#pragma once

#include "FrameTypes.h"
#include "ISerialPort.h"
#include "CRadarProtocol.h"
#include <memory>
#include <functional>
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>

namespace radar {

/**
 * @brief 雷达数据处理引擎
 *
 * 连接串口适配器 → 协议解析 → 点迹处理 → 输出扫描帧
 *
 * VC6 映射: 对应 MFC 中 CRadarDoc + 部分 CMainFrame 数据处理逻辑
 */
class CDataProcessor {
public:
    using FrameCallback = std::function<void(const RadarFrame&)>;
    using AlarmCallback  = std::function<void(int alarmCode, const std::string& msg)>;

    explicit CDataProcessor(std::unique_ptr<ISerialPort> serial);
    ~CDataProcessor();

    CDataProcessor(const CDataProcessor&) = delete;
    CDataProcessor& operator=(const CDataProcessor&) = delete;

    // ── 生命周期 ──────────────────────────────

    /** @brief 启动数据采集（异步，内部线程） */
    bool start(const ISerialPort::Config& serialCfg, int pollIntervalMs = 50);

    /** @brief 停止采集 */
    void stop();

    /** @brief 是否运行中 */
    bool isRunning() const noexcept { return m_running; }

    // ── 回调注册 ──────────────────────────────

    void setFrameCallback(FrameCallback cb) { m_frameCb = std::move(cb); }
    void setAlarmCallback(AlarmCallback cb)   { m_alarmCb = std::move(cb); }

    // ── 查询接口 ──────────────────────────────

    /** @brief 获取最近 N 帧（用于回放/显示） */
    std::vector<RadarFrame> getRecentFrames(size_t maxCount = 100) const;

    /** @brief 统计信息 */
    uint64_t totalFrames()  const noexcept { return m_totalFrames; }
    uint64_t crcErrors()    const noexcept;
    uint64_t totalBytes()   const noexcept;

    // ── 运动目标检测 ──────────────────────────

    /** @brief 简单背景差分检测运动目标 */
    std::vector<ScanPoint> detectMovingTargets(const RadarFrame& frame,
                                                float thresholdMm = 500.0f);

private:
    void pollLoop(int intervalMs);

    std::unique_ptr<ISerialPort> m_serial;
    CRadarProtocol               m_protocol;
    FrameCallback                m_frameCb;
    AlarmCallback                m_alarmCb;

    std::atomic<bool> m_running{false};
    std::deque<RadarFrame> m_recentFrames;
    mutable std::mutex    m_frameMutex;

    std::vector<ScanPoint> m_background; // 背景模型

    uint64_t m_totalFrames = 0;
    int      m_pollFailCount = 0;
    static constexpr int MAX_POLL_FAILS = 10;
};

} // namespace radar
