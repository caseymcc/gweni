#
#  Gweni
#  Copyright (c) 2010 Facepunch Studios
#  MIT License, see LICENSE
#
#  subproject_consumer (subproject_consumer_web in a web tree): an app taking
#  gweni with add_subdirectory gets the CMake interface the installed package's
#  gweniConfig.cmake gives (package_consumer, tests/package/): gweni_add_resources,
#  GWENI_RESOURCE_DIR and gweni_RENDER_OPENGL_CORE, gweni_RENDER_VULKAN and
#  gweni_GL_ES. Run as a cmake -P script (tests/CMakeLists.txt registers it in
#  every tree, label package natively and web on the web):
#
#      cmake -DSOURCE_DIR=<repo> -DCONSUMER_DIR=<tests/subproject>
#            -DSCRATCH_DIR=<dir> -DGENERATOR=<generator> -DBUILD_TYPE=<type>
#            -DTOOLCHAIN=<vcpkg.cmake> -DCHAINLOAD=<toolchain> -DTRIPLET=<triplet>
#            -DINSTALLED_DIR=<the tree's vcpkg_installed> -DC_COMPILER=... -DCXX_COMPILER=...
#            -DRENDER_OPENGL_CORE=<the tree's> -DRENDER_VULKAN=<..> -DGL_ES=<..>
#            [-DWEB=ON] -P subprojectConsumer.cmake
#
#  1. seeds a stray file into the inner gweni's staged resources
#     (<build>/gweni/share/gweni/resources/) and, natively, one into app's
#     resources/ (<build>/resources/);
#  2. configures tests/subproject/ (add_subdirectory of the checkout, the
#     tree's toolchain, triplet, compilers and vcpkg_installed with no manifest
#     install, the tree's renderer options), whose configure fails with its own
#     subproject_consumer: line unless the interface is there with the values
#     expected here: the tree's options as ON or OFF, gweni_GL_ES ON on the web
#     with the GL renderer (WebGL 2 is GLES 3.0, the option OFF there). Worked
#     out here from the options, not from gweni's own computation, so a check
#     of one against itself cannot pass;
#  3. natively builds app_gweni_resources alone (the mirror: no compiler runs);
#  4. fails unless the staged resources and, natively, app's resources/ hold
#     exactly the textured skin's 12 files (the list below, kept apart from
#     CMakeLists.txt's as packageConsumer.cmake keeps its own), each
#     byte-identical to the checkout's resources/, both stray files gone.
#
#  It needs no context and builds no gweni, so it takes no lock.
#

function(check_run what)
    execute_process(${ARGN} RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "subproject_consumer: ${what} failed (${status})")
    endif()
endfunction()

# a stale run must not be able to pass
file(REMOVE_RECURSE "${SCRATCH_DIR}")
set(build "${SCRATCH_DIR}/build")
set(stage "${build}/gweni/share/gweni/resources")
set(app_resources "${build}/resources")

# 1. stray files a mirror must remove
file(WRITE "${stage}/stray-stage.txt" "not one of the skin's files\n")
if(NOT WEB)
    file(WRITE "${app_resources}/stray-app.txt" "not one of the skin's files\n")
endif()

# what the package's gweniConfig.cmake would say for this tree
foreach(name RENDER_OPENGL_CORE RENDER_VULKAN GL_ES)
    if(${name})
        set(option_${name} ON)
    else()
        set(option_${name} OFF)
    endif()
    set(expect_${name} ${option_${name}})
endforeach()
if(WEB AND RENDER_OPENGL_CORE)
    set(expect_GL_ES ON)
endif()

# 2. the configure
set(configure_args
    -S "${CONSUMER_DIR}" -B "${build}" -G "${GENERATOR}"
    "-DCMAKE_BUILD_TYPE=${BUILD_TYPE}"
    "-DCMAKE_TOOLCHAIN_FILE=${TOOLCHAIN}"
    "-DVCPKG_TARGET_TRIPLET=${TRIPLET}"
    "-DVCPKG_INSTALLED_DIR=${INSTALLED_DIR}"
    -DVCPKG_MANIFEST_MODE=OFF
    "-DGWENI_SOURCE=${SOURCE_DIR}"
    "-DGWENI_RENDER_OPENGL_CORE=${option_RENDER_OPENGL_CORE}"
    "-DGWENI_RENDER_VULKAN=${option_RENDER_VULKAN}"
    "-DGWENI_GL_ES=${option_GL_ES}"
    "-DEXPECT_RENDER_OPENGL_CORE=${expect_RENDER_OPENGL_CORE}"
    "-DEXPECT_RENDER_VULKAN=${expect_RENDER_VULKAN}"
    "-DEXPECT_GL_ES=${expect_GL_ES}")
if(CHAINLOAD)
    list(APPEND configure_args "-DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=${CHAINLOAD}")
endif()
if(C_COMPILER)
    list(APPEND configure_args "-DCMAKE_C_COMPILER=${C_COMPILER}")
endif()
if(CXX_COMPILER)
    list(APPEND configure_args "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
endif()
check_run("configuring tests/subproject (add_subdirectory of ${SOURCE_DIR})"
    COMMAND "${CMAKE_COMMAND}" ${configure_args})

# 3. the mirror alone
if(NOT WEB)
    check_run("building app_gweni_resources"
        COMMAND "${CMAKE_COMMAND}" --build "${build}" --target app_gweni_resources)
endif()

# 4. exactly the skin's files, as the checkout has them
set(skin_files
    DefaultSkin.json DefaultSkin.png
    DejaVuSansMono-LICENSE.txt DejaVuSansMono.ttf DejaVuSansMono-Bold.ttf
    DejaVuSansMono-Oblique.ttf DejaVuSansMono-BoldOblique.ttf
    OpenSans-Bold.ttf OpenSans-BoldItalic.ttf OpenSans-Italic.ttf
    OpenSans-LICENSE.txt OpenSans.ttf)
list(SORT skin_files)
set(dirs "${stage}")
if(NOT WEB)
    list(APPEND dirs "${app_resources}")
endif()
set(problems "")
foreach(dir IN LISTS dirs)
    file(GLOB_RECURSE held RELATIVE "${dir}" "${dir}/*")
    list(SORT held)
    if(NOT held STREQUAL skin_files)
        string(APPEND problems "\n  ${dir} holds [${held}], not the skin's [${skin_files}]")
        continue()
    endif()
    foreach(file IN LISTS skin_files)
        file(SHA256 "${dir}/${file}" copy)
        file(SHA256 "${SOURCE_DIR}/resources/${file}" original)
        if(NOT copy STREQUAL original)
            string(APPEND problems "\n  ${dir}/${file} differs from resources/${file}")
        endif()
    endforeach()
endforeach()
if(problems)
    message(FATAL_ERROR "subproject_consumer: the resources are wrong:${problems}")
endif()
message(STATUS "subproject_consumer: ${dirs} hold the skin's files")
