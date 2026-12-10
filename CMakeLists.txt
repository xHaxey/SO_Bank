cmake_minimum_required(VERSION 3.16)

project(project_so)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(Biletomat Biletomat.cpp)
add_executable(DKB       DKB.cpp)
add_executable(DKI       DKI.cpp)
add_executable(DKZ       DKZ.cpp)
add_executable(Dyrektor  Dyrektor.cpp)
add_executable(EKH       EKH.cpp)
add_executable(Kasjer    Kasjer.cpp)