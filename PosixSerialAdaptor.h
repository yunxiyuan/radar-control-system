#pragma once

#include "ISerialPort.h"

#ifndef _WIN32
#include <string>
#include <mutex>
#include <termios.h>

/**
 * @brief Linux POSIX 串口适配器 (termios + ioctl TIOCSRS485)
 *
 * VC6 MFC CnComm 类的 Linux 等价实现。
 * 迁移映射:
 *   CreateFile("COM3")  → open("/dev/ttyUSB0")
 *   DCB / SetCommState  → struct termios / tcsetattr
 *   RTS_CONTROL_TOGGLE  → ioctl(TIOCSRS485)
 *   COMMTIMEOUTS        → select() / VMIN+VTIME
 */
class PosixSerialAdaptor final : public ISerialPort {
public:
    PosixSerialAdaptor();
    ~PosixSerialAdaptor() override;

    PosixSerialAdaptor(const PosixSerialAdaptor&) = delete;
    PosixSerialAdaptor& operator=(const PosixSerialAdaptor&) = delete;

    bool open(const Config& cfg) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override { return m_fd >= 0; }

    int  write(const uint8_t* data, size_t len) override;
    int  read(uint8_t* buf, size_t maxLen, int timeoutMs = 1000) override;
    void flush() override;

    [[nodiscard]] std::string getLastError() const override;

    void setTxMode() override;
    void setRxMode() override;

private:
    int         m_fd = -1;
    std::string m_lastError;
    mutable std::mutex m_mutex;
    bool        m_rs485Mode = false;

    void closeNoLock();
    bool configureTermios(const Config& cfg);
    bool configureRs485(const Config& cfg);
    static speed_t baudToSpeed(int baudRate);
};

#endif // !_WIN32
