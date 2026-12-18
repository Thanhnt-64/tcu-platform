#pragma once
#include "Binder.h"
#include "Log.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

namespace tcu::v1 {
using Json = nlohmann::json;
struct Peer { std::string role, instance; ipc::EndpointId endpoint = 0; };
Peer CurrentCaller();
std::int64_t NowNs();
std::string Uuid();
std::string UpperHex(const ipc::Bytes&);
ipc::Bytes ParseHex(const std::string&);

class IJsonService {
  public:
    virtual ~IJsonService() = default;
    virtual Json Invoke(const Json&) = 0;
    virtual std::string ServiceName() const = 0;
    virtual void Stop() {}
};
class SecureStub final : public ipc::rpc::IService {
  public:
    explicit SecureStub(std::shared_ptr<IJsonService>);
    ~SecureStub() override;
    ipc::rpc::Reply invoke(ipc::OperationId, const ipc::Bytes&, const ipc::rpc::Context&) override;
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
class Runtime {
  public:
    explicit Runtime(unsigned short port);
    ~Runtime();
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    Json Call(const std::string& service, std::uint32_t id, const Json&,
              std::chrono::milliseconds timeout = std::chrono::seconds(5));
    template<class Api> void Publish(std::shared_ptr<IJsonService> service) {
        if (service->ServiceName() != Api::name)
            throw std::invalid_argument("service/API name mismatch");
        binder_->publish<Api>(port_, std::move(service));
    }
    void RegisterClient(const std::string&, std::uint32_t id = 0x1f01);
    void OnDisconnect(std::function<void(ipc::EndpointId)>);
    const std::string& InstanceId() const;
    const std::string& Instance() const { return InstanceId(); }
    const std::string& Role() const;
    ipc::EndpointId EndpointId() const;
    void WaitForSignal();
    void Stop();
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    unsigned short port_;
    std::unique_ptr<ipc::rpc::Binder> binder_;
};
template<class Api, class Implementation>
int RunService(int argc, char** argv) {
    try {
        ipc::log::Config config;
        config.service = Api::name;
        ipc::log::Logger::instance().configure(config);
        const auto port = argc > 1 ? std::stoul(argv[1]) : 9000UL;
        if (port > 65535) throw std::invalid_argument("invalid Driver port");
        Runtime runtime(static_cast<unsigned short>(port));
        auto service = std::make_shared<Implementation>(runtime);
        runtime.Publish<Api>(service);
        std::cout << "READY " << Api::name << ' ' << runtime.EndpointId() << std::endl;
        try { runtime.WaitForSignal(); }
        catch (...) { service->Stop(); runtime.Stop(); throw; }
        service->Stop();
        runtime.Stop();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << Api::name << ": " << error.what() << '\n';
        return 1;
    }
}
} // namespace tcu::v1
