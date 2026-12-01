cmake_minimum_required(VERSION 3.20)
project(host_tests C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Stage the real production sources into a header-free directory: the C
# preprocessor searches the .c file's own directory before -I paths, so
# compiling them in place would pick up the real display.h / main.h.
set(SOURCE_MAIN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../source/main)
set(STAGE_DIR ${CMAKE_BINARY_DIR}/staged)
file(MAKE_DIRECTORY ${STAGE_DIR})
set(STAGED_SOURCES
    midi_helper.c
    midi_helper_tonex.c
    midi_helper_valeton.c
    tonex_params.c
    valeton_params.c
)
set(STAGED_FILES "")
foreach(src IN LISTS STAGED_SOURCES)
    configure_file(${SOURCE_MAIN_DIR}/${src} ${STAGE_DIR}/${src} COPYONLY)
    list(APPEND STAGED_FILES ${STAGE_DIR}/${src})
endforeach()

add_library(catch2 STATIC third_party/catch2/catch_amalgamated.cpp)
target_include_directories(catch2 PUBLIC third_party/catch2)

add_library(under_test STATIC ${STAGED_FILES} stub_impl.c)
target_include_directories(under_test PUBLIC
    stubs
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SOURCE_MAIN_DIR})

add_executable(host_tests
    test_midi_helper.cpp
    test_midi_tonex.cpp
    test_midi_valeton.cpp
)
target_link_libraries(host_tests PRIVATE under_test catch2)

enable_testing()
add_test(NAME host_tests COMMAND host_tests)