# SANCAK Beyin (Raspberry Pi 5) — Combat Pipeline
#
# Windows'ta da derlenir (donanımsız simülasyon/test); RPi'de aynen derlenir.
# Modüller referans/arkadas_repo/raspi'den TEK TEK, gözden geçirilerek taşınacak.
#
# Derleme:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#   ctest --test-dir build

cmake_minimum_required(VERSION 3.21)
project(sancak_beyin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SANCAK_BUILD_TESTS "Birim testlerini derle" ON)
option(SANCAK_WITH_OPENCV "OpenCV gerektiren görü modüllerini derle" OFF)

# Ortak protokol (Mega ile tek kaynak)
add_library(sancak_ortak INTERFACE)
target_include_directories(sancak_ortak INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../ortak)

# Çekirdek kütüphane (saf mantık: balistik, durum makinesi — donanımsız test edilebilir)
add_library(sancak_core
    src/ballistics.cpp
    src/combat_pipeline.cpp
    src/combat_state_machine.cpp
    src/serial_transport.cpp
    src/uart_link.cpp
)
target_include_directories(sancak_core PUBLIC include)
target_link_libraries(sancak_core PUBLIC sancak_ortak)
if(NOT MSVC)
    target_compile_options(sancak_core PRIVATE -Wall -Wextra)
endif()

# Ana uygulama
add_executable(sancak_beyin src/main.cpp)
target_link_libraries(sancak_beyin PRIVATE sancak_core)

if(SANCAK_WITH_OPENCV)
    find_package(OpenCV REQUIRED)
    target_link_libraries(sancak_core PUBLIC ${OpenCV_LIBS})
    target_include_directories(sancak_core PUBLIC ${OpenCV_INCLUDE_DIRS})
    target_compile_definitions(sancak_core PUBLIC SANCAK_WITH_OPENCV)
endif()

# Testler (Catch2 v3, FetchContent ile)
if(SANCAK_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.5.2
    )
    FetchContent_MakeAvailable(Catch2)

    enable_testing()
    add_executable(sancak_tests
        tests/test_ballistics.cpp
        tests/test_combat_pipeline.cpp
        tests/test_combat_state_machine.cpp
        tests/test_frame_parser.cpp
        tests/test_uart_link.cpp
    )
    target_link_libraries(sancak_tests PRIVATE sancak_core Catch2::Catch2WithMain)

    include(CTest)
    include(Catch)
    catch_discover_tests(sancak_tests)
endif()
