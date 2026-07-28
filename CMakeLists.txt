cmake_minimum_required(VERSION 3.14)
project(TuWeb VERSION 1.0.0 LANGUAGES CXX)

# Стандарт C++17, отключаем расширения компилятора
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Опция для включения/выключения сборки примеров (по умолчанию включена)
option(BUILD_EXAMPLES "Build example applications" ON)
option(BUILD_TESTS "Build unit tests" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

# Библиотека сервера (всегда собирается)
add_subdirectory(src)

# Примеры (только если опция включена)
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# Тесты подключаются явно, чтобы обычная сборка не требовала GoogleTest.
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()


add_library(sanitizers INTERFACE)

if(ENABLE_ASAN)
    target_compile_options(sanitizers INTERFACE
        -fsanitize=address
        -fno-omit-frame-pointer
        -g
    )

    target_link_options(sanitizers INTERFACE
        -fsanitize=address
    )
endif()

