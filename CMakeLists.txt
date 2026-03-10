cmake_minimum_required(VERSION 3.24)
project(Moteur3D VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Vulkan SDK
find_package(Vulkan REQUIRED)

# Third-party dependencies
add_subdirectory(ThirdParty)

# Engine library
add_subdirectory(Engine)

# Sandbox executable
add_subdirectory(Sandbox)
