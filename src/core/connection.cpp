#include "core/connection.hpp"

#include <cerrno>
#include <string>
#include <unistd.h>

constexpr size_t READ_CHUNK = 4096;

namespace TuWeb {
    namespace Core {
        Connection::Connection(int fd) noexcept:
            _epol_fd(-1),
            _fd(fd),
            _status(Connection::Status::READ),
            _isize(0),
            _osize(0)
        {}

        int Connection::get_fd() const noexcept {
            return _fd;
        }

        Connection::Status Connection::status() const noexcept {
            return _status;
        }

        int Connection::set_status(Connection::Status status) noexcept {
            _status = status;
            return 1;
        }

        int Connection::read() noexcept {
            _ibuffer.resize(_isize + READ_CHUNK);
            ssize_t n = ::read(_fd,
                             _ibuffer.data() + _isize,
                             READ_CHUNK);
            while (n > 0) {
                _isize += n;
                if (_ibuffer.size() - _isize < READ_CHUNK) {
                    _ibuffer.resize(_ibuffer.size() + READ_CHUNK);
                }
                n = ::read(_fd,
                             _ibuffer.data() + _isize,
                             READ_CHUNK);
            } 
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return 1;
            }
            return n;
        }

        int Connection::write() noexcept {
            while (_osize < _obuffer.size()) {
                ssize_t n = ::write(_fd,
                                  _obuffer.data() + _osize,
                                  _obuffer.size() - _osize);
                if (n > 0) {
                    _osize += n;
                } else if (n == -1) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    return -1;
                }
            }

            if (_osize >= _obuffer.size()) {
                return 1;
            }
            return 0;
        }

        std::string_view Connection::get_input() const noexcept {
            return std::string_view(_ibuffer.data(), _isize);
        }

        void Connection::set_output(std::string&& buf) noexcept {
            _obuffer.assign(buf.begin(), buf.end());
            _status = Connection::Status::WRITE;
        }

        Connection::~Connection() {
            close(_fd);
        }
    }
}
