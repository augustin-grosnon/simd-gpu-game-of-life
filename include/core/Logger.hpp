#pragma once

#include <cstdint>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <sstream>
#include <string>

namespace gol::core
{
    class Logger
    {
        public:
            enum Level : std::uint8_t
            {
                INFO, WARNING, ERROR_LEVEL, DEBUG_LEVEL
            };

            static void init(const std::string &filePath = "");
            static void flush();

            class LogStream
            {
                public:
                    LogStream(Level level) : _level(level) {}
                    ~LogStream();

                    template<typename T>
                    auto operator<<(const T &value) -> LogStream &
                    {
                        _oss << value;
                        return *this;
                    }

                    auto operator<<(std::ostream &(*manip)(std::ostream&)) -> LogStream &
                    {
                        _oss << manip;
                        return *this;
                    }

                private:
                    Level _level;
                    std::ostringstream _oss;
            };

            static auto info() -> LogStream  { return LogStream(INFO); }
            static auto warn() -> LogStream  { return LogStream(WARNING); }
            static auto error() -> LogStream { return LogStream(ERROR_LEVEL); }
            static auto debug() -> LogStream { return LogStream(DEBUG_LEVEL); }

        private:
            struct LogEntry
            {
                Level level;
                std::string message;
            };

            static auto levelToString(Level level) -> std::string;
            static auto timestamp() -> std::string;

            static std::ofstream _file;
            static std::mutex _queueMutex;
            static std::queue<LogEntry> _messageQueue;
    };
}
