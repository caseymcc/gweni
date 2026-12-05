#
#  Gweni
#  Copyright (c) 2010 Facepunch Studios
#  MIT License, see LICENSE
#
#  ControlTest's --terminal-cmd (examples/openglcore/terminalPty.h), run as a
#  cmake -P script (tests/CMakeLists.txt registers it as
#  controltest_terminal_pty, and _vulkan):
#
#      cmake -DCONTROLTEST=<ControlTest> -DSCRATCH_DIR=<dir> -P terminalPty.cmake
#
#  Output: a program run in TerminalDemo's pty that writes coloured text, moves
#  the cursor and prints TERM and `stty size` must leave exactly those rows on
#  the Terminal's screen, its pty the size of the terminal's grid, its exit
#  status reported. Input: a program that reads a line gets the text typed
#  into the focused Terminal (--type, --key return) and the Return as the
#  line's end.
#

foreach(var CONTROLTEST SCRATCH_DIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "terminalPty.cmake: pass -D${var}=...")
    endif()
endforeach()

file(REMOVE_RECURSE "${SCRATCH_DIR}")
file(MAKE_DIRECTORY "${SCRATCH_DIR}")

set(failures "")

# Runs ControlTest with the extra arguments; its stdout in <out>
function(run_pty out)
    execute_process(
        COMMAND "${CONTROLTEST}" --headless --control TerminalDemo ${ARGN}
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "ControlTest ${ARGN} exited ${result}:\n${output}\n${errors}")
    endif()
    message(STATUS "ControlTest ${ARGN}:\n${output}")
    set(${out} "${output}" PARENT_SCOPE)
endfunction()

function(expect output line)
    string(FIND "${output}" "${line}\n" at)
    if(at LESS 0)
        set(failures "${failures}\n  no line '${line}'" PARENT_SCOPE)
    endif()
endfunction()

# the programs, as scripts: a ";" in an argument would split it
file(WRITE "${SCRATCH_DIR}/output.sh" [=[
printf '\033[1;32mgweni-pty-ok\033[0m\n\033[4;10Hat row 3\n'
printf '%s %s\n' "$TERM" "$(stty size)"
exit 3
]=])
file(WRITE "${SCRATCH_DIR}/input.sh" [=[
read line
printf 'got <%s>\n' "$line"
]=])

run_pty(output --terminal-cmd "sh ${SCRATCH_DIR}/output.sh" --shot "${SCRATCH_DIR}/output.png")

expect("${output}" "terminal-cmd: row 0: gweni-pty-ok")
expect("${output}" "terminal-cmd: row 3:          at row 3")
expect("${output}" "terminal-cmd: exit=3")
if(output MATCHES "terminal-cmd: grid=([0-9]+)x([0-9]+)\n")
    expect("${output}" "terminal-cmd: row 4: xterm-256color ${CMAKE_MATCH_1} ${CMAKE_MATCH_2}")
else()
    set(failures "${failures}\n  no grid line")
endif()
# nothing else on the screen but the end's line
string(REGEX MATCHALL "terminal-cmd: row [0-9]+:" rows "${output}")
list(LENGTH rows count)
if(NOT count EQUAL 4)
    set(failures "${failures}\n  ${count} rows not blank, not 4 (the three and the end's)")
endif()

run_pty(input --terminal-cmd "sh ${SCRATCH_DIR}/input.sh" --type "typed é" --key return --frames 1)

expect("${input}" "terminal-cmd: row 1: got <typed é>")
expect("${input}" "terminal-cmd: exit=0")

if(failures)
    message(FATAL_ERROR "terminalPty.cmake:${failures}")
endif()
message(STATUS "terminalPty.cmake: passed")
