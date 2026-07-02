#include "ModbusAdaptor.h"

#ifdef HAS_LIBMODBUS
#include <modbus/modbus.h>
#endif

#include <cstring>
#include <cerrno>

ModbusAdaptor::ModbusAdaptor() = default;

ModbusAdaptor::~ModbusAdaptor()
{
    close();
}

bool ModbusAdaptor::open(const Config& cfg)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_ctx) close();

    // 创建 Modbus RTU 上下文
    m_ctx = modbus_new_rtu(cfg.portName.c_str(), cfg.baudRate,
                           static_cast<char>(cfg.parity == ISerialPort::Parity::None ? 'N' :
                                             cfg.parity == ISerialPort::Parity::Odd  ? 'O' :
                                             cfg.parity == ISerialPort::Parity::Even ? 'E' : 'N'),
                           cfg.dataBits,
                           cfg.stopBits == ISerialPort::StopBits::One ? 1 : 2);

    if (!m_ctx) {
        m_lastError = "modbus_new_rtu failed: " + std::string(modbus_strerror(errno));
        return false;
    }

    // 设置 RS485 模式
    if (cfg.rs485Mode) {
        modbus_rtu_set_serial_mode(m_ctx, MODBUS_RTU_RS485);
    }

    // 设置响应超时
    modbus_set_response_timeout(m_ctx, 1, 0); // 1 秒

    // 连接
    if (modbus_connect(m_ctx) != 0) {
        m_lastError = "modbus_connect failed: " + std::string(modbus_strerror(errno));
        modbus_free(m_ctx);
        m_ctx = nullptr;
        return false;
    }

    m_openFlag = true;
    m_lastError.clear();
    return true;
#else
    (void)cfg;
    m_lastError = "libmodbus not available (compile with -DHAS_LIBMODBUS)";
    return false;
#endif
}

void ModbusAdaptor::close()
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_ctx) {
        modbus_close(m_ctx);
        modbus_free(m_ctx);
        m_ctx = nullptr;
    }
    m_openFlag = false;
#endif
}

int ModbusAdaptor::write(const uint8_t* data, size_t len)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) { m_lastError = "not open"; return -1; }

    // libmodbus 发送原始数据（绕过 Modbus 协议封装）
    int ret = modbus_send_raw(m_ctx, data, static_cast<int>(len));
    if (ret < 0) {
        m_lastError = std::string("modbus_send_raw failed: ") + modbus_strerror(errno);
    }
    return ret;
#else
    (void)data; (void)len;
    return -1;
#endif
}

int ModbusAdaptor::read(uint8_t* buf, size_t maxLen, int timeoutMs)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) { m_lastError = "not open"; return -1; }

    // 安全断言: libmodbus 内部缓冲区为 MODBUS_RTU_MAX_ADU_LENGTH (256)
    if (maxLen < 256) {
        m_lastError = "buffer too small for Modbus RTU frame (need >= 256)";
        return -1;
    }

    modbus_set_response_timeout(m_ctx, timeoutMs / 1000,
                                (timeoutMs % 1000) * 1000);

    // modbus_receive 接收 Modbus 响应帧，自动 CRC 校验
    int ret = modbus_receive(m_ctx, buf);
    if (ret < 0) {
        m_lastError = std::string("modbus_receive failed: ") + modbus_strerror(errno);
    }
    return ret;
#else
    (void)buf; (void)maxLen; (void)timeoutMs;
    return -1;
#endif
}

void ModbusAdaptor::flush()
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_ctx) modbus_flush(m_ctx);
#endif
}

std::string ModbusAdaptor::getLastError() const {
    return m_lastError;
}

void ModbusAdaptor::setSlave(int slaveId)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_ctx) modbus_set_slave(m_ctx, slaveId);
#else
    (void)slaveId;
#endif
}

int ModbusAdaptor::readHoldingRegisters(int slaveId, int addr, int nb, uint16_t* dest)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) return -1;
    modbus_set_slave(m_ctx, slaveId);
    return modbus_read_registers(m_ctx, addr, nb, dest);
#else
    (void)slaveId; (void)addr; (void)nb; (void)dest;
    return -1;
#endif
}

int ModbusAdaptor::readInputRegisters(int slaveId, int addr, int nb, uint16_t* dest)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) return -1;
    modbus_set_slave(m_ctx, slaveId);
    return modbus_read_input_registers(m_ctx, addr, nb, dest);
#else
    (void)slaveId; (void)addr; (void)nb; (void)dest;
    return -1;
#endif
}

int ModbusAdaptor::writeSingleRegister(int slaveId, int addr, uint16_t value)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) return -1;
    modbus_set_slave(m_ctx, slaveId);
    return modbus_write_register(m_ctx, addr, value);
#else
    (void)slaveId; (void)addr; (void)value;
    return -1;
#endif
}

int ModbusAdaptor::writeMultipleRegisters(int slaveId, int addr, int nb, const uint16_t* src)
{
#ifdef HAS_LIBMODBUS
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_ctx) return -1;
    modbus_set_slave(m_ctx, slaveId);
    return modbus_write_registers(m_ctx, addr, nb, src);
#else
    (void)slaveId; (void)addr; (void)nb; (void)src;
    return -1;
#endif
}
