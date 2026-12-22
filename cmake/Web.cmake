# Browser build, included by the main CMakeLists.txt when using Emscripten.
#
# SDL3 comes from Emscripten's own ports. SDL3_image is not needed because SDL3
# can read PNG files, OpenGL is emulated by src/web/GLCompat.cpp, and browsers
# do not allow the UDP sockets that the network code uses.

option(
    CARWORLD_WEB_SINGLE_FILE
    "Put the whole web version in index.html, which also works without a server"
    OFF
)

add_executable(carworld ${CARWORLD_SOURCES} src/web/GLCompat.cpp)

target_compile_features(carworld PRIVATE cxx_std_17)
target_include_directories(carworld PRIVATE src)
target_compile_definitions(carworld PRIVATE CARWORLD_ENABLE_NETWORKING=0)

target_compile_options(
    carworld
    PRIVATE
        -Wall
        -Wextra
        --use-port=sdl3
        -fexceptions
)
target_link_options(
    carworld
    PRIVATE
        --use-port=sdl3
        -fexceptions
        -sMIN_WEBGL_VERSION=2
        -sMAX_WEBGL_VERSION=2
        -sALLOW_MEMORY_GROWTH
        -sEXPORTED_RUNTIME_METHODS=ccall
        -sMINIFY_HTML=0
        "SHELL:--shell-file \"${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html\""
)

if(CARWORLD_WEB_SINGLE_FILE)
    target_link_options(
        carworld
        PRIVATE
            -sSINGLE_FILE
            -sSINGLE_FILE_BINARY_ENCODE=0
            "SHELL:--embed-file \"${CMAKE_CURRENT_SOURCE_DIR}/data@data\""
    )
else()
    target_link_options(
        carworld
        PRIVATE
            "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/data@data\""
    )
endif()

# The site consists of index.html, index.js, index.wasm and index.data
set_target_properties(
    carworld
    PROPERTIES
        OUTPUT_NAME index
        SUFFIX .html
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/site"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
)
