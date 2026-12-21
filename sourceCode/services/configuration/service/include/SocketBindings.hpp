#pragma once
#include "Binding.hpp"
#include "ConfigMgrStub.hpp"

// Forward declarations only; native framework headers/linking await service integration.
class Looper;
namespace ipc::rpc {
class Endpoint;
}

namespace tcu::config::service {
enum class InvocationPolicy { Serialized, Concurrent };
struct ServerBindingOptions {
    std::string service_name;
    InvocationPolicy invocation_policy;
    std::size_t maximum_in_flight{};
    std::size_t maximum_bytes{};
};

class SocketConfigClientBinding final : public IConfigClientBinding {
  public:
    SocketConfigClientBinding(std::shared_ptr<ipc::rpc::Endpoint>, const std::string& service_name);
    ~SocketConfigClientBinding() override;
    Result<EncodedPayload>
    Call(ConfigMethod, const EncodedPayload&, const RpcCallOptions&) override;
    Result<std::string> RegisterLocalListener(std::shared_ptr<IConfigListenMgr>) override;
    Status RetireLocalListener(const std::string&, const RpcCallOptions&) override;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class SocketConfigServerBinding {
  public:
    SocketConfigServerBinding(std::shared_ptr<ipc::rpc::Endpoint>,
                              ConfigMgrStub&,
                              const ServerBindingOptions&);
    ~SocketConfigServerBinding();
    Status Register();
    Status CloseAdmissionAndDrain(const DrainBudget&);
    Status Unregister();

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class SocketLooperExecutor final : public IExecutionContext {
  public:
    explicit SocketLooperExecutor(::Looper&);
    ~SocketLooperExecutor() override;
    Status Post(std::function<void()>, std::size_t accounted_bytes) override;
    Status CloseAdmissionAndDrain(const DrainBudget&);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class ConfigTimerBinding {
  public:
    ConfigTimerBinding(IExecutionContext& main_context, std::weak_ptr<IMainEventSink>);
    ~ConfigTimerBinding();
    Result<std::string> Schedule(const TimerExpired&, const ClockStamp& due);
    Status Cancel(const std::string& timer_id);
    Status StopAndDrain(const DrainBudget&);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class SocketNotificationTransport final : public INotificationTransport {
  public:
    explicit SocketNotificationTransport(std::shared_ptr<ipc::rpc::Endpoint>);
    ~SocketNotificationTransport() override;
    Status Send(const ListenerRoute&, const ConfigNotification&) override;
    Status Drain(const DrainBudget&) override;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class SocketPlatformEventSource final : public IPlatformEventSource {
  public:
    explicit SocketPlatformEventSource(std::shared_ptr<ipc::rpc::Endpoint>);
    ~SocketPlatformEventSource() override;
    Status Subscribe(std::weak_ptr<IMainEventSink>) override;
    Status UnsubscribeAndDrain(const DrainBudget&) override;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
