#pragma once

#include "CompilerCompat.hpp"
#include <iostream>
#include <fstream>
#include <mutex>
#include <string>
#include <queue>
#include <sstream>
#include <chrono>
#include <ctime>

namespace gol::core
{
    class Logger
    {
        public:
            enum Level { INFO, WARNING, ERROR_LEVEL, DEBUG_LEVEL };

            static void init(const std::string &filePath = "");
            static void flush();

            class LogStream
            {
                public:
                    LogStream(Level level) : _level(level) {}
                    ~LogStream();

                    template<typename T>
                    LogStream &operator<<(const T &value)
                    {
                        _oss << value;
                        return *this;
                    }

                    LogStream &operator<<(std::ostream &(*manip)(std::ostream&))
                    {
                        _oss << manip;
                        return *this;
                    }

                private:
                    Level _level;
                    std::ostringstream _oss;
            };

            static LogStream info()  { return LogStream(INFO); }
            static LogStream warn()  { return LogStream(WARNING); }
            static LogStream error() { return LogStream(ERROR_LEVEL); }
            static LogStream debug() { return LogStream(DEBUG_LEVEL); }

        private:
            struct LogEntry
            {
                Level level;
                std::string message;
            };

            static std::string levelToString(Level level);
            static std::string timestamp();

            static std::ofstream _file;
            static std::mutex _queueMutex;
            static std::queue<LogEntry> _messageQueue;
    };
}
