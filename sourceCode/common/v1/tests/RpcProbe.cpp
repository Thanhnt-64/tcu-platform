#include "v1/Rpc.hpp"
struct Echo : tcu::v1::IJsonService {
    explicit Echo(tcu::v1::Runtime&) {}
    std::string ServiceName()const override{return "test.rpc";}
    tcu::v1::Json Invoke(const tcu::v1::Json& input)override{
        const auto peer=tcu::v1::CurrentCaller();
        return {{"echo",input},{"role",peer.role},{"instance",peer.instance}};
    }
};
struct Api{static constexpr unsigned id=0x1fff;static constexpr auto name="test.rpc";using Interface=tcu::v1::IJsonService;using Stub=tcu::v1::SecureStub;};
int main(int argc,char**argv){return tcu::v1::RunService<Api,Echo>(argc,argv);}
