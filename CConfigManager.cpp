#include "CConfigManager.h"
#include <fstream>
#include <algorithm>

CConfigManager::CConfigManager(const std::string& filePath)
    : m_filePath(filePath)
{}

bool CConfigManager::load()
{
    std::ifstream file(m_filePath);
    if (!file.is_open()) return false;

    m_data.clear();
    std::string line, currentSection;

    while (std::getline(file, line)) {
        // 去除注释和首尾空白
        auto commentPos = line.find_first_of(";#");
        if (commentPos != std::string::npos) {
            line = line.substr(0, commentPos);
        }

        // 去除首尾空格
        line.erase(0, line.find_first_not_of(" \t\r"));
        line.erase(line.find_last_not_of(" \t\r") + 1);

        if (line.empty()) continue;

        // [Section]
        if (line.front() == '[' && line.back() == ']') {
            currentSection = line.substr(1, line.size() - 2);
            continue;
        }

        // key=value
        auto eqPos = line.find('=');
        if (eqPos != std::string::npos) {
            std::string key = line.substr(0, eqPos);
            std::string val = line.substr(eqPos + 1);

            // 去除 key/value 尾部空格
            key.erase(key.find_last_not_of(" \t") + 1);
            val.erase(0, val.find_first_not_of(" \t"));

            m_data[currentSection][key] = val;
        }
    }
    return true;
}

bool CConfigManager::save() const
{
    std::ofstream file(m_filePath);
    if (!file.is_open()) return false;

    for (const auto& [section, kv] : m_data) {
        file << "[" << section << "]\n";
        for (const auto& [key, val] : kv) {
            file << key << " = " << val << "\n";
        }
        file << "\n";
    }
    return true;
}

bool CConfigManager::hasSection(const std::string& section) const
{
    return m_data.find(section) != m_data.end();
}

bool CConfigManager::hasKey(const std::string& section, const std::string& key) const
{
    auto it = m_data.find(section);
    if (it == m_data.end()) return false;
    return it->second.find(key) != it->second.end();
}
