cmake_minimum_required(VERSION 4.1...4.3)
project(poisson_bvp LANGUAGES CXX)

include(FetchContent)

FetchContent_Declare(
    tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.4.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(tomlplusplus)

FetchContent_Declare(
    exprtk
    GIT_REPOSITORY https://github.com/ArashPartow/exprtk.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(exprtk)

add_library(exprtk_header INTERFACE)
target_include_directories(exprtk_header INTERFACE ${exprtk_SOURCE_DIR})
add_library(exprtk::exprtk ALIAS exprtk_header)

add_executable(poisson_app
    src/main.cpp
)

target_include_directories(poisson_app PRIVATE include)
target_link_libraries(poisson_app PRIVATE exprtk::exprtk tomlplusplus::tomlplusplus)
