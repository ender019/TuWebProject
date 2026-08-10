SET(HEADERS 
    core/listner.hpp
    core/conn_manager.hpp
    core/connection.hpp
    core/event_loop.hpp
    core/threadpool.hpp
    core/logger.hpp
    http/http.hpp
    http/parser.hpp
    http/context.hpp
    http/router.hpp
    server/server.hpp   # заголовки можно добавлять для отображения в IDE
    utils/cli_logger.hpp
    utils/ring_buffer.hpp
)

SET(SOURCES 
    core/listner.cpp
    core/conn_manager.cpp
    core/connection.cpp
    core/event_loop.cpp
    core/threadpool.cpp
    http/parser.cpp
    http/context.cpp
    http/router.cpp
    server/server.cpp
    utils/cli_logger.cpp
    utils/ring_buffer.cpp
)

# Исходники библиотеки
add_library(tuweb ${HEADERS} ${SOURCES})

# Публичные заголовки находятся в этой же директории
target_include_directories(tuweb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# На Linux дополнительных библиотек не требуется, 
# но на других системах можно указать:
if(NOT UNIX)
    target_link_libraries(tuweb PUBLIC)  # пусто, но можно добавить при необходимости
endif()

# Строгие предупреждения (опционально)
target_compile_options(tuweb PRIVATE -Wall -Wextra -pedantic)

if(ENABLE_ASAN)
    target_link_libraries(tuweb PRIVATE sanitizers)
endif()
