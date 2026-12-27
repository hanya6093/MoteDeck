#include "ui/shell/appearance_source.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include <QDir>
#include <QStandardPaths>

#include "platform/windows/ui/appearance_file.h"

namespace motedeck::ui {
namespace {

constexpr std::string_view sectionName = "appearance";
constexpr std::string_view keyName = "themeMode";
constexpr std::string_view bom = "\xef\xbb\xbf";

bool isSpace(char ch) noexcept
{
    return ch == ' ' || ch == '\t' || ch == '\v' || ch == '\f';
}

// Only the distinguished names are retained. Long unrelated lines and values use constant space.
class Name {
public:
    void append(char ch) noexcept
    {
        if (length_ < text_.size()) {
            text_[length_++] = ch;
        } else {
            overflow_ = true;
        }
    }

    bool is(std::string_view expected) const noexcept
    {
        return !overflow_ && std::string_view(text_.data(), length_) == expected;
    }

private:
    std::array<char, sectionName.size()> text_{};
    std::size_t length_ = 0;
    bool overflow_ = false;
};

class Line {
public:
    void append(char ch) noexcept;
    void finish(bool& inAppearance, bool& invalid, std::optional<int>& mode) const noexcept;

private:
    enum class State { Leading, Comment, Section, ClosedSection, Key, IgnoredValue, Mode };

    State state_ = State::Leading;
    Name name_;
    std::optional<int> value_;
    bool malformed_ = false;
    bool sectionHasText_ = false;
    bool keySpace_ = false;
};

void Line::append(char ch) noexcept
{
    switch (state_) {
    case State::Leading:
        if (isSpace(ch)) {
            return;
        }
        if (ch == ';') {
            state_ = State::Comment;
            return;
        }
        if (ch == '[') {
            state_ = State::Section;
            return;
        }
        state_ = State::Key;
        [[fallthrough]];
    case State::Key:
        if (ch == '=') {
            malformed_ = name_.is({});
            state_ = name_.is(keyName) ? State::Mode : State::IgnoredValue;
        } else if (isSpace(ch)) {
            keySpace_ = true;
        } else {
            if (keySpace_) {
                name_.append(' ');
            }
            name_.append(ch);
            keySpace_ = false;
        }
        break;
    case State::Section:
        if (ch == ']') {
            state_ = State::ClosedSection;
        } else {
            sectionHasText_ = sectionHasText_ || !isSpace(ch);
            name_.append(ch);
        }
        break;
    case State::ClosedSection:
        malformed_ = malformed_ || !isSpace(ch);
        break;
    case State::Mode:
        if (!isSpace(ch)) {
            if (!value_ && ch >= '0' && ch <= '2') {
                value_ = ch - '0';
            } else {
                malformed_ = true;
            }
        }
        break;
    case State::Comment:
    case State::IgnoredValue:
        break;
    }
}

void Line::finish(bool& inAppearance, bool& invalid, std::optional<int>& mode) const noexcept
{
    switch (state_) {
    case State::Section:
        invalid = true;
        break;
    case State::ClosedSection:
        invalid = invalid || malformed_ || !sectionHasText_;
        inAppearance = name_.is(sectionName);
        break;
    case State::Key:
        invalid = invalid || inAppearance;
        break;
    case State::Mode:
        if (inAppearance) {
            invalid = invalid || malformed_ || !value_ || mode.has_value();
            mode = value_;
        }
        break;
    case State::IgnoredValue:
        invalid = invalid || (inAppearance && malformed_);
        break;
    case State::Leading:
    case State::Comment:
        break;
    }
}

class IniReader {
public:
    void append(char ch) noexcept;
    AppearanceRead finish() noexcept;

private:
    void appendBody(char ch) noexcept;

    Line line_;
    std::optional<int> mode_;
    std::size_t bomMatched_ = 0;
    bool bodyStarted_ = false;
    bool inAppearance_ = false;
    bool invalid_ = false;
    bool pendingCr_ = false;
};

void IniReader::append(char ch) noexcept
{
    if (!bodyStarted_) {
        if (ch == bom[bomMatched_]) {
            bodyStarted_ = ++bomMatched_ == bom.size();
            return;
        }
        bodyStarted_ = true;
        for (std::size_t index = 0; index < bomMatched_; ++index) {
            appendBody(bom[index]);
        }
    }
    appendBody(ch);
}

void IniReader::appendBody(char ch) noexcept
{
    if (ch == '\n') {
        line_.finish(inAppearance_, invalid_, mode_);
        line_ = {};
        pendingCr_ = false;
        return;
    }
    if (pendingCr_) {
        line_.append('\r');
    }
    pendingCr_ = ch == '\r';
    if (!pendingCr_) {
        invalid_ = invalid_ || ch == '\0';
        line_.append(ch);
    }
}

AppearanceRead IniReader::finish() noexcept
{
    if (pendingCr_) {
        line_.append('\r');
    }
    line_.finish(inAppearance_, invalid_, mode_);
    if (invalid_) {
        return {AppearanceStatus::Invalid, {}};
    }
    return {mode_ ? AppearanceStatus::Loaded : AppearanceStatus::MissingKey, mode_};
}

AppearanceRead readFile(AppearanceFile& file)
{
    const auto size = file.size();
    if (!size) {
        return {AppearanceStatus::Io, {}};
    }

    IniReader ini;
    std::array<char, 4096> buffer;
    auto left = *size;
    while (left != 0) {
        const auto count = static_cast<unsigned>(std::min<std::uint64_t>(left, buffer.size()));
        const auto read = file.read(buffer.data(), count);
        if (read != count) {
            return {AppearanceStatus::Io, {}};
        }
        for (unsigned index = 0; index < count; ++index) {
            ini.append(buffer[index]);
        }
        left -= count;
    }
    if (file.read(buffer.data(), 1) != 0U) {
        return {AppearanceStatus::Io, {}};
    }
    return ini.finish();
}

class ProductAppearanceSource final : public AppearanceSource {
public:
    AppearanceRead read() override
    {
        return readFromLocalRoot(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    }
};

class LocalAppearanceSource final : public AppearanceSource {
public:
    explicit LocalAppearanceSource(QString root) : root_(std::move(root)) {}
    AppearanceRead read() override { return readFromLocalRoot(root_); }

private:
    const QString root_;
};

bool hasDriveRoot(const QString& path)
{
    if (path.size() < 3 || path[1] != QLatin1Char(':') || path[2] != QLatin1Char('/')) {
        return false;
    }
    const auto drive = path[0];
    return (drive >= QLatin1Char('a') && drive <= QLatin1Char('z'))
        || (drive >= QLatin1Char('A') && drive <= QLatin1Char('Z'));
}

bool hasUncRoot(const QString& path, int begin)
{
    const auto separator = QLatin1Char('/');
    const int shareStart = path.indexOf(separator, begin) + 1;
    if (shareStart <= begin + 1) {
        return false;
    }
    const auto server = path.mid(begin, shareStart - begin - 1);
    const int shareEnd = path.indexOf(separator, shareStart);
    const auto share = path.mid(shareStart, shareEnd < 0 ? -1 : shareEnd - shareStart);
    return server != QLatin1String(".") && server != QLatin1String("..") && server != QLatin1String("?")
        && !share.isEmpty() && share != QLatin1String(".") && share != QLatin1String("..");
}

bool hasAbsoluteRoot(const QString& path)
{
    if (path.contains(QChar::Null)) {
        return false;
    }
    if (path.startsWith(QLatin1String("//?/UNC/"), Qt::CaseInsensitive)) {
        return hasUncRoot(path, 8);
    }
    if (path.startsWith(QLatin1String("//?/"))) {
        return hasDriveRoot(path.mid(4));
    }
    return hasDriveRoot(path) || (path.startsWith(QLatin1String("//")) && hasUncRoot(path, 2));
}

} // namespace

std::unique_ptr<AppearanceSource> makeProductAppearanceSource()
{
    return std::make_unique<ProductAppearanceSource>();
}

std::unique_ptr<AppearanceSource> makeLocalAppearanceSource(QString root)
{
    return std::make_unique<LocalAppearanceSource>(std::move(root));
}

AppearanceRead readFromLocalRoot(const QString& root)
{
    return readFromLocalRoot(root, openAppearanceFile);
}

AppearanceRead readFromLocalRoot(const QString& root, OpenAppearanceFile open)
{
    if (!hasAbsoluteRoot(QDir::fromNativeSeparators(root))) {
        return {AppearanceStatus::NoRoot, {}};
    }
    auto error = AppearanceStatus::Io;
    const auto path = QDir(root).filePath(QStringLiteral("MoteDeck/ui.ini"));
    auto file = open(QDir::toNativeSeparators(path), error);
    return file ? readFile(*file) : AppearanceRead{error, {}};
}

} // namespace motedeck::ui
