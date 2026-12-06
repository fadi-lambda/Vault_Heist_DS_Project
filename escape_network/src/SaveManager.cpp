#include "SaveManager.h"
#include <fstream>
#include <sstream>

namespace EscapeNetwork {

namespace {
static inline int clampStars(int s) {
    if (s < 0) return 0;
    if (s > 3) return 3;
    return s;
}
} // namespace

bool SaveManager::saveToFile(const std::string& filePath, const EscapeSaveData& data) {
    std::ofstream ofs(filePath, std::ios::trunc);
    if (!ofs.is_open()) return false;

    ofs << "ESCAPE_NETWORK_SAVE_V1\n";

    ofs << "COMPLETED";
    for (int i = 0; i < EscapeSaveData::NUM_MISSIONS; ++i) {
        ofs << " " << (data.completed[i] ? 1 : 0);
    }
    ofs << "\n";

    ofs << "STARS";
    for (int i = 0; i < EscapeSaveData::NUM_MISSIONS; ++i) {
        ofs << " " << clampStars(data.stars[i]);
    }
    ofs << "\n";

    ofs.flush();
    return ofs.good();
}

bool SaveManager::loadFromFile(const std::string& filePath, EscapeSaveData& outData) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) return false;

    std::string header;
    if (!std::getline(ifs, header)) return false;
    if (!header.empty() && header.back() == '\r') header.pop_back();
    if (header != "ESCAPE_NETWORK_SAVE_V1") return false;

    EscapeSaveData parsed;
    bool gotCompleted = false;
    bool gotStars = false;

    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string tag;
        iss >> tag;

        if (tag == "COMPLETED") {
            for (int i = 0; i < EscapeSaveData::NUM_MISSIONS; ++i) {
                int v = 0;
                if (iss >> v) parsed.completed[i] = (v != 0);
            }
            gotCompleted = true;
        } else if (tag == "STARS") {
            for (int i = 0; i < EscapeSaveData::NUM_MISSIONS; ++i) {
                int s = 0;
                if (iss >> s) parsed.stars[i] = clampStars(s);
            }
            gotStars = true;
        }
    }

    if (!gotCompleted && !gotStars) return false;
    outData = parsed;
    return true;
}

} // namespace EscapeNetwork
