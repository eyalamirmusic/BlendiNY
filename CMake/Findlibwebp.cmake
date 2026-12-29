include(CPM)

# Call after find_package(eacp), for silence_target_warnings. Only `webpdecoder`
# is built, since nothing links the other targets.
CPMAddPackage(
        NAME libwebp
        GIT_REPOSITORY https://chromium.googlesource.com/webm/libwebp
        GIT_TAG v1.6.0
        EXCLUDE_FROM_ALL YES
        SYSTEM YES
        OPTIONS
            "WEBP_BUILD_ANIM_UTILS OFF"
            "WEBP_BUILD_CWEBP OFF"
            "WEBP_BUILD_DWEBP OFF"
            "WEBP_BUILD_GIF2WEBP OFF"
            "WEBP_BUILD_IMG2WEBP OFF"
            "WEBP_BUILD_VWEBP OFF"
            "WEBP_BUILD_WEBPINFO OFF"
            "WEBP_BUILD_LIBWEBPMUX OFF"
            "WEBP_BUILD_WEBPMUX OFF"
            "WEBP_BUILD_EXTRAS OFF"
            "WEBP_USE_THREAD OFF")

# libwebp's own include path has no <webp/decode.h> for this target. It has
# install rules, so CMake rejects a plain path inside the project's folder.
target_include_directories(webpdecoder SYSTEM INTERFACE
        "$<BUILD_INTERFACE:${libwebp_SOURCE_DIR}/src>")

foreach (target webpdecode webpdspdecode webputilsdecode webpdecoder)
    silence_target_warnings(${target})
endforeach ()
