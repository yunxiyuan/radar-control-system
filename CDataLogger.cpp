#include "CDataLogger.h"
#include <fstream>
#include <cstring>

namespace radar {

CDataLogger::CDataLogger(const std::string& filePath)
    : m_filePath(filePath)
{}

CDataLogger::~CDataLogger()
{
    if (m_writer.is_open()) {
        m_writer.close();
    }
}

void CDataLogger::newSession()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_writer.is_open()) m_writer.close();

    m_writer.open(m_filePath, std::ios::binary | std::ios::app);
    m_count = 0;
}

bool CDataLogger::append(const RadarFrame& frame)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_writer.is_open()) return false;

    return writeFrame(m_writer, frame);
}

bool CDataLogger::writeFrame(std::ofstream& out, const RadarFrame& frame)
{
    // 二进制格式: [sequence:4] [timestamp:8] [pointCount:4] [points...]
    uint32_t seq  = frame.sequence;
    uint64_t ts   = frame.timestamp;
    uint32_t count = static_cast<uint32_t>(frame.points.size());

    out.write(reinterpret_cast<const char*>(&seq), sizeof(seq));
    out.write(reinterpret_cast<const char*>(&ts), sizeof(ts));
    out.write(reinterpret_cast<const char*>(&count), sizeof(count));

    for (const auto& pt : frame.points) {
        out.write(reinterpret_cast<const char*>(&pt.index), sizeof(pt.index));
        out.write(reinterpret_cast<const char*>(&pt.range), sizeof(pt.range));
        out.write(reinterpret_cast<const char*>(&pt.azimuth), sizeof(pt.azimuth));
        out.write(reinterpret_cast<const char*>(&pt.x), sizeof(pt.x));
        out.write(reinterpret_cast<const char*>(&pt.y), sizeof(pt.y));
    }

    out.flush();
    if (!out.good()) return false;
    ++m_count;
    return true;
}

std::vector<RadarFrame> CDataLogger::loadAll() const
{
    std::vector<RadarFrame> frames;
    std::ifstream in(m_filePath, std::ios::binary);
    if (!in.is_open()) return frames;

    while (in.good()) {
        RadarFrame frame;
        uint32_t seq = 0, count = 0;
        uint64_t ts = 0;

        in.read(reinterpret_cast<char*>(&seq), sizeof(seq));
        in.read(reinterpret_cast<char*>(&ts), sizeof(ts));
        in.read(reinterpret_cast<char*>(&count), sizeof(count));

        if (!in.good()) break;

        frame.sequence  = seq;
        frame.timestamp = ts;
        frame.points.reserve(count);

        for (uint32_t i = 0; i < count; ++i) {
            ScanPoint pt;
            in.read(reinterpret_cast<char*>(&pt.index), sizeof(pt.index));
            in.read(reinterpret_cast<char*>(&pt.range), sizeof(pt.range));
            in.read(reinterpret_cast<char*>(&pt.azimuth), sizeof(pt.azimuth));
            in.read(reinterpret_cast<char*>(&pt.x), sizeof(pt.x));
            in.read(reinterpret_cast<char*>(&pt.y), sizeof(pt.y));

            if (!in.good()) break;
            frame.points.push_back(pt);
        }
        frames.push_back(std::move(frame));
    }

    return frames;
}

} // namespace radar
