#pragma once
#include <imgui.h>
#include <string>
#include <vector>
#include <mutex>
#include <cstdio>
#include <cstdarg>

enum class LogLevel { Info, Warning, Error };

struct LogEntry {
    LogLevel    level;
    std::string message;
};

// Singleton log sink — captures printf-style messages from the engine
class LogPanel {
public:
    static LogPanel& instance() {
        static LogPanel s;
        return s;
    }

    void log(LogLevel level, const char* fmt, ...) {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_entries.push_back({ level, std::string(buf) });
        if ((int)m_entries.size() > MAX_ENTRIES)
            m_entries.erase(m_entries.begin());
        m_scrollToBottom = true;
    }

    void draw() {
        ImGui::Begin("Logs");

        // Toolbar
        if (ImGui::Button("Clear")) { std::lock_guard<std::mutex> lk(m_mutex); m_entries.clear(); }
        ImGui::SameLine();
        ImGui::Checkbox("Info",    &m_showInfo);
        ImGui::SameLine();
        ImGui::Checkbox("Warning", &m_showWarning);
        ImGui::SameLine();
        ImGui::Checkbox("Error",   &m_showError);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputTextWithHint("##logsearch", "Filter...", m_filterBuf, sizeof(m_filterBuf));

        ImGui::Separator();

        ImGui::BeginChild("##logscroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& e : m_entries) {
            if (!_shouldShow(e)) continue;
            std::string filter(m_filterBuf);
            if (!filter.empty() && e.message.find(filter) == std::string::npos) continue;

            ImVec4 col = _color(e.level);
            const char* prefix = _prefix(e.level);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            ImGui::TextUnformatted((prefix + e.message).c_str());
            ImGui::PopStyleColor();
        }

        if (m_scrollToBottom) { ImGui::SetScrollHereY(1.0f); m_scrollToBottom = false; }
        ImGui::EndChild();
        ImGui::End();
    }

    // Redirect std::cout/cerr by hooking this — call from main after init
    static void hookStdout();

private:
    static constexpr int MAX_ENTRIES = 1000;

    std::vector<LogEntry> m_entries;
    std::mutex            m_mutex;
    bool                  m_scrollToBottom = false;
    bool                  m_showInfo       = true;
    bool                  m_showWarning    = true;
    bool                  m_showError      = true;
    char                  m_filterBuf[128] = {};

    LogPanel() = default;

    bool _shouldShow(const LogEntry& e) const {
        if (e.level == LogLevel::Info    && !m_showInfo)    return false;
        if (e.level == LogLevel::Warning && !m_showWarning) return false;
        if (e.level == LogLevel::Error   && !m_showError)   return false;
        return true;
    }

    ImVec4 _color(LogLevel l) const {
        switch (l) {
            case LogLevel::Warning: return ImVec4(1.0f, 0.85f, 0.3f, 1.0f);
            case LogLevel::Error:   return ImVec4(1.0f, 0.3f,  0.3f, 1.0f);
            default:                return ImVec4(0.85f,0.85f, 0.85f,1.0f);
        }
    }

    const char* _prefix(LogLevel l) const {
        switch (l) {
            case LogLevel::Warning: return "[WARN]  ";
            case LogLevel::Error:   return "[ERROR] ";
            default:                return "[INFO]  ";
        }
    }
};

// ── Convenience macros ────────────────────────────────────────────────────────
#define LOG_INFO(fmt, ...)  LogPanel::instance().log(LogLevel::Info,    fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  LogPanel::instance().log(LogLevel::Warning, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) LogPanel::instance().log(LogLevel::Error,   fmt, ##__VA_ARGS__)

// ── Stream redirect: capture std::cout and std::cerr into LogPanel ───────────
#include <streambuf>
#include <iostream>
#include <sstream>

class LogStreamBuf : public std::streambuf {
public:
    LogStreamBuf(LogLevel level, std::streambuf* orig)
        : m_level(level), m_orig(orig) {}

protected:
    int overflow(int c) override {
        if (c == '\n') {
            LogPanel::instance().log(m_level, "%s", m_buf.c_str());
            if (m_orig) { m_orig->sputn((m_buf + "\n").c_str(), m_buf.size()+1); }
            m_buf.clear();
        } else {
            m_buf += (char)c;
        }
        return c;
    }

private:
    LogLevel        m_level;
    std::streambuf* m_orig;
    std::string     m_buf;
};

// Call once after ImGui init to redirect cout/cerr into the log panel
inline void redirectLogsToPanel() {
    static LogStreamBuf coutBuf(LogLevel::Info,    std::cout.rdbuf());
    static LogStreamBuf cerrBuf(LogLevel::Error,   std::cerr.rdbuf());
    std::cout.rdbuf(&coutBuf);
    std::cerr.rdbuf(&cerrBuf);
}
