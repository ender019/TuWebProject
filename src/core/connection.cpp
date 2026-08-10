#include "core/connection.hpp"

#include <cerrno>
#include <cstddef>
#include <string>
#include <unistd.h>
#include <utility>

constexpr std::size_t CHUNK_SIZE = 4096;

namespace TuWeb {
    namespace Core {
        /////////////////////////////////////////////////////////////////////
        // ------------------------ Connection --------------------------- //
        /////////////////////////////////////////////////////////////////////

        Connection::Connection(int id) noexcept:
            _id(id), _fd(-1), _status(Status::CLOSE),
            _keep_alive(false)
        {}

        int Connection::get_id() const noexcept {
            return _id;
        }

        int Connection::get_fd() const noexcept {
            return _fd;
        }

        Connection::Status Connection::status() const noexcept {
            return _status.load();
        }

        bool Connection::keep_alive() const noexcept {
            return _keep_alive;
        }

        void Connection::set_keep_alive(const bool val) noexcept {
            _keep_alive = val;
        }

        int Connection::set_status(Status status) noexcept {
            _status.store(status);
            return 1;
        }

        bool Connection::is_open() const noexcept {
            return _status != Status::CLOSE;
        }

        int Connection::open(int fd) noexcept {
            if (_status.load() != Status::CLOSE) { return -1; }
            _fd = fd;
            _status.store(Status::READ);
            _keep_alive = false;
            return 1;
        }

        int Connection::read() noexcept {
            char buf[CHUNK_SIZE];

            while (true) {
                const ssize_t read_size = ::read(_fd, buf, CHUNK_SIZE);
                if (read_size > 0) {
                    _ibuffer.push(buf, static_cast<std::size_t>(read_size));
                    continue;
                }
                if (read_size == 0) {
                    return 0;
                }
                if (errno == EINTR) {
                    continue;
                }
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    return 1;
                }
                return -1;
            }
        }

        int Connection::write() noexcept {
            char buf[CHUNK_SIZE];

            while (!_obuffer.empty()) {
                const std::size_t buffered = _obuffer.copy(buf, CHUNK_SIZE);
                const ssize_t written = ::write(_fd, buf, buffered);
                if (written > 0) {
                    _obuffer.pop(static_cast<std::size_t>(written));
                    continue;
                }
                if (written == -1 && errno == EINTR) {
                    continue;
                }
                if (written == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    return 0;
                }
                return -1;
            }

            return 1;
        }

        std::string Connection::get_input() const noexcept {
            return _ibuffer.get();
        }

        int Connection::consume_input(std::size_t size) noexcept {
            return _ibuffer.pop(size);
        }

        void Connection::set_output(std::string&& buf) noexcept {
            _obuffer.push(buf.data(), buf.size());
            _status.store(Status::WRITE);
        }

        std::any& Connection::get_context() noexcept {
            return _context;
        }

        void Connection::update_context(std::any context) {
            _context = std::move(context);
        }

        void Connection::close() noexcept {
            if (_status.load() == Status::CLOSE) return;
            _ibuffer.clear();
            _obuffer.clear();
            _context.reset();
            if(_fd != -1) {
                ::close(_fd);
                _fd = -1;
            }
            _status.store(Status::CLOSE);
        }

        Connection::~Connection() {
            close();
        }
    }
}
