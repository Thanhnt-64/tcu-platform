#!/usr/bin/env python3
"""Build fixture source or check the real Driver/RemoteDiag/client process flow."""
import argparse
import json
import os
from pathlib import Path
import queue
import signal
import subprocess
import tempfile
import threading
import time

# Fixture only: generated into the ignored build directory, not another
# production service source file. It uses the same typed client API as ADA.
CLIENT_SOURCE = r'''
#include "IRemoteDiagMgr.h"
#include "Log.h"
#include <iostream>
#include <stdexcept>

using namespace tcu::remotediag;
void require(bool condition, const char* text) {
    if (!condition) throw std::runtime_error(text);
}
template<class F> void invalid(F action) {
    try { action(); } catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("invalid client input was accepted");
}
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::invalid_argument("client requires Driver port");
        const auto port = std::stoul(argv[1]);
        if (port > 65535) throw std::invalid_argument("invalid port");
        ipc::log::Config config;
        config.service = "remotediag-test-client";
        ipc::log::Logger::instance().configure(config);
        ipc::rpc::Process process;
        // This fixture registers its session under a separate demo identity.
        process.start(static_cast<unsigned short>(port), 0x1002, "tcu.remotediag.test-client");
        ipc::rpc::Binder binder(process);
        auto proxy = binder.getService<RemoteDiagApi>();
        IRemoteDiagMgr& api = proxy;
        ExecutionRequest request{"req-1", Route::Local, Addressing::Physical,
                                 "CURRENT_TCU", {0x22, 0xf1, 0x90}};
        const auto result = api.Execute(request);
        require(result.request_id == request.request_id && result.error == Error::NotImplemented,
                "Execute did not return explicit draft result");
        request.route = Route::External;
        request.addressing = Addressing::Functional;
        request.uds_request.resize(maxUdsBytes, 0xa5);
        require(api.Execute(request).error == Error::NotImplemented, "4095-byte request failed");
        require(api.ContinueReceive({"req-1", "context-1"}).error == Error::NotImplemented,
                "ContinueReceive failed");
        require(api.Cancel({"req-1", "context-1"}).error == Error::NotImplemented, "Cancel failed");
        request.uds_request.clear();
        require(api.Execute(request).error == Error::InvalidArgument, "empty UDS accepted");
        require(api.ContinueReceive({"req-1", ""}).error == Error::InvalidArgument,
                "empty receive context accepted");
        require(api.Cancel({"", "context-1"}).error == Error::InvalidArgument,
                "empty cancellation identity accepted");
        request.uds_request.resize(maxUdsBytes + 1);
        invalid([&] { api.Execute(request); });
        invalid([&] { api.Cancel({std::string(maxIdentityBytes + 1, 'x'), "context-1"}); });

        const auto address = process.resolve(RemoteDiagApi::name);
        auto raw = process.remote(address);
        auto rejected = [&](ipc::OperationId operation, ipc::Bytes payload, ipc::Status status) {
            try { raw.call(operation, std::move(payload)); }
            catch (const ipc::rpc::Error& error) {
                require(error.status() == status, "wrong remote error status");
                return;
            }
            throw std::runtime_error("malformed request accepted");
        };
        rejected(1, {}, ipc::Status::InvalidRequest);
        rejected(1, {2}, ipc::Status::InvalidRequest); // Wrong major version.
        rejected(2, {1, 0xff, 0xff}, ipc::Status::InvalidRequest); // Field exceeds bounds.
        rejected(3, {1, 0, 0, 0, 0, 0}, ipc::Status::InvalidRequest); // Trailing byte.
        rejected(999, {}, ipc::Status::NotFound);
        require(api.Execute({"after-errors", Route::Local, Addressing::Physical,
                             "CURRENT_TCU", {0x22}}).error == Error::NotImplemented,
                "service did not recover after invalid requests");
        std::cout << "CLIENT_ID " << process.identity() << '\n';
        std::cout << "PASS typed APIs, bounds, malformed payloads and error separation" << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "client: " << error.what() << std::endl;
        return 1;
    }
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--write-client', type=Path)
    parser.add_argument('--build-dir', type=Path)
    parser.add_argument('--driver', type=Path)
    args = parser.parse_args()
    if args.write_client:
        args.write_client.write_text(CLIENT_SOURCE)
        return
    if not args.build_dir or not args.driver:
        parser.error('--build-dir and --driver required for integration')
    build_dir = args.build_dir.resolve()
    driver = args.driver.resolve()
    processes = []

    def start(command, directory):
        directory.mkdir()
        proc = subprocess.Popen([str(arg) for arg in command], cwd=directory,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                env={**os.environ, 'IPC_LOG_LEVEL': 'DEBUG',
                                     'IPC_LOG_DIR': str(directory / 'logs'), 'IPC_LOG_CONSOLE': '0'})
        lines = queue.Queue()
        history = []

        def read():
            for line in proc.stdout:
                history.append(line.rstrip())
                lines.put(line.rstrip())
            lines.put(None)

        threading.Thread(target=read, daemon=True).start()
        processes.append((proc, history))
        return proc, lines, history

    def wait_line(state, prefix):
        proc, lines, history = state
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            try:
                line = lines.get(timeout=max(0.01, deadline - time.monotonic()))
            except queue.Empty:
                break
            if line is None:
                break
            if line.startswith(prefix):
                return line
        raise AssertionError(f'missing {prefix!r}, exit={proc.poll()}, output={history}')

    with tempfile.TemporaryDirectory(prefix='tcu-remotediag-ipc-') as scratch:
        root = Path(scratch)
        try:
            router = start([driver, 0], root / 'driver')
            port = wait_line(router, 'READY driver ').split()[-1]
            service = start([build_dir / 'remotediag-service', port], root / 'service')
            wait_line(service, 'READY remotediag ')
            client = start([build_dir / 'remotediag-client', port], root / 'client')
            peer = wait_line(client, 'CLIENT_ID ').split()[-1]
            wait_line(client, 'PASS typed APIs,')
            assert client[0].wait(timeout=5) == 0, client[2]
            print('PASS real typed RPC through Driver and separate RemoteDiag process')

            # Wait for the asynchronous disconnect event, not an arbitrary
            # sleep followed by SIGTERM that could race Driver notification.
            notice = f'Peer disconnected on MainLooper peer={peer}'
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if any(notice in path.read_text()
                       for path in (root / 'service' / 'logs').rglob('*.jsonl')):
                    break
                time.sleep(0.02)
            else:
                raise AssertionError('Driver disconnect notification not delivered')

            # Shutdown flushes native logs and drains posted Handler messages.
            service[0].send_signal(signal.SIGTERM)
            assert service[0].wait(timeout=5) == 0, service[2]
            records = []
            for logfile in (root / 'service' / 'logs').rglob('*.jsonl'):
                records.extend(json.loads(line) for line in logfile.read_text().splitlines())
            loop_threads = {record['tid'] for record in records
                            if record['class'] == 'Looper' and record['message'] == 'Loop started'}
            notices = [record for record in records
                       if record['message'] == notice]
            assert notices and all(record['tid'] in loop_threads for record in notices), records[-10:]
            stub_threads = {record['tid'] for record in records
                            if record['class'] == 'Stub' and record['message'].startswith('Invoke operation=')}
            assert stub_threads and loop_threads.isdisjoint(stub_threads), records[-10:]
            print('PASS Driver disconnect -> weak owner -> InputMgr -> MainLooper; RPC on separate executor')
            print('PASS SIGTERM shutdown drains Handler targets before destruction')
        finally:
            for proc, _ in reversed(processes):
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait(timeout=5)
                if proc.stdout:
                    proc.stdout.close()


if __name__ == '__main__':
    main()
