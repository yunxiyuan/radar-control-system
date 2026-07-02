#pragma once

#include "ISerialPort.h"
#include <string>
#include <mutex>

struct modbus_t;

/**
 * @brief Modbus RTU 适配器（libmodbus, IEC 61158）
 *
 * 用工业标准 Modbus RTU 协议替代手动串口字节流。
 * VC6 MFC 中手动拼接 Modbus 帧 + 手动 CRC → 此处全部由 libmodbus 处理。
 *
 * IEC 61158 映射: Modbus RTU 是 IEC 61158 第5部分子集
 */
class ModbusAdaptor final : public ISerialPort {
public:
    ModbusAdaptor();
    ~ModbusAdaptor() override;

    ModbusAdaptor(const ModbusAdaptor&) = delete;
    ModbusAdaptor& operator=(const ModbusAdaptor&) = delete;

    bool open(const Config& cfg) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override { return m_ctx != nullptr; }

    int  write(const uint8_t* data, size_t len) override;
    int  read(uint8_t* buf, size_t maxLen, int timeoutMs = 1000) override;
    void flush() override;

    [[nodiscard]] std::string getLastError() const override;

    void setTxMode() override { /* libmodbus 自动管理 */ }
    void setRxMode() override { /* libmodbus 自动管理 */ }

    // ── Modbus 高层操作 ───────────────────────

    void setSlave(int slaveId);

    int readHoldingRegisters(int slaveId, int addr, int nb, uint16_t* dest);
    int readInputRegisters(int slaveId, int addr, int nb, uint16_t* dest);
    int writeSingleRegister(int slaveId, int addr, uint16_t value);
    int writeMultipleRegisters(int slaveId, int addr, int nb, const uint16_t* src);

private:
    modbus_t*   m_ctx = nullptr;
    std::string m_lastError;
    mutable std::mutex m_mutex;
    bool        m_openFlag = false;
};
