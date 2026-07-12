file(GLOB TUWEB_TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*_tests.cpp"
)

if(NOT TUWEB_TEST_SOURCES)
    message(STATUS "No TuWeb test sources found in ${CMAKE_CURRENT_SOURCE_DIR}")
    return()
endif()

find_package(GTest CONFIG REQUIRED)

add_executable(tuweb_tests
    ${TUWEB_TEST_SOURCES}
)

set(TUWEB_TEST_LIBRARIES
    tuweb
    GTest::gtest_main
)

if(TARGET GTest::gmock)
    list(APPEND TUWEB_TEST_LIBRARIES GTest::gmock)
endif()

target_link_libraries(tuweb_tests
    PRIVATE
        ${TUWEB_TEST_LIBRARIES}
)

target_compile_options(tuweb_tests PRIVATE -Wall -Wextra -pedantic)

include(GoogleTest)
gtest_discover_tests(tuweb_tests)
