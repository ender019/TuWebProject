#pragma once

#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace TuWeb {
    namespace Core {
        /**
         * @brief Уровень важности сообщения журнала.
         */
        enum class LogLevel {
            Trace,
            Debug,
            Info,
            Warn,
            Error
        };

        /**
         * @brief Интерфейс журналирования готовых сообщений.
         */
        class ILogger {
        public:
            /** @brief Записать трассировочное сообщение. */
            virtual void trace(std::string_view msg) noexcept = 0;

            /** @brief Записать отладочное сообщение. */
            virtual void debug(std::string_view msg) noexcept = 0;

            /** @brief Записать информационное сообщение. */
            virtual void info(std::string_view msg) noexcept = 0;

            /** @brief Записать предупреждение. */
            virtual void warn(std::string_view msg) noexcept = 0;

            /** @brief Записать сообщение об ошибке. */
            virtual void error(std::string_view msg) noexcept = 0;

            /** @brief Виртуальный деструктор интерфейса. */
            virtual ~ILogger() noexcept = default;
        };

        /**
         * @brief Интерфейс журналирования с подстановкой аргументов в шаблон сообщения.
         */
        class ITLogger
        {
        protected:
            /**
             * @brief Записать подготовленное сообщение.
             * @param level Уровень сообщения.
             * @param msg Подготовленный текст сообщения.
             */
            virtual void log(LogLevel level, std::string_view msg) noexcept = 0;

            /**
             * @brief Проверить, будет ли записано сообщение указанного уровня.
             * @param level Проверяемый уровень.
             * @return true, если сообщение будет записано.
             */
            virtual bool enabled(LogLevel level) const noexcept = 0;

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

            template<typename... Args>
            void log_formatted(LogLevel level, std::string_view fmt, Args&&... args) {
                // Уровень проверяется до создания потока и форматирования сообщения в горячем пути.
                if (!enabled(level)) {
                    return;
                }

                if constexpr (sizeof...(Args) == 0) {
                    log(level, fmt);
                } else {
                    log(level, format(fmt, std::forward<Args>(args)...));
                }
            }

        public:
            /** @brief Записать трассировочное сообщение с аргументами. */
            template<typename... Args>
            void trace(std::string_view fmt, Args&&... args) {
                log_formatted(LogLevel::Trace, fmt, std::forward<Args>(args)...);
            }

            /** @brief Записать отладочное сообщение с аргументами. */
            template<typename... Args>
            void debug(std::string_view fmt, Args&&... args) {
                log_formatted(LogLevel::Debug, fmt, std::forward<Args>(args)...);
            }

            /** @brief Записать информационное сообщение с аргументами. */
            template<typename... Args>
            void info(std::string_view fmt, Args&&... args) {
                log_formatted(LogLevel::Info, fmt, std::forward<Args>(args)...);
            }

            /** @brief Записать предупреждение с аргументами. */
            template<typename... Args>
            void warn(std::string_view fmt, Args&&... args) {
                log_formatted(LogLevel::Warn, fmt, std::forward<Args>(args)...);
            }

            /** @brief Записать сообщение об ошибке с аргументами. */
            template<typename... Args>
            void error(std::string_view fmt, Args&&... args) {
                log_formatted(LogLevel::Error, fmt, std::forward<Args>(args)...);
            }

            /** @brief Виртуальный деструктор интерфейса. */
            virtual ~ITLogger() noexcept = default;
        };
    }
}
