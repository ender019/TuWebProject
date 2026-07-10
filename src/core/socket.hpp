#pragma once

#include <string_view>
#include <vector>

namespace TuWeb {
    namespace Core {
        enum class SocketStatus {
            READ,
            PROCESS,
            WRITE,
            ERROR,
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

            int get_fd();
            SocketStatus status();

            int read();
            int write();

            std::string_view get_input();
            void set_output(std::string&& buf);

            ~LinkSocket();
        };
    }
}

