cmake_minimum_required(VERSION 3.16)
project(thread_pool_1 VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# База команд для clang-tidy и редакторов.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Предупреждения: аналогично флагам CI соседнего проекта tls-echo-server
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "Проект рассчитан на компилятор GCC или Clang")
endif()
add_compile_options(-Wall -Wextra -Wpedantic)
option(THREAD_POOL_WERROR "Считать предупреждения ошибками" OFF)
if(THREAD_POOL_WERROR)
    add_compile_options(-Werror)
endif()

option(ENABLE_COVERAGE "Инструментировать код для gcov (GCC)" OFF)
set(THREAD_POOL_SANITIZER "" CACHE STRING "Санитайзер: address, thread или memory")
set_property(CACHE THREAD_POOL_SANITIZER PROPERTY STRINGS "" address thread memory)
set(THREAD_POOL_MSAN_LIBCXX "" CACHE PATH "Префикс libc++ с инструментацией MSan")

if(ENABLE_COVERAGE AND THREAD_POOL_SANITIZER)
    message(FATAL_ERROR "Покрытие и санитайзеры требуют отдельных сборок")
endif()
if(THREAD_POOL_SANITIZER AND NOT THREAD_POOL_SANITIZER MATCHES "^(address|thread|memory)$")
    message(FATAL_ERROR "THREAD_POOL_SANITIZER: допустимы address, thread и memory")
endif()

# Флаги передаются потребителям: enqueue определён в заголовке.
add_library(thread_pool_instrumentation INTERFACE)
if(ENABLE_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ENABLE_COVERAGE требует GCC и соответствующий gcov")
    endif()
    target_compile_options(thread_pool_instrumentation INTERFACE --coverage -O0 -g)
    target_link_options(thread_pool_instrumentation INTERFACE --coverage)
endif()
if(THREAD_POOL_SANITIZER)
    target_compile_options(thread_pool_instrumentation INTERFACE
        -fsanitize=${THREAD_POOL_SANITIZER} -fno-omit-frame-pointer -g)
    target_link_options(thread_pool_instrumentation INTERFACE -fsanitize=${THREAD_POOL_SANITIZER})
endif()
if(THREAD_POOL_SANITIZER STREQUAL "memory")
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "MemorySanitizer требует Clang")
    endif()
    if(NOT EXISTS "${THREAD_POOL_MSAN_LIBCXX}/include/c++/v1/__config"
       OR NOT EXISTS "${THREAD_POOL_MSAN_LIBCXX}/lib/libc++.so"
       OR NOT EXISTS "${THREAD_POOL_MSAN_LIBCXX}/lib/libc++abi.so")
        message(FATAL_ERROR
            "Укажите THREAD_POOL_MSAN_LIBCXX: префикс инструментированных libc++ и libc++abi")
    endif()
    target_compile_options(thread_pool_instrumentation INTERFACE
        -fsanitize-memory-track-origins=2 -fPIE -nostdinc++)
    target_include_directories(thread_pool_instrumentation SYSTEM INTERFACE
        "${THREAD_POOL_MSAN_LIBCXX}/include/c++/v1")
    target_link_directories(thread_pool_instrumentation INTERFACE "${THREAD_POOL_MSAN_LIBCXX}/lib")
    target_link_options(thread_pool_instrumentation INTERFACE
        -fsanitize-memory-track-origins=2 -pie -stdlib=libc++
        "-Wl,-rpath,${THREAD_POOL_MSAN_LIBCXX}/lib")
    target_link_libraries(thread_pool_instrumentation INTERFACE c++abi)
endif()

find_package(Threads REQUIRED)

# Библиотека пула потоков
add_library(thread_pool src/thread_pool.cpp)
target_compile_features(thread_pool PUBLIC cxx_std_20)
target_include_directories(thread_pool PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(thread_pool PUBLIC Threads::Threads thread_pool_instrumentation)

enable_testing()
add_executable(test_thread_pool tests/test_thread_pool.cpp)
target_link_libraries(test_thread_pool PRIVATE thread_pool)
add_test(NAME thread_pool_tests COMMAND test_thread_pool)
set_tests_properties(thread_pool_tests PROPERTIES TIMEOUT 60)

# Примеры использования
add_executable(example_basic examples/example_basic.cpp)
target_link_libraries(example_basic PRIVATE thread_pool)

add_executable(example_parallel_sum examples/example_parallel_sum.cpp)
target_link_libraries(example_parallel_sum PRIVATE thread_pool)

add_test(NAME example_basic_smoke COMMAND example_basic)
add_test(NAME example_parallel_sum_smoke COMMAND example_parallel_sum)
set_tests_properties(example_basic_smoke example_parallel_sum_smoke PROPERTIES TIMEOUT 60)

install(TARGETS thread_pool example_basic example_parallel_sum
        RUNTIME DESTINATION bin
        ARCHIVE DESTINATION lib)
install(FILES README.md DESTINATION share/thread-pool-1)
