#include "utils/cli_logger.hpp"

#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>

namespace TuWeb {
    namespace Utils {

        namespace {

            constexpr std::string_view level_name(Core::LogLevel level) noexcept {
                switch (level) {
                    case Core::LogLevel::Trace: return "TRACE";
                    case Core::LogLevel::Debug: return "DEBUG";
                    case Core::LogLevel::Info:  return " INFO";
                    case Core::LogLevel::Warn:  return " WARN";
                    case Core::LogLevel::Error: return "ERROR";
                }

                return "UNKNOWN";
            }

            std::string timestamp() {
                using clock = std::chrono::system_clock;

                const auto now = clock::now();
                const std::time_t t = clock::to_time_t(now);

                std::tm tm{};
#ifdef _WIN32
                localtime_s(&tm, &t);
#else
                localtime_r(&t, &tm);
#endif

                std::ostringstream ss;
                ss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");

                return ss.str();
            }
        }

        std::mutex TuWeb::Utils::CliLogger::_mtx;

        CliLogger::CliLogger(std::string name, Core::LogLevel level) noexcept
            : _name(std::move(name))
            , _level(level)
        {}

        void CliLogger::log(Core::LogLevel lvl, std::string_view msg) noexcept {
            if (lvl < _level) {
                return;
            }

            std::lock_guard lock(_mtx);

            std::cout
                << timestamp() << " - "
                << '<' << _name << "> "
                << '[' << level_name(lvl) << "] - "
                << msg
                << '\n';
        }

        void CliLogger::trace(std::string_view msg) noexcept {
            log(Core::LogLevel::Trace, msg);
        }

        void CliLogger::debug(std::string_view msg) noexcept {
            log(Core::LogLevel::Debug, msg);
        }

        void CliLogger::info(std::string_view msg) noexcept {
            log(Core::LogLevel::Info, msg);
        }

        void CliLogger::warn(std::string_view msg) noexcept {
            log(Core::LogLevel::Warn, msg);
        }

        void CliLogger::error(std::string_view msg) noexcept {
            log(Core::LogLevel::Error, msg);
        }



        std::mutex TuWeb::Utils::CliTLogger::_mtx;

        CliTLogger::CliTLogger(std::string name, Core::LogLevel level) noexcept
            : _name(std::move(name))
            , _level(level)
        {}

        void CliTLogger::log(Core::LogLevel lvl, std::string_view msg) noexcept {
            if (lvl < _level) {
                return;
            }

            std::lock_guard lock(_mtx);

            std::cout
                << timestamp() << ' '
                << '|' << _name << "| "
                << '[' << level_name(lvl) << "] - "
                << msg
                << '\n';
        }

        bool CliTLogger::enabled(Core::LogLevel level) const noexcept {
            return _level <= level;
        }
    }
}
