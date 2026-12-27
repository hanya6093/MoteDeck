#pragma once

#include <future>
#include <thread>

#include <QObject>
#include <QTimer>

#include "ui/shell/appearance_source.h"

namespace motedeck::ui {

class ReadLauncher {
public:
    virtual ~ReadLauncher() = default;
    virtual std::future<AppearanceRead> launch(std::unique_ptr<AppearanceSource> source) = 0;
};

std::unique_ptr<ReadLauncher> makeAppearanceReadLauncher();

using AppearanceThreadEntry = void (*)(void*) noexcept;
using AppearanceThreadFactory = std::thread (*)(AppearanceThreadEntry, void*);

class AppearanceTaskObserver {
public:
    virtual ~AppearanceTaskObserver() = default;
    virtual void takingResult() noexcept = 0;
};

// The application thread owns this receiver until the native thread has ended.
class AppearanceReadTask final : public QObject {
    Q_OBJECT

public:
    explicit AppearanceReadTask(AppearanceThreadFactory factory = nullptr, AppearanceTaskObserver* observer = nullptr);
    ~AppearanceReadTask() override;

    bool start(std::unique_ptr<ReadLauncher> launcher, std::unique_ptr<AppearanceSource> source);
    bool attempted() const noexcept { return attempted_; }
    bool pending() const noexcept { return worker_.joinable(); }
    bool cleanupFailed() const noexcept { return cleanupFailed_; }
    AppearanceRead result() const noexcept { return result_; }

signals:
    void reclaimed();
    void reclaimFailed();

private:
    struct Work;
    static void receive(void* payload) noexcept;
    void checkThread();

    const AppearanceThreadFactory factory_;
    AppearanceTaskObserver* const observer_;
    QTimer timer_;
    std::unique_ptr<Work> work_;
    std::thread worker_;
    AppearanceRead result_;
    bool attempted_ = false;
    bool cleanupFailed_ = false;
};

} // namespace motedeck::ui
