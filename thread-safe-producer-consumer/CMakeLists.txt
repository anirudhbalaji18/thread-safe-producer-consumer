cmake_minimum_required(VERSION 3.16)
project(thread_safe_producer_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(pipeline src/main.cpp)
target_include_directories(pipeline PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(pipeline PRIVATE Threads::Threads)

add_executable(queue_tests tests/test_bounded_queue.cpp)
target_include_directories(queue_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(queue_tests PRIVATE Threads::Threads)

enable_testing()
add_test(NAME bounded_queue_tests COMMAND queue_tests)
