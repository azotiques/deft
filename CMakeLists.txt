cmake_minimum_required(VERSION 3.20)
project(deft LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(socket_lib
    src/lib/socket.cpp
    src/lib/util.cpp
)

target_include_directories(socket_lib PUBLIC
    ${PROJECT_SOURCE_DIR}/src/lib
)

add_executable(deft-server
    src/main.cpp
)

add_executable(deft-client
    src/client.cpp
)

target_link_libraries(deft-server PRIVATE socket_lib)
target_link_libraries(deft-client PRIVATE socket_lib)

target_compile_options(socket_lib PRIVATE
    -Wall -Wextra -Wpedantic
)

target_compile_options(deft-server PRIVATE
    -Wall -Wextra -Wpedantic
)

target_compile_options(deft-client PRIVATE
    -Wall -Wextra -Wpedantic
)
