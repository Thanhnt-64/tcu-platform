#pragma once
#include "IMCUMgr.h"
#include <memory>
namespace tcu::mcu::service {
class MCUMgr final:public v1::IJsonService {
 public:
  explicit MCUMgr(v1::Runtime&);
  ~MCUMgr() override;
  v1::Json Invoke(const v1::Json&) override;
  std::string ServiceName() const override {return MCUApi::name;}
  void Stop() override;
 private:
  struct Impl;
  std::shared_ptr<Impl> impl_;
};
}
