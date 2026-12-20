#include "DiagnosticTransaction.h"
#include "ResponseWindow.h"
#include "services/LinuxIds.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace tcu::ada::service {
namespace remote = tcu::remotediag;
namespace {
constexpr timing::Deadline ms = 1000000;
} // namespace

DiagnosticTransaction::DiagnosticTransaction(ipc::rpc::Binder binder,
                                             ipc::EndpointId peer,
                                             const std::string& id)
    : owner(peer), requestId(id), binder_(binder) {
}

void DiagnosticTransaction::cancel() {
    std::string remoteId;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (cancelled_.exchange(true))
            return;
        remoteId = remoteRequest_;
    }
    changed_.notify_all();
    if (remoteId.empty())
        return;
    try {
        const auto end = timing::NowNs() + 120 * ms;
        (void)remoteService(end, true).Cancel({remoteId, {}, end});
    } catch (const std::exception&) {
        // The backend lifetime still bounds cleanup if the peer has gone away.
    }
}

void DiagnosticTransaction::checkTime(timing::Deadline deadline) const {
    if (cancelled_)
        throw Failure(Error::Cancelled, "ADA stopped or tester disconnected");
    if (timing::NowNs() >= deadline)
        throw Failure(Error::ResponseTimeout, "Request deadline reached; no retransmission");
}

void DiagnosticTransaction::wait(timing::Deadline deadline, unsigned milliseconds) {
    const auto end = std::min(deadline, timing::NowNs() + milliseconds * ms);
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait_until(lock,
                        std::chrono::steady_clock::time_point(std::chrono::nanoseconds(end)),
                        [&] { return cancelled_.load(); });
    lock.unlock();
    checkTime(deadline);
}

mcu::McuCall
DiagnosticTransaction::makeCall(timing::Deadline outer, unsigned ceilingMs, bool cleanup) {
    if (!cleanup)
        checkTime(outer);
    const auto end = std::min(outer, timing::NowNs() + (ceilingMs + 20) * ms);
    if (end <= timing::NowNs())
        throw Failure(Error::ResponseTimeout, "MCU operation deadline reached");
    mcu::McuCall call;
    call.rpc_id = ids::Uuid();
    call.caller_instance_id = "endpoint-" + std::to_string(binder_.identity());
    call.call_deadline_mono_ns = end;
    if (!boot_.empty())
        call.expected_mcu_boot_id = boot_;
    return call;
}

mcu::MCUProxy DiagnosticTransaction::mcuService(const mcu::McuCall& call) {
    return binder_.getService<mcu::MCUApi>(mcu::MCUApi::name,
                                           timing::Remaining(call.call_deadline_mono_ns));
}

template <class T>
void DiagnosticTransaction::validate(const mcu::McuCall& call, const mcu::Reply<T>& reply) const {
    if (reply.rpc_id != call.rpc_id || reply.code > 35)
        throw Failure(Error::RemoteError, "Invalid MCU reply identity");
    if (!boot_.empty() && reply.mcu_boot_id != boot_)
        throw Failure(Error::Interrupted, "MCU boot generation changed");
}

remote::RemoteDiagProxy DiagnosticTransaction::remoteService(timing::Deadline deadline,
                                                             bool cleanup) {
    if (!cleanup)
        checkTime(deadline);
    if (timing::NowNs() >= deadline)
        throw Failure(Error::ResponseTimeout, "RemoteDiag deadline reached");
    return binder_.getService<remote::RemoteDiagApi>(remote::RemoteDiagApi::name,
                                                     timing::Remaining(deadline));
}

void DiagnosticTransaction::closeContext(timing::Deadline deadline, bool cancel) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        remoteRequest_.clear();
    }
    if (context_.empty())
        return;
    try {
        if (cancel) {
            const auto end = std::min(deadline, timing::NowNs() + 120 * ms);
            const auto reply = remoteService(end, true).Cancel({contextRequest_, context_, end});
            if (reply.error != remote::Error::Ok && reply.error != remote::Error::UnknownContext)
                cleanupError_ = remote::ToString(reply.error);
        }
        const auto end = std::min(deadline, timing::NowNs() + 120 * ms);
        const auto reply = remoteService(end, true).Close({contextRequest_, context_, end});
        if (reply.error != remote::Error::Ok && reply.error != remote::Error::UnknownContext)
            cleanupError_ = remote::ToString(reply.error);
        if (!reply.cleanup_error.empty())
            cleanupError_ = reply.cleanup_error;
    } catch (const std::exception&) {
        cleanupError_ = "Backend cleanup outcome uncertain";
    }
    context_.clear();
    guardDue_ = true;
}

void DiagnosticTransaction::cleanup(timing::Deadline outer, bool cancel) {
    closeContext(outer, cancel);
    if (guardDue_ && !cancelled_ && timing::NowNs() + 250 * ms < outer) {
        try {
            wait(outer, 250);
        } catch (...) {
        }
        guardDue_ = false;
    }
    for (auto it = grants_.rbegin(); it != grants_.rend(); ++it) {
        try {
            const auto call = makeCall(outer, 100, true);
            const auto result = mcuService(call).ReleaseNetwork(call, *it);
            validate(call, result);
            if (result.code)
                cleanupError_ = result.error;
        } catch (const std::exception&) {
            cleanupError_ = "Network release outcome uncertain";
        }
    }
    grants_.clear();
}

void DiagnosticTransaction::acquireNetworks(RequestPlan& plan, timing::Deadline deadline) {
    const auto call = makeCall(deadline, 100);
    const auto capabilities = mcuService(call).GetCapabilities(call, {});
    validate(call, capabilities);
    if (capabilities.code || !capabilities.result)
        throw Failure(Error::NetworkPreparationFailed, capabilities.error);
    boot_ = capabilities.mcu_boot_id;
    revision_ = capabilities.result->profile_revision;
    if (revision_ != 1)
        throw Failure(Error::ConfigurationError, "Unsupported MCU profile revision");
    for (auto& branch : plan.branches) {
        mcu::AcquireNetworkArgs args;
        args.network_id = branch.network_id;
        args.acquire_id = ids::Uuid();
        args.expected_profile_revision = revision_;
        mcu::ReleaseNetworkArgs revoke;
        revoke.acquire_id = args.acquire_id;
        bool acquired = false;
        for (unsigned attempt = 1; attempt <= 3; ++attempt) {
            checkTime(deadline);
            args.attempt_no = attempt;
            mcu::Reply<mcu::LeaseResult> reply;
            try {
                const auto acquireCall = makeCall(deadline, 2000);
                reply = mcuService(acquireCall).AcquireNetwork(acquireCall, args);
                validate(acquireCall, reply);
            } catch (...) {
                grants_.push_back(revoke); // Lost reply may conceal a committed lease.
                throw;
            }
            if (!reply.code) {
                if (!reply.result || reply.result->lease_token.empty() ||
                    reply.result->state != "READY") {
                    grants_.push_back(revoke);
                    throw Failure(Error::NetworkPreparationFailed,
                                  "MCU did not return a committed READY grant");
                }
                const auto& grant = *reply.result;
                revoke.lease_token = grant.lease_token;
                revoke.acquire_id.reset();
                revoke.generation.server_generation = grant.server_generation;
                revoke.generation.profile_generation = grant.profile_generation;
                revoke.generation.network_epoch = grant.network_epoch;
                grants_.push_back(revoke);
                branch.lease_token = grant.lease_token;
                acquired = true;
                break;
            }
            if (reply.error != "NETWORK_START_FAILED" || attempt == 3) {
                if (reply.error != "NETWORK_START_FAILED")
                    grants_.push_back(revoke);
                throw Failure(Error::NetworkPreparationFailed, reply.error);
            }
            wait(deadline, attempt == 1 ? 200 : 400);
        }
        if (!acquired)
            throw Failure(Error::NetworkPreparationFailed, "Network could not become READY");
    }
}

Result DiagnosticTransaction::collect(const RequestPlan& plan,
                                      const ipc::Bytes& uds,
                                      const std::string& remoteId,
                                      timing::Deadline outer,
                                      unsigned windowMs) {
    const auto workEnd = outer - cleanupReserve;
    checkTime(workEnd);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        remoteRequest_ = remoteId;
    }
    auto output = resultFor(
        remoteId, Error::ResponseTimeout, "No complete ECU response in configured window");
    remote::ExecutionRequest request;
    request.request_id = remoteId;
    request.route = plan.local ? remote::Route::Local : remote::Route::External;
    request.addressing =
        plan.functional ? remote::Addressing::Functional : remote::Addressing::Physical;
    request.uds_request = uds;
    request.caller_deadline = workEnd;
    request.receive_deadline = workEnd;
    request.receive_window_ms = windowMs;
    request.timer_start =
        plan.local ? remote::TimerStart::LocalDispatch : remote::TimerStart::ConfirmedTx;
    request.lifetime_ms = static_cast<unsigned>(std::min<timing::Deadline>(
        15000, std::max<timing::Deadline>(1, (workEnd - timing::NowNs()) / ms)));
    if (!plan.local) {
        request.expected_mcu_boot_id = boot_;
        request.expected_profile_revision = revision_;
        request.branches = plan.branches;
        request.allowed_sources = plan.sources;
    }
    ResponseWindow window(std::min(workEnd, timing::NowNs() + windowMs * ms));
    bool first = true;
    for (;;) {
        if (cancelled_ || timing::NowNs() >= workEnd) {
            output.error = cancelled_ ? Error::Cancelled : Error::ResponseTimeout;
            output.detail = "Execution stopped or absolute request deadline reached";
            return output;
        }
        remote::ExecutionResult reply;
        try {
            if (first)
                reply = remoteService(workEnd).Execute(request);
            else
                reply = remoteService(workEnd).ContinueReceive(
                    {remoteId, context_, workEnd, window.receiveEnd});
        } catch (const ipc::rpc::Error& error) {
            output.error = error.code() == ipc::rpc::ErrorCode::Timeout ? Error::ResponseTimeout
                                                                        : Error::BackendUnavailable;
            output.detail = "Dependent RPC failed; diagnostic request was not replayed";
            // Cancel by stable request identity if Execute's reply, including
            // its context handle, was lost after downstream admission.
            if (context_.empty()) {
                try {
                    const auto end = std::min(outer, timing::NowNs() + 120 * ms);
                    const auto cancelled = remoteService(end, true).Cancel({remoteId, {}, end});
                    if (cancelled.error != remote::Error::Ok &&
                        cancelled.error != remote::Error::UnknownContext)
                        cleanupError_ = remote::ToString(cancelled.error);
                } catch (...) {
                    cleanupError_ = "Backend cleanup outcome uncertain";
                }
            }
            return output;
        } catch (const std::exception&) {
            output.error = Error::InvalidResponse;
            output.detail = "Invalid RemoteDiag API reply";
            return output;
        }
        if (reply.request_id != remoteId) {
            output.error = Error::InvalidResponse;
            output.detail = "RemoteDiag result identity mismatch";
            return output;
        }
        if (!reply.context_id.empty()) {
            context_ = reply.context_id;
            contextRequest_ = remoteId;
        }
        if (cancelled_) {
            output.error = Error::Cancelled;
            output.detail = "ADA execution interrupted";
            return output;
        }
        if (first && reply.receive_deadline)
            window.receiveEnd = std::min(workEnd, reply.receive_deadline);
        first = false;
        if (window.accept(plan, uds, reply, !context_.empty(), workEnd, output))
            return output;
    }
}

void DiagnosticTransaction::maintainSession(const RequestPlan& plan, timing::Deadline workEnd) {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!changed_.wait_for(
        lock, std::chrono::seconds(2), [this] { return sessionFinished_ || cancelled_; })) {
        if (timing::NowNs() >= workEnd)
            return;
        lock.unlock();
        for (const auto& branch : plan.branches) {
            try {
                // Keep 20 ms of the MCU's 100 ms budget for the RPC reply.
                const auto call = makeCall(workEnd, 80);
                const auto sent = mcuService(call).SendMaintenance(
                    call, {branch.bus_id, 1, branch.lease_token, {0x3e, 0x80}});
                validate(call, sent);
            } catch (const std::exception&) {
                // The main diagnostic request retains its original deadline.
            }
        }
        lock.lock();
    }
}

Result DiagnosticTransaction::run(RequestPlan& plan,
                                  timing::Deadline outer,
                                  std::atomic<std::uint64_t>& dispatched) {
    const auto workEnd = outer - cleanupReserve;
    auto result = resultFor(requestId, Error::RemoteError);
    std::thread maintenance;
    try {
        checkTime(workEnd);
        if (!plan.local)
            acquireNetworks(plan, workEnd);
        bool prepared = true;
        if (plan.extended && !plan.local) {
            auto prep = collect(plan, {0x10, 0x03}, ids::Uuid(), outer, 1000);
            closeContext(workEnd, prep.error != Error::Ok);
            if (prep.error != Error::Ok) {
                result = std::move(prep);
                result.request_id = requestId;
                result.error = Error::SessionPreparationFailed;
                result.detail =
                    "Extended-session preparation failed; main request was not dispatched";
                prepared = false;
            } else {
                wait(workEnd, 250);
                guardDue_ = false;
                maintenance =
                    std::thread([this, &plan, workEnd] { maintainSession(plan, workEnd); });
            }
        }
        if (prepared) {
            ++dispatched;
            result = collect(plan, plan.uds, requestId, outer, plan.receiveMs);
        }
    } catch (const Failure& error) {
        result.error = error.code;
        result.detail = error.what();
    } catch (const ipc::rpc::Error& error) {
        result.error = error.code() == ipc::rpc::ErrorCode::Timeout ? Error::ResponseTimeout
                                                                    : Error::BackendUnavailable;
        result.detail = "Dependent RPC failed; diagnostic request was not replayed";
    } catch (const std::exception&) {
        result.error = Error::RemoteError;
        result.detail = "Invalid dependent service result";
    }
    if (maintenance.joinable()) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            sessionFinished_ = true;
        }
        changed_.notify_all();
        maintenance.join();
    }
    cleanup(outer, result.error != Error::Ok);
    result.request_id = requestId;
    if (!cleanupError_.empty()) {
        result.cleanup_error = cleanupError_;
        if (result.error == Error::Ok)
            result.error = Error::CleanupFailed;
    }
    return result;
}
} // namespace tcu::ada::service
