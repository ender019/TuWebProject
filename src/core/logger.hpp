#pragma once

#include <string_view>
namespace TuWeb {
    namespace Core {
        enum class LogLevel {
            Trace,
            Debug,
            Info,
            Warn,
            Error
        };

        class ILogger {
        public:
            virtual void trace(std::string_view msg) noexcept = 0;
            virtual void debug(std::string_view msg) noexcept = 0;
            virtual void info(std::string_view msg) noexcept = 0;
            virtual void warn(std::string_view msg) noexcept = 0;
            virtual void error(std::string_view msg) noexcept = 0;

            virtual ~ILogger() noexcept = default;
        };
    }
}
