#pragma once

#include <string>
#include <vector>
#include <cstddef>

namespace TuWeb {
    namespace Utils {
        /**
         * @brief Кольцевой буфер байтов с автоматическим расширением.
         */
        class RingBuffer {
        private:
            std::vector<char> _buffer;

            size_t _head = 0; // начало данных
            size_t _tail = 0; // место записи
            size_t _size = 0; // сколько данных лежит

            void resize(size_t cap) noexcept;

        public:
            /** @brief Создать буфер с начальной ёмкостью не менее одного байта. */
            explicit RingBuffer(size_t capacity = 8192) noexcept;

            /** @brief Получить количество сохранённых байтов. */
            size_t size() const noexcept;

            /** @brief Проверить, пуст ли буфер. */
            bool empty() const noexcept;

            /** @brief Удалить все байты из буфера. */
            void clear() noexcept;

            /** @brief Добавить байты в конец буфера. */
            void push(const char* buf, size_t len) noexcept;

            /** @brief Получить копию байтов из начала буфера. */
            std::string get(size_t len = 0) const noexcept;
            /** @brief Скопировать байты из начала буфера без удаления. */
            size_t copy(char* buf, size_t len) noexcept;

            /** @brief Удалить заданное количество байтов из начала буфера. */
            int pop(size_t len) noexcept;
        };
    }
}
