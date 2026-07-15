#pragma once

#include <string_view>
#include <vector>

namespace TuWeb {
    namespace Core {

        class Connection
        {
        public:
        enum class Status {
            WAIT,
            READ,
            PROCESS,
            WRITE,
            ERROR,
            CLOSE,
        };


        private:
            int _epol_fd;

            int _fd;
            Status _status;

            size_t _isize;
            std::vector<char> _ibuffer;
            size_t _osize;
            std::vector<char> _obuffer;

        public:
            explicit Connection(int fd) noexcept;
            Connection(const Connection &obj) = delete;
            Connection& operator=(const Connection &obj) = delete;

            int get_fd() const noexcept;
            Status status() const noexcept;
            int set_status(Status status) noexcept;

            int read() noexcept;
            int write() noexcept;

            std::string_view get_input() const noexcept;
            void set_output(std::string&& buf) noexcept;

            ~Connection();
        };
    }
}

