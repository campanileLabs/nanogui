# Install script for directory: /Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/src/python

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/usr/local")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

# Set path to fallback-tool for dependency-resolution.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "/usr/bin/objdump")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE MODULE FILES "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/nanogui/nanogui_ext.abi3.so")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/nanogui_ext.abi3.so" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/nanogui_ext.abi3.so")
    execute_process(COMMAND /usr/bin/install_name_tool
      -delete_rpath "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal"
      -add_rpath "@loader_path"
      "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/nanogui_ext.abi3.so")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" -x "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/nanogui_ext.abi3.so")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE FILE FILES
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/__init__.py"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/formhelper.py"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/interop.py"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/__init__.pyi"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/glfw.pyi"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/icons.pyi"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/ituth273.pyi"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/nanovg.pyi"
    "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/../../nanogui/py.typed"
    )
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "/Volumes/Crucial X8/SoftwareProjects/User_Interface/nanogui-metal/nanogui/build-metal/src/python/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
