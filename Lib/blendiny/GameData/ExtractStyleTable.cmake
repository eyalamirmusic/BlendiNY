# Usage: cmake -DINPUT=<style.js> -DOUTPUT=<file> -P ExtractStyleTable.cmake
cmake_minimum_required(VERSION 3.31)

file(READ "${INPUT}" script)

string(REGEX MATCHALL "}\\)\\('[A-Za-z0-9+/]+=?=?'\\)" calls "${script}")
list(LENGTH calls num_calls)

if (NOT num_calls EQUAL 1)
    message(FATAL_ERROR
            "Expected one base64 style table in ${INPUT}, found ${num_calls}.\n"
            "If BlendiManhattan's pin moved, check what the file looks like now.")
endif ()

string(REGEX REPLACE "^}\\)\\('|'\\)$" "" table "${calls}")
string(LENGTH "${table}" num_characters)
math(EXPR num_extra_characters "${num_characters} % 4")

if (NOT num_extra_characters EQUAL 0)
    message(FATAL_ERROR
            "The style table in ${INPUT} is not valid base64: "
            "${num_characters} characters is not a multiple of four.")
endif ()

file(WRITE "${OUTPUT}" "${table}")
