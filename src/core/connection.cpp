#include "core/connection.hpp"

#include <cerrno>
#include <cstddef>
#include <string>
#include <unistd.h>

constexpr std::size_t CHUNK_SIZE = 4096;

namespace TuWeb {
    namespace Core {
        /////////////////////////////////////////////////////////////////////
        // ------------------------ Connection --------------------------- //
        /////////////////////////////////////////////////////////////////////

        Connection::Connection(int fd) noexcept:
            _epol_fd(-1), _fd(fd),
            _status(Connection::Status::READ),
            _keep_alive(false)
        {}

        int Connection::get_fd() const noexcept {
            return _fd;
        }

        Connection::Status Connection::status() const noexcept {
            return _status;
        }

        bool Connection::keep_alive() const noexcept {
            return _keep_alive;
        }

        void Connection::set_keep_alive(const bool val) noexcept {
            _keep_alive = val;
        }

        int Connection::set_status(Connection::Status status) noexcept {
            _status = status;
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
            _status = Connection::Status::WRITE;
        }

        std::any& Connection::get_context() noexcept {
            return _context;
        }

        void Connection::update_context(std::any context) {
            _context = std::move(context);
        }

        Connection::~Connection() {
            _context.reset();
            close(_fd);
        }
    }
}
