#pragma once
#include "v1/Rpc.hpp"
#include <memory>
namespace tcu::diagnostic::service {
class DiagnosticMgr final : public tcu::v1::IJsonService {
  public:
    explicit DiagnosticMgr(tcu::v1::Runtime&);
    ~DiagnosticMgr() override;
    tcu::v1::Json Invoke(const tcu::v1::Json&) override;
    std::string ServiceName() const override { return "tcu.diagnostic"; }
    void Stop() override;
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::diagnostic::service
