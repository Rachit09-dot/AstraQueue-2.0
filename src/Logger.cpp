#include "Logger.h"

#include <iostream>

namespace astraqueue {

Logger::Logger(std::ostream& output) : output_(output) {}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    switch (level) {
        case LogLevel::DEBUG: output_ << "[DEBUG] "; break;
        case LogLevel::INFO: output_ << "[INFO] "; break;
        case LogLevel::WARNING: output_ << "[WARN] "; break;
        case LogLevel::ERROR: output_ << "[ERROR] "; break;
    }
    output_ << message << '\n';
}

} // namespace astraqueue
