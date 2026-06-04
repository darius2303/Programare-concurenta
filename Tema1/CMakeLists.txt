cmake_minimum_required(VERSION 3.16)

project(Tema1 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(app1 app1.c)
add_executable(app2 app2.c)
add_executable(app3 app3.c)

find_package(argtable3 CONFIG REQUIRED)
find_package(libconfig CONFIG REQUIRED)

target_link_libraries(app3 PRIVATE argtable3::argtable3 libconfig::libconfig)