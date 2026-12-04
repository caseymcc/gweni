#
#  Gweni
#  Copyright (c) 2010 Facepunch Studios
#  MIT License, see LICENSE
#
#  The consumer of gweni as a subproject (tests/subprojectConsumer.cmake
#  configures it with the tree's vcpkg toolchain and vcpkg_installed): a
#  project of its own, which takes gweni only as an app would, through
#  add_subdirectory(<gweni> gweni), gweni::gweni and gweni_add_resources, the
#  interface the installed package's gweniConfig.cmake gives
#  (tests/package/).
#
#  Configuring fails, with one subproject_consumer: line naming it, unless after
#  the add_subdirectory
#  - gweni_add_resources is a command;
#  - GWENI_RESOURCE_DIR is a directory;
#  - gweni_RENDER_OPENGL_CORE, gweni_RENDER_VULKAN and gweni_GL_ES are defined
#    and are EXPECT_RENDER_OPENGL_CORE, EXPECT_RENDER_VULKAN and EXPECT_GL_ES
#    (ON or OFF, which the script works out from the tree's options);
#  - on the web, app's link options preload GWENI_RESOURCE_DIR at /resources
#    with the licenses left out.
#  The script builds app_gweni_resources natively, and compiles nothing: main.cpp
#  is never built by the test.
#
cmake_minimum_required(VERSION 3.16)
project(gweni_subproject_consumer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

function(subproject_fail message)
    message(FATAL_ERROR "subproject_consumer: ${message}")
endfunction()

if(NOT GWENI_SOURCE OR NOT EXISTS "${GWENI_SOURCE}/CMakeLists.txt")
    subproject_fail("GWENI_SOURCE (${GWENI_SOURCE}) is not a gweni checkout")
endif()
add_subdirectory("${GWENI_SOURCE}" gweni)

# what find_package(gweni) gives, given by add_subdirectory too
if(NOT COMMAND gweni_add_resources)
    subproject_fail("gweni_add_resources is not defined after add_subdirectory(gweni)")
endif()
if(NOT GWENI_RESOURCE_DIR OR NOT IS_DIRECTORY "${GWENI_RESOURCE_DIR}")
    subproject_fail("GWENI_RESOURCE_DIR (${GWENI_RESOURCE_DIR}) is not a directory after add_subdirectory(gweni)")
endif()
foreach(name RENDER_OPENGL_CORE RENDER_VULKAN GL_ES)
    if(NOT DEFINED gweni_${name})
        subproject_fail("gweni_${name} is not defined after add_subdirectory(gweni)")
    endif()
    if(NOT gweni_${name} STREQUAL EXPECT_${name})
        subproject_fail("gweni_${name} is '${gweni_${name}}', not '${EXPECT_${name}}'")
    endif()
endforeach()
if(NOT TARGET gweni::gweni)
    subproject_fail("there is no gweni::gweni after add_subdirectory(gweni)")
endif()

add_executable(app main.cpp)
target_link_libraries(app PRIVATE gweni::gweni)
gweni_add_resources(app)

if(EMSCRIPTEN)
    get_target_property(link_options app LINK_OPTIONS)
    foreach(option
            "SHELL:--preload-file ${GWENI_RESOURCE_DIR}@/resources"
            "SHELL:--exclude-file *-LICENSE.txt")
        if(NOT option IN_LIST link_options)
            subproject_fail("app's LINK_OPTIONS [${link_options}] do not hold '${option}'")
        endif()
    endforeach()
elseif(NOT TARGET app_gweni_resources)
    subproject_fail("gweni_add_resources(app) made no app_gweni_resources target")
endif()
