#include "CDataProcessor.h"
#include <thread>
#include <chrono>
#include <algorithm>

namespace radar {

CDataProcessor::CDataProcessor(std::unique_ptr<ISerialPort> serial)
    : m_serial(std::move(serial))
{}

CDataProcessor::~CDataProcessor()
{
    stop();
}

uint64_t CDataProcessor::crcErrors() const noexcept
{
    return m_protocol.crcErrors();
}

uint64_t CDataProcessor::totalBytes() const noexcept
{
    return m_protocol.totalBytes();
}

bool CDataProcessor::start(const ISerialPort::Config& serialCfg, int pollIntervalMs)
{
    if (m_running) return false;

    if (!m_serial->open(serialCfg)) {
        if (m_alarmCb)
            m_alarmCb(1, "串口打开失败: " + m_serial->getLastError());
        return false;
    }

    m_running = true;
    m_pollFailCount = 0;

    std::thread([this, pollIntervalMs]() {
        pollLoop(pollIntervalMs);
    }).detach();

    return true;
}

void CDataProcessor::stop()
{
    m_running = false;
    // 给线程一点时间退出
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    m_serial->close();
}

void CDataProcessor::pollLoop(int intervalMs)
{
    std::vector<uint8_t> rxBuf(4096);
    RadarFrame currentFrame;

    auto onFrame = [&](const ProtocolFrame& frame) {
        // 提取扫描点
        auto points = m_protocol.extractPoints(frame);

        currentFrame.sequence  = static_cast<uint32_t>(m_totalFrames);
        currentFrame.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        currentFrame.points = std::move(points);

        // 存入历史缓冲区
        {
            std::lock_guard<std::mutex> lock(m_frameMutex);
            m_recentFrames.push_back(currentFrame);
            if (m_recentFrames.size() > 200) {
                m_recentFrames.pop_front();
            }
        }

        ++m_totalFrames;

        // 通知 GUI
        if (m_frameCb) {
            m_frameCb(currentFrame);
        }

        currentFrame.clear();
    };

    while (m_running) {
        int n = m_serial->read(rxBuf.data(), rxBuf.size(), intervalMs);

        if (n > 0) {
            m_pollFailCount = 0;
            m_protocol.feedBytes(rxBuf.data(), static_cast<size_t>(n), onFrame);
        } else if (n < 0) {
            m_pollFailCount++;
            if (m_pollFailCount >= MAX_POLL_FAILS && m_alarmCb) {
                m_alarmCb(2, "串口读取错误: " + m_serial->getLastError());
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::vector<RadarFrame> CDataProcessor::getRecentFrames(size_t maxCount) const
{
    std::lock_guard<std::mutex> lock(m_frameMutex);
    std::vector<RadarFrame> result;
    result.reserve(maxCount);

    auto start = m_recentFrames.size() > maxCount
                     ? m_recentFrames.end() - static_cast<ptrdiff_t>(maxCount)
                     : m_recentFrames.begin();

    for (auto it = start; it != m_recentFrames.end(); ++it) {
        result.push_back(*it);
    }
    return result;
}

std::vector<ScanPoint> CDataProcessor::detectMovingTargets(
    const RadarFrame& frame, float thresholdMm)
{
    std::vector<ScanPoint> movers;
    if (frame.empty()) return movers;

    // 首次初始化背景
    if (m_background.empty()) {
        m_background = frame.points;
        return movers;
    }

    // 逐点比较
    for (size_t i = 0; i < frame.points.size() && i < m_background.size(); ++i) {
        float diff = std::abs(
            static_cast<float>(frame.points[i].range) -
            static_cast<float>(m_background[i].range));

        if (diff > thresholdMm) {
            movers.push_back(frame.points[i]);
        }
    }

    // 更新背景模型（简单滑动平均）
    constexpr float ALPHA = 0.1f;
    for (size_t i = 0; i < frame.points.size() && i < m_background.size(); ++i) {
        m_background[i].range = static_cast<uint16_t>(
            ALPHA * frame.points[i].range + (1.0f - ALPHA) * m_background[i].range);
    }

    return movers;
}

} // namespace radar
