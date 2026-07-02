#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include <chrono>
#include <deque>
#include <mutex>

/**
 * @brief 告警引擎
 *
 * 替代 VC6 MFC 中分散在 CMainFrame 和各个 Dialog 中的告警逻辑。
 */
class CAlarmEngine {
public:
    enum class Severity : uint8_t {
        Info     = 0,
        Warning  = 1,
        Critical = 2
    };

    struct AlarmRecord {
        uint64_t              timestamp;
        int                   code;
        Severity              severity;
        std::string           message;
        bool                  acknowledged = false;
    };

    using AlarmHandler = std::function<void(const AlarmRecord&)>;

    // ── 告警触发 ───────────────────────────────

    void trigger(int code, Severity sev, const std::string& msg);
    void info(int code, const std::string& msg)     { trigger(code, Severity::Info, msg); }
    void warn(int code, const std::string& msg)     { trigger(code, Severity::Warning, msg); }
    void critical(int code, const std::string& msg) { trigger(code, Severity::Critical, msg); }

    // ── 告警管理 ───────────────────────────────

    void acknowledge(int code);
    void acknowledgeAll();
    void clear();

    // ── 通知回调 ───────────────────────────────

    void setHandler(AlarmHandler handler) { m_handler = std::move(handler); }

    // ── 查询 ───────────────────────────────────

    std::vector<AlarmRecord> getActive() const;
    std::vector<AlarmRecord> getHistory(size_t maxCount = 100) const;
    size_t activeCount() const { return m_active.size(); }

private:
    AlarmHandler m_handler;
    std::deque<AlarmRecord> m_active;
    std::deque<AlarmRecord> m_history;
    mutable std::mutex m_mutex;

    static constexpr size_t MAX_HISTORY = 1000;
};
