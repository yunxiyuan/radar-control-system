#include "SimulatedSerialAdaptor.h"
#include "CRadarProtocol.h"
#include <chrono>
#include <cmath>
#include <algorithm>

SimulatedSerialAdaptor::SimulatedSerialAdaptor()
    : m_rng(static_cast<uint32_t>(std::chrono::steady_clock::now()
          .time_since_epoch().count() & 0xFFFFFFFF))
{
    // 5 个固定模拟目标: {方位(度), 距离(mm), 回波强度}
    m_targets = {
        { 45.0,  3000, 5000},
        {120.0,  5000, 5000},
        {200.0,  2000, 3000},
        {270.0,  8000, 3000},
        {330.0,  4000, 5000},
    };
}

bool SimulatedSerialAdaptor::open(const Config& /*cfg*/)
{
    m_open = true;
    m_angle = 0.0;
    m_frameCount = 0;
    return true;
}

void SimulatedSerialAdaptor::close()
{
    m_open = false;
}

bool SimulatedSerialAdaptor::isOpen() const
{
    return m_open;
}

int SimulatedSerialAdaptor::write(const uint8_t* /*data*/, size_t /*len*/)
{
    return 0; // 模拟器不发送数据
}

int SimulatedSerialAdaptor::read(uint8_t* buf, size_t maxLen, int /*timeoutMs*/)
{
    if (!m_open) return -1;

    // ── 构建一帧模拟数据 ──────────────────────────
    // 帧格式: FA FB + 命令(1B) + 长度(2B LE) + 数据(N×2B LE) + CRC(2B)
    //
    // 每帧 10 个测距点, 每点 2 字节 (uint16_t LE)
    // 在当前角度 ±5° 范围内的目标产生强回波

    constexpr int POINTS_PER_FRAME = 10;
    constexpr double BEAM_WIDTH   = 5.0;   // 波束宽度 ±5°
    constexpr double ANGLE_STEP   = 1.0;   // 每帧角度增量

    std::vector<uint8_t> packet;
    packet.reserve(256);

    // 帧头
    packet.push_back(0xFA);
    packet.push_back(0xFB);

    // 命令: 0x42 = START_SCAN
    packet.push_back(0x42);

    // 数据长度 (小端): POINTS_PER_FRAME * 2
    uint16_t dataLen = static_cast<uint16_t>(POINTS_PER_FRAME * 2);
    packet.push_back(static_cast<uint8_t>(dataLen & 0xFF));
    packet.push_back(static_cast<uint8_t>((dataLen >> 8) & 0xFF));

    // 生成测距点数据
    for (int i = 0; i < POINTS_PER_FRAME; ++i) {
        // 每个点对应一个角度: m_angle + i * (360.0 / POINTS_PER_FRAME) 的变形
        double ptAngle = m_angle + (static_cast<double>(i) - POINTS_PER_FRAME / 2.0) * 3.0;
        if (ptAngle < 0.0) ptAngle += 360.0;
        if (ptAngle >= 360.0) ptAngle -= 360.0;

        uint16_t range = 0; // 0 = 无效回波

        // 检查是否有目标在当前角度波束内
        for (const auto& t : m_targets) {
            double delta = std::abs(ptAngle - t.azimuth);
            if (delta > 180.0) delta = 360.0 - delta;

            if (delta <= BEAM_WIDTH) {
                // 越靠近目标中心，回波越强
                double factor = 1.0 - (delta / BEAM_WIDTH);
                uint16_t noise = static_cast<uint16_t>(m_rng() % 200);
                range = static_cast<uint16_t>(t.range + noise - 100);
                if (range > 0 && range < 30000) {
                    break; // 命中目标，不再检查其他
                }
            }
        }

        // 非目标角度: 随机背景噪声 (30% 概率产生弱回波)
        if (range == 0 && (m_rng() % 100) < 30) {
            range = static_cast<uint16_t>(1000 + m_rng() % 9000);
        }

        // 写入测距值 (小端)
        packet.push_back(static_cast<uint8_t>(range & 0xFF));
        packet.push_back(static_cast<uint8_t>((range >> 8) & 0xFF));
    }

    // 计算 CRC-16（对所有非 CRC 字节）
    uint16_t crc = radar::CRadarProtocol::crc16(packet.data(), packet.size());
    packet.push_back(static_cast<uint8_t>(crc & 0xFF));
    packet.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));

    // 复制到输出缓冲区
    size_t copyLen = std::min(packet.size(), maxLen);
    std::copy(packet.begin(), packet.begin() + copyLen, buf);

    // 推进扫描角度
    m_angle += ANGLE_STEP;
    if (m_angle >= 360.0) m_angle -= 360.0;
    ++m_frameCount;

    return static_cast<int>(copyLen);
}

void SimulatedSerialAdaptor::flush()
{
    // 空操作
}

std::string SimulatedSerialAdaptor::getLastError() const
{
    return {};
}

void SimulatedSerialAdaptor::setTxMode()
{
    // 空操作
}

void SimulatedSerialAdaptor::setRxMode()
{
    // 空操作
}
