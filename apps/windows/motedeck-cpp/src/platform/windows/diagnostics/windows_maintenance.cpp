#include "platform/windows/diagnostics/windows_session.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace motedeck::windows::diagnostics_detail {
namespace {

using namespace motedeck::diagnostics;

constexpr auto kNeverCreate = std::numeric_limits<std::size_t>::max();
constexpr std::array kSlots{LogSlot::Current, LogSlot::Backup};
constexpr std::size_t kFileCount = kProcessRoles.size() * kSlots.size();

struct CloseFind {
    void operator()(void* object) const noexcept
    {
        ::FindClose(object);
    }
};

struct Candidate {
    SessionGroup group{};
    GroupEvidence evidence;
    std::wstring name;
    DirectoryChain directory;
    std::array<WriterLock, kProcessRoles.size()> locks;
    std::array<OpenFile, kFileCount> files;
    std::uint64_t latest = 0;
};

std::vector<std::wstring> groupNames(const Directory& root)
{
    WIN32_FIND_DATAW data{};
    auto* raw = ::FindFirstFileW(childPath(root.identity.canonicalPath, L"*").c_str(), &data);
    if (raw == INVALID_HANDLE_VALUE) {
        return {};
    }
    const std::unique_ptr<void, CloseFind> find{raw};
    std::vector<std::wstring> names;
    do {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            && parseGroup(data.cFileName)) {
            names.emplace_back(data.cFileName);
        }
    } while (::FindNextFileW(find.get(), &data));
    return ::GetLastError() == ERROR_NO_MORE_FILES ? std::move(names) : std::vector<std::wstring>{};
}

bool pinFiles(Candidate& candidate, PSID user)
{
    const auto& directory = candidate.directory.parent();
    std::size_t index = 0;
    for (const auto role : kProcessRoles) {
        for (const auto slot : kSlots) {
            auto file = openFile(directory, logName(role, slot), READ_CONTROL | DELETE, OPEN_EXISTING,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE);
            if (file.status == PathStatus::Ready && ownedBy(file.handle.get(), user)) {
                candidate.latest = (std::max)(candidate.latest, file.identity.stamp.modified);
            } else if (file.status != PathStatus::Missing) {
                return false;
            }
            candidate.files[index++] = std::move(file);
        }
    }
    return true;
}

std::optional<Candidate> inspectCandidate(const LogEnvironment& environment, const LogContext& context,
                                          const std::wstring& name)
{
    Candidate candidate;
    candidate.group = *parseGroup(name);
    candidate.name = name;
    candidate.directory = pinDirectories(context.root, kNeverCreate);
    if (candidate.directory.status != PathStatus::Ready
        || pinChildDirectory(candidate.directory, name, false, DELETE) != PathStatus::Ready
        || !ownedDirectory(candidate.directory.parent(), environment.user())) {
        return std::nullopt;
    }
    candidate.evidence = sessionEvidence(environment, candidate.group, context.current);
    if (candidate.evidence.state != GroupState::Absent && candidate.evidence.state != GroupState::Reused) {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < kProcessRoles.size(); ++index) {
        const auto lock = candidate.locks[index].acquire(writerMutex(context, candidate.group, kProcessRoles[index]),
                                                         environment.user(), true);
        if (lock != LockState::Acquired && lock != LockState::Abandoned) {
            return std::nullopt;
        }
    }
    if (!(candidate.evidence == sessionEvidence(environment, candidate.group, context.current))
        || !candidate.directory.verify() || !pinFiles(candidate, environment.user())) {
        return std::nullopt;
    }
    return candidate;
}

bool verifyFiles(const Candidate& candidate)
{
    const auto& directory = candidate.directory.parent();
    std::size_t index = 0;
    for (const auto role : kProcessRoles) {
        for (const auto slot : kSlots) {
            const auto& held = candidate.files[index++];
            const auto current = openFile(directory, logName(role, slot), 0);
            if (held.status != current.status
                || (held.status == PathStatus::Ready && (!sameFile(held.identity, current.identity)
                    || !sameStamp(held.identity.stamp, current.identity.stamp)))) {
                return false;
            }
        }
    }
    return true;
}

bool stillEnded(const Candidate& candidate, const LogEnvironment& environment, const LogContext& context)
{
    return candidate.directory.verify() && verifyFiles(candidate)
        && candidate.evidence == sessionEvidence(environment, candidate.group, context.current);
}

bool newestFirst(const Candidate& first, const Candidate& second) noexcept
{
    return first.latest == second.latest ? first.name < second.name : first.latest > second.latest;
}

void clearCandidate(Candidate& candidate)
{
    auto& directory = candidate.directory.parent();
    bool complete = true;
    for (auto& file : candidate.files) {
        if (file.handle) {
            complete = deleteFile(file.handle.get()) && complete;
            file.handle.reset();
        }
    }
    if (complete) {
        deleteFile(directory.handle.get());
    }
}

} // namespace

void maintainEndedGroups(const LogEnvironment& environment, const LogContext& context)
{
    WriterLock guard;
    const auto result = guard.acquire(maintenanceMutex(context), environment.user(), true);
    if (result != LockState::Acquired && result != LockState::Abandoned) {
        return;
    }
    const auto root = pinDirectories(context.root, kNeverCreate);
    if (root.status != PathStatus::Ready || !ownedDirectory(root.parent(), environment.user())) {
        return;
    }
    std::vector<Candidate> candidates;
    for (const auto& name : groupNames(root.parent())) {
        if (auto candidate = inspectCandidate(environment, context, name)) {
            candidates.push_back(std::move(*candidate));
        }
    }
    if (candidates.size() < 2) {
        return;
    }
    std::sort(candidates.begin(), candidates.end(), newestFirst);
    const auto& retained = candidates.front();
    for (auto candidate = std::next(candidates.begin()); candidate != candidates.end(); ++candidate) {
        if (!stillEnded(retained, environment, context)) {
            return;
        }
        if (stillEnded(*candidate, environment, context)) {
            clearCandidate(*candidate);
        }
    }
}

} // namespace motedeck::windows::diagnostics_detail
