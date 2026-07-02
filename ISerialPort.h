#pragma once

#include <cstdint>
#include <cstddef>
#include <string>

/**
 * @brief 串口抽象接口（依赖倒置原则）
 *
 * 业务逻辑只依赖此接口，不依赖具体平台。
 * Windows: Win32SerialAdaptor (CreateFile/SetCommState)
 * Linux:   PosixSerialAdaptor (termios + TIOCSRS485)
 * IEC标准: ModbusAdaptor      (libmodbus, IEC 61158)
 */
class ISerialPort {
public:
    enum class Parity : uint8_t { None = 0, Odd = 1, Even = 2, Mark = 3, Space = 4 };
    enum class StopBits : uint8_t { One = 0, OnePointFive = 1, Two = 2 };
    enum class FlowControl : uint8_t { None = 0, Hardware = 1, Software = 2 };

    struct Config {
        std::string  portName;
        int          baudRate      = 115200;
        uint8_t      dataBits      = 8;
        Parity       parity        = Parity::None;
        StopBits     stopBits      = StopBits::One;
        FlowControl  flowCtrl      = FlowControl::None;
        bool         rs485Mode     = false;     // Linux: 启用 TIOCSRS485
        int          rs485DelayRtsUs = 0;       // RTS 发送后延时(微秒)
    };

    virtual ~ISerialPort() = default;

    virtual bool open(const Config& cfg) = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual bool isOpen() const = 0;

    virtual int  write(const uint8_t* data, size_t len) = 0;
    virtual int  read(uint8_t* buf, size_t maxLen, int timeoutMs = 1000) = 0;
    virtual void flush() = 0;

    [[nodiscard]] virtual std::string getLastError() const = 0;

    virtual void setTxMode() = 0;   // RS485 发送模式
    virtual void setRxMode() = 0;   // RS485 接收模式
};
