#include "utils/ring_buffer.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

namespace TuWeb {
    namespace Utils {
        /////////////////////////////////////////////////////////////////////
        // ------------------------ RingBuffer --------------------------- //
        /////////////////////////////////////////////////////////////////////

        void RingBuffer::resize(size_t cap) noexcept {
            std::vector<char> tmp(cap);
            for (size_t index = 0; index < _size; ++index) {
                tmp[index] = _buffer[(_head + index) % _buffer.size()];
            }
            _buffer.swap(tmp);
            _head = 0;
            _tail = _size;
        }

        RingBuffer::RingBuffer(size_t capacity) noexcept :
            _buffer(std::max<size_t>(capacity, 1))
        {}

        size_t RingBuffer::size() const noexcept {
            return _size;
        }

        bool RingBuffer::empty() const noexcept {
            return _size == 0;
        }

        void RingBuffer::clear() noexcept {
            _head = 0;
            _tail = 0;
            _size = 0;
            _buffer.resize(8192);
        }

        void RingBuffer::push(const char* buf, size_t len) noexcept {
            if (_size + len > _buffer.size()) {
                size_t cap = _buffer.size();
                while (_size + len > cap) cap *= 2;
                resize(cap);
            }

            const size_t first_part = std::min(len, _buffer.size() - _tail);
            std::copy(buf, buf + first_part, _buffer.data() + _tail);
            std::copy(buf + first_part, buf + len, _buffer.data());
            _tail = (_tail + len) % _buffer.size();
            _size += len;
        }

        std::string RingBuffer::get(size_t len) const noexcept {
            if (len == 0 || len > _size) len = _size;
            std::string result(len, '\0');
            const size_t first_part = std::min(len, _buffer.size() - _head);
            std::copy_n(_buffer.data() + _head, first_part, result.data());
            std::copy_n(_buffer.data(), len - first_part, result.data() + first_part);
            return result;
        }

        size_t RingBuffer::copy(char* buf, size_t len) noexcept {
            if (len > _size) len = _size;
            const size_t first_part = std::min(len, _buffer.size() - _head);
            std::copy_n(_buffer.data() + _head, first_part, buf);
            std::copy_n(_buffer.data(), len - first_part, buf + first_part);
            return len;
        }

        int RingBuffer::pop(size_t len) noexcept {
            if (len > _size) return 0;
            _size -= len;
            _head = (_head + len) % _buffer.size();
            if (_size == 0) {
                _head = 0;
                _tail = 0;
            }
            return 1;
        }
    }
}
