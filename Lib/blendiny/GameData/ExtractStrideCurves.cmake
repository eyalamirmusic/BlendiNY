# Usage: cmake -DINPUT=<walkers.js> -DOUTPUT=<file> -P ExtractStrideCurves.cmake
# Writes a line of nine numbers for each of the 17 channels of the four walks.
cmake_minimum_required(VERSION 3.31)

file(READ "${INPUT}" script)

set(table_start "const strideLibrary=[")
string(FIND "${script}" "${table_start}" start)
string(FIND "${script}" "const cycleSamples=" end)

if (start EQUAL -1 OR end LESS start)
    message(FATAL_ERROR
            "Found no table of recorded strides in ${INPUT}.\n"
            "If BlendiManhattan's pin moved, check what the file looks like now.")
endif ()

math(EXPR length "${end} - ${start}")
string(SUBSTRING "${script}" ${start} ${length} table)
string(REPLACE "${table_start}" "" table "${table}")
string(REGEX REPLACE "//[^\n]*" "" table "${table}")
string(REGEX REPLACE "[ \t\r\n]" "" table "${table}")

# CMake does not split lists inside square brackets.
string(REPLACE "[" "(" table "${table}")
string(REPLACE "]" ")" table "${table}")

string(REPEAT ",-?[0-9]+" 8 further_numbers)
string(REGEX MATCHALL "\\(-?[0-9]+${further_numbers}\\)" curves "${table}")
list(LENGTH curves num_curves)
string(REGEX REPLACE "[^0-9]+" ";" all_numbers "${table}")
list(REMOVE_ITEM all_numbers "")
list(LENGTH all_numbers num_numbers)

if (NOT num_curves EQUAL 68 OR NOT num_numbers EQUAL 612)
    message(FATAL_ERROR
            "Expected 68 curves of nine numbers in ${INPUT}, found "
            "${num_curves} curves and ${num_numbers} numbers.")
endif ()

list(JOIN curves "\n" lines)
string(REGEX REPLACE "[()]" "" lines "${lines}")
file(WRITE "${OUTPUT}" "${lines}\n")
