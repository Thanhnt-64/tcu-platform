#pragma once
#include "v1/Rpc.hpp"
#include <memory>

namespace tcu::ada::service {
class ADAV1Mgr final : public tcu::v1::IJsonService {
  public:
    explicit ADAV1Mgr(tcu::v1::Runtime&);
    ~ADAV1Mgr() override;
    tcu::v1::Json Invoke(const tcu::v1::Json&) override;
    std::string ServiceName() const override { return "tcu.ada"; }
    void Stop() override;
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::ada::service
