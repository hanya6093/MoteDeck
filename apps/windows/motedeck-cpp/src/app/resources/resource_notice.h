#pragma once

#include <cstdint>
#include <optional>

namespace motedeck::resources {

enum class ResourceKind { QtWidgetsZh, ApplicationZh, EnglishSource, Common, Light, Dark };
enum class ResourceResult { Begin, Ok, Degraded, Skipped, Recovered };

enum class ResourceError : std::uint32_t {
    Missing = 1,
    WorkerStart = 2,
    Install = 3,
    Access = 4,
    Io = 5,
    ReadException = 6,
    Format = 7,
    BadEntry = 8,
    AppRollback = 9,
    Cancelled = 10,
};

struct ResourceNotice
{
    ResourceKind kind;
    ResourceResult result;
    std::optional<ResourceError> error;
};

class ResourceObserver
{
public:
    virtual ~ResourceObserver() = default;
    virtual void report(ResourceNotice notice) noexcept = 0;
};

} // namespace motedeck::resources
