#pragma once
#include "IRemoteDiagV1.h"
#include <memory>
namespace tcu::remotediag::service {
class RemoteDiagV1 final : public v1::IJsonService {
  public:
    explicit RemoteDiagV1(v1::Runtime&);
    ~RemoteDiagV1() override;
    v1::Json Invoke(const v1::Json&) override;
    std::string ServiceName() const override { return RemoteDiagV1Api::name; }
    void Stop() override;
  private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
}
