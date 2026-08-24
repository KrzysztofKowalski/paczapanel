#include "monitor_cache.h"

#include <QFutureWatcher>
#include <QtConcurrent>

namespace pacza {

namespace {

struct PollResult {
    MonitorState state;
    GamingState gaming;
    std::vector<MonitorInfo> monitors;
};

}  // namespace

MonitorCache& MonitorCache::instance() {
    static MonitorCache cache;
    return cache;
}

MonitorCache::MonitorCache() {
    timer_.setInterval(10000);
    connect(&timer_, &QTimer::timeout, this, &MonitorCache::poll);
}

void MonitorCache::start(int interval_ms) {
    if (timer_.isActive()) return;
    timer_.setInterval(interval_ms);
    timer_.start();
    request_refresh();
}

void MonitorCache::request_refresh() {
    poll();
}

void MonitorCache::poll() {
    if (polling_.exchange(true)) return;  // a poll is already running

    // Run the ddcutil reads off the GUI thread. The finished lambda runs back
    // on the GUI thread (the watcher's parent), so emitting signals here is safe.
    auto* watcher = new QFutureWatcher<PollResult>(this);
    connect(watcher, &QFutureWatcher<PollResult>::finished, this, [this, watcher] {
        polling_ = false;
        auto r = watcher->result();
        on_poll_done(r.state, r.gaming, r.monitors);
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([] {
        PollResult r;
        r.monitors = detect_monitors();
        r.state = get_monitor_state();
        r.gaming = get_all_gaming_state();
        return r;
    }));
}

void MonitorCache::on_poll_done(MonitorState state, GamingState gaming,
                                std::vector<MonitorInfo> monitors) {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        state_ = std::move(state);
        gaming_state_ = std::move(gaming);
        monitors_ = std::move(monitors);
        valid_ = true;
    }
    emit stateUpdated();
    emit gamingStateUpdated();
    emit monitorsUpdated();
}

bool MonitorCache::valid() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return valid_;
}

MonitorState MonitorCache::state() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return state_;
}

GamingState MonitorCache::gaming_state() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return gaming_state_;
}

std::vector<MonitorInfo> MonitorCache::monitors() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return monitors_;
}

}  // namespace pacza
