# Исходники библиотеки
add_library(tuweb
    core/threadpool.cpp
    core/threadpool.hpp
    http/http.cpp
    http/http.hpp
    http/router.cpp
    http/router.hpp
    server/server.cpp
    server/server.hpp   # заголовки можно добавлять для отображения в IDE
)

# Публичные заголовки находятся в этой же директории
target_include_directories(tuweb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# На Linux дополнительных библиотек не требуется, 
# но на других системах можно указать:
if(NOT UNIX)
    target_link_libraries(tuweb PUBLIC)  # пусто, но можно добавить при необходимости
endif()

# Строгие предупреждения (опционально)
target_compile_options(tuweb PRIVATE -Wall -Wextra -pedantic)
