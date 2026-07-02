#pragma once

#include "ISerialPort.h"

#ifdef _WIN32
#include <windows.h>
#include <string>
#include <mutex>

/**
 * @brief Windows 原生串口适配器（Win32 API）
 *
 * VC6 MFC CnComm 类的现代等价实现。
 * 迁移映射:
 *   CnComm::Open()      → open()
 *   CnComm::WriteComm()  → write()
 *   CnComm::ReadComm()   → read()
 */
class Win32SerialAdaptor final : public ISerialPort {
public:
    Win32SerialAdaptor();
    ~Win32SerialAdaptor() override;

    Win32SerialAdaptor(const Win32SerialAdaptor&) = delete;
    Win32SerialAdaptor& operator=(const Win32SerialAdaptor&) = delete;

    bool open(const Config& cfg) override;
    void close() override;
    [[nodiscard]] bool isOpen() const override {
        return m_hCom != INVALID_HANDLE_VALUE;
    }

    int  write(const uint8_t* data, size_t len) override;
    int  read(uint8_t* buf, size_t maxLen, int timeoutMs = 1000) override;
    void flush() override;

    [[nodiscard]] std::string getLastError() const override;

    void setTxMode() override { /* RTS_CONTROL_TOGGLE 自动 */ }
    void setRxMode() override { /* RTS_CONTROL_TOGGLE 自动 */ }

private:
    HANDLE      m_hCom = INVALID_HANDLE_VALUE;
    std::string m_lastError;
    mutable std::mutex m_mutex;

    bool configureDCB(const Config& cfg);
    bool configureTimeouts(int readTimeoutMs);
};

#endif // _WIN32
