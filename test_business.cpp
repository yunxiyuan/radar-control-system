#include <cassert>
#include <iostream>
#include "CDataProcessor.h"
#include "CConfigManager.h"
#include "CAlarmEngine.h"
#include "CDataLogger.h"

#ifdef _WIN32
#include "Win32SerialAdaptor.h"
#else
#include "PosixSerialAdaptor.h"
#endif

using namespace radar;

// ── 测试配置管理器 ───────────────────────────────

static void testConfigManager()
{
    std::cout << "[TEST] ConfigManager..." << std::endl;

    CConfigManager cfg("test_config.ini");

    cfg.set<int>("Serial", "BaudRate", 115200);
    cfg.set<std::string>("Serial", "Port", "/dev/ttyUSB0");
    cfg.set<std::string>("Radar", "Mode", "SCAN");

    cfg.save();

    CConfigManager cfg2("test_config.ini");
    cfg2.load();

    assert(cfg2.get<int>("Serial", "BaudRate", 0) == 115200);
    assert(cfg2.get<std::string>("Serial", "Port", "") == "/dev/ttyUSB0");
    assert(cfg2.get<std::string>("Radar", "Mode", "") == "SCAN");

    // 默认值
    assert(cfg2.get<int>("Nonexistent", "Key", 42) == 42);

    // 清理
    std::remove("test_config.ini");
    std::cout << "  Config read/write ✅" << std::endl;
}

// ── 测试告警引擎 ─────────────────────────────────

static void testAlarmEngine()
{
    std::cout << "[TEST] AlarmEngine..." << std::endl;

    CAlarmEngine engine;
    int handlerCalls = 0;

    engine.setHandler([&](const CAlarmEngine::AlarmRecord& rec) {
        handlerCalls++;
        std::cout << "  Alarm: code=" << rec.code
                  << " sev=" << static_cast<int>(rec.severity)
                  << " msg=" << rec.message << std::endl;
    });

    engine.warn(1, "Test warning");
    engine.critical(2, "Test critical");
    engine.info(3, "Test info");

    assert(handlerCalls == 3);
    assert(engine.activeCount() == 3);

    engine.acknowledgeAll();
    assert(engine.activeCount() == 0);
    std::cout << "  Alarms triggered and acknowledged ✅" << std::endl;
}

// ── 测试数据日志 ─────────────────────────────────

static void testDataLogger()
{
    std::cout << "[TEST] DataLogger..." << std::endl;

    CDataLogger logger("test_radar.bin");
    logger.newSession();

    RadarFrame f1;
    f1.sequence = 1;
    f1.timestamp = 1000;
    f1.points = {
        {0, 100, 0.0f, 100.0f, 0.0f},
        {1, 200, 1.0f, 199.9f, 3.5f}
    };

    assert(logger.append(f1));

    RadarFrame f2;
    f2.sequence = 2;
    f2.timestamp = 1050;
    f2.points = {{0, 150, 0.0f, 150.0f, 0.0f}};
    assert(logger.append(f2));

    // 加载
    auto frames = logger.loadAll();
    assert(frames.size() == 2);
    assert(frames[0].sequence == 1);
    assert(frames[0].points.size() == 2);
    assert(frames[1].sequence == 2);
    assert(frames[1].points[0].range == 150);

    std::remove("test_radar.bin");
    std::cout << "  Data logged and reloaded ✅" << std::endl;
}

// ── 测试数据处理 ─────────────────────────────────

static void testDataProcessorConfig()
{
    std::cout << "[TEST] DataProcessor..." << std::endl;

    // 不连接真实串口，只测试对象构造
#ifdef _WIN32
    auto mockSerial = std::make_unique<Win32SerialAdaptor>();
#else
    auto mockSerial = std::make_unique<PosixSerialAdaptor>();
#endif
    CDataProcessor processor(std::move(mockSerial));

    assert(!processor.isRunning());

    // 尝试打开一个不存在的端口（预期失败）
    ISerialPort::Config cfg;
    cfg.portName = "/dev/nonexistent_port_test_12345";
    bool opened = processor.start(cfg);
    // 预期失败，但不应崩溃
    if (opened) {
        processor.stop();
        std::cout << "  (unexpectedly connected to test port) ⚠️" << std::endl;
    } else {
        std::cout << "  Port open correctly rejected (port doesn't exist) ✅" << std::endl;
    }
}

// ── Main ─────────────────────────────────────────

int main()
{
    std::cout << "=== 业务逻辑测试套件 ===" << std::endl << std::endl;

    testConfigManager();
    testAlarmEngine();
    testDataLogger();
    testDataProcessorConfig();

    std::cout << std::endl << "=== 所有测试通过 ✅ ===" << std::endl;
    return 0;
}
