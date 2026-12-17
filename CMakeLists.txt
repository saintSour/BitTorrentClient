cmake_minimum_required(VERSION 3.15)

project(mytorrent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#################################

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS program_options)
find_package(OpenSSL REQUIRED)

#################################

set(SOURCES 
    src/bencode.cpp
    src/file_storage.cpp
    src/peer_session.cpp
    src/piece_manager.cpp
    src/torrent_file.cpp
    src/tracker.cpp

    src/main.cpp
)


add_executable(${PROJECT_NAME}
    ${SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE 
    include
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Threads::Threads
    Boost::headers
    Boost::program_options
    OpenSSL::SSL
    OpenSSL::Crypto
)
