#pragma once

#include "FrameTypes.h"
#include <string>
#include <fstream>
#include <mutex>
#include <vector>

namespace radar {

/**
 * @brief 数据记录与回放
 *
 * VC6 映射: 替代 MFC 中 CFile / CArchive 的文件读写逻辑。
 */
class CDataLogger {
public:
    explicit CDataLogger(const std::string& filePath = "radar_data.bin");
    ~CDataLogger();

    // ── 记录 ───────────────────────────────────

    /** @brief 追加一帧数据到文件 */
    bool append(const RadarFrame& frame);

    // ── 回放 ───────────────────────────────────

    /** @brief 加载所有帧 */
    std::vector<RadarFrame> loadAll() const;

    /** @brief 帧数 */
    size_t frameCount() const { return m_count; }

    /** @brief 开启新记录会话 */
    void newSession();

private:
    std::string   m_filePath;
    std::ofstream m_writer;
    size_t        m_count = 0;
    mutable std::mutex m_mutex;

    bool writeFrame(std::ofstream& out, const RadarFrame& frame);
};

} // namespace radar
