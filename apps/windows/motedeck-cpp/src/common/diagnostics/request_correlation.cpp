#include "common/diagnostics/snapshot_data.h"

#include <algorithm>
#include <map>
#include <tuple>
#include <utility>

namespace motedeck::diagnostics::detail {
namespace {

using RequestKey = std::tuple<ChannelTag, ProcessRole, std::uint64_t>;
using SegmentKey = std::tuple<ProcessRole, std::uint64_t, std::uint64_t>;
struct Segment {
    std::vector<Observation> records;
    TraceId trace{};
    bool consistent = true;
};
using Segments = std::map<SegmentKey, Segment>;
using Requests = std::map<RequestKey, Segments>;

struct TraceUse {
    RequestKey request;
    std::map<ProcessRole, SegmentKey> segments;
    bool ambiguous = false;
};
using TraceUses = std::map<TraceId, TraceUse>;

RequestKey requestKey(const RequestRef& request) noexcept
{
    return {request.channel, request.initiator, request.requestId};
}

SegmentKey segmentKey(const Observation& row, const RequestRef& request) noexcept
{
    return {row.role, row.runId, request.span};
}

bool sequenceOrder(const Observation& first, const Observation& second) noexcept
{
    return first.sequence < second.sequence;
}

bool hasOrderedPair(const std::vector<Observation>& records)
{
    std::uint64_t request = 0;
    std::uint64_t reply = 0;
    for (const auto& record : records) {
        if (record.event.kind == EventKind::IpcRequest) {
            if (request != 0) {
                return false;
            }
            request = record.sequence;
        } else if (record.event.kind == EventKind::IpcReply) {
            if (reply != 0) {
                return false;
            }
            reply = record.sequence;
        }
    }
    return request != 0 && request < reply;
}

void associate(Requests& requests, TraceUses& traces, const Observation& row, const RequestRef& ref)
{
    const auto request = requestKey(ref);
    const auto segment = segmentKey(row, ref);
    auto& destination = requests[request][segment];
    if (destination.records.empty()) {
        destination.trace = ref.traceId;
    }
    destination.consistent &= destination.trace == ref.traceId;
    destination.records.push_back(row);
    auto& use = traces.try_emplace(ref.traceId, TraceUse{request, {}, false}).first->second;
    const auto observed = use.segments.try_emplace(row.role, segment).first;
    use.ambiguous |= use.request != request || observed->second != segment;
}

bool confirmed(const RequestKey& key, const Segments& segments, const TraceUses& traces)
{
    if (segments.size() != 2) {
        return false;
    }
    const auto direction = requestDirection(std::get<0>(key));
    if (!direction) {
        return false;
    }
    auto initiator = false;
    auto recipient = false;
    const auto& trace = segments.begin()->second.trace;
    if (traces.at(trace).ambiguous) {
        return false;
    }
    for (const auto& [segment, records] : segments) {
        const auto role = std::get<0>(segment);
        initiator |= role == direction->initiator;
        recipient |= role == direction->recipient;
        if (!records.consistent || records.trace != trace || !hasOrderedPair(records.records)) {
            return false;
        }
    }
    return initiator && recipient;
}

} // namespace

void addCorrelations(const Snapshot& snapshot, FaultReport& report)
{
    Requests requests;
    TraceUses traces;
    std::vector<Observation> handoffs;
    for (const auto& slot : snapshot.files) {
        for (const auto& row : slot.records) {
            if (row.retention || !row.event.request) {
                continue;
            }
            const auto entry = observation(row);
            const auto& request = *row.event.request;
            associate(requests, traces, entry, request);
            if (row.event.parentRequest) {
                const auto& parent = *row.event.parentRequest;
                associate(requests, traces, entry, parent);
                handoffs.push_back(entry);
            }
        }
    }
    for (const auto& handoff : handoffs) {
        const auto request = requestKey(*handoff.event.request);
        const auto parent = requestKey(*handoff.event.parentRequest);
        report.handoffs.push_back({
            handoff, !snapshot.incomplete && confirmed(request, requests.at(request), traces)
                && confirmed(parent, requests.at(parent), traces)
        });
    }
    for (auto& [request, segments] : requests) {
        const auto [channel, initiator, id] = request;
        RequestGroup group{channel, initiator, id, !snapshot.incomplete && confirmed(request, segments, traces), {}};
        for (auto& [segment, records] : segments) {
            const auto [role, run, span] = segment;
            std::sort(records.records.begin(), records.records.end(), sequenceOrder);
            group.segments.push_back({role, run, span, std::move(records.records)});
        }
        report.requests.push_back(std::move(group));
    }
}

} // namespace motedeck::diagnostics::detail
