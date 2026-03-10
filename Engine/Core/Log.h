#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <mutex>

namespace Engine {

enum class LogLevel { Debug, Info, Warn, Error };

struct LogEntry {
    LogLevel    level;
    std::string message;
};

/// Global log buffer for the console panel
class LogBuffer {
public:
    static LogBuffer& instance() {
        static LogBuffer s_instance;
        return s_instance;
    }

    void push(LogLevel level, const std::string& msg) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_entries.push_back({level, msg});
    }

    const std::vector<LogEntry>& getEntries() const { return m_entries; }
    void clear() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_entries.clear();
    }

private:
    std::vector<LogEntry> m_entries;
    std::mutex m_mutex;
};

} // namespace Engine

#define _LOG_TO_BUFFER(lvl, msg) do {                              \
        std::ostringstream _oss; _oss << msg;                      \
        ::Engine::LogBuffer::instance().push(lvl, _oss.str());     \
    } while(0)

#define LOG_INFO(msg)  do { std::cout << "[INFO]  " << msg << std::endl; \
    _LOG_TO_BUFFER(::Engine::LogLevel::Info, msg); } while(0)

#define LOG_WARN(msg)  do { std::cout << "[WARN]  " << msg << std::endl; \
    _LOG_TO_BUFFER(::Engine::LogLevel::Warn, msg); } while(0)

#define LOG_ERROR(msg) do { std::cerr << "[ERROR] " << msg << std::endl; \
    _LOG_TO_BUFFER(::Engine::LogLevel::Error, msg); } while(0)

#ifdef NDEBUG
    #define LOG_DEBUG(msg) ((void)0)
#else
    #define LOG_DEBUG(msg) do { std::cout << "[DEBUG] " << msg << std::endl; \
        _LOG_TO_BUFFER(::Engine::LogLevel::Debug, msg); } while(0)
#endif
