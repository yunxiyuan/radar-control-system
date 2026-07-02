#include <cassert>
#include <iostream>
#include <vector>
#include <cstring>
#include "CRadarProtocol.h"
#include "FrameTypes.h"

using namespace radar;

// ── 测试 CRC-16 ──────────────────────────────────

static void testCrc16()
{
    std::cout << "[TEST] CRC-16..." << std::endl;

    // 已知测试向量: 空数据 → CRC = 0xFFFF (初始值)
    // 验证: Modbus CRC 对单个字节的计算
    uint8_t data1[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x02};
    uint16_t crc = CRadarProtocol::crc16(data1, sizeof(data1));
    // Modbus CRC: 01 03 00 00 00 02 → C4 0B
    assert(crc == 0x0BC4); // 小端：低字节在前
    std::cout << "  CRC: 01 03 00 00 00 02 → 0x" << std::hex << crc << std::dec << " ✅" << std::endl;

    // 测试 CRC 校验
    uint8_t frame[] = {0x01, 0x03, 0x04, 0x00, 0x0A, 0x00, 0x14};
    uint16_t frameCrc = CRadarProtocol::crc16(frame, sizeof(frame));
    // CRC of 01 03 04 00 0A 00 14 → 3E DA
    assert(frameCrc == 0x3EDA);
    std::cout << "  CRC: complete frame → 0x" << std::hex << frameCrc << std::dec << " ✅" << std::endl;
}

// ── 测试帧解析状态机 ─────────────────────────────

static void testFrameParsing()
{
    std::cout << "[TEST] Frame parsing state machine..." << std::endl;

    CRadarProtocol parser;

    // 构造一帧完整数据: 头(FA FB) + 命令(42) + 长度(04 00) + 数据(11 22 33 44) + CRC
    std::vector<uint8_t> packet = {
        0xFA, 0xFB,                   // 帧头
        0x42,                         // 命令: START_SCAN
        0x04, 0x00,                   // 数据长度: 4 (小端)
        0x11, 0x22, 0x33, 0x44        // 数据体
    };

    // 计算 CRC
    uint16_t crc = CRadarProtocol::crc16(packet.data(), packet.size());
    packet.push_back(static_cast<uint8_t>(crc & 0xFF));         // CRC 低字节
    packet.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));  // CRC 高字节

    int frames = 0;
    parser.feedBytes(packet.data(), packet.size(), [&](const ProtocolFrame& frame) {
        frames++;
        assert(frame.command == 0x42);
        assert(frame.data.size() == 4);
        assert(frame.data[0] == 0x11 && frame.data[3] == 0x44);
        assert(frame.crcValid());
        std::cout << "  Parsed frame: cmd=0x" << std::hex
                  << static_cast<int>(frame.command) << std::dec
                  << " dataLen=" << frame.data.size()
                  << " CRC valid ✅" << std::endl;
    });

    assert(frames == 1);
    assert(parser.totalFrames() == 1);
    assert(parser.crcErrors() == 0);
}

// ── 测试坏帧处理 ─────────────────────────────────

static void testCorruptedFrame()
{
    std::cout << "[TEST] Corrupted frame handling..." << std::endl;

    CRadarProtocol parser;

    // 构造坏帧: CRC 错误
    std::vector<uint8_t> badPacket = {
        0xFA, 0xFB, 0x42, 0x02, 0x00, 0xAA, 0xBB,
        0x00, 0x00  // 错误 CRC
    };

    parser.feedBytes(badPacket.data(), badPacket.size(), [](const ProtocolFrame& frame) {
        assert(!frame.crcValid());
        std::cout << "  Detected corrupted frame (CRC mismatch) ✅" << std::endl;
    });

    assert(parser.crcErrors() == 1);
}

// ── 测试坐标转换 ─────────────────────────────────

static void testCoordinateConversion()
{
    std::cout << "[TEST] Polar → Cartesian conversion..." << std::endl;

    // 0° → X+, Y≈0
    auto [x0, y0] = CRadarProtocol::polarToCartesian(1000.0f, 0.0f);
    assert(std::abs(x0 - 1000.0f) < 0.1f);
    assert(std::abs(y0) < 0.1f);
    std::cout << "  0°: (1000, 0) → (" << x0 << ", " << y0 << ") ✅" << std::endl;

    // 90° → X≈0, Y+
    auto [x90, y90] = CRadarProtocol::polarToCartesian(1000.0f, 90.0f);
    assert(std::abs(x90) < 0.1f);
    assert(std::abs(y90 - 1000.0f) < 0.1f);
    std::cout << "  90°: (1000, 90) → (" << x90 << ", " << y90 << ") ✅" << std::endl;

    // 180° → X-, Y≈0
    auto [x180, y180] = CRadarProtocol::polarToCartesian(1000.0f, 180.0f);
    assert(std::abs(x180 + 1000.0f) < 0.1f);
    std::cout << "  180°: (1000, 180) → (" << x180 << ", " << y180 << ") ✅" << std::endl;

    // 45° → X=Y=1000/√2
    auto [x45, y45] = CRadarProtocol::polarToCartesian(1000.0f, 45.0f);
    float expected = 1000.0f * 0.70710678f;
    assert(std::abs(x45 - expected) < 0.5f);
    assert(std::abs(y45 - expected) < 0.5f);
    std::cout << "  45°: (1000, 45) → (" << x45 << ", " << y45 << ") ✅" << std::endl;
}

// ── 测试点提取 ───────────────────────────────────

static void testPointExtraction()
{
    std::cout << "[TEST] Point extraction..." << std::endl;

    CRadarProtocol parser;
    ProtocolFrame frame;
    frame.command = 0x42;

    // 模拟 4 个测距点: 100mm, 200mm, 0(无效), 50000(溢出)
    frame.data = {
        0x64, 0x00,   // 100
        0xC8, 0x00,   // 200
        0x00, 0x00,   // 无效
        0x50, 0xC3    // 50000 = 溢出
    };

    auto points = parser.extractPoints(frame, 0.0f, 1.0f);
    assert(points.size() == 2); // 只有前两个有效
    assert(points[0].range == 100);
    assert(points[1].range == 200);
    std::cout << "  Extracted " << points.size() << " valid points ✅" << std::endl;
}

// ── 测试帧不完整 ─────────────────────────────────

static void testPartialFrame()
{
    std::cout << "[TEST] Partial frame in two chunks..." << std::endl;

    CRadarProtocol parser;

    std::vector<uint8_t> chunk1 = {0xFA, 0xFB, 0x42, 0x02, 0x00};

    int framed = 0;
    parser.feedBytes(chunk1.data(), chunk1.size(), [&](const ProtocolFrame&) { framed++; });
    assert(framed == 0); // 不完整，不应触发回调
    std::cout << "  Chunk1: 0 frames (expected) ✅" << std::endl;

    // Chunk2: 数据 + CRC
    std::vector<uint8_t> chunk2 = {0xAA, 0xBB};
    uint16_t crc = CRadarProtocol::crc16(
        std::vector<uint8_t>{0xFA, 0xFB, 0x42, 0x02, 0x00, 0xAA, 0xBB}.data(), 7);
    chunk2.push_back(static_cast<uint8_t>(crc & 0xFF));
    chunk2.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));

    parser.feedBytes(chunk2.data(), chunk2.size(), [&](const ProtocolFrame&) { framed++; });
    assert(framed == 1);
    std::cout << "  Chunk2: 1 frame completed ✅" << std::endl;
}

// ── Main ─────────────────────────────────────────

int main()
{
    std::cout << "=== 雷达协议测试套件 ===" << std::endl << std::endl;

    testCrc16();
    testFrameParsing();
    testCorruptedFrame();
    testCoordinateConversion();
    testPointExtraction();
    testPartialFrame();

    std::cout << std::endl << "=== 所有测试通过 ✅ ===" << std::endl;
    return 0;
}
