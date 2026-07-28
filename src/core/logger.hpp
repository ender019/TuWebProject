#pragma once

#include <sstream>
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

        class ITLogger
        {
        protected:
            virtual void log(LogLevel level, std::string_view msg) noexcept = 0;

        private:
            static void format_impl(std::ostringstream& out, std::string_view fmt) {
                out << fmt;
            }

            template<typename T, typename... Args>
            static void format_impl(std::ostringstream& out,
                                    std::string_view fmt,
                                    T&& value,
                                    Args&&... args)
            {
                const auto pos = fmt.find("{}");

                if (pos == std::string_view::npos) {
                    out << fmt;
                    return;
                }

                out.write(fmt.data(), static_cast<std::streamsize>(pos));
                out << std::forward<T>(value);

                format_impl(
                    out,
                    fmt.substr(pos + 2),
                    std::forward<Args>(args)...);
            }

            template<typename... Args>
            static std::string format(std::string_view fmt, Args&&... args)
            {
                std::ostringstream out;
                format_impl(out, fmt, std::forward<Args>(args)...);
                return out.str();
            }

        public:
            template<typename... Args>
            void trace(std::string_view fmt, Args&&... args) {
                log(LogLevel::Trace, format(fmt, std::forward<Args>(args)...));
            }

            template<typename... Args>
            void debug(std::string_view fmt, Args&&... args) {
                log(LogLevel::Debug, format(fmt, std::forward<Args>(args)...));
            }

            template<typename... Args>
            void info(std::string_view fmt, Args&&... args) {
                log(LogLevel::Info, format(fmt, std::forward<Args>(args)...));
            }

            template<typename... Args>
            void warn(std::string_view fmt, Args&&... args) {
                log(LogLevel::Warn, format(fmt, std::forward<Args>(args)...));
            }

            template<typename... Args>
            void error(std::string_view fmt, Args&&... args) {
                log(LogLevel::Error, format(fmt, std::forward<Args>(args)...));
            }

            virtual ~ITLogger() noexcept = default;
        };
    }
}
