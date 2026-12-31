cmake_minimum_required(VERSION 3.23)

project(mytorrent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#################################

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

if(ENABLE_SANITIZERS)
    if(MSVC)
        # На MSVC есть базовый ASan
        add_compile_options(/fsanitize=address)
    else()
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

#################################

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS program_options)
find_package(OpenSSL REQUIRED)

#################################

set(CORE_SOURCES 
    src/bencode.cpp
    src/file_storage.cpp
    src/peer_session.cpp
    src/piece_manager.cpp
    src/torrent_file.cpp
    src/tracker.cpp
    src/torrent_client.cpp
)

#################################

add_library(torrent_core STATIC ${CORE_SOURCES})

target_include_directories(torrent_core PUBLIC include)

target_link_libraries(torrent_core PUBLIC
    Threads::Threads
    Boost::headers
    OpenSSL::SSL
    OpenSSL::Crypto
)

#################################

add_executable(${PROJECT_NAME}
    src/main.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE 
    torrent_core
    Boost::program_options
)

#################################

option(BUILD_TESTING "Build utit tests" ON)

if(BUILD_TESTING)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_executable(unit_tests
        tests/test_bencode.cpp
        tests/test_torrent_and_storage.cpp
        tests/test_peer_session.cpp
    )

    target_link_libraries(unit_tests PRIVATE
        torrent_core
        GTest::gtest_main
    )

    include(GoogleTest)
    gtest_discover_tests(unit_tests)
endif()

#################################

