#pragma once

#include "FrameTypes.h"
#include <cstdint>
#include <vector>
#include <functional>
#include <cmath>
#include <array>

namespace radar {

/**
 * @brief 雷达协议解析器
 *
 * 协议逻辑移植自 VC6 MFC 的 CnComm::OnReceive() + CRadarDoc
 * 语法升级至 C++17（constexpr CRC、span、optional 等）
 */
class CRadarProtocol {
public:
    // ── CRC-16 (MODBUS 多项式 0x8005, 初始值 0xFFFF) ──

    static constexpr uint16_t crc16(const uint8_t* data, size_t len) noexcept {
        uint16_t crc = 0xFFFF;
        for (size_t i = 0; i < len; ++i) {
            uint8_t idx = static_cast<uint8_t>(crc ^ data[i]);
            crc = static_cast<uint16_t>((crc >> 8) ^ s_crcTable[idx]);
        }
        return crc;
    }

    static bool crc16Check(const uint8_t* data, size_t len, uint16_t expected) noexcept {
        return crc16(data, len) == expected;
    }

    // ── 帧解析（状态机） ─────────────────────────

    int feedBytes(const uint8_t* data, size_t len,
                  const std::function<void(const ProtocolFrame&)>& onFrame);

    // ── 扫描点提取 ───────────────────────────────

    std::vector<ScanPoint> extractPoints(const ProtocolFrame& frame,
                                         float startAngle = 0.0f,
                                         float angleStep  = 0.36f);

    // ── 坐标转换 ─────────────────────────────────

    static void polarToCartesian(ScanPoint* points, size_t count);

    static std::pair<float, float> polarToCartesian(float rangeMm, float azimuthDeg) noexcept {
        constexpr float DEG2RAD = 3.14159265358979323846f / 180.0f;
        float rad = azimuthDeg * DEG2RAD;
        return { rangeMm * std::cos(rad), rangeMm * std::sin(rad) };
    }

    // ── 状态 ─────────────────────────────────────

    void reset() noexcept;
    ParseState state() const noexcept { return m_state; }
    uint64_t   totalBytes()  const noexcept { return m_totalBytes; }
    uint64_t   totalFrames() const noexcept { return m_totalFrames; }
    uint64_t   crcErrors()   const noexcept { return m_crcErrors; }

private:
    ParseState m_state    = ParseState::WaitHeaderHigh;
    uint8_t    m_cmd      = 0;
    uint16_t   m_dataLen  = 0;
    uint16_t   m_dataIdx  = 0;
    std::vector<uint8_t> m_buffer;
    std::vector<uint8_t> m_dataBuffer;

    uint64_t m_totalBytes  = 0;
    uint64_t m_totalFrames = 0;
    uint64_t m_crcErrors   = 0;

    static constexpr std::array<uint16_t, 256> s_crcTable = []() noexcept {
        std::array<uint16_t, 256> table{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint16_t crc = static_cast<uint16_t>(i);
            for (int j = 0; j < 8; ++j) {
                if (crc & 0x0001)
                    crc = static_cast<uint16_t>((crc >> 1) ^ 0xA001);
                else
                    crc >>= 1;
            }
            table[i] = crc;
        }
        return table;
    }();
};

} // namespace radar
