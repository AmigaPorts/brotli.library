# Tests the release archive: programs are built with the headers in it alone, and run
# with the libraries in it.
#   cmake -G Ninja -S tests/dist -B build/dist-test
cmake_minimum_required(VERSION 3.21)
# For the toolchain file: the CPU, FPU and C library are set below.
foreach(var M68K_CPU M68K_FPU M68K_CRT)
    set(${var} custom CACHE STRING "")
endforeach()
project(brotli_library_test LANGUAGES C CXX)
enable_testing()

cmake_path(SET ROOT NORMALIZE ${PROJECT_SOURCE_DIR}/../..)
set(ARCHIVE ${ROOT}/build/amiga/dist/brotli_library.lha CACHE FILEPATH "The release archive")
set(VOLAMOS volamos CACHE STRING "The volamos command")
find_program(LHA lha REQUIRED)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ARCHIVE})
set(DIST ${PROJECT_BINARY_DIR}/brotli_library)
file(REMOVE_RECURSE ${DIST})
execute_process(COMMAND ${LHA} xq ${ARCHIVE} WORKING_DIRECTORY ${PROJECT_BINARY_DIR} RESULT_VARIABLE result)
if(NOT result EQUAL 0 OR NOT EXISTS ${DIST}/Libs/brotli.library)
    message(FATAL_ERROR "cannot unpack ${ARCHIVE}: ${result}")
endif()

set(CMAKE_C_FLAGS_RELEASE "")
set(CMAKE_CXX_FLAGS_RELEASE "")
add_compile_options(-O2 -m68000 -msoft-float -Wall -Wextra)
add_link_options(-m68000 -msoft-float)
include_directories(${DIST}/Developer/include)
foreach(test test_library test_tasks test_corpus test_oldcpu)
    add_executable(${test} ${ROOT}/tests/${test}.c)
endforeach()
target_include_directories(test_library PRIVATE ${ROOT}/library)   # version.h
add_executable(test_cxx ${ROOT}/tests/test_cxx.cpp)
add_executable(unbrotli ${DIST}/Example/unbrotli.c)

# The 68000 unpacker beside the 68020 packer: on a 68000 as if there were none, and on a
# 68020 all of it.
file(COPY ${DIST}/Libs/68000/brotli.library ${DIST}/Libs/brotlienc.library
     DESTINATION ${PROJECT_BINARY_DIR}/mixed)

# run_test(NAME CPU LIBS COMMAND...)
function(run_test name cpu libs)
    set(work ${PROJECT_BINARY_DIR}/run/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} WORKING_DIRECTORY ${work}
        COMMAND ${VOLAMOS} --cpu ${cpu} --stack 4096 --libs-dir ${libs} -V WORK:${work}
                -V CORPUS:${ROOT}/tests/corpus --cwd WORK: ${ARGN})
    set_tests_properties(${name} PROPERTIES TIMEOUT 3000)
endfunction()

set(libs ${DIST}/Libs)
set(mixed ${PROJECT_BINARY_DIR}/mixed)
set(bin ${PROJECT_BINARY_DIR})
run_test(library   68020 ${libs} ${bin}/test_library)
run_test(cxx       68020 ${libs} ${bin}/test_cxx)
run_test(tasks     68020 ${libs} ${bin}/test_tasks)
run_test(corpus    68020 ${libs} ${bin}/test_corpus CORPUS:)
run_test(refuses   68000 ${libs} ${bin}/test_oldcpu)
run_test(bench     68020 ${libs} ${DIST}/Bench/bench QUICK)
file(COPY ${DIST}/Bench/bench.dat DESTINATION ${bin}/run/bench)
run_test(mixed-no-packer 68000 ${mixed} ${bin}/test_library missing)
run_test(mixed-corpus    68000 ${mixed} ${bin}/test_corpus CORPUS: unpack)
run_test(mixed-library   68020 ${mixed} ${bin}/test_library)
# The example as it is in the archive, and built from the source there.
run_test(example       68020 ${libs}  ${DIST}/Example/unbrotli CORPUS:text-9.br WORK:nine.txt)
run_test(mixed-example 68000 ${mixed} ${bin}/unbrotli CORPUS:text-9.br WORK:nine.txt)
add_test(NAME example-same COMMAND cmake -E compare_files
    ${bin}/run/example/nine.txt ${bin}/run/mixed-example/nine.txt)
set_tests_properties(example-same PROPERTIES DEPENDS "example;mixed-example")
