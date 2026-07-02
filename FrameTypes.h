#pragma once

#include <cstdint>
#include <vector>
#include <array>

namespace radar {

// ── 雷达扫描点 ────────────────────────────────────

struct ScanPoint {
    uint16_t index   = 0;
    uint16_t range   = 0;     // 距离 (mm)
    float    azimuth = 0.0f;  // 角度 (度)
    float    x       = 0.0f;  // 直角坐标 X (mm)
    float    y       = 0.0f;  // 直角坐标 Y (mm)

    bool isValid() const noexcept { return range > 0 && range < 30000; }
};

// ── 雷达数据帧 ────────────────────────────────────

struct RadarFrame {
    uint32_t               sequence  = 0;
    uint64_t               timestamp = 0;
    std::vector<ScanPoint> points;

    bool empty() const noexcept { return points.empty(); }
    size_t size() const noexcept { return points.size(); }
    void clear() noexcept { points.clear(); sequence = 0; }
};

// ── 协议常量 ──────────────────────────────────────

namespace constants {
    constexpr uint8_t  FRAME_HEADER_HIGH = 0xFA;
    constexpr uint8_t  FRAME_HEADER_LOW  = 0xFB;
    constexpr size_t   MIN_FRAME_LEN     = 8;

    constexpr uint8_t  CMD_START_SCAN = 0x42;
    constexpr uint8_t  CMD_STOP_SCAN  = 0x53;
    constexpr uint8_t  CMD_GET_INFO   = 0x49;
    constexpr uint8_t  CMD_SET_PARAM  = 0x50;
    constexpr uint8_t  CMD_RESET      = 0x52;
}

// ── 解析状态机 ────────────────────────────────────

enum class ParseState : uint8_t {
    WaitHeaderHigh, WaitHeaderLow, ReadCommand,
    ReadLength, ReadData, ReadCRC, FrameComplete
};

// ── 协议帧 ────────────────────────────────────────

struct ProtocolFrame {
    uint8_t              command       = 0;
    std::vector<uint8_t> data;
    uint16_t             crcReceived   = 0;
    uint16_t             crcCalculated = 0;

    bool crcValid() const noexcept { return crcReceived == crcCalculated; }
};

} // namespace radar
