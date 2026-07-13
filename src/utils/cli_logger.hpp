#pragma once

#include <mutex>
#include <string>

#include "core/logger.hpp"

namespace TuWeb {
    namespace Utils {
        class CliLogger: public Core::ILogger
        {
        private:
            static std::mutex _mtx;

            std::string _name;
            Core::LogLevel _level;

            void log(Core::LogLevel lvl, std::string_view msg) noexcept;

        public:
            CliLogger(std::string name, Core::LogLevel level = Core::LogLevel::Info) noexcept;

            void trace(std::string_view msg) noexcept override;
            void debug(std::string_view msg) noexcept override;
            void info(std::string_view msg) noexcept override;
            void warn(std::string_view msg) noexcept override;
            void error(std::string_view msg) noexcept override;

            ~CliLogger() noexcept  override = default;
        };

        class CliTLogger: public Core::ITLogger
        {
        private:
            static std::mutex _mtx;

            std::string _name;
            Core::LogLevel _level;

        protected:
            void log(Core::LogLevel lvl, std::string_view msg) noexcept override;

        public:
            CliTLogger(std::string name, Core::LogLevel level = Core::LogLevel::Info) noexcept;

            ~CliTLogger() noexcept  override = default;
        };
    }
}
