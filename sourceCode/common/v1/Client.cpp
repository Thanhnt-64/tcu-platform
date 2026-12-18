#include "v1/Rpc.hpp"
#include <cstdlib>
#include <iostream>
#include <iterator>
int main(int argc,char**argv) {
    try {
        if(argc!=4)throw std::invalid_argument("usage: v1-client DRIVER_PORT SERVICE_NAME SERVICE_ID");
        const auto port=std::stoul(argv[1]);
        const auto id=std::stoul(argv[3],nullptr,0);
        if(port>65535 || id>0xffffffffUL)throw std::invalid_argument("invalid port/service ID");
        ipc::log::Config config;
        config.service="v1-client";
        ipc::log::Logger::instance().configure(config);
        if(!std::getenv("TCU_V1_WORKERS"))setenv("TCU_V1_WORKERS","2",1);
        tcu::v1::Runtime runtime(static_cast<unsigned short>(port));
        runtime.RegisterClient("v1-client-"+tcu::v1::Uuid());
        const auto input=std::string(std::istreambuf_iterator<char>(std::cin),std::istreambuf_iterator<char>());
        const auto request=tcu::v1::Json::parse(input);
        auto timeout=std::chrono::milliseconds(20000);
        if(const char* value=std::getenv("TCU_V1_CALL_TIMEOUT_MS"))timeout=std::chrono::milliseconds(std::stoll(value));
        std::cout<<runtime.Call(argv[2],static_cast<std::uint32_t>(id),request,timeout).dump()<<std::endl;
        return 0;
    } catch(const std::exception&error) {
        std::cerr<<"v1-client: "<<error.what()<<std::endl;
        return 1;
    }
}
