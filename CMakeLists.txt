cmake_minimum_required(VERSION 3.24)
project(VibeCraftSuite VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4
)
FetchContent_MakeAvailable(glfw)

find_package(OpenGL REQUIRED)

add_executable(VibeCraftLauncher Launcher/main.cpp)
target_link_libraries(VibeCraftLauncher PRIVATE glfw)
if(WIN32)
  target_link_libraries(VibeCraftLauncher PRIVATE shell32)
endif()

add_executable(VibeCraft Game/main.cpp)
target_link_libraries(VibeCraft PRIVATE glfw OpenGL::GL)
