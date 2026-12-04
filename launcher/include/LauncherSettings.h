#pragma once

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace VaultLauncher {

static inline int clampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float clampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float minFloat(float a, float b) {
    return (a < b) ? a : b;
}

static inline float maxFloat(float a, float b) {
    return (a > b) ? a : b;
}

struct LauncherPaths {
    std::filesystem::path exeDir;
    std::filesystem::path repoRoot;
    std::filesystem::path settingsFile;
};

static inline LauncherPaths resolvePaths() {
    LauncherPaths p;
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        p.exeDir = std::filesystem::path(buf).parent_path();
    } else {
        p.exeDir = std::filesystem::current_path();
    }
#else
    p.exeDir = std::filesystem::current_path();
#endif

    // Walk up from exeDir (then current_path) to find repo root (CMakeLists.txt + assets/).
    auto findRootFrom = [](std::filesystem::path cur, std::filesystem::path& out) -> bool {
        for (int i = 0; i < 8; ++i) {
            if (std::filesystem::exists(cur / "CMakeLists.txt") &&
                std::filesystem::exists(cur / "assets")) {
                out = cur;
                return true;
            }
            std::filesystem::path parent = cur.parent_path();
            if (parent.empty() || parent == cur) break;
            cur = parent;
        }
        return false;
    };

    if (!findRootFrom(p.exeDir, p.repoRoot)) {
        if (!findRootFrom(std::filesystem::current_path(), p.repoRoot)) {
            p.repoRoot = p.exeDir;
        }
    }

    p.settingsFile = p.repoRoot / "vault_settings.json";
    return p;
}

static inline std::string findAssetPath(const LauncherPaths& paths, const char* relPath) {
    const std::filesystem::path candidates[6] = {
        paths.exeDir / relPath,
        paths.repoRoot / relPath,
        std::filesystem::path(relPath),
        std::filesystem::path("..") / relPath,
        std::filesystem::path("../..") / relPath,
        std::filesystem::path("../../..") / relPath
    };
    for (int i = 0; i < 6; ++i) {
        if (std::filesystem::exists(candidates[i])) {
            return candidates[i].string();
        }
    }
    return std::string(relPath);
}

// Hand-rolled JSON reader for vault_settings.json (reads "volume": 0..100).
static inline int loadVolumeSetting(const std::filesystem::path& settingsFile, int defaultVol = 35) {
    std::ifstream in(settingsFile);
    if (!in.is_open()) return clampInt(defaultVol, 0, 100);

    std::string content;
    std::string line;
    while (std::getline(in, line)) {
        content += line;
        content += '\n';
    }
    in.close();

    std::size_t keyPos = content.find("\"volume\"");
    if (keyPos == std::string::npos) return clampInt(defaultVol, 0, 100);
    std::size_t colonPos = content.find(':', keyPos + 8);
    if (colonPos == std::string::npos) return clampInt(defaultVol, 0, 100);

    std::size_t pos = colonPos + 1;
    while (pos < content.size() && std::isspace(static_cast<unsigned char>(content[pos]))) {
        ++pos;
    }
    if (pos >= content.size()) return clampInt(defaultVol, 0, 100);

    char* endPtr = nullptr;
    double parsed = std::strtod(content.c_str() + pos, &endPtr);
    if (endPtr == content.c_str() + pos) return clampInt(defaultVol, 0, 100);

    int vol = static_cast<int>(parsed + 0.5);
    return clampInt(vol, 0, 100);
}

static inline bool saveVolumeSetting(const std::filesystem::path& settingsFile, int volume) {
    int clamped = clampInt(volume, 0, 100);
    std::ofstream out(settingsFile, std::ios::trunc);
    if (!out.is_open()) return false;
    out << "{\n";
    out << "  \"volume\": " << clamped << "\n";
    out << "}\n";
    out.close();
    return out.good();
}

struct ChildProcess {
#ifdef _WIN32
    HANDLE handle;
    ChildProcess() : handle(nullptr) {}
#else
    int pid;
    ChildProcess() : pid(-1) {}
#endif
};

static inline void closeChildHandle(ChildProcess& child) {
#ifdef _WIN32
    if (child.handle != nullptr) {
        CloseHandle(child.handle);
        child.handle = nullptr;
    }
#else
    child.pid = -1;
#endif
}

static inline bool isChildRunning(ChildProcess& child) {
#ifdef _WIN32
    if (child.handle == nullptr) return false;
    DWORD res = WaitForSingleObject(child.handle, 0);
    if (res == WAIT_TIMEOUT) return true;
    closeChildHandle(child);
    return false;
#else
    return false;
#endif
}

static inline bool launchSiblingExe(const LauncherPaths& paths,
                                    const char* exeName,
                                    ChildProcess& outChild,
                                    std::string& outError) {
    std::filesystem::path exePath = paths.exeDir / exeName;
    if (!std::filesystem::exists(exePath)) {
        outError = std::string("Executable not found: ") + exePath.string();
        return false;
    }

    // Use repoRoot as working directory when it contains assets/, else exeDir.
    std::filesystem::path workDir = std::filesystem::exists(paths.repoRoot / "assets")
                                        ? paths.repoRoot
                                        : paths.exeDir;

#ifdef _WIN32
    std::wstring appW = exePath.wstring();
    std::wstring cmdW = L"\"" + appW + L"\"";
    std::wstring cwdW = workDir.wstring();

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    // CreateProcessW requires a mutable command line buffer.
    wchar_t cmdBuf[1024];
    if (cmdW.size() + 1 >= 1024) {
        outError = "Executable path is too long.";
        return false;
    }
    for (std::size_t i = 0; i < cmdW.size(); ++i) cmdBuf[i] = cmdW[i];
    cmdBuf[cmdW.size()] = L'\0';

    BOOL ok = CreateProcessW(
        appW.c_str(),
        cmdBuf,
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        cwdW.c_str(),
        &si,
        &pi
    );

    if (!ok) {
        DWORD errCode = GetLastError();
        outError = std::string("Failed to launch ") + exeName +
                   " (Win32 error " + std::to_string(static_cast<unsigned long>(errCode)) + ")";
        return false;
    }

    CloseHandle(pi.hThread);
    closeChildHandle(outChild);
    outChild.handle = pi.hProcess;
    return true;
#else
    outError = "Unsupported platform.";
    return false;
#endif
}

} // namespace VaultLauncher
