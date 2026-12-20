#pragma once

#include "RequestPlan.h"
#include <set>

namespace tcu::ada::service {
// Tracks complete responders and the byte budget across ContinueReceive replies.
class ResponseWindow final {
  public:
    explicit ResponseWindow(timing::Deadline end) : receiveEnd(end) {
    }

    // True when the current UDS operation has a final result.
    bool accept(const RequestPlan& plan,
                const ipc::Bytes& uds,
                const remotediag::ExecutionResult& reply,
                bool hasContext,
                timing::Deadline workEnd,
                Result& output);

    timing::Deadline receiveEnd;

  private:
    std::set<std::pair<unsigned, unsigned>> completed_;
    std::size_t byteCount_ = 0;
    bool negative_ = false;
};
} // namespace tcu::ada::service
