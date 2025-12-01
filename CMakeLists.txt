cmake_minimum_required(VERSION 3.10)
project(skey_protocol)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(BIN_DIR ${CMAKE_BINARY_DIR}/bin)

find_package(nlohmann_json REQUIRED)
find_package(OpenSSL REQUIRED)

add_library(skey_utils STATIC
    common/skey_utils.cpp
    common/skey_utils.h
)

target_link_libraries(skey_utils PUBLIC
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
)
target_include_directories(skey_utils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common)

add_executable(server
    server/server.h
    server/server.cpp
    server/main.cpp
)

target_link_libraries(server skey_utils)

add_executable(client
    client/client.h
    client/client.cpp
    client/main.cpp
)

target_link_libraries(client skey_utils)

set_target_properties(server client PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${BIN_DIR}
)