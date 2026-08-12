add_executable(routing
    routing.cpp
)

target_link_libraries(routing PRIVATE tuweb)

add_executable(route_group
    route_group.cpp
)

target_link_libraries(route_group PRIVATE tuweb)

add_executable(middleware
    middleware.cpp
)

target_link_libraries(middleware PRIVATE tuweb)

add_executable(request_body
    request_body.cpp
)

target_link_libraries(request_body PRIVATE tuweb)

add_executable(endpoints
    endpoints.cpp
)

target_link_libraries(endpoints PRIVATE tuweb)

if(ENABLE_ASAN)
    target_link_libraries(middleware PRIVATE sanitizers)
    target_link_libraries(routing PRIVATE sanitizers)
    target_link_libraries(route_group PRIVATE sanitizers)
    target_link_libraries(request_body PRIVATE sanitizers)
    target_link_libraries(endpoints PRIVATE sanitizers)
endif()
