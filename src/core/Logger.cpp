#include "Logger.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <ios>
#include <iostream>
#include <mutex>
#include <ostream>
#include <queue>
#include <string>
#include <utility>


using gol::core::Logger;

std::ofstream Logger::_file;
std::mutex Logger::_queueMutex;
std::queue<Logger::LogEntry> Logger::_messageQueue;

void Logger::init(const std::string &filePath)
{
    std::lock_guard<std::mutex> lock(_queueMutex);
    if (!filePath.empty()) {
        _file.open(filePath, std::ios::out | std::ios::app);
        if (!_file.is_open()) {
            std::cerr << "[Logger] Failed to open log file: " << filePath << '\n';
        }
    }
}

Logger::LogStream::~LogStream()
{
    try {
        LogEntry entry{.level=_level, .message=_oss.str()};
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
        {
            _file << line;
        }
        else
        {
            std::cout << line;
        }

        _messageQueue.pop();
    }

    if (_file.is_open())
    {
        _file.flush();
    }
    else
    {
        std::cout.flush();
    }
}

auto Logger::levelToString(Logger::Level level) -> std::string
{
    switch (level) {
        case Logger::INFO:         return "INFO";
        case Logger::WARNING:      return "WARN";
        case Logger::ERROR_LEVEL:  return "ERROR";
        case Logger::DEBUG_LEVEL:  return "DEBUG";
    }
    return "UNKNOWN";
}

auto Logger::timestamp() -> std::string
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[32];

    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));

    return buf;
}
