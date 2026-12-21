cmake_minimum_required(VERSION 3.16)

project(project_so LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_compile_options(-Wall -Wextra -Wpedantic)

add_executable(Biletomat Biletomat.cpp)
add_executable(DKB       DKB.cpp)
add_executable(DKI       DKI.cpp)
add_executable(DKZ       DKZ.cpp)
add_executable(Dyrektor  Dyrektor.cpp CLI.cpp)
add_executable(EKH       EKH.cpp)
add_executable(Kasjer    Kasjer.cpp)

target_link_libraries(Dyrektor PRIVATE Threads::Threads)
