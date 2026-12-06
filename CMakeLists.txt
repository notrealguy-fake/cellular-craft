cmake_minimum_required(VERSION 3.20)
project(cellular_craft VERSION 0.1.0 LANGUAGES C)

# C11 standard, strict warnings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Default build type is Debug if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build" FORCE)
endif()

# Warning flags (shared)
set(COMMON_WARNING_FLAGS "-Wall -Wextra -Wpedantic -Werror=implicit-function-declaration -Werror=incompatible-pointer-types -Werror=int-conversion -Werror=return-type -Werror=format=2 -Wshadow -Wpointer-arith -Wcast-align -Wstrict-prototypes -Wmissing-prototypes -Wmissing-declarations -Wredundant-decls -Wnested-externs -Winline -Wvla -Wdouble-promotion -Wformat-overflow=2 -Wformat-truncation=2")

# Debug configuration: sanitizers + debug info, no optimization
set(CMAKE_C_FLAGS_DEBUG "${COMMON_WARNING_FLAGS} -fsanitize=address,undefined -g -O0 -fno-omit-frame-pointer")

# Release configuration: optimization + warnings as errors
set(CMAKE_C_FLAGS_RELEASE "${COMMON_WARNING_FLAGS} -O2 -DNDEBUG")

# Linker flags for sanitizers in Debug
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "-fsanitize=address,undefined")

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ---------------------------------------------------------------------------
# Third-party dependencies via FetchContent
# ---------------------------------------------------------------------------
include(FetchContent)

# zlib for compression (Login Set Compression)
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG        v1.3.1
    GIT_SHALLOW    TRUE
)
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(zlib)

# GLFW 3.4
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

# GLAD (OpenGL loader) - generate for core profile 3.3+
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG        v0.1.36
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(glad)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${glad_SOURCE_DIR}/include)
include_directories(${zlib_SOURCE_DIR})

# Source files
file(GLOB_RECURSE SOURCES "src/*.c")
file(GLOB_RECURSE TOOL_SOURCES "tools/*.c")

# Main executable
add_executable(cellular_craft ${SOURCES})
target_link_libraries(cellular_craft PRIVATE glfw glad zlib)

# Atlas generator tool
add_executable(generate_atlas tools/generate_atlas.c)
target_link_libraries(generate_atlas PRIVATE glad)
target_include_directories(generate_atlas PRIVATE ${glad_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Custom target to generate atlas
add_custom_target(generate_atlas_target
    COMMAND generate_atlas
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Generating texture atlas from assets/textures/"
    DEPENDS generate_atlas
)

# Platform-specific system libraries
if(WIN32)
    target_link_libraries(cellular_craft PRIVATE opengl32 gdi32 user32 shell32)
elseif(APPLE)
    target_link_libraries(cellular_craft PRIVATE "-framework OpenGL" "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
elseif(UNIX)
    target_link_libraries(cellular_craft PRIVATE GL X11 pthread dl z)
endif()

# Enable testing
enable_testing()

# Add tests directory
add_subdirectory(tests)

# Asset extraction target (extract from Minecraft 26.3 jar)
add_custom_target(extract_assets
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/extract_assets.py
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Extracting textures and sounds from Minecraft 26.3 jar"
    DEPENDS extract_assets.py
)

# Asset copy target (copy extracted assets to build directory)
add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets
    COMMENT "Copying assets to build directory"
    DEPENDS extract_assets
)

# Atlas generation target
add_custom_target(generate_atlas_target
    COMMAND generate_atlas
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Generating texture atlas from assets/textures/"
    DEPENDS generate_atlas
)

# Main executable
add_executable(cellular_craft ${SOURCES})
target_link_libraries(cellular_craft PRIVATE glfw glad zlib)

# Atlas generator tool
add_executable(generate_atlas tools/generate_atlas.c)
target_link_libraries(generate_atlas PRIVATE glad)
target_include_directories(generate_atlas PRIVATE ${glad_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Custom target to generate atlas
add_custom_target(generate_atlas_target
    COMMAND generate_atlas
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Generating texture atlas from assets/textures/"
    DEPENDS generate_atlas
)

# Install target (optional)
install(TARGETS cellular_craft DESTINATION bin)