#pragma once
// Minimal thread-safe logger with pluggable sinks. Default sink writes to stderr (Warning and above).
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ue::core {

enum class LogLevel { Trace = 0, Debug, Info, Warning, Error, Off };

inline const char* ToString(LogLevel l) {
    switch (l) {
        case LogLevel::Trace: return "TRACE"; case LogLevel::Debug: return "DEBUG"; case LogLevel::Info: return "INFO";
        case LogLevel::Warning: return "WARN"; case LogLevel::Error: return "ERROR"; case LogLevel::Off: return "OFF";
    }
    return "?";
}

struct LogRecord { LogLevel level; std::string channel, message; };
using LogSink = std::function<void(const LogRecord&)>;

class Logger {
public:
    Logger() { sinks_.push_back([](const LogRecord& r) {
        std::fprintf(stderr, "[%s] %s: %s\n", ToString(r.level), r.channel.c_str(), r.message.c_str()); }); }

    void SetLevel(LogLevel l) { std::lock_guard<std::mutex> g(m_); level_ = l; }
    LogLevel Level() const { std::lock_guard<std::mutex> g(m_); return level_; }
    void ClearSinks() { std::lock_guard<std::mutex> g(m_); sinks_.clear(); }
    void AddSink(LogSink s) { std::lock_guard<std::mutex> g(m_); sinks_.push_back(std::move(s)); }

    void Log(LogLevel l, const std::string& channel, const std::string& msg) {
        std::vector<LogSink> sinks;
        {
            std::lock_guard<std::mutex> g(m_);
            if (l < level_ || level_ == LogLevel::Off) return;
            sinks = sinks_;  // call sinks outside the lock so a sink may itself log
        }
        LogRecord r{l, channel, msg};
        for (auto& s : sinks) s(r);
    }
    void Info(const std::string& ch, const std::string& m) { Log(LogLevel::Info, ch, m); }
    void Warn(const std::string& ch, const std::string& m) { Log(LogLevel::Warning, ch, m); }
    void Error(const std::string& ch, const std::string& m) { Log(LogLevel::Error, ch, m); }
    void Debug(const std::string& ch, const std::string& m) { Log(LogLevel::Debug, ch, m); }

private:
    mutable std::mutex m_;
    LogLevel level_ = LogLevel::Warning;
    std::vector<LogSink> sinks_;
};

inline Logger& GlobalLogger() { static Logger l; return l; }

// Captures records in memory (tests, editor console). Attach with logger.AddSink(capture.Sink()).
class LogCapture {
public:
    LogSink Sink() { return [this](const LogRecord& r) { std::lock_guard<std::mutex> g(m_); records_.push_back(r); }; }
    std::vector<LogRecord> Records() const { std::lock_guard<std::mutex> g(m_); return records_; }
    size_t Count(LogLevel l) const { std::lock_guard<std::mutex> g(m_); size_t n = 0; for (auto& r : records_) n += r.level == l; return n; }
    void Clear() { std::lock_guard<std::mutex> g(m_); records_.clear(); }
private:
    mutable std::mutex m_;
    std::vector<LogRecord> records_;
};

}  // namespace ue::core
