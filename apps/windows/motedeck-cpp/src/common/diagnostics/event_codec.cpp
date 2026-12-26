#include "common/diagnostics/event_codec.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

namespace motedeck::diagnostics::detail {
namespace {

using Mask = std::uint16_t;

template <typename... Values>
constexpr Mask mask(Values... values) noexcept
{
    return static_cast<Mask>(((1u << static_cast<unsigned>(values)) | ...));
}

constexpr auto kLifecycle = mask(Result::Begin, Result::Ok, Result::Stopped, Result::Failed);
constexpr auto kSettings = mask(Result::Begin, Result::Ok, Result::Skipped, Result::Failed,
                                Result::Degraded, Result::Recovered);
constexpr auto kOperation = mask(Result::Begin, Result::Ok, Result::Cancelled, Result::Stopped,
                                 Result::Skipped, Result::Failed, Result::Degraded, Result::Recovered);

enum Fields : unsigned {
    Request = 1u << 0,
    RequiredRequest = 1u << 1,
    Parent = 1u << 2,
    Fault = 1u << 3,
    EventStage = 1u << 4,
    Count = 1u << 5,
    Source = 1u << 6,
    WriterOnly = 1u << 7,
    Detail = 1u << 8,
};

struct EventContract {
    std::string_view module;
    std::string_view event;
    Mask results;
    unsigned fields = 0;
};

constexpr std::array<EventContract, kEventCount> kContracts{{
    {"", "invalid", 0},
    {"process", "start", kLifecycle},
    {"process", "ready", kLifecycle},
    {"process", "stop", kLifecycle},
    {"process", "exit", kLifecycle},
    {"process", "cleanup", kLifecycle | mask(Result::Cancelled, Result::Degraded), EventStage},
    {"config", "load", kSettings},
    {"config", "commit", kSettings, Request},
    {"config", "verify", kSettings},
    {"config", "rollback", kSettings},
    {"resources", "translation", kSettings},
    {"resources", "common_style", kSettings},
    {"resources", "light_style", kSettings},
    {"resources", "dark_style", kSettings},
    {"ipc", "connect", kLifecycle},
    {"ipc", "disconnect", kLifecycle},
    {"ipc", "reject", mask(Result::Rejected)},
    {"ipc", "request", mask(Result::Ok), Request | RequiredRequest},
    {"ipc", "reply", mask(Result::Ok), Request | RequiredRequest},
    {"ipc", "handoff", mask(Result::Ok), Request | RequiredRequest | Parent},
    {"device", "select", kOperation, Request},
    {"device", "connect", kOperation, Request},
    {"device", "switch", kOperation, Request},
    {"device", "disconnect", kOperation, Request},
    {"device", "reconnect", kOperation, Request},
    {"input", "receive", kOperation},
    {"input", "map", kOperation},
    {"input", "dispatch", kOperation},
    {"input", "cancel", kOperation},
    {"input", "release", kOperation},
    {"recovery", "fault", mask(Result::Failed), Fault | Request},
    {"recovery", "retry", mask(Result::Retry), Fault | Request},
    {"recovery", "resume", mask(Result::Recovered), Fault | Request},
    {"recovery", "halt", mask(Result::Failed), Fault | Request},
    {"diagnostics", "storage", mask(Result::Degraded, Result::Recovered), EventStage | WriterOnly},
    {"diagnostics", "export", mask(Result::Ok, Result::Cancelled, Result::Failed, Result::Degraded)},
    {"diagnostics", "suppressed", mask(Result::Skipped), Count | Source | WriterOnly},
    {"diagnostics", "dropped", mask(Result::Degraded), Count | Source | WriterOnly},
    {"diagnostics", "rejected", mask(Result::Rejected), Count | Source | WriterOnly},
    {"diagnostics.qt", "debug", mask(Result::Ok), Count | Detail},
    {"diagnostics.qt", "info", mask(Result::Ok), Count | Detail},
    {"diagnostics.qt", "warning", mask(Result::Degraded)},
    {"diagnostics.qt", "critical", mask(Result::Failed)},
    {"diagnostics.qt", "fatal", mask(Result::Failed)},
    {"detail", "frames", mask(Result::Ok), Count | Detail},
    {"detail", "mappings", mask(Result::Ok), Count | Detail},
    {"detail", "heartbeats", mask(Result::Ok), Count | Detail},
    {"diagnostics", "retained", mask(Result::Ok), Count | WriterOnly},
    {"diagnostics", "fault_counts", mask(Result::Ok), WriterOnly},
    {"diagnostics", "correlation", mask(Result::Failed)},
}};

constexpr std::array<std::string_view, 10> kResults{
    "begin", "ok", "cancelled", "stopped", "recovered",
    "skipped", "rejected", "degraded", "retry", "failed"
};
constexpr std::array<std::string_view, 15> kReasons{
    "invalid", "unsupported", "identity", "stale", "timeout", "busy", "capacity",
    "unavailable", "access", "io", "format", "cancelled", "interrupted", "unconfirmed", "unknown"
};
constexpr std::array<std::string_view, 9> kStages{
    "startup", "config", "resources", "ipc", "device", "input", "cleanup", "shutdown", "storage"
};
constexpr std::array<std::string_view, 5> kChannels{
    "Settings", "Management", "ServiceHealth", "ReceiverControl", "ReceiverHealth"
};
constexpr std::array<std::string_view, 2> kCertainties{"confirmed", "suspected"};

template <typename Enum, std::size_t Size>
std::string_view name(Enum value, const std::array<std::string_view, Size>& names) noexcept
{
    const auto index = static_cast<std::size_t>(value);
    return index < names.size() ? names[index] : std::string_view{};
}

QString text(std::string_view value)
{
    return QString::fromLatin1(value.data(), static_cast<int>(value.size()));
}

bool matches(const QString& value, std::string_view expected) noexcept
{
    return value == QLatin1String(expected.data(), static_cast<int>(expected.size()));
}

template <typename Enum, std::size_t Size>
std::optional<Enum> parseEnum(const QJsonValue& value, const std::array<std::string_view, Size>& names)
{
    if (!value.isString()) {
        return std::nullopt;
    }
    const auto string = value.toString();
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (matches(string, names[index])) {
            return static_cast<Enum>(index);
        }
    }
    return std::nullopt;
}

bool validTime(UtcTime time) noexcept
{
    const auto milliseconds = time.time_since_epoch().count();
    return milliseconds >= -62135596800000LL && milliseconds <= 253402300799999LL;
}

QString formatTime(UtcTime time)
{
    return QDateTime::fromMSecsSinceEpoch(time.time_since_epoch().count(), Qt::UTC)
        .toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss.zzz'Z'"));
}

std::optional<UtcTime> parseTime(const QJsonValue& value)
{
    const auto string = value.toString();
    if (string.size() != 24 || !string.endsWith(QLatin1Char('Z'))) {
        return std::nullopt;
    }
    const auto date = QDateTime::fromString(string, Qt::ISODateWithMs);
    if (!date.isValid()) {
        return std::nullopt;
    }
    const UtcTime time{std::chrono::milliseconds{date.toMSecsSinceEpoch()}};
    return validTime(time) && formatTime(time) == string ? std::optional{time} : std::nullopt;
}

std::optional<ProcessRole> parseRole(const QJsonValue& value)
{
    if (!value.isString()) {
        return std::nullopt;
    }
    const auto string = value.toString();
    for (const auto role : kProcessRoles) {
        if (matches(string, processRoleName(role))) {
            return role;
        }
    }
    return std::nullopt;
}

std::optional<std::uint64_t> parseU64(const QJsonValue& value)
{
    const auto bytes = value.toString().toLatin1();
    if (bytes.isEmpty() || (bytes.size() > 1 && bytes.front() == '0')) {
        return std::nullopt;
    }
    std::uint64_t number = 0;
    const auto end = bytes.constData() + bytes.size();
    const auto result = std::from_chars(bytes.constData(), end, number);
    return result.ec == std::errc{} && result.ptr == end ? std::optional{number} : std::nullopt;
}

std::optional<std::uint32_t> parseU32(const QJsonValue& value)
{
    const auto number = value.toDouble(-1);
    if (number < 0 || number > (std::numeric_limits<std::uint32_t>::max)() || std::trunc(number) != number) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(number);
}

std::string_view level(Result result) noexcept
{
    if (result == Result::Failed) {
        return "error";
    }
    return result >= Result::Skipped ? "warning" : "info";
}

const EventContract& contractFor(EventKind kind) noexcept
{
    return kContracts[counterIndex(kind)];
}

bool validReference(ProcessRole role, const RequestRef& reference) noexcept
{
    const auto direction = requestDirection(reference.channel);
    return direction && reference.initiator == direction->initiator
        && (role == direction->initiator || role == direction->recipient)
        && reference.requestId != 0 && reference.span != 0 && reference.traceId != TraceId{};
}

bool validFault(ProcessRole role, const Event& event) noexcept
{
    const auto& facts = *event.fault;
    const bool monitors = (role == ProcessRole::Watchdog && facts.subject == ProcessRole::Service)
        || ((role == ProcessRole::Watchdog || role == ProcessRole::Service)
            && facts.subject == ProcessRole::Receiver);
    const bool attemptRequired = event.kind == EventKind::Retry || event.kind == EventKind::Halt;
    return monitors && !name(facts.stage, kStages).empty() && !name(facts.certainty, kCertainties).empty()
        && (!facts.lastHeartbeat || validTime(*facts.lastHeartbeat))
        && facts.attempt.has_value() == attemptRequired
        && facts.retryDelayMs.has_value() == (event.kind == EventKind::Retry);
}

bool fixedReason(const Event& event) noexcept
{
    switch (event.kind) {
    case EventKind::Suppressed:
    case EventKind::Dropped:
        return event.reason == Reason::Capacity && !event.errorCode;
    case EventKind::Rejected:
        return event.reason == Reason::Invalid && !event.errorCode;
    case EventKind::CorrelationUnavailable:
        return event.reason == Reason::Unavailable && !event.errorCode;
    case EventKind::QtWarning:
    case EventKind::QtCritical:
    case EventKind::QtFatal:
        return event.reason == Reason::Unknown && !event.errorCode;
    default:
        return true;
    }
}

bool validateEvent(ProcessRole role, const Event& event, bool internal) noexcept
{
    const auto& contract = contractFor(event.kind);
    if (processRoleName(role).empty() || name(event.result, kResults).empty()
        || !(contract.results & mask(event.result)) || (!internal && (contract.fields & WriterOnly))) {
        return false;
    }
    const bool hasReason = event.result >= Result::Skipped;
    if (event.reason.has_value() != hasReason || (!hasReason && event.errorCode)
        || (event.reason && name(*event.reason, kReasons).empty()) || !fixedReason(event)) {
        return false;
    }
    if ((!event.request && (contract.fields & RequiredRequest))
        || (event.request && (!(contract.fields & Request) || !validReference(role, *event.request)))
        || (event.parentRequest.has_value() != ((contract.fields & Parent) != 0))) {
        return false;
    }
    if (event.parentRequest
        && (!validReference(role, *event.parentRequest)
            || requestDirection(event.parentRequest->channel)->recipient != role
            || event.request->initiator != role || event.request->traceId == event.parentRequest->traceId)) {
        return false;
    }
    if (event.fault.has_value() != ((contract.fields & Fault) != 0)
        || (event.fault && !validFault(role, event))
        || event.stage.has_value() != ((contract.fields & EventStage) != 0)
        || (event.stage && name(*event.stage, kStages).empty())) {
        return false;
    }
    if (event.kind == EventKind::Storage) {
        return event.stage == Stage::Storage && (!event.count || (event.result == Result::Recovered && *event.count > 0));
    }
    return event.count.has_value() == ((contract.fields & Count) != 0)
        && (!event.count || (*event.count > 0 && (event.kind != EventKind::Retained || *event.count <= 96)));
}

bool validOrigin(const Origin& origin) noexcept
{
    return origin.runId != 0 && origin.sequence != 0 && validTime(origin.time);
}

bool validRecord(const Record& record) noexcept
{
    const auto& contract = contractFor(record.event.kind);
    if (!validOrigin(record.position) || !validateEvent(record.role, record.event, true)
        || record.source.has_value() != ((contract.fields & Source) != 0)
        || (record.source && *record.source != EventKind::Invalid && counterIndex(*record.source) == 0)) {
        return false;
    }
    if (record.faultCount.has_value() != (record.event.kind == EventKind::FaultCounts)
        || (record.faultCount && (record.faultCount->anchorRun == 0 || record.faultCount->anchorSeq == 0))) {
        return false;
    }
    if (!record.retention) {
        return true;
    }
    const auto& retention = *record.retention;
    return !(contract.fields & (WriterOnly | Detail))
        && validOrigin(retention.origin) && retention.groupIndex >= 1 && retention.groupIndex <= 3
        && retention.repeats.has_value() == retention.omitted.has_value()
        && retention.repeats.has_value() == retention.pinned.has_value()
        && retention.repeats.has_value() == retention.countIncomplete.has_value()
        && (retention.origin.runId != record.position.runId || retention.origin.sequence < record.position.sequence);
}

void putU32(QJsonObject& object, const char* key, std::optional<std::uint32_t> value)
{
    if (value) {
        object.insert(QLatin1String(key), static_cast<double>(*value));
    }
}

void putU64(QJsonObject& object, const char* key, std::uint64_t value)
{
    object.insert(QLatin1String(key), QString::number(static_cast<qulonglong>(value)));
}

struct RequestKeys {
    const char* channel;
    const char* initiator;
    const char* number;
    const char* span;
    const char* trace;
};

constexpr RequestKeys kRequest{"channel", "initiator", "requestId", "span", "traceId"};
constexpr RequestKeys kParent{"parentChannel", "parentInitiator", "parentRequestId", "parentSpan", "parentTraceId"};

QString traceText(const TraceId& trace)
{
    const auto bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(trace.data()), static_cast<int>(trace.size()));
    return QString::fromLatin1(bytes.toHex());
}

std::optional<TraceId> parseTrace(const QJsonValue& value)
{
    const auto spelling = value.toString().toLatin1();
    if (spelling.size() != 32) {
        return {};
    }
    const auto bytes = QByteArray::fromHex(spelling);
    if (bytes.size() != 16 || bytes.toHex() != spelling) {
        return {};
    }
    TraceId trace{};
    std::copy(bytes.begin(), bytes.end(), trace.begin());
    return trace;
}

void putRequest(QJsonObject& object, const RequestKeys& keys, const RequestRef& request)
{
    object.insert(QLatin1String(keys.channel), text(name(request.channel, kChannels)));
    object.insert(QLatin1String(keys.initiator), text(processRoleName(request.initiator)));
    putU64(object, keys.number, request.requestId);
    putU64(object, keys.span, request.span);
    object.insert(QLatin1String(keys.trace), traceText(request.traceId));
}

std::optional<RequestRef> parseRequest(const QJsonObject& object, const RequestKeys& keys)
{
    const auto channel = parseEnum<ChannelTag>(object.value(QLatin1String(keys.channel)), kChannels);
    if (!channel) {
        return std::nullopt;
    }
    const auto initiator = parseRole(object.value(QLatin1String(keys.initiator)));
    const auto number = parseU64(object.value(QLatin1String(keys.number)));
    const auto span = parseU64(object.value(QLatin1String(keys.span)));
    const auto trace = parseTrace(object.value(QLatin1String(keys.trace)));
    if (!initiator || !number || !span || !trace) {
        return std::nullopt;
    }
    return RequestRef{*channel, *initiator, *number, *span, *trace};
}

void putFault(QJsonObject& object, const FaultFacts& facts)
{
    object.insert(QStringLiteral("subject"), text(processRoleName(facts.subject)));
    object.insert(QStringLiteral("stage"), text(name(facts.stage, kStages)));
    object.insert(QStringLiteral("certainty"), text(name(facts.certainty, kCertainties)));
    putU32(object, "exitCode", facts.exitCode);
    if (facts.uptimeMs) {
        putU64(object, "uptimeMs", *facts.uptimeMs);
    }
    if (facts.lastHeartbeat) {
        object.insert(QStringLiteral("lastHeartbeat"), formatTime(*facts.lastHeartbeat));
    }
    putU32(object, "retryDelayMs", facts.retryDelayMs);
    putU32(object, "attempt", facts.attempt);
}

std::optional<FaultFacts> parseFault(const QJsonObject& object)
{
    const auto subject = parseRole(object.value(QStringLiteral("subject")));
    if (!subject) {
        return std::nullopt;
    }
    const auto stage = parseEnum<Stage>(object.value(QStringLiteral("stage")), kStages);
    const auto certainty = parseEnum<Certainty>(object.value(QStringLiteral("certainty")), kCertainties);
    if (!stage || !certainty) {
        return std::nullopt;
    }
    return FaultFacts{*subject, *stage, *certainty,
                      parseU32(object.value(QStringLiteral("exitCode"))),
                      parseU64(object.value(QStringLiteral("uptimeMs"))),
                      parseTime(object.value(QStringLiteral("lastHeartbeat"))),
                      parseU32(object.value(QStringLiteral("retryDelayMs"))),
                      parseU32(object.value(QStringLiteral("attempt")))};
}

QString sourceName(EventKind kind)
{
    const auto& contract = contractFor(kind);
    if (kind == EventKind::Invalid) {
        return text(contract.event);
    }
    return text(contract.module) + QLatin1Char('.') + text(contract.event);
}

std::optional<EventKind> parseSource(const QJsonValue& value)
{
    if (!value.isString()) {
        return std::nullopt;
    }
    const auto string = value.toString();
    for (std::size_t index = 0; index < kContracts.size(); ++index) {
        const auto kind = static_cast<EventKind>(index);
        if (string == sourceName(kind)) {
            return kind;
        }
    }
    return std::nullopt;
}

EventKind parseKind(const QJsonObject& object)
{
    const auto module = object.value(QStringLiteral("module")).toString();
    const auto event = object.value(QStringLiteral("event")).toString();
    for (std::size_t index = 1; index < kContracts.size(); ++index) {
        if (matches(module, kContracts[index].module) && matches(event, kContracts[index].event)) {
            return static_cast<EventKind>(index);
        }
    }
    return EventKind::Invalid;
}

} // namespace

std::optional<RequestDirection> requestDirection(ChannelTag channel) noexcept
{
    using R = ProcessRole;
    switch (channel) {
    case ChannelTag::Settings: return RequestDirection{R::Widget, R::Service};
    case ChannelTag::Management: return RequestDirection{R::Widget, R::Watchdog};
    case ChannelTag::ServiceHealth: return RequestDirection{R::Service, R::Watchdog};
    case ChannelTag::ReceiverControl: return RequestDirection{R::Service, R::Receiver};
    case ChannelTag::ReceiverHealth: break;
    }
    return std::nullopt;
}

bool validateSubmission(ProcessRole role, const Event& event) noexcept
{
    return validateEvent(role, event, false);
}

bool isDetail(EventKind kind) noexcept
{
    return (contractFor(kind).fields & Detail) != 0;
}

bool isRecovery(EventKind kind) noexcept
{
    return (contractFor(kind).fields & Fault) != 0;
}

bool canUseReserve(const Event& event) noexcept
{
    return event.result == Result::Failed || isRecovery(event.kind)
        || event.result == Result::Recovered || event.kind == EventKind::ProcessCleanup
        || event.kind == EventKind::ProcessStop || event.kind == EventKind::ProcessExit
        || event.kind == EventKind::InputCancel || event.kind == EventKind::InputRelease;
}

std::size_t counterIndex(EventKind kind) noexcept
{
    const auto index = static_cast<std::size_t>(kind);
    return index < kContracts.size() ? index : 0;
}

std::string encodeRecord(const Record& record)
{
    if (!validRecord(record)) {
        return {};
    }
    const auto& event = record.event;
    const auto& contract = contractFor(event.kind);
    QJsonObject object{
        {QStringLiteral("v"), 1},
        {QStringLiteral("time"), formatTime(record.position.time)},
        {QStringLiteral("role"), text(processRoleName(record.role))},
        {QStringLiteral("module"), text(contract.module)},
        {QStringLiteral("event"), text(contract.event)},
        {QStringLiteral("level"), text(level(event.result))},
        {QStringLiteral("result"), text(name(event.result, kResults))}
    };
    putU64(object, "runId", record.position.runId);
    putU64(object, "seq", record.position.sequence);
    if (event.reason) {
        object.insert(QStringLiteral("reason"), text(name(*event.reason, kReasons)));
    }
    putU32(object, "errorCode", event.errorCode);
    if (event.request) {
        putRequest(object, kRequest, *event.request);
    }
    if (event.parentRequest) {
        putRequest(object, kParent, *event.parentRequest);
    }
    if (event.fault) {
        putFault(object, *event.fault);
    }
    if (event.stage) {
        object.insert(QStringLiteral("stage"), text(name(*event.stage, kStages)));
    }
    putU32(object, "count", event.count);
    if (record.source) {
        object.insert(QStringLiteral("source"), sourceName(*record.source));
    }
    if (record.retention) {
        const auto& retention = *record.retention;
        putU64(object, "originRun", retention.origin.runId);
        putU64(object, "originSeq", retention.origin.sequence);
        object.insert(QStringLiteral("originTime"), formatTime(retention.origin.time));
        putU32(object, "groupIndex", retention.groupIndex);
        putU32(object, "repeats", retention.repeats);
        putU32(object, "omitted", retention.omitted);
        if (retention.pinned) {
            object.insert(QStringLiteral("pinned"), *retention.pinned);
            object.insert(QStringLiteral("countIncomplete"), *retention.countIncomplete);
        }
    }
    if (record.faultCount) {
        const auto& counts = *record.faultCount;
        putU64(object, "anchorRun", counts.anchorRun);
        putU64(object, "anchorSeq", counts.anchorSeq);
        putU32(object, "repeats", counts.repeats);
        putU32(object, "omitted", counts.omitted);
        object.insert(QStringLiteral("countIncomplete"), counts.countIncomplete);
    }
    auto bytes = QJsonDocument{object}.toJson(QJsonDocument::Compact);
    bytes.append('\n');
    if (static_cast<std::size_t>(bytes.size()) > kRecordLimit) {
        return {};
    }
    return {bytes.constData(), static_cast<std::size_t>(bytes.size())};
}

std::optional<Record> decodeRecord(std::string_view line, ProcessRole expectedRole)
{
    if (line.empty() || line.size() > kRecordLimit || line.back() != '\n') {
        return std::nullopt;
    }
    const auto document = QJsonDocument::fromJson(QByteArray::fromRawData(line.data(), static_cast<int>(line.size() - 1)));
    const auto object = document.object();
    const auto role = parseRole(object.value(QStringLiteral("role")));
    const auto time = parseTime(object.value(QStringLiteral("time")));
    const auto runId = parseU64(object.value(QStringLiteral("runId")));
    const auto sequence = parseU64(object.value(QStringLiteral("seq")));
    const auto result = parseEnum<Result>(object.value(QStringLiteral("result")), kResults);
    if (!role || *role != expectedRole || !time || !runId || !sequence || !result) {
        return std::nullopt;
    }
    Event event;
    event.kind = parseKind(object);
    event.result = *result;
    event.reason = parseEnum<Reason>(object.value(QStringLiteral("reason")), kReasons);
    event.errorCode = parseU32(object.value(QStringLiteral("errorCode")));
    event.request = parseRequest(object, kRequest);
    event.parentRequest = parseRequest(object, kParent);
    event.fault = parseFault(object);
    if (!event.fault) {
        event.stage = parseEnum<Stage>(object.value(QStringLiteral("stage")), kStages);
    }
    event.count = parseU32(object.value(QStringLiteral("count")));

    Record record{event, *role, {*runId, *sequence, *time},
                  parseSource(object.value(QStringLiteral("source"))), std::nullopt, std::nullopt};
    const auto originRun = parseU64(object.value(QStringLiteral("originRun")));
    const auto originSeq = parseU64(object.value(QStringLiteral("originSeq")));
    const auto originTime = parseTime(object.value(QStringLiteral("originTime")));
    const auto groupIndex = parseU32(object.value(QStringLiteral("groupIndex")));
    const auto repeats = parseU32(object.value(QStringLiteral("repeats")));
    const auto omitted = parseU32(object.value(QStringLiteral("omitted")));
    const auto pinned = object.value(QStringLiteral("pinned"));
    const auto incomplete = object.value(QStringLiteral("countIncomplete"));
    if (originRun && originSeq && originTime && groupIndex) {
        record.retention = Retention{{*originRun, *originSeq, *originTime}, *groupIndex,
                                     repeats, omitted, pinned.isBool() ? std::optional{pinned.toBool()} : std::nullopt,
                                     incomplete.isBool() ? std::optional{incomplete.toBool()} : std::nullopt};
    }
    const auto anchorRun = parseU64(object.value(QStringLiteral("anchorRun")));
    const auto anchorSeq = parseU64(object.value(QStringLiteral("anchorSeq")));
    if (anchorRun && anchorSeq && repeats && omitted && incomplete.isBool()) {
        record.faultCount = FaultCount{*anchorRun, *anchorSeq, *repeats, *omitted, incomplete.toBool()};
    }
    return encodeRecord(record) == line ? std::optional{record} : std::nullopt;
}

} // namespace motedeck::diagnostics::detail
