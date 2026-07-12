#include "core/socket.hpp"

#include <iostream>
#include <unistd.h>

constexpr size_t READ_CHUNK = 4096;

namespace TuWeb {
    namespace Core {
        LinkSocket::LinkSocket(int fd) noexcept:
            _epol_fd(-1),
            _fd(fd),
            _status(SocketStatus::READ),
            _isize(0),
            _osize(0),
            _connected(true)
        {
            std::cout << "[info] accepted connection fd=" << _fd << std::endl;
        }

        int LinkSocket::get_fd() const noexcept {
            return _fd;
        }

        SocketStatus LinkSocket::status() const noexcept {
            return _status;
        }

        int LinkSocket::read() noexcept {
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

        int LinkSocket::write() noexcept {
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
                std::cout << "[info] response sent to fd=" << _fd
                          << ", closing." << std::endl;
                return 1;
            }
            return 0;
        }

        std::string_view LinkSocket::get_input() const noexcept {
            return std::string_view(_ibuffer.data(), _isize);
        }

        void LinkSocket::set_output(std::string&& buf) noexcept {
            _obuffer.assign(buf.begin(), buf.end());
            _status = SocketStatus::WRITE;
        }

        LinkSocket::~LinkSocket() {
            if (_connected) close(_fd);
        }
    }
}
