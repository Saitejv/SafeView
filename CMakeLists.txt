cmake_minimum_required(VERSION 3.24)
project(safeview_interposer LANGUAGES C CXX OBJC OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_subdirectory(interception-core)
add_subdirectory(browser-engine)
add_subdirectory(safeview-app)
add_subdirectory(tests)
