#pragma once
// monitor_cache.h — shared cache for slow DDC/CI reads.
//
// ddcutil subprocess calls are slow on FO32U2P (get_monitor_state ≈ 2.6s,
// get_all_gaming_state ≈ 2.2s). Tabs used to re-read everything on every
// refresh, blocking the UI for seconds. MonitorCache polls in the background
// on a timer and lets tabs read the cached state synchronously — instant tab
// switches, fresh values within one poll cycle. Never blocks the GUI thread.

#include "monitor_ddc.h"

#include <QObject>
#include <QTimer>

#include <atomic>
#include <mutex>
#include <vector>

namespace pacza {

class MonitorCache : public QObject {
    Q_OBJECT
public:
    static MonitorCache& instance();

    // Start background polling (idempotent). interval_ms between polls.
    void start(int interval_ms = 10000);

    // Force an immediate background refresh (e.g. after a write).
    void request_refresh();

    // Synchronous, instant — never blocks on ddcutil.
    bool valid() const;
    MonitorState state() const;
    GamingState gaming_state() const;
    std::vector<MonitorInfo> monitors() const;

signals:
    void stateUpdated();
    void gamingStateUpdated();
    void monitorsUpdated();

private:
    MonitorCache();

    void poll();
    void on_poll_done(MonitorState state, GamingState gaming,
                      std::vector<MonitorInfo> monitors);

    QTimer timer_;
    mutable std::mutex mutex_;
    MonitorState state_;
    GamingState gaming_state_;
    std::vector<MonitorInfo> monitors_;
    bool valid_ = false;
    std::atomic<bool> polling_{false};
};

}  // namespace pacza
