#pragma once

#include "ISerialPort.h"
#include <vector>
#include <random>

/**
 * @brief 雷达数据模拟器（无需硬件，演示用）
 *
 * 实现 ISerialPort 接口，在 read() 中动态生成符合协议格式的
 * 模拟雷达扫描帧。包含 5 个固定目标 + 随机背景噪声。
 */
class SimulatedSerialAdaptor final : public ISerialPort {
public:
    SimulatedSerialAdaptor();
    ~SimulatedSerialAdaptor() override = default;

    bool open(const Config& cfg) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override;

    int  write(const uint8_t* data, size_t len) override;
    int  read(uint8_t* buf, size_t maxLen, int timeoutMs = 1000) override;
    void flush() override;

    [[nodiscard]] std::string getLastError() const override;

    void setTxMode() override;
    void setRxMode() override;

private:
    struct SimTarget {
        double azimuth;   // 方位角 (度)
        uint16_t range;   // 距离 (mm)
        uint16_t strength; // 回波强度
    };

    bool m_open = false;
    double m_angle = 0.0;          // 当前扫描角度 (0-360)
    uint32_t m_frameCount = 0;
    std::vector<SimTarget> m_targets;
    std::mt19937 m_rng;
};
