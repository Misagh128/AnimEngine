#pragma once
#include <string>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <unistd.h>
  #include <limits.h>
#endif

// ─── getExeDir ────────────────────────────────────────────────────────────────
// Returns the directory containing the running exe, with trailing slash.
// Use this to locate shaders/, assets/, imgui.ini at runtime — regardless
// of what working directory the process was launched from.

inline std::string getExeDir() {
#ifdef _WIN32
    char buf[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string path(buf);
    auto pos = path.find_last_of("\\/");
    return (pos != std::string::npos) ? path.substr(0, pos + 1) : "./";
#else
    char buf[PATH_MAX] = {};
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len == -1) return "./";
    std::string path(buf, static_cast<size_t>(len));
    auto pos = path.find_last_of('/');
    return (pos != std::string::npos) ? path.substr(0, pos + 1) : "./";
#endif
}
