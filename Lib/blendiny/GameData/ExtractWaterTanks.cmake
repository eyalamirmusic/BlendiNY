# Usage: cmake -DINPUT=<roofs.js> -DOUTPUT=<file> -P ExtractWaterTanks.cmake
cmake_minimum_required(VERSION 3.31)

file(READ "${INPUT}" script)

set(list_start "const tanks=new Map()\n let id=1000000\n for(const token of `")
string(FIND "${script}" "${list_start}" start)

if (start EQUAL -1)
    message(FATAL_ERROR
            "Found no list of water tanks in ${INPUT}.\n"
            "If BlendiManhattan's pin moved, check what the file looks like now.")
endif ()

string(LENGTH "${list_start}" start_length)
math(EXPR start "${start} + ${start_length}")
string(SUBSTRING "${script}" ${start} -1 rest)
string(FIND "${rest}" "`" length)
string(SUBSTRING "${rest}" 0 ${length} tanks)
string(STRIP "${tanks}" tanks)

if (NOT tanks MATCHES "^[0-9a-z \n]+$")
    message(FATAL_ERROR
            "The list of water tanks in ${INPUT} is not only base-36 numbers.")
endif ()

file(WRITE "${OUTPUT}" "${tanks}")
