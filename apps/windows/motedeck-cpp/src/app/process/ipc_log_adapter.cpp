#include "app/process/ipc_log_adapter.h"

#include <limits>
#include <utility>

namespace motedeck::app {
namespace log = diagnostics;
namespace {

std::optional<log::ChannelTag> channelTag(ipc::Channel channel) noexcept
{
    switch (channel) {
    case ipc::Channel::Settings: return log::ChannelTag::Settings;
    case ipc::Channel::Management: return log::ChannelTag::Management;
    case ipc::Channel::ServiceHealth: return log::ChannelTag::ServiceHealth;
    case ipc::Channel::ReceiverControl: return log::ChannelTag::ReceiverControl;
    case ipc::Channel::ReceiverHealth: return log::ChannelTag::ReceiverHealth;
    }
    return {};
}

std::optional<ProcessRole> requestInitiator(ipc::Channel channel) noexcept
{
    switch (channel) {
    case ipc::Channel::Settings:
    case ipc::Channel::Management: return ProcessRole::Widget;
    case ipc::Channel::ServiceHealth:
    case ipc::Channel::ReceiverControl: return ProcessRole::Service;
    case ipc::Channel::ReceiverHealth: return {};
    }
    return {};
}

log::Reason failureReason(ipc::DiagnosticReason reason) noexcept
{
    switch (reason) {
    case ipc::DiagnosticReason::Identity: return log::Reason::Identity;
    case ipc::DiagnosticReason::Protocol: return log::Reason::Format;
    case ipc::DiagnosticReason::Timeout: return log::Reason::Timeout;
    case ipc::DiagnosticReason::Transport: return log::Reason::Interrupted;
    case ipc::DiagnosticReason::Capacity: return log::Reason::Capacity;
    case ipc::DiagnosticReason::Clock: return log::Reason::Invalid;
    case ipc::DiagnosticReason::Binding: return log::Reason::Unconfirmed;
    case ipc::DiagnosticReason::Closed: return log::Reason::Cancelled;
    default: return log::Reason::Unknown;
    }
}

log::Event failure(log::EventKind kind, log::Result result, const ipc::Diagnostic& diagnostic) noexcept
{
    log::Event event{kind, result, failureReason(diagnostic.reason)};
    if (diagnostic.systemError) {
        event.errorCode = diagnostic.systemError;
    }
    return event;
}

} // namespace

std::uint64_t IpcLogContext::nextSpan() noexcept
{
    return lastSpan_ == std::numeric_limits<std::uint64_t>::max() ? 0 : ++lastSpan_;
}

void IpcLogContext::recordLoss() noexcept
{
    if (losses_ != std::numeric_limits<std::uint64_t>::max()) {
        ++losses_;
    }
}

IpcLogAdapter::IpcLogAdapter(ProcessRole role, ipc::Channel channel, log::EventSink sink, IpcLogContext& context) noexcept
    : role_(role), channel_(channel), sink_(std::move(sink)), context_(context)
{
}

void IpcLogAdapter::submit(log::Event event) noexcept
{
    const auto result = sink_.trySubmit(event);
    if (result != log::SubmitResult::Accepted) {
        context_.recordLoss();
    }
}

void IpcLogAdapter::opening() noexcept
{
    submit({log::EventKind::IpcConnect, log::Result::Begin});
}

void IpcLogAdapter::openFailed(log::Reason reason) noexcept
{
    ended_ = true;
    submit({log::EventKind::IpcConnect, log::Result::Failed, reason});
}

void IpcLogAdapter::unconfirmed(log::Reason reason) noexcept
{
    submit({log::EventKind::IpcReject, log::Result::Rejected, reason});
}

void IpcLogAdapter::correlationFailure() noexcept
{
    submit({log::EventKind::CorrelationUnavailable, log::Result::Failed, log::Reason::Unavailable});
}

void IpcLogAdapter::observeRequest(const ipc::Diagnostic& diagnostic) noexcept
{
    const auto& request = diagnostic.correlation;
    const auto tag = channelTag(channel_);
    const auto endpoints = ipc::channelEndpoints(channel_);
    if (!connected_ || !span_ || !request || !tag || !endpoints || request->channel != channel_
        || (role_ != endpoints->creator && role_ != endpoints->connector)
        || requestInitiator(channel_) != request->initiator || !request->requestId
        || request->traceId == ipc::TraceId{}) {
        correlationFailure();
        return;
    }
    const auto kind = diagnostic.event == ipc::DiagnosticEvent::Request ? log::EventKind::IpcRequest
                                                                      : log::EventKind::IpcReply;
    log::Event event{kind, log::Result::Ok};
    event.request = log::RequestRef{*tag, request->initiator, request->requestId, span_, request->traceId};
    submit(event);
}

void IpcLogAdapter::observe(ipc::ConnectionGeneration connection, const ipc::Diagnostic& diagnostic) noexcept
{
    if (ended_ || !connection || (connection_ && connection_ != connection)) {
        return;
    }
    connection_ = connection;
    using ipc::DiagnosticEvent;
    using ipc::DiagnosticReason;
    using ipc::DiagnosticResult;
    const auto succeeded = diagnostic.result == DiagnosticResult::Succeeded;
    switch (diagnostic.event) {
    case DiagnosticEvent::Connect:
        if (connected_) {
            return;
        }
        if (succeeded) {
            connected_ = true;
            span_ = context_.nextSpan();
            submit({log::EventKind::IpcConnect, log::Result::Ok});
            if (!span_) {
                correlationFailure();
            }
        } else {
            submit(failure(log::EventKind::IpcConnect, log::Result::Failed, diagnostic));
            ended_ = true;
        }
        break;
    case DiagnosticEvent::Disconnect:
        if (connected_) {
            if (succeeded) {
                submit({log::EventKind::IpcDisconnect, log::Result::Stopped});
            } else {
                submit(failure(log::EventKind::IpcDisconnect, log::Result::Failed, diagnostic));
            }
            ended_ = true;
        }
        break;
    case DiagnosticEvent::Request:
    case DiagnosticEvent::Reply:
        if (succeeded) {
            observeRequest(diagnostic);
        }
        break;
    case DiagnosticEvent::Reject:
        submit(failure(log::EventKind::IpcReject, log::Result::Rejected, diagnostic));
        break;
    case DiagnosticEvent::CorrelationUnavailable:
        if (connected_ && diagnostic.result == DiagnosticResult::Failed
            && diagnostic.reason == DiagnosticReason::TraceUnavailable && !diagnostic.correlation) {
            correlationFailure();
        }
        break;
    }
}

} // namespace motedeck::app
