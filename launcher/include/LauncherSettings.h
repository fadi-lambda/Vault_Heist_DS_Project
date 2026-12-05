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

struct WindowPlacement {
    int x;
    int y;
    int width;
    int height;
    bool valid;
    bool maximized;
    WindowPlacement() : x(0), y(0), width(0), height(0), valid(false), maximized(false) {}
};

static inline WindowPlacement captureWindowPlacement(void* nativeHandle) {
    WindowPlacement wp;
#ifdef _WIN32
    if (nativeHandle != nullptr) {
        HWND hwnd = static_cast<HWND>(nativeHandle);
        RECT rc;
        if (GetWindowRect(hwnd, &rc)) {
            wp.x = static_cast<int>(rc.left);
            wp.y = static_cast<int>(rc.top);
            wp.width = static_cast<int>(rc.right - rc.left);
            wp.height = static_cast<int>(rc.bottom - rc.top);
            wp.valid = (wp.width > 0 && wp.height > 0);
            wp.maximized = (IsZoomed(hwnd) != 0);
        }
    }
#else
    (void)nativeHandle;
#endif
    return wp;
}

static inline void restoreWindowForeground(void* nativeHandle, const WindowPlacement& placement) {
#ifdef _WIN32
    if (nativeHandle != nullptr) {
        HWND hwnd = static_cast<HWND>(nativeHandle);
        if (placement.valid) {
            SetWindowPos(hwnd, HWND_TOP,
                         placement.x, placement.y,
                         placement.width, placement.height,
                         SWP_SHOWWINDOW);
        } else {
            ShowWindow(hwnd, placement.maximized ? SW_SHOWMAXIMIZED : SW_SHOW);
        }
        SetForegroundWindow(hwnd);
    }
#else
    (void)nativeHandle;
    (void)placement;
#endif
}

static inline void restoreWindowForeground(void* nativeHandle, bool maximized) {
    WindowPlacement wp;
    wp.maximized = maximized;
    restoreWindowForeground(nativeHandle, wp);
}

struct ChildProcess {
#ifdef _WIN32
    HANDLE handle;
    DWORD pid;
    ChildProcess() : handle(nullptr), pid(0) {}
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
    child.pid = 0;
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

#ifdef _WIN32
struct FindChildWindowCtx {
    DWORD targetPid;
    HWND found;
};

static inline BOOL CALLBACK findChildTopWindowProc(HWND hwnd, LPARAM lParam) {
    FindChildWindowCtx* ctx = reinterpret_cast<FindChildWindowCtx*>(lParam);
    if (ctx == nullptr) return FALSE;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->targetPid) return TRUE;
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;
    RECT rc;
    if (!GetWindowRect(hwnd, &rc)) return TRUE;
    if ((rc.right - rc.left) < 100 || (rc.bottom - rc.top) < 100) return TRUE;
    ctx->found = hwnd;
    return FALSE;
}
#endif

static inline bool launchSiblingExe(const LauncherPaths& paths,
                                    const char* exeName,
                                    const WindowPlacement& placement,
                                    ChildProcess& outChild,
                                    std::string& outError,
                                    const char* extraArgs = nullptr) {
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
    if (extraArgs != nullptr && extraArgs[0] != '\0') {
        cmdW += L" ";
        for (const char* p = extraArgs; *p != '\0'; ++p) {
            cmdW += static_cast<wchar_t>(static_cast<unsigned char>(*p));
        }
    }
    std::wstring cwdW = workDir.wstring();

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (placement.valid && !placement.maximized) {
        si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE;
        si.dwX = static_cast<DWORD>(placement.x);
        si.dwY = static_cast<DWORD>(placement.y);
        si.dwXSize = static_cast<DWORD>(placement.width);
        si.dwYSize = static_cast<DWORD>(placement.height);
    }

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
    outChild.pid = pi.dwProcessId;
    return true;
#else
    (void)placement;
    outError = "Unsupported platform.";
    return false;
#endif
}

// Non-blocking single poll: if the child's top-level window is visible, snap it
// onto the launcher's saved screen rect and bring it to foreground. Returns true
// once positioned (or if the child already exited).
static inline bool tryPositionChildWindow(ChildProcess& child,
                                          const WindowPlacement& placement,
                                          bool& outExited) {
    outExited = false;
#ifdef _WIN32
    if (child.handle == nullptr) {
        outExited = true;
        return true;
    }
    DWORD waitRes = WaitForSingleObject(child.handle, 0);
    if (waitRes == WAIT_OBJECT_0) {
        closeChildHandle(child);
        outExited = true;
        return true;
    }
    if (!placement.valid || child.pid == 0) return false;

    FindChildWindowCtx ctx;
    ctx.targetPid = child.pid;
    ctx.found = nullptr;
    EnumWindows(findChildTopWindowProc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.found != nullptr) {
        if (placement.maximized) {
            ShowWindow(ctx.found, SW_MAXIMIZE);
        } else {
            SetWindowPos(ctx.found, HWND_TOP,
                         placement.x, placement.y,
                         placement.width, placement.height,
                         SWP_SHOWWINDOW);
        }
        SetForegroundWindow(ctx.found);
        return true;
    }
    return false;
#else
    (void)child;
    (void)placement;
    return false;
#endif
}

static inline void waitForChildExit(ChildProcess& child) {
#ifdef _WIN32
    if (child.handle == nullptr) return;
    WaitForSingleObject(child.handle, INFINITE);
    closeChildHandle(child);
#else
    (void)child;
#endif
}

// Cosmetic "same-screen" launch illusion (NOT true window-sharing or process merging):
// After CreateProcessW spawns the child deliverable .exe, SFML normally centers its new
// window on the desktop. We briefly poll for the child's visible top-level HWND and snap
// it onto the launcher's saved screen rect, then block on the child process handle until
// the child game exits so the launcher can cleanly reappear in its place.
static inline void waitAndPositionChildWindow(ChildProcess& child,
                                              const WindowPlacement& placement) {
#ifdef _WIN32
    if (child.handle == nullptr) return;

    if (placement.valid && child.pid != 0) {
        for (int attempt = 0; attempt < 120; ++attempt) {
            DWORD waitRes = WaitForSingleObject(child.handle, 25);
            if (waitRes == WAIT_OBJECT_0) {
                closeChildHandle(child);
                return;
            }
            bool exited = false;
            if (tryPositionChildWindow(child, placement, exited)) {
                if (exited) return;
                break;
            }
        }
    }

    waitForChildExit(child);
#else
    (void)child;
    (void)placement;
#endif
}

} // namespace VaultLauncher
