#include "PosixSerialAdaptor.h"

#ifndef _WIN32

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <cstring>
#include <cerrno>

// Linux 3.2+ 支持 RS485 模式
#ifndef TIOCSRS485
#define TIOCSRS485 0x542F
#endif

#ifdef __linux__
#include <linux/serial.h>
#endif

PosixSerialAdaptor::PosixSerialAdaptor() = default;

PosixSerialAdaptor::~PosixSerialAdaptor()
{
    close();
}

// ── 波特率转换 ────────────────────────────────────

speed_t PosixSerialAdaptor::baudToSpeed(int baudRate)
{
    switch (baudRate) {
        case 4800:    return B4800;
        case 9600:    return B9600;
        case 19200:   return B19200;
        case 38400:   return B38400;
        case 57600:   return B57600;
        case 115200:  return B115200;
        case 230400:  return B230400;
        case 460800:  return B460800;
        case 921600:  return B921600;
        default:      return B115200;
    }
}

// ── 打开串口 ──────────────────────────────────────

bool PosixSerialAdaptor::open(const Config& cfg)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_fd >= 0) {
        closeNoLock();
    }

    // O_NOCTTY: 不将终端设为此进程的控制终端
    // O_SYNC:   同步写入（RS485 需要）
    int flags = O_RDWR | O_NOCTTY;
    m_fd = ::open(cfg.portName.c_str(), flags);

    if (m_fd < 0) {
        m_lastError = std::string("open('") + cfg.portName + "') failed: " + strerror(errno);
        return false;
    }

    if (!configureTermios(cfg)) {
        close();
        return false;
    }

    if (cfg.rs485Mode) {
        if (!configureRs485(cfg)) {
            // RS485 配置失败不致命，降级为普通串口模式
            m_rs485Mode = false;
        } else {
            m_rs485Mode = true;
        }
    }

    m_lastError.clear();
    return true;
}

// ── 配置 termios ──────────────────────────────────

bool PosixSerialAdaptor::configureTermios(const Config& cfg)
{
    struct termios tio;
    if (tcgetattr(m_fd, &tio) != 0) {
        m_lastError = std::string("tcgetattr failed: ") + strerror(errno);
        return false;
    }

    // 原始模式: 无行缓冲、无回显、无信号处理
    cfmakeraw(&tio);

    // 波特率
    speed_t speed = baudToSpeed(cfg.baudRate);
    cfsetispeed(&tio, speed);
    cfsetospeed(&tio, speed);

    // 数据位
    tio.c_cflag &= ~CSIZE;
    switch (cfg.dataBits) {
        case 5: tio.c_cflag |= CS5; break;
        case 6: tio.c_cflag |= CS6; break;
        case 7: tio.c_cflag |= CS7; break;
        case 8: default: tio.c_cflag |= CS8; break;
    }

    // 校验位
    switch (cfg.parity) {
        case ISerialPort::Parity::None:
            tio.c_cflag &= ~PARENB;
            break;
        case ISerialPort::Parity::Odd:
            tio.c_cflag |= PARENB;
            tio.c_cflag |= PARODD;
            break;
        case ISerialPort::Parity::Even:
            tio.c_cflag |= PARENB;
            tio.c_cflag &= ~PARODD;
            break;
        default:
            tio.c_cflag &= ~PARENB;
            break;
    }

    // 停止位
    if (cfg.stopBits == ISerialPort::StopBits::Two) {
        tio.c_cflag |= CSTOPB;
    } else {
        tio.c_cflag &= ~CSTOPB;
    }

    // 硬件流控
    if (cfg.flowCtrl == ISerialPort::FlowControl::Hardware) {
        tio.c_cflag |= CRTSCTS;
    } else {
        tio.c_cflag &= ~CRTSCTS;
    }

    // 启用接收
    tio.c_cflag |= CREAD | CLOCAL;

    // 超时: VMIN=0, VTIME=1 (0.1s 粒度的字节间超时)
    tio.c_cc[VMIN]  = 0;
    tio.c_cc[VTIME] = 1;

    if (tcsetattr(m_fd, TCSANOW, &tio) != 0) {
        m_lastError = std::string("tcsetattr failed: ") + strerror(errno);
        return false;
    }

    return true;
}

// ── RS485 配置 ────────────────────────────────────

bool PosixSerialAdaptor::configureRs485(const Config& cfg)
{
#ifdef __linux__
    struct serial_rs485 rs485conf;
    memset(&rs485conf, 0, sizeof(rs485conf));

    rs485conf.flags = SER_RS485_ENABLED;

    // RTS 自动切换: 发送时 RTS=高, 发送完成后延时, 然后 RTS=低
    if (cfg.rs485DelayRtsUs > 0) {
        rs485conf.flags |= SER_RS485_RTS_ON_SEND;
        rs485conf.delay_rts_after_send = cfg.rs485DelayRtsUs;
    } else {
        rs485conf.flags |= SER_RS485_RTS_AFTER_SEND;
    }

    if (ioctl(m_fd, TIOCSRS485, &rs485conf) < 0) {
        m_lastError = std::string("ioctl(TIOCSRS485) failed: ") + strerror(errno);
        return false;
    }
    return true;
#else
    (void)cfg;
    m_lastError = "RS485 ioctl not supported on this platform";
    return false;
#endif
}

void PosixSerialAdaptor::closeNoLock()
{
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
}

// ── 关闭 ──────────────────────────────────────────

void PosixSerialAdaptor::close()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    closeNoLock();
}

// ── 发送 ──────────────────────────────────────────

int PosixSerialAdaptor::write(const uint8_t* data, size_t len)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_fd < 0) {
        m_lastError = "port not open";
        return -1;
    }

    ssize_t n = ::write(m_fd, data, len);
    if (n < 0) {
        m_lastError = std::string("write failed: ") + strerror(errno);
        return -1;
    }

    // 等待输出缓冲区排空（RS485 半双工必须）
    if (m_rs485Mode) {
        tcdrain(m_fd);
    }

    return static_cast<int>(n);
}

// ── 接收（select + read） ─────────────────────────

int PosixSerialAdaptor::read(uint8_t* buf, size_t maxLen, int timeoutMs)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_fd < 0) {
        m_lastError = "port not open";
        return -1;
    }

    if (timeoutMs >= 0) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(m_fd, &readfds);

        struct timeval tv;
        tv.tv_sec  = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;

        int ret = ::select(m_fd + 1, &readfds, nullptr, nullptr, &tv);
        if (ret < 0) {
            m_lastError = std::string("select failed: ") + strerror(errno);
            return -1;
        }
        if (ret == 0) {
            return 0; // 超时无数据
        }
    }

    ssize_t n = ::read(m_fd, buf, maxLen);
    if (n < 0) {
        m_lastError = std::string("read failed: ") + strerror(errno);
        return -1;
    }

    return static_cast<int>(n);
}

void PosixSerialAdaptor::flush()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_fd >= 0) {
        tcflush(m_fd, TCIOFLUSH);
    }
}

std::string PosixSerialAdaptor::getLastError() const {
    return m_lastError;
}

// ── RS485 方向控制 ────────────────────────────────

void PosixSerialAdaptor::setTxMode()
{
    // 内核 TIOCSRS485 自动切换，无需手动操作
}

void PosixSerialAdaptor::setRxMode()
{
    // 内核 TIOCSRS485 自动切换，无需手动操作
}

#endif // !_WIN32
