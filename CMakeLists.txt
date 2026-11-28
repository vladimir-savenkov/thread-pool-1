cmake_minimum_required(VERSION 3.16)
project(thread_pool_1 VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Предупреждения: аналогично флагам CI соседнего проекта tls-echo-server
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "Проект рассчитан на компилятор GCC или Clang")
endif()
add_compile_options(-Wall -Wextra -Wpedantic)
option(THREAD_POOL_WERROR "Считать предупреждения ошибками" OFF)
if(THREAD_POOL_WERROR)
    add_compile_options(-Werror)
endif()

find_package(Threads REQUIRED)

# Библиотека пула потоков
add_library(thread_pool src/thread_pool.cpp)
target_compile_features(thread_pool PUBLIC cxx_std_20)
target_include_directories(thread_pool PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(thread_pool PUBLIC Threads::Threads)

enable_testing()
add_executable(test_thread_pool tests/test_thread_pool.cpp)
target_link_libraries(test_thread_pool PRIVATE thread_pool)
add_test(NAME thread_pool_tests COMMAND test_thread_pool)

# Примеры использования
add_executable(example_basic examples/example_basic.cpp)
target_link_libraries(example_basic PRIVATE thread_pool)

add_executable(example_parallel_sum examples/example_parallel_sum.cpp)
target_link_libraries(example_parallel_sum PRIVATE thread_pool)

install(TARGETS thread_pool example_basic example_parallel_sum
        RUNTIME DESTINATION bin
        ARCHIVE DESTINATION lib)
install(FILES README.md DESTINATION share/thread-pool-1)
