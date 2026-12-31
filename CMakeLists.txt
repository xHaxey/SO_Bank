cmake_minimum_required(VERSION 3.16)

project(project_so LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_compile_options(-Wall -Wextra -Wpedantic)

add_library(BankCore STATIC Logger.cpp)

add_executable(Biletomat Biletomat.cpp)
add_executable(DKB       DKB.cpp)
add_executable(DKI       DKI.cpp)
add_executable(DKZ       DKZ.cpp)
add_executable(Dyrektor  Dyrektor.cpp CLI.cpp)
add_executable(EKH       EKH.cpp)
add_executable(Kasjer    Kasjer.cpp)
add_executable(Klient    Klient.cpp)

target_link_libraries(Klient PRIVATE BankCore Threads::Threads)
target_link_libraries(Dyrektor PRIVATE BankCore Threads::Threads)
target_link_libraries(Kasjer PRIVATE BankCore)
target_link_libraries(Biletomat PRIVATE BankCore)
target_link_libraries(DKI PRIVATE BankCore)
target_link_libraries(DKB PRIVATE BankCore)
target_link_libraries(DKZ PRIVATE BankCore)
target_link_libraries(EKH PRIVATE BankCore)
