cmake_minimum_required(VERSION 3.16)
project(SmartParking VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

file(GLOB_RECURSE LIB_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM LIB_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(smartparking_core STATIC ${LIB_SOURCES})
target_include_directories(smartparking_core PUBLIC include)
target_link_libraries(smartparking_core PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(smartparking_core PRIVATE /W4 /utf-8)
else()
  target_compile_options(smartparking_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(smart_parking src/main.cpp)
target_link_libraries(smart_parking PRIVATE smartparking_core)

enable_testing()
add_executable(smart_parking_tests tests/tests.cpp)
target_link_libraries(smart_parking_tests PRIVATE smartparking_core)
add_test(NAME unit_tests COMMAND smart_parking_tests)
