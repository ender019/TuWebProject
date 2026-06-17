# Исполняемый файл примера
add_executable(example
    simple.cpp
)

# Линкуем библиотеку сервера
target_link_libraries(example PRIVATE tuweb)
