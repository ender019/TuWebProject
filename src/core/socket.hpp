#pragma once

#include <string_view>
#include <vector>

namespace TuWeb {
    namespace Core {
        enum class SocketStatus {
            WAIT,
            READ,
            PROCESS,
            WRITE,
            ERROR,
        };

        class Socket
        {
        public:
            virtual int get_fd() = 0;
            virtual SocketStatus status() = 0;
            virtual int read() = 0;
            virtual int write() = 0;
            virtual std::string_view get_input() = 0;
            virtual void set_output(std::string&& buf) = 0;
        };

        class LinkSocket
        {
        private:
            int _epol_fd;

            int _fd;
            SocketStatus _status;

            size_t _isize;
            std::vector<char> _ibuffer;
            size_t _osize;
            std::vector<char> _obuffer;

            bool _connected;

        public:
            explicit LinkSocket(int fd) noexcept;
            LinkSocket(const LinkSocket &obj) = delete;
            LinkSocket& operator=(const LinkSocket &obj) = delete;

            int get_fd() const noexcept;
            SocketStatus status() const noexcept;
            int set_status(SocketStatus status) noexcept;

            int read() noexcept;
            int write() noexcept;

            std::string_view get_input() const noexcept;
            void set_output(std::string&& buf) noexcept;

            ~LinkSocket();
        };
    }
}

