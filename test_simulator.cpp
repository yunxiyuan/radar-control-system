#include <cassert>
#include <iostream>
#include "SimulatedSerialAdaptor.h"
#include "CRadarProtocol.h"

using namespace radar;

int main()
{
    std::cout << "=== 模拟器测试套件 ===" << std::endl << std::endl;

    // ── 测试 1: 基本构造和开关 ────────────────────
    std::cout << "[TEST] 模拟器基本操作..." << std::endl;
    SimulatedSerialAdaptor sim;
    assert(!sim.isOpen());

    ISerialPort::Config cfg;
    assert(sim.open(cfg));
    assert(sim.isOpen());

    sim.close();
    assert(!sim.isOpen());
    std::cout << "  模拟器打开/关闭 ✅" << std::endl;

    // ── 测试 2: 生成帧数据并被协议解析器识别 ──────
    std::cout << "[TEST] 帧数据生成与解析..." << std::endl;
    sim.open(cfg);

    CRadarProtocol parser;
    int framesParsed = 0;

    for (int i = 0; i < 50; ++i) {
        uint8_t buf[256];
        int n = sim.read(buf, sizeof(buf), 100);
        assert(n > 0);

        parser.feedBytes(buf, static_cast<size_t>(n),
            [&](const ProtocolFrame& frame) {
                framesParsed++;
                assert(frame.command == 0x42);
                assert(frame.crcValid());
                assert(!frame.data.empty());
            });
    }

    assert(framesParsed == 50);
    assert(parser.totalFrames() == 50);
    assert(parser.crcErrors() == 0);
    std::cout << "  50 帧全部解析通过，CRC 零错误 ✅" << std::endl;

    // ── 测试 3: 帧内容合理性 ──────────────────────
    std::cout << "[TEST] 帧内容合理性..." << std::endl;
    uint8_t buf[256];
    sim.read(buf, sizeof(buf), 100);

    // 验证帧头
    assert(buf[0] == 0xFA);
    assert(buf[1] == 0xFB);

    // 验证命令
    assert(buf[2] == 0x42);

    // 验证数据长度 (10 点 × 2 字节 = 20 = 0x14)
    uint16_t dataLen = static_cast<uint16_t>(buf[3] | (buf[4] << 8));
    assert(dataLen == 20);

    // 验证帧总长度 = 头2 + 命令1 + 长度2 + 数据20 + CRC2 = 27
    size_t frameSize = 2 + 1 + 2 + dataLen + 2;

    // 验证 CRC
    uint16_t expectedCrc = CRadarProtocol::crc16(buf, frameSize - 2);
    uint16_t receivedCrc = static_cast<uint16_t>(
        buf[frameSize - 2] | (buf[frameSize - 1] << 8));
    assert(expectedCrc == receivedCrc);
    std::cout << "  帧头/命令/长度/CRC 全部正确 ✅" << std::endl;

    // ── 测试 4: 存在有效测距点 ────────────────────
    std::cout << "[TEST] 检测模拟目标..." << std::endl;
    bool foundTarget = false;
    for (int i = 0; i < 360; ++i) { // 扫描完整一圈
        sim.read(buf, sizeof(buf), 100);
        parser.feedBytes(buf, static_cast<size_t>(27),
            [&](const ProtocolFrame& frame) {
                // 检查是否有非零测距值
                for (size_t j = 0; j < frame.data.size(); j += 2) {
                    uint16_t range = static_cast<uint16_t>(
                        frame.data[j] | (frame.data[j + 1] << 8));
                    if (range > 0 && range < 30000) {
                        foundTarget = true;
                    }
                }
            });
    }

    assert(foundTarget);
    std::cout << "  检测到有效回波 ✅" << std::endl;

    sim.close();

    std::cout << std::endl << "=== 模拟器测试全部通过 ✅ ===" << std::endl;
    return 0;
}
