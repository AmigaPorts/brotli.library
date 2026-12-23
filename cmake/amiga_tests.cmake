# Tests of the Amiga build, under volamos. They have the names of the build and the CPU
# they run on: `ctest --preset amiga -R 68020-on-68060` runs one set. The programs are
# found when ctest runs, so that this can be on another system than the build.
set(VOLAMOS volamos CACHE STRING "The volamos command")
set(HOST_CLIENT ${PROJECT_SOURCE_DIR}/build/host/host_client CACHE STRING
    "host_client of the host build, which exchanges files with the Amiga build")

set(TESTS ${PROJECT_SOURCE_DIR}/tests)
set(EXPECT ${PROJECT_SOURCE_DIR}/cmake/expect.cmake)

add_test(NAME vectors COMMAND python3 ${TESTS}/check_vectors.py ${SFD} ${TESTS}/test_library.c)

# Directories with brotli.library alone, and beside a packer of another release.
foreach(cpu 68000 68020)
    set(bin ${PROJECT_BINARY_DIR}/${cpu})
    add_custom_command(
        OUTPUT ${bin}/alone/brotli.library ${bin}/other/brotli.library
        COMMAND ${CMAKE_COMMAND} -E make_directory ${bin}/alone ${bin}/other
        COMMAND ${CMAKE_COMMAND} -E copy ${bin}/brotli.library ${bin}/alone/
        COMMAND ${CMAKE_COMMAND} -E copy ${bin}/brotli.library ${bin}/other/
        DEPENDS brotli-${cpu}
        VERBATIM)
    add_custom_target(copies-${cpu} ALL DEPENDS ${bin}/alone/brotli.library ${bin}/other/brotli.library)
endforeach()

# run_test(NAME [RC code] [LIBS dir] [PLAIN] COMMAND program [argument...])
# Uses `cpu`, `run`, `bin` and `work`. The program has a caller stack of 4 KB, and
# without PLAIN its memory use is checked.
function(run_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "PLAIN" "RC;LIBS" "COMMAND")
    if(NOT arg_LIBS)
        set(arg_LIBS ${bin})
    endif()
    set(command ${VOLAMOS} --cpu ${run} --libs-dir ${arg_LIBS} -V WORK:${work} -V CORPUS:${TESTS}/corpus
                --cwd WORK: --stack 4096)
    if(NOT arg_PLAIN)
        list(APPEND command --sanitize --sanitize-lowmem --sanitize-wild --dirty-heap)
    endif()
    list(APPEND command ${arg_COMMAND})
    if(arg_RC)
        set(command cmake -DRC=${arg_RC} -P ${EXPECT} -- ${command})
    endif()
    add_test(NAME ${cpu}-on-${run}.${name} COMMAND ${command} WORKING_DIRECTORY ${work})
endfunction()

# host_test(NAME COMMAND...)
function(host_test name)
    add_test(NAME ${cpu}-on-${run}.${name} COMMAND ${ARGN} WORKING_DIRECTORY ${work})
endfunction()

# after(NAME OTHER...): NAME needs the files of the others.
function(after name)
    list(TRANSFORM ARGN PREPEND ${cpu}-on-${run}.)
    set_tests_properties(${cpu}-on-${run}.${name} PROPERTIES DEPENDS "${ARGN}")
endfunction()

# The 68020 build must also run on a 68040 and a 68060.
foreach(pair 68000/68000 68020/68020 68020/68040 68020/68060)
    string(REPLACE "/" ";" pair ${pair})
    list(GET pair 0 cpu)
    list(GET pair 1 run)
    set(bin ${PROJECT_BINARY_DIR}/${cpu})
    set(work ${PROJECT_BINARY_DIR}/run/${cpu}-on-${run})
    file(MAKE_DIRECTORY ${work})

    run_test(library COMMAND ${bin}/test_library)
    run_test(cxx COMMAND ${bin}/test_cxx)
    run_test(tasks COMMAND ${bin}/test_tasks)
    run_test(corpus COMMAND ${bin}/test_corpus CORPUS:)

    # Without the packer, and with one from another release.
    run_test(no-packer PLAIN LIBS ${bin}/alone COMMAND ${bin}/test_library missing)
    run_test(other-packer PLAIN LIBS ${bin}/other COMMAND ${bin}/test_library missing)

    # Started as programs, the libraries do nothing.
    run_test(execute-brotli PLAIN RC 255 COMMAND ${bin}/brotli.library)
    run_test(execute-brotlienc PLAIN RC 255 COMMAND ${bin}/brotlienc.library)

    # The host and the Amiga read each other's files, which are the same.
    host_test(host-writes ${HOST_CLIENT} write host.br)
    run_test(amiga-reads COMMAND ${bin}/test_library read host.br)
    run_test(amiga-writes COMMAND ${bin}/test_library write amiga.br)
    host_test(host-reads ${HOST_CLIENT} read amiga.br)
    host_test(same-files cmake -E compare_files host.br amiga.br)
    after(amiga-reads host-writes)
    after(host-reads amiga-writes)
    after(same-files host-writes amiga-writes)

    set(unbrotli ${PROJECT_BINARY_DIR}/68000/unbrotli)
    run_test(example-9 COMMAND ${unbrotli} CORPUS:text-9.br WORK:nine.txt)
    run_test(example-1 COMMAND ${unbrotli} CORPUS:text-1.br WORK:one.txt)
    host_test(example-same cmake -E compare_files nine.txt one.txt)
    after(example-same example-9 example-1)
    run_test(example-cut PLAIN RC 20 COMMAND ${unbrotli} CORPUS:cut-data.br WORK:cut.txt)
endforeach()

# The 68020 build on a 68000: neither library opens, and nothing crashes.
set(cpu 68020)
set(run 68000)
set(bin ${PROJECT_BINARY_DIR}/68020)
set(work ${PROJECT_BINARY_DIR}/run/68020-on-68000)
file(MAKE_DIRECTORY ${work})
run_test(refuses PLAIN COMMAND ${PROJECT_BINARY_DIR}/68000/test_oldcpu)

# Also for slow machines.
get_property(tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${tests} PROPERTIES TIMEOUT 3000)
