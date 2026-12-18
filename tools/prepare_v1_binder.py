#!/usr/bin/env python3
"""Pinned downstream adaptation; never modify the checked-out submodule.

Enable optional bounded concurrent dispatch/worker budgets and explicit resolve
RPC timeout. Legacy defaults remain serialized, two business workers and5s.
"""
import argparse
from pathlib import Path
import shutil
import subprocess

PIN = "085a1526794403d66db5eba5a31c753cc67534bb"

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    source=args.source.resolve()
    output=args.output.resolve()
    if source==output or source in output.parents:
        raise SystemExit('output must be outside the source dependency')
    head=subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True).strip()
    if head!=PIN:
        raise SystemExit('unsupported binderSocket revision; review patch before updating pin')
    marker=output/'.v1-adaptation'
    if marker.exists() and marker.read_text()==PIN+'-dispatch-v2\n':
        if not (output/'tests').exists():
            shutil.copytree(source/'tests',output/'tests')
        return
    output.mkdir(parents=True,exist_ok=True)
    for name in ('framework','driver','services','tests'):
        shutil.copytree(source/name,output/name,dirs_exist_ok=True)
    shutil.copy2(source/'Makefile',output/'Makefile')
    def patch(relative,old,new):
        path=output/relative
        text=path.read_text()
        if text.count(old)!=1:
            raise SystemExit(f'patch context mismatch: {relative}: {old}')
        path.write_text(text.replace(old,new))
    patch('framework/rpc/include/Stub.h','std::size_t capacity = 64);','std::size_t capacity = 64, bool serialized = true);')
    patch('framework/rpc/include/Stub.h','asio::strand<asio::any_io_executor> executor_;','asio::any_io_executor executor_;')
    patch('framework/rpc/src/Stub.cpp','asio::any_io_executor executor, std::size_t capacity)','asio::any_io_executor executor, std::size_t capacity, bool serialized)')
    patch('framework/rpc/src/Stub.cpp','executor_(asio::make_strand(executor))','executor_(serialized ? asio::any_io_executor(asio::make_strand(executor)) : executor)')
    patch('framework/application/include/Process.h','    Process();','    explicit Process(std::size_t business_threads = 2, bool serialized = true);')
    patch('framework/application/include/Process.h','ServiceAddress resolve(const std::string& name) const;','ServiceAddress resolve(const std::string& name, std::chrono::milliseconds timeout = std::chrono::seconds(5)) const;')
    patch('framework/application/include/Process.h','asio::thread_pool business_{2};','asio::thread_pool business_;\n    bool serialized_ = true;')
    patch('framework/application/src/Process.cpp','Process::Process() {','Process::Process(std::size_t business_threads, bool serialized) : business_(business_threads), serialized_(serialized) {')
    patch('framework/application/src/Process.cpp','business_.get_executor()))','business_.get_executor(), 64, serialized_))')
    patch('framework/application/src/Process.cpp','ServiceAddress Process::resolve(const std::string& name) const {','ServiceAddress Process::resolve(const std::string& name, std::chrono::milliseconds timeout) const {')
    patch('framework/application/src/Process.cpp','ControlCodec::encodeName(name)));','ControlCodec::encodeName(name), timeout));')
    # Both accepted Driver sockets and connecting service sockets carry small
    # RPC/control frames. Avoid Nagle/delayed-ACK stalls in bounded calls.
    patch('framework/transport/src/TcpConnection.cpp',
          'throw std::invalid_argument("invalid transport limits");',
          'throw std::invalid_argument("invalid transport limits");\n    if (socket_.is_open()) socket_.set_option(tcp::no_delay(true));')
    patch('framework/transport/src/TcpConnection.cpp',
          '                                        self->connectTimer_.cancel();',
          '                                        self->socket_.set_option(tcp::no_delay(true), ec);\n'
          '                                        if (ec) { self->fail(ec); return; }\n'
          '                                        self->connectTimer_.cancel();')
    marker.write_text(PIN+'-dispatch-v2\n')
    print('Prepared bounded concurrent dispatch over pinned binderSocket; source unchanged')

if __name__=='__main__':
    main()
