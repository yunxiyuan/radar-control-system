#include "CAlarmEngine.h"
#include <algorithm>

namespace {

uint64_t nowMs()
{
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count());
}

} // anonymous

void CAlarmEngine::trigger(int code, Severity sev, const std::string& msg)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    AlarmRecord rec{nowMs(), code, sev, msg, false};

    // 去重: 同 code 且未确认 → 忽略
    auto it = std::find_if(m_active.begin(), m_active.end(),
        [code](const AlarmRecord& r) { return r.code == code && !r.acknowledged; });
    if (it != m_active.end()) return;

    m_active.push_back(rec);
    m_history.push_back(rec);
    if (m_history.size() > MAX_HISTORY) {
        m_history.pop_front();
    }

    if (m_handler) {
        m_handler(rec);
    }
}

void CAlarmEngine::acknowledge(int code)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& rec : m_active) {
        if (rec.code == code) {
            rec.acknowledged = true;
        }
    }
    // 移除已确认的告警
    m_active.erase(
        std::remove_if(m_active.begin(), m_active.end(),
            [](const AlarmRecord& r) { return r.acknowledged; }),
        m_active.end());
}

void CAlarmEngine::acknowledgeAll()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_active.clear();
}

void CAlarmEngine::clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_active.clear();
    m_history.clear();
}

std::vector<CAlarmEngine::AlarmRecord> CAlarmEngine::getActive() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return {m_active.begin(), m_active.end()};
}

std::vector<CAlarmEngine::AlarmRecord> CAlarmEngine::getHistory(size_t maxCount) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<AlarmRecord> result;
    result.reserve(maxCount);

    auto start = m_history.size() > maxCount
                     ? m_history.end() - static_cast<ptrdiff_t>(maxCount)
                     : m_history.begin();

    for (auto it = start; it != m_history.end(); ++it)
        result.push_back(*it);
    return result;
}
