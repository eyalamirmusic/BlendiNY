# Usage: cmake -DINPUT=<file> -DOUTPUT=<file> -DMEMBER=<name> -P RemoveJsonMember.cmake
cmake_minimum_required(VERSION 3.31)

file(READ "${INPUT}" json)

string(JSON member_type ERROR_VARIABLE error TYPE "${json}" "${MEMBER}")

if (error)
    message(FATAL_ERROR
            "Cannot remove '${MEMBER}' from ${INPUT}: ${error}\n"
            "If BlendiManhattan's pin moved, check what its data looks like now.")
endif ()

string(JSON trimmed REMOVE "${json}" "${MEMBER}")

# JSON strings cannot contain a raw newline, so this only strips indentation.
string(REGEX REPLACE "\n[\t ]*" "" trimmed "${trimmed}")

file(WRITE "${OUTPUT}" "${trimmed}")
