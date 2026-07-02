#include "Win32SerialAdaptor.h"

#ifdef _WIN32

#include <tchar.h>

Win32SerialAdaptor::Win32SerialAdaptor() = default;

Win32SerialAdaptor::~Win32SerialAdaptor()
{
    close();
}

bool Win32SerialAdaptor::open(const Config& cfg)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_hCom != INVALID_HANDLE_VALUE) close();

    std::string portPath = "\\\\.\\" + cfg.portName; // "COM3" → "\\.\COM3"

    m_hCom = CreateFileA(
        portPath.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,                    // 独占打开
        nullptr,
        OPEN_EXISTING,
        0,                    // 非重叠 I/O
        nullptr
    );

    if (m_hCom == INVALID_HANDLE_VALUE) {
        m_lastError = "CreateFile failed for " + portPath +
                      " (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    if (!configureDCB(cfg)) { close(); return false; }
    if (!configureTimeouts(1000)) { close(); return false; }

    // RS485 自动方向切换 (RTS_CONTROL_TOGGLE)
    if (cfg.rs485Mode) {
        DCB dcb = {0};
        dcb.DCBlength = sizeof(DCB);
        GetCommState(m_hCom, &dcb);
        dcb.fRtsControl = RTS_CONTROL_TOGGLE;
        SetCommState(m_hCom, &dcb);
    }

    m_lastError.clear();
    return true;
}

bool Win32SerialAdaptor::configureDCB(const Config& cfg)
{
    DCB dcb = {0};
    dcb.DCBlength = sizeof(DCB);

    if (!GetCommState(m_hCom, &dcb)) {
        m_lastError = "GetCommState failed";
        return false;
    }

    dcb.BaudRate = static_cast<DWORD>(cfg.baudRate);
    dcb.ByteSize = cfg.dataBits;
    dcb.fParity  = (cfg.parity != ISerialPort::Parity::None) ? TRUE : FALSE;

    switch (cfg.parity) {
        case ISerialPort::Parity::None:  dcb.Parity = NOPARITY;   break;
        case ISerialPort::Parity::Odd:   dcb.Parity = ODDPARITY;  break;
        case ISerialPort::Parity::Even:  dcb.Parity = EVENPARITY; break;
        case ISerialPort::Parity::Mark:  dcb.Parity = MARKPARITY; break;
        case ISerialPort::Parity::Space: dcb.Parity = SPACEPARITY;break;
    }

    switch (cfg.stopBits) {
        case ISerialPort::StopBits::One:         dcb.StopBits = ONESTOPBIT;    break;
        case ISerialPort::StopBits::OnePointFive:dcb.StopBits = ONE5STOPBITS;  break;
        case ISerialPort::StopBits::Two:         dcb.StopBits = TWOSTOPBITS;   break;
    }

    if (cfg.flowCtrl == ISerialPort::FlowControl::Hardware) {
        dcb.fOutxCtsFlow = TRUE;
        dcb.fRtsControl  = RTS_CONTROL_HANDSHAKE;
    }

    if (!SetCommState(m_hCom, &dcb)) {
        m_lastError = "SetCommState failed";
        return false;
    }

    return true;
}

bool Win32SerialAdaptor::configureTimeouts(int readTimeoutMs)
{
    COMMTIMEOUTS to;
    to.ReadIntervalTimeout        = MAXDWORD; // 字节间不限间隔
    to.ReadTotalTimeoutMultiplier  = 0;
    to.ReadTotalTimeoutConstant   = static_cast<DWORD>(readTimeoutMs);
    to.WriteTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant  = 500;

    if (!SetCommTimeouts(m_hCom, &to)) {
        m_lastError = "SetCommTimeouts failed";
        return false;
    }
    return true;
}

void Win32SerialAdaptor::close()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_hCom != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hCom);
        m_hCom = INVALID_HANDLE_VALUE;
    }
}

int Win32SerialAdaptor::write(const uint8_t* data, size_t len)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_hCom == INVALID_HANDLE_VALUE) {
        m_lastError = "port not open";
        return -1;
    }

    DWORD written = 0;
    if (!WriteFile(m_hCom, data, static_cast<DWORD>(len), &written, nullptr)) {
        m_lastError = "WriteFile failed (error " + std::to_string(GetLastError()) + ")";
        return -1;
    }

    FlushFileBuffers(m_hCom);
    return static_cast<int>(written);
}

int Win32SerialAdaptor::read(uint8_t* buf, size_t maxLen, int timeoutMs)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_hCom == INVALID_HANDLE_VALUE) {
        m_lastError = "port not open";
        return -1;
    }

    // 更新超时
    configureTimeouts(timeoutMs > 0 ? timeoutMs : 1);

    DWORD bytesRead = 0;
    if (!ReadFile(m_hCom, buf, static_cast<DWORD>(maxLen), &bytesRead, nullptr)) {
        DWORD err = GetLastError();
        if (err == ERROR_TIMEOUT) {
            return 0;
        }
        m_lastError = "ReadFile failed (error " + std::to_string(err) + ")";
        return -1;
    }

    return static_cast<int>(bytesRead);
}

void Win32SerialAdaptor::flush()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_hCom != INVALID_HANDLE_VALUE) {
        PurgeComm(m_hCom, PURGE_RXCLEAR | PURGE_TXCLEAR);
    }
}

std::string Win32SerialAdaptor::getLastError() const {
    return m_lastError;
}

#endif // _WIN32
