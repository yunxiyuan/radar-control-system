#include "CRadarProtocol.h"

namespace radar {

void CRadarProtocol::reset() noexcept
{
    m_state    = ParseState::WaitHeaderHigh;
    m_cmd      = 0;
    m_dataLen  = 0;
    m_dataIdx  = 0;
    m_buffer.clear();
    m_dataBuffer.clear();
}

int CRadarProtocol::feedBytes(const uint8_t* data, size_t len,
                               const std::function<void(const ProtocolFrame&)>& onFrame)
{
    int framesReady = 0;
    m_totalBytes += len;

    for (size_t i = 0; i < len; ++i) {
        uint8_t byte = data[i];

        switch (m_state) {
        case ParseState::WaitHeaderHigh:
            if (byte == constants::FRAME_HEADER_HIGH) {
                m_buffer.clear();
                m_buffer.push_back(byte);
                m_state = ParseState::WaitHeaderLow;
            }
            break;

        case ParseState::WaitHeaderLow:
            if (byte == constants::FRAME_HEADER_LOW) {
                m_buffer.push_back(byte);
                m_state = ParseState::ReadCommand;
            } else {
                // 无效帧头，退回等待
                m_state = ParseState::WaitHeaderHigh;
                m_buffer.clear();
            }
            break;

        case ParseState::ReadCommand:
            m_cmd = byte;
            m_buffer.push_back(byte);
            m_state = ParseState::ReadLength;
            break;

        case ParseState::ReadLength: {
            // 长度字段占 2 字节（小端）
            m_buffer.push_back(byte);
            if (m_buffer.size() == 5) { // 头2+命令1=3, 长度需要2字节, 总共5字节到达
                uint8_t lo = m_buffer[3];
                uint8_t hi = m_buffer[4];
                m_dataLen = static_cast<uint16_t>(lo | (hi << 8));
                m_dataIdx = 0;
                m_dataBuffer.clear();
                m_dataBuffer.resize(m_dataLen);

                if (m_dataLen == 0) {
                    m_state = ParseState::ReadCRC;
                } else {
                    m_state = ParseState::ReadData;
                }
            }
            break;
        }

        case ParseState::ReadData:
            m_dataBuffer[m_dataIdx++] = byte;
            m_buffer.push_back(byte);
            if (m_dataIdx >= m_dataLen) {
                m_state = ParseState::ReadCRC;
            }
            break;

        case ParseState::ReadCRC: {
            m_buffer.push_back(byte);
            // 帧完整: 头2 + 命令1 + 长度2 + 数据N + CRC2 = 7 + m_dataLen
            constexpr size_t HEADER_BYTES = 2;  // FA FB
            constexpr size_t CMD_BYTES    = 1;
            constexpr size_t LEN_BYTES    = 2;
            constexpr size_t CRC_BYTES    = 2;
            if (m_buffer.size() == HEADER_BYTES + CMD_BYTES + LEN_BYTES + m_dataLen + CRC_BYTES) {
                size_t crcPos = m_buffer.size() - 2;
                uint8_t crcLo = m_buffer[crcPos];
                uint8_t crcHi = m_buffer[crcPos + 1];

                ProtocolFrame frame;
                frame.command     = m_cmd;
                frame.data        = std::move(m_dataBuffer);
                frame.crcReceived = static_cast<uint16_t>(crcLo | (crcHi << 8));

                // 对所有非 CRC 字节计算校验
                frame.crcCalculated = crc16(m_buffer.data(), m_buffer.size() - 2);

                if (!frame.crcValid()) {
                    ++m_crcErrors;
                }

                ++m_totalFrames;
                ++framesReady;

                if (onFrame) {
                    onFrame(frame);
                }

                m_state = ParseState::WaitHeaderHigh;
                m_buffer.clear();
                m_dataBuffer.clear();
            }
            break;
        }

        case ParseState::FrameComplete:
            m_state = ParseState::WaitHeaderHigh;
            break;
        }
    }

    return framesReady;
}

std::vector<ScanPoint> CRadarProtocol::extractPoints(const ProtocolFrame& frame,
                                                      float startAngle,
                                                      float angleStep)
{
    std::vector<ScanPoint> points;

    if (frame.data.size() < 2) return points;

    // 雷达数据编码: 每 2 字节一个测距点 (uint16_t, 小端)
    size_t pointCount = frame.data.size() / 2;
    points.reserve(pointCount);

    for (size_t i = 0; i < pointCount; ++i) {
        uint16_t lo = frame.data[i * 2];
        uint16_t hi = frame.data[i * 2 + 1];
        uint16_t range = static_cast<uint16_t>(lo | (hi << 8));

        // 过滤无效点（0=无回波, >30000=溢出）
        if (range == 0 || range > 30000) continue;

        ScanPoint pt;
        pt.index   = static_cast<uint16_t>(i);
        pt.range   = range;
        pt.azimuth = startAngle + static_cast<float>(i) * angleStep;
        points.push_back(pt);
    }

    // 极坐标 → 直角坐标
    polarToCartesian(points.data(), points.size());

    return points;
}

void CRadarProtocol::polarToCartesian(ScanPoint* points, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        auto [x, y] = polarToCartesian(static_cast<float>(points[i].range), points[i].azimuth);
        points[i].x = x;
        points[i].y = y;
    }
}

} // namespace radar
