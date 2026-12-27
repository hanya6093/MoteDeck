#pragma once

#include "app/resources/translation_session.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QLocale>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <gtest/gtest.h>

#include <array>
#include <string_view>
#include <utility>
#include <vector>

namespace motedeck::resources::test {

constexpr bool chineseBuild = std::string_view(MOTEDECK_TEST_LANGUAGE) == "zh_CN";

class ScopedEnvironment
{
public:
    ScopedEnvironment()
        : originalDirectory_(QDir::currentPath())
    {
    }

    ~ScopedEnvironment()
    {
        QDir::setCurrent(originalDirectory_);
        QLocale::setDefault(originalLocale_);
    }

    bool use(QLocale::Language language, QLocale::Country country)
    {
        QLocale::setDefault(QLocale(language, country));
        return temporary_.isValid() && QDir::setCurrent(temporary_.path());
    }

private:
    QTemporaryDir temporary_;
    const QString originalDirectory_;
    const QLocale originalLocale_;
};

inline void expectText(const QStringList& actual, int firstRow, bool chinese)
{
    QFile expected(QCoreApplication::applicationDirPath() + QStringLiteral("/../catalog_expectations.tsv"));
    ASSERT_TRUE(expected.open(QIODevice::ReadOnly));
    const auto rows = expected.readAll().trimmed().split('\n');
    ASSERT_LE(firstRow + actual.size(), rows.size());

    for (int i = 0; i < actual.size(); ++i) {
        const auto fields = rows.at(firstRow + i).trimmed().split('\t');
        ASSERT_EQ(fields.size(), 5);
        SCOPED_TRACE(fields.at(1).toStdString());
        EXPECT_EQ(actual.at(i).toUtf8().toStdString(), fields.at(chinese ? 4 : 2).toStdString());
    }
}

struct SourceTrace
{
    std::vector<CatalogId> ids;
    bool onWorkerThread = true;
};

class RecordingSource final : public CatalogSource
{
public:
    RecordingSource(SourceTrace& trace, std::unique_ptr<CatalogSource> wrapped)
        : trace_(trace), wrapped_(std::move(wrapped))
    {
    }

    CatalogRead read(CatalogId id) override
    {
        trace_.ids.push_back(id);
        trace_.onWorkerThread &= QThread::currentThread() != QCoreApplication::instance()->thread();
        return wrapped_->read(id);
    }

private:
    SourceTrace& trace_;
    std::unique_ptr<CatalogSource> wrapped_;
};

enum class RegistryOperation { Load, Install, Remove };
using RegistryCall = std::pair<RegistryOperation, CatalogId>;

struct RegistryTrace
{
    std::vector<RegistryCall> calls;
    bool onApplicationThread = true;

    void record(RegistryOperation operation, CatalogId id)
    {
        calls.emplace_back(operation, id);
        onApplicationThread &= QThread::currentThread() == QCoreApplication::instance()->thread();
    }
};

class RecordingRegistry final : public TranslatorRegistry
{
public:
    explicit RecordingRegistry(RegistryTrace& trace)
        : trace_(trace), wrapped_(makeTranslatorRegistry())
    {
    }

    bool load(CatalogId id, QTranslator& translator, const CheckedCatalog& catalog) override
    {
        trace_.record(RegistryOperation::Load, id);
        return wrapped_->load(id, translator, catalog);
    }

    bool install(CatalogId id, QTranslator& translator) override
    {
        trace_.record(RegistryOperation::Install, id);
        return wrapped_->install(id, translator);
    }

    void remove(CatalogId id, QTranslator& translator) override
    {
        trace_.record(RegistryOperation::Remove, id);
        wrapped_->remove(id, translator);
    }

private:
    RegistryTrace& trace_;
    std::unique_ptr<TranslatorRegistry> wrapped_;
};

class RecordingObserver final : public ResourceObserver
{
public:
    void report(ResourceNotice notice) noexcept override
    {
        onApplicationThread &= QThread::currentThread() == QCoreApplication::instance()->thread();
        if (count < notices.size()) {
            notices[count] = notice;
        }
        ++count;
    }

    void expect(std::size_t index, ResourceKind kind, ResourceResult result,
        std::optional<ResourceError> error = std::nullopt) const
    {
        ASSERT_LT(index, count);
        ASSERT_LT(index, notices.size());
        EXPECT_EQ(notices[index].kind, kind);
        EXPECT_EQ(notices[index].result, result);
        EXPECT_EQ(notices[index].error, error);
    }

    std::size_t count = 0;
    bool onApplicationThread = true;

private:
    std::array<ResourceNotice, 8> notices{};
};

class ReadyLoop final : public QObject
{
public:
    explicit ReadyLoop(TranslationSession& session, const RecordingObserver* observer = nullptr)
        : observer_(observer)
    {
        connect(&session, &TranslationSession::ready, this, &ReadyLoop::onReady);
        timer_.setSingleShot(true);
        connect(&timer_, &QTimer::timeout, &loop_, &QEventLoop::quit);
    }

    bool run()
    {
        timer_.start(5000);
        loop_.exec();
        const bool completed = timer_.isActive() && readyCount == 1;
        timer_.stop();
        return completed;
    }

    int readyCount = 0;
    std::size_t noticesAtReady = 0;
    bool onApplicationThread = true;

private:
    void onReady()
    {
        ++readyCount;
        onApplicationThread &= QThread::currentThread() == QCoreApplication::instance()->thread();
        if (observer_) {
            noticesAtReady = observer_->count;
        }
        loop_.quit();
    }

    const RecordingObserver* observer_;
    QTimer timer_;
    QEventLoop loop_;
};

inline void expectCatalog(const CatalogOutcome& file, CatalogDisposition expected)
{
    EXPECT_EQ(file.status, expected);
    EXPECT_FALSE(file.error.has_value());
}

} // namespace motedeck::resources::test
