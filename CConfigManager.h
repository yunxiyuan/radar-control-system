#pragma once

#include <string>
#include <map>
#include <fstream>
#include <sstream>

/**
 * @brief 配置文件管理器（INI 风格，跨平台）
 *
 * 替代 MFC CWinApp::WriteProfileString / GetProfileString
 */
class CConfigManager {
public:
    explicit CConfigManager(const std::string& filePath = "radar_config.ini");

    bool load();
    bool save() const;

    // ── 读写 ───────────────────────────────────

    template<typename T>
    T get(const std::string& section, const std::string& key, T defaultValue) const;

    template<typename T>
    void set(const std::string& section, const std::string& key, T value);

    bool hasSection(const std::string& section) const;
    bool hasKey(const std::string& section, const std::string& key) const;

private:
    std::string m_filePath;
    using SectionMap = std::map<std::string, std::string>;
    std::map<std::string, SectionMap> m_data; // section → {key → value}
};

// ── 模板实现 ──────────────────────────────────────

template<typename T>
T CConfigManager::get(const std::string& section, const std::string& key, T defaultValue) const
{
    auto secIt = m_data.find(section);
    if (secIt == m_data.end()) return defaultValue;

    auto keyIt = secIt->second.find(key);
    if (keyIt == secIt->second.end()) return defaultValue;

    std::istringstream iss(keyIt->second);
    T val;
    if (iss >> val) return val;
    return defaultValue;
}

// 特化 for string
template<>
inline std::string CConfigManager::get<std::string>(
    const std::string& section, const std::string& key, std::string defaultValue) const
{
    auto secIt = m_data.find(section);
    if (secIt == m_data.end()) return defaultValue;
    auto keyIt = secIt->second.find(key);
    if (keyIt == secIt->second.end()) return defaultValue;
    return keyIt->second;
}

template<typename T>
void CConfigManager::set(const std::string& section, const std::string& key, T value)
{
    std::ostringstream oss;
    oss << value;
    m_data[section][key] = oss.str();
}

template<>
inline void CConfigManager::set<std::string>(
    const std::string& section, const std::string& key, std::string value)
{
    m_data[section][key] = std::move(value);
}
