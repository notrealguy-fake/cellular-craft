cmake_minimum_required(VERSION 3.20)
project(cellular_craft VERSION 0.1.0 LANGUAGES C)

# ---------------------------------------------------------------------------
# Language / warning configuration
# ---------------------------------------------------------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build" FORCE)
endif()

# CMake 4 removed compatibility with projects declaring cmake_minimum_required
# below 3.5.  GLFW 3.4 still declares an older minimum, so allow it.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(
        -Wall -Wextra -Wpedantic
        -Werror=implicit-function-declaration
        -Werror=incompatible-pointer-types
        -Werror=int-conversion
        -Werror=return-type
        -Wshadow -Wpointer-arith -Wstrict-prototypes
        -Wmissing-prototypes -Wmissing-declarations
    )
endif()

option(CC_ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan" OFF)
if(CC_ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g -O1)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------------------------------------------------
# Output directories
# ---------------------------------------------------------------------------
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
foreach(_cfg DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${_cfg} ${CMAKE_BINARY_DIR}/lib)
endforeach()

# ---------------------------------------------------------------------------
# Third-party dependencies
# ---------------------------------------------------------------------------
include(FetchContent)

# zlib 1.3.1 (network packet compression)
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG        v1.3.1
    GIT_SHALLOW    TRUE
)
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(zlib)

# GLFW 3.4 (windowing + input + GL context)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE
)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# GLAD 2 generated OpenGL 3.3 core loader (vendored; no generator needed)
set(GLAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad)
add_library(glad STATIC ${GLAD_DIR}/src/gl.c)
target_include_directories(glad PUBLIC ${GLAD_DIR}/include)

# ---------------------------------------------------------------------------
# Core library (everything except the program entry point)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS "src/*.c")
list(FILTER CORE_SOURCES EXCLUDE REGEX "[/\\\\]main\\.c$")

add_library(cellular_craft_core STATIC ${CORE_SOURCES})
target_include_directories(cellular_craft_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)
target_link_libraries(cellular_craft_core PUBLIC glfw glad zlib)

if(WIN32)
    target_link_libraries(cellular_craft_core PUBLIC opengl32 gdi32 user32 shell32 ws2_32)
elseif(APPLE)
    target_link_libraries(cellular_craft_core PUBLIC
        "-framework OpenGL" "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
else()
    target_link_libraries(cellular_craft_core PUBLIC GL X11 pthread dl m)
endif()

# ---------------------------------------------------------------------------
# Main executable
# ---------------------------------------------------------------------------
add_executable(cellular_craft src/main.c)
target_link_libraries(cellular_craft PRIVATE cellular_craft_core)

# ---------------------------------------------------------------------------
# Texture atlas generator (POSIX-only directory walker; opt-in)
# ---------------------------------------------------------------------------
option(CC_BUILD_ATLAS_TOOL "Build the texture atlas generator" OFF)
if(CC_BUILD_ATLAS_TOOL)
    add_executable(generate_atlas tools/generate_atlas.c)
    target_include_directories(generate_atlas PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party
        ${GLAD_DIR}/include
    )
    target_link_libraries(generate_atlas PRIVATE glad)
    if(WIN32)
        target_link_libraries(generate_atlas PRIVATE opengl32)
    endif()

    add_custom_target(generate_atlas_target
        COMMAND generate_atlas
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Generating texture atlas from assets/textures/"
        DEPENDS generate_atlas
    )
endif()

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# ---------------------------------------------------------------------------
# Asset helpers
# ---------------------------------------------------------------------------
add_custom_target(extract_assets
    COMMAND python ${CMAKE_CURRENT_SOURCE_DIR}/extract_assets.py
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Extracting textures and sounds from Minecraft 26.3 jar"
)

add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets
    COMMENT "Copying assets to build directory"
)

install(TARGETS cellular_craft DESTINATION bin)
