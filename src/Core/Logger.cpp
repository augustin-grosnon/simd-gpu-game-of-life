#include "Logger.hpp"

using gol::core::Logger;

std::ofstream Logger::_file;
std::mutex Logger::_queueMutex;
std::queue<Logger::LogEntry> Logger::_messageQueue;

void Logger::init(const std::string &filePath)
{
    std::lock_guard<std::mutex> lock(_queueMutex);
    if (!filePath.empty()) {
#if PLATFORM_WINDOWS
        _file.open(filePath, std::ios::out | std::ios::app | std::ios::binary);
#else
        _file.open(filePath, std::ios::out | std::ios::app);
#endif
        if (!_file.is_open()) {
            std::cerr << "[Logger] Failed to open log file: " << filePath << std::endl;
        }
    }
}

Logger::LogStream::~LogStream()
{
    try {
        LogEntry entry{_level, _oss.str()};
        std::lock_guard<std::mutex> lock(_queueMutex);
        _messageQueue.push(std::move(entry));
    } catch (...) {}
}

void Logger::flush()
{
    std::lock_guard<std::mutex> lock(_queueMutex);

    while (!_messageQueue.empty()) {
        const auto &entry = _messageQueue.front();
        std::string line = "[" + timestamp() + "] " + levelToString(entry.level) + ": " + entry.message;

        if (_file.is_open())
            _file << line;
        else
            std::cout << line;

        _messageQueue.pop();
    }

    if (_file.is_open())
        _file.flush();
    else
        std::cout.flush();
}

std::string Logger::levelToString(Logger::Level level)
{
    switch (level) {
        case Logger::INFO:         return "INFO";
        case Logger::WARNING:      return "WARN";
        case Logger::ERROR_LEVEL:  return "ERROR";
        case Logger::DEBUG_LEVEL:  return "DEBUG";
    }
    return "UNKNOWN";
}

std::string Logger::timestamp()
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[32];

#if COMPILER_MSVC
    struct tm timeinfo;
    localtime_s(&timeinfo, &t);
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
#else
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
#endif

    return buf;
}
