#
#  Gweni
#  Copyright (c) 2010 Facepunch Studios
#  MIT License, see LICENSE
#
#  The demo shell with every page built up front (--eager-pages), run as a
#  cmake -P script (tests/CMakeLists.txt registers it as
#  controltest_demo_eager_pages):
#
#      cmake -DCONTROLTEST=<ControlTest> -DSOURCE_DIR=<repo root> \
#            -P demoEagerPages.cmake
#
#  The shell builds a page the first time it is shown (controls::LazyPage), so
#  a run on Demo lays out and numbers only the page it shows. This one keeps
#  the whole tree's coverage: ControlTest --control Demo --eager-pages --stats
#  --require-one-pass --verify-layout at 1024x768 must exit 0 (every frame one
#  layout pass, every frame's layout the full one's), and its first frame must
#  create at least 5 times the controls the same run without --eager-pages
#  does, so the flag builds the pages (measured: 8891 against 878).
#

foreach(var CONTROLTEST SOURCE_DIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "demoEagerPages.cmake: pass -D${var}=...")
    endif()
endforeach()

# run(<name> <args>...): its first frame's created= in created_<name>
function(run name)
    execute_process(
        COMMAND "${CONTROLTEST}" --headless --control Demo --size 1024x768
            --stats --require-one-pass --verify-layout ${ARGN}
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message("${output}${errors}")
        message(FATAL_ERROR "demoEagerPages: FAIL: the ${name} run exited ${result}")
    endif()
    string(REGEX MATCH "frame=0 control=Demo [^\n]* created=([0-9]+)" first "${output}")
    if(NOT first)
        message("${output}")
        message(FATAL_ERROR "demoEagerPages: FAIL: the ${name} run printed no first frame")
    endif()
    set(created_${name} ${CMAKE_MATCH_1} PARENT_SCOPE)
endfunction()

run(eager --eager-pages)
run(lazy)

message("demoEagerPages: created eager=${created_eager} lazy=${created_lazy}")
math(EXPR least "${created_lazy} * 5")
if(created_eager LESS least)
    message(FATAL_ERROR "demoEagerPages: FAIL: --eager-pages created ${created_eager} controls in its first frame, under 5 times the lazy shell's ${created_lazy}")
endif()
