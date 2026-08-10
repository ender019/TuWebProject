#pragma once

#include <mutex>
#include <string>

#include "core/logger.hpp"

namespace TuWeb {
    namespace Utils {
        /**
         * @brief Консольный логер готовых сообщений.
         */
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

        /**
         * @brief Консольный логер с форматированием сообщений.
         */
        class CliTLogger: public Core::ITLogger
        {
        private:
            static std::mutex _mtx;

            std::string _name;
            Core::LogLevel _level;

        protected:
            void log(Core::LogLevel lvl, std::string_view msg) noexcept override;

            /**
             * @brief Проверить, будет ли записано сообщение указанного уровня.
             * @param level Проверяемый уровень.
             * @return true, если уровень не ниже настроенного порога.
             */
            bool enabled(Core::LogLevel level) const noexcept override;

        public:
            /**
             * @brief Создать консольный логер.
             * @param name Имя источника сообщений.
             * @param level Минимальный записываемый уровень.
             */
            CliTLogger(std::string name, Core::LogLevel level = Core::LogLevel::Info) noexcept;

            /** @brief Уничтожить логер. */
            ~CliTLogger() noexcept  override = default;
        };
    }
}
