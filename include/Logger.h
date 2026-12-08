#pragma once

#include <mutex>
#include <ostream>
#include <iostream>
#include <string>

namespace astraqueue {

enum class LogLevel { DEBUG, INFO, WARNING, ERROR };

class Logger {
public:
    explicit Logger(std::ostream& output = std::cerr);
    void log(LogLevel level, const std::string& message);

private:
    std::ostream& output_;
    std::mutex mutex_;
};

} // namespace astraqueue
