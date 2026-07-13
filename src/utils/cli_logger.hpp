#pragma once

#include <mutex>
#include <string>

#include "core/logger.hpp"

namespace TuWeb {
    namespace Utils {
        class CliLogger: public Core::ILogger
        {
        private:
            std::mutex _mtx;

            std::string _name;
            Core::LogLevel _level;

            void log(Core::LogLevel lvl, std::string_view msg) noexcept;

        public:
            CliLogger(std::string name, Core::LogLevel level = Core::LogLevel::Info) noexcept;

            void trace(std::string_view msg) noexcept;
            void debug(std::string_view msg) noexcept;
            void info(std::string_view msg) noexcept;
            void warn(std::string_view msg) noexcept;
            void error(std::string_view msg) noexcept;

            ~CliLogger() noexcept = default;
        };
    }
}
