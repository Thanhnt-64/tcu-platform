#!/usr/bin/env python3
"""Exercise tester -> ADA -> RemoteDiag through the real binderSocket Driver."""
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

CLIENT_SOURCE = r'''
#include "IADAMgr.h"
#include "IRemoteDiagMgr.h"
#include "Log.h"
#include <iostream>
#include <stdexcept>
using namespace tcu::ada;
void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
template<class F> void invalid(F action) {
    try { action(); } catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("oversized client field accepted");
}
class BadRemote final : public ipc::rpc::IService {
    ipc::rpc::Reply invoke(ipc::OperationId, const ipc::Bytes&, const ipc::rpc::Context&) override {
        return {ipc::Status::Ok, {2}}; // Invalid RemoteDiag reply schema, not an ECU PDU.
    }
};
int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::invalid_argument("client requires port and mode");
        const auto port = std::stoul(argv[1]);
        if (port > 65535) throw std::invalid_argument("invalid port");
        const std::string mode = argv[2];
        ipc::log::Config config;
        config.service = "ada-test-client";
        ipc::log::Logger::instance().configure(config);
        ipc::rpc::Process process;
        if (mode == "bad-server") {
            process.publish(static_cast<unsigned short>(port), tcu::remotediag::RemoteDiagApi::id,
                            tcu::remotediag::RemoteDiagApi::name, std::make_shared<BadRemote>());
            std::cout << "READY bad-remote" << std::endl;
            process.waitForSignal();
            return 0;
        }
        process.start(static_cast<unsigned short>(port), 0x1102, "tcu.ada.test." + mode);
        ipc::rpc::Binder binder(process);
        auto proxy = binder.getService<ADAApi>();
        IADAMgr& api = proxy;
        const Request valid{"vin-1", Addressing::Physical, "CURRENT_TCU", {0x22, 0xf1, 0x90}};
        auto check = [&](Request request, Error expected) {
            const auto result = api.Execute(request);
            require(result.request_id == request.request_id, "tester request identity lost");
            require(result.error == expected, "wrong ADA final error");
        };
        if (mode == "initial") {
            auto request = valid;
            request.request_id.clear(); check(request, Error::InvalidRequest);
            request = valid; request.uds_request.clear(); check(request, Error::InvalidRequest);
            request = valid; request.addressing = Addressing::Unspecified; check(request, Error::InvalidRequest);
            request = valid; request.target = "UNKNOWN_ECU"; check(request, Error::UnknownTarget);
            request = valid; request.addressing = Addressing::Functional; check(request, Error::NotImplemented);
            request = valid; request.uds_request = {0x19, 1, 0xff}; check(request, Error::UnsupportedOperation);
            request = valid; request.uds_request = {0x22, 0xf1}; check(request, Error::InvalidRequest);
            request = valid; request.uds_request = {0x22, 0xf1, 0x90, 0}; check(request, Error::InvalidRequest);
            request = valid; request.uds_request = {0x22, 0xf1, 0x90, 0xf1, 0x91};
            check(request, Error::NotImplemented);
            request = valid; request.uds_request = {0x22, 0xf1, 0x91}; check(request, Error::UnsupportedOperation);
            request = valid; request.uds_request.resize(maxUdsBytes + 1);
            invalid([&] { api.Execute(request); });
            request = valid; request.request_id.resize(maxIdentityBytes + 1, 'x');
            invalid([&] { api.Execute(request); });
            auto raw = process.remote(process.resolve(ADAApi::name));
            auto rejected = [&](ipc::OperationId op, ipc::Bytes data, ipc::Status status) {
                try { raw.call(op, std::move(data)); }
                catch (const ipc::rpc::Error& error) {
                    require(error.status() == status, "wrong malformed request status");
                    return;
                }
                throw std::runtime_error("malformed ADA payload accepted");
            };
            rejected(1, {}, ipc::Status::InvalidRequest);
            rejected(1, {2}, ipc::Status::InvalidRequest);
            rejected(1, {1, 0xff, 0xff}, ipc::Status::InvalidRequest);
            rejected(1, {1, 0, 0, 0xff}, ipc::Status::InvalidRequest);
            rejected(999, {}, ipc::Status::NotFound);
        }
        if (mode == "missing") {
            check(valid, Error::RemoteUnavailable);
            auto invalid_request = valid;
            invalid_request.uds_request.clear();
            check(invalid_request, Error::InvalidRequest);
        } else if (mode == "bad-reply") {
            check(valid, Error::InvalidResponse);
        } else {
            check(valid, Error::NotImplemented); // Preserve real RemoteDiag draft outcome.
        }
        std::cout << "CLIENT_ID " << process.identity() << '\n';
        std::cout << "PASS ADA " << mode << std::endl;
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "ADA fixture: " << error.what() << std::endl;
        return 1;
    }
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--write-client', type=Path)
    parser.add_argument('--ada-dir', type=Path)
    parser.add_argument('--remote-dir', type=Path)
    parser.add_argument('--driver', type=Path)
    args = parser.parse_args()
    if args.write_client:
        args.write_client.write_text(CLIENT_SOURCE)
        return
    if not all((args.ada_dir, args.remote_dir, args.driver)):
        parser.error('--ada-dir, --remote-dir and --driver are required')
    ada = args.ada_dir.resolve()
    remote = args.remote_dir.resolve()
    processes = []

    def start(command, directory):
        directory.mkdir()
        proc = subprocess.Popen([str(arg) for arg in command], cwd=directory,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                env={**os.environ, 'IPC_LOG_LEVEL': 'DEBUG',
                                     'IPC_LOG_DIR': str(directory / 'logs'), 'IPC_LOG_CONSOLE': '0'})
        lines, history = queue.Queue(), []

        def read():
            for line in proc.stdout:
                history.append(line.rstrip())
                lines.put(line.rstrip())
            lines.put(None)

        reader = threading.Thread(target=read, daemon=True)
        reader.start()
        processes.append((proc, reader))
        return proc, lines, history

    def wait_line(state, prefix):
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            try:
                line = state[1].get(timeout=max(0.01, deadline - time.monotonic()))
            except queue.Empty:
                break
            if line is None:
                break
            if line.startswith(prefix):
                return line
        raise AssertionError(f'missing {prefix}, exit={state[0].poll()}, output={state[2]}')

    def stop(state):
        state[0].send_signal(signal.SIGTERM)
        assert state[0].wait(timeout=5) == 0, state[2]

    def records(directory):
        return [json.loads(line) for path in (directory / 'logs').rglob('*.jsonl')
                for line in path.read_text().splitlines()]

    with tempfile.TemporaryDirectory(prefix='tcu-ada-ipc-') as scratch:
        root = Path(scratch)
        try:
            router = start([args.driver.resolve(), 0], root / 'driver')
            port = wait_line(router, 'READY driver ').split()[-1]
            first = start([remote / 'remotediag-service', port], root / 'remote-first')
            wait_line(first, 'READY remotediag ')
            service = start([ada / 'ada-service', port], root / 'ada')
            wait_line(service, 'READY ada ')

            def client(mode):
                state = start([ada / 'ada-client', port, mode], root / mode)
                peer = wait_line(state, 'CLIENT_ID ').split()[-1]
                wait_line(state, f'PASS ADA {mode}')
                assert state[0].wait(timeout=5) == 0, state[2]
                return peer

            peer = client('initial')
            print('PASS tester -> ADA validation -> real RemoteDiag; malformed and unsupported requests rejected')
            stop(first)
            accepted = [r for r in records(root / 'remote-first')
                        if r['message'] == 'Execute received; no backend dispatch']
            assert len(accepted) == 1, accepted
            print('PASS exactly one RemoteDiag dispatch; rejected tester requests never forwarded')

            client('missing')
            print('PASS missing RemoteDiag -> typed final error, ADA remains responsive')
            bad = start([ada / 'ada-client', port, 'bad-server'], root / 'bad-remote')
            wait_line(bad, 'READY bad-remote')
            client('bad-reply')
            stop(bad)
            print('PASS malformed RemoteDiag reply -> ADA InvalidResponse, no false success')
            restored = start([remote / 'remotediag-service', port], root / 'remote-restored')
            wait_line(restored, 'READY remotediag ')
            client('restored')
            stop(restored)
            assert sum(r['message'] == 'Execute received; no backend dispatch'
                       for r in records(root / 'remote-restored')) == 1
            print('PASS next request resolves restarted provider without replaying previous request')

            notice = f'Peer disconnected on MainLooper peer={peer}'
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if any(notice in path.read_text() for path in (root / 'ada' / 'logs').rglob('*.jsonl')):
                    break
                time.sleep(0.02)
            else:
                raise AssertionError('ADA disconnect event missing')
            stop(service)
            logs = records(root / 'ada')
            loop_threads = {r['tid'] for r in logs if r['class'] == 'Looper' and r['message'] == 'Loop started'}
            events = [r for r in logs if r['message'] == notice]
            assert events and all(r['tid'] in loop_threads for r in events)
            rpc_threads = {r['tid'] for r in logs if r['message'] == 'Forward Execute to RemoteDiag once'}
            assert rpc_threads and rpc_threads.isdisjoint(loop_threads)
            assert sum(r['message'] == 'Forward Execute to RemoteDiag once' for r in logs) == 3
            print('PASS ADA callbacks on MainLooper, nested sync RPC on service executor, clean SIGTERM')
        finally:
            for proc, reader in reversed(processes):
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait(timeout=5)
                reader.join(timeout=1)
                if proc.stdout:
                    proc.stdout.close()


if __name__ == '__main__':
    main()
