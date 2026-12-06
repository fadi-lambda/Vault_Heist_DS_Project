#pragma once

#include <string>

namespace EscapeNetwork {

struct EscapeSaveData {
    static const int NUM_MISSIONS = 10;

    bool completed[NUM_MISSIONS];
    int stars[NUM_MISSIONS];

    EscapeSaveData() {
        for (int i = 0; i < NUM_MISSIONS; ++i) {
            completed[i] = false;
            stars[i] = 0;
        }
    }
};

/**
 * @brief Plain-text campaign progress persistence for Deliverable 2 (Escape Network).
 *
 * Writes to a separate save file (escape_network_save.dat) without touching
 * Deliverable 1's savegame.dat. Persists completion status and star count
 * (0..3) for all 10 campaign missions.
 */
class SaveManager {
public:
    static bool saveToFile(const std::string& filePath, const EscapeSaveData& data);
    static bool loadFromFile(const std::string& filePath, EscapeSaveData& outData);
};

} // namespace EscapeNetwork
