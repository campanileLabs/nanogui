cmake_minimum_required(VERSION 3.21)

# Top-level entry point for the two NanoGUI libraries. Each build directory
# builds exactly one of them: they both define a target called "nanogui".
#
#   cmake --preset metal  && cmake --build --preset metal    -> build-metal/
#   cmake --preset vulkan && cmake --build --preset vulkan   -> build-vulkan/

# Must be set before project(); matches metal/'s own default.
if (NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET AND NANOGUI_BACKEND STREQUAL "Metal")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0)
endif()

project(nanogui_all LANGUAGES C CXX)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Python bindings are opt-in (-DNANOGUI_BUILD_PYTHON=ON). metal/'s need
# Python 3.10 or newer.
set(NANOGUI_BUILD_PYTHON OFF CACHE BOOL "Build a Python plugin for NanoGUI?")

if (NANOGUI_BACKEND STREQUAL "Metal")
  if (NOT APPLE)
    message(FATAL_ERROR "The Metal backend requires macOS.")
  endif()
  # metal/ enables these itself, but CMake needs it done at the top level.
  enable_language(OBJC OBJCXX)
  set(NANOGUI_SOURCE_SUBDIR metal)
elseif (NANOGUI_BACKEND STREQUAL "Vulkan")
  set(NANOGUI_VULKAN_BACKEND ON CACHE BOOL "Use Vulkan backend?")
  set(NANOGUI_SOURCE_SUBDIR vulkan)
else()
  message(FATAL_ERROR "Set -DNANOGUI_BACKEND=Metal or -DNANOGUI_BACKEND=Vulkan, "
    "or use: cmake --preset metal / cmake --preset vulkan")
endif()

# Library, examples and icons all end up in <build dir>/bin.
add_subdirectory(${NANOGUI_SOURCE_SUBDIR} bin)
