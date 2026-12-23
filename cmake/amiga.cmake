# brotli.library, brotlienc.library, their tests and the release archive.
enable_language(CXX)

# The targets set the CPU, FPU and C library themselves.
foreach(var M68K_CPU M68K_FPU M68K_CRT)
    if(NOT "${${var}}" STREQUAL "custom")
        message(FATAL_ERROR "${var} must be \"custom\". The preset \"amiga\" sets it.")
    endif()
endforeach()

get_filename_component(TOOLCHAIN_BIN ${CMAKE_C_COMPILER} DIRECTORY)
find_program(SFDC sfdc HINTS ${TOOLCHAIN_BIN} REQUIRED)
find_program(LHA lha REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

include(${PROJECT_SOURCE_DIR}/cmake/CPM-init.cmake)

set(SFD ${PROJECT_SOURCE_DIR}/library/sfd/brotli_lib.sfd)
set(GEN ${PROJECT_BINARY_DIR}/gen)
file(MAKE_DIRECTORY ${GEN}/clib ${GEN}/inline ${GEN}/proto)

# ---- Files made from the SFD ----

# The headers for programs. AmigaPorts' function writes them to include/, and the
# corrected ones, which are used and released, go to gen/.
execute_process(COMMAND sfdc RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
if(NOT result MATCHES "^[0-9]+$")
    message(FATAL_ERROR "sfdc() needs ${TOOLCHAIN_BIN} in PATH")
endif()
sfdc(library/sfd/brotli_lib.sfd)
set(generated)
foreach(header clib/brotli_protos.h inline/brotli.h proto/brotli.h)
    add_custom_command(
        OUTPUT ${GEN}/${header}
        COMMAND ${CMAKE_COMMAND} -DINPUT=${PROJECT_BINARY_DIR}/include/${header} -DOUTPUT=${GEN}/${header}
                -P ${PROJECT_SOURCE_DIR}/cmake/correct_header.cmake
        DEPENDS ${PROJECT_BINARY_DIR}/include/${header} ${PROJECT_SOURCE_DIR}/cmake/correct_header.cmake
        VERBATIM)
    list(APPEND generated ${GEN}/${header})
endforeach()

# The library's side: its function table, and functions that take registers.
function(gates file mode)
    add_custom_command(
        OUTPUT ${GEN}/${file}
        COMMAND ${SFDC} -q --target=m68k-amigaos --mode=${mode} --gateprefix=gate_ --libarg=none
                -o ${GEN}/${file} ${SFD}
        DEPENDS ${SFD}
        VERBATIM)
    set(generated ${generated} ${GEN}/${file} PARENT_SCOPE)
endfunction()
gates(gates.c       gatestubs)
gates(gateproto.h   gateproto)
gates(functable.inc functable)

add_custom_command(
    OUTPUT ${GEN}/brotli.doc
    COMMAND ${Python3_EXECUTABLE} tools/make_autodoc.py ${SFD} autodocs/brotli.txt ${GEN}/brotli.doc
    DEPENDS tools/make_autodoc.py ${SFD} autodocs/brotli.txt
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    VERBATIM)
add_custom_target(generated ALL DEPENDS ${generated} ${GEN}/brotli.doc)

# ---- The libraries ----

set(CLIENT_INCLUDES ${PROJECT_SOURCE_DIR}/library ${PROJECT_SOURCE_DIR}/library/include ${GEN})
set(WARNINGS -Wall -Wextra)
# The 68020 build must also run on a 68060, which lacks the 64-bit multiply.
set(FLAGS_68020 -m68020-60 -msoft-float)
set(FLAGS_68000 -m68000 -msoft-float)
# The packer gets the dictionary from brotli.library.
set(LENT -DBROTLI_EXTERNAL_DICTIONARY_DATA)

# objects(NAME SOURCE... OPTIONS OPTION...)
function(objects name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;OPTIONS")
    add_library(${name} OBJECT ${arg_SOURCES})
    target_include_directories(${name} PRIVATE ${BROTLI_INCLUDES} ${CLIENT_INCLUDES})
    target_compile_options(${name} PRIVATE -O2 -fomit-frame-pointer ${WARNINGS} ${BROTLI_OPTIONS} ${arg_OPTIONS})
    add_dependencies(${name} generated)
endfunction()

# amiga_library(TARGET FILE CPU OBJECTS...): the objects are linked in this order.
function(amiga_library target file cpu)
    list(TRANSFORM ARGN REPLACE "(.+)" "$<TARGET_OBJECTS:\\1>")
    add_executable(${target} ${ARGN})
    cmake_path(GET file PARENT_PATH dir)
    cmake_path(GET file FILENAME name)
    set(map ${PROJECT_BINARY_DIR}/${file}.map)
    set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C OUTPUT_NAME ${name}
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${dir})
    target_link_options(${target} PRIVATE ${FLAGS_${cpu}} -nostartfiles -Wl,-Map,${map})
    target_link_libraries(${target} PRIVATE -lgcc -lc -lgcc)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -DMAP=${map} -DLIBRARY=$<TARGET_FILE:${target}>
                -P ${PROJECT_SOURCE_DIR}/cmake/check_map.cmake
        VERBATIM)
endfunction()

# Released: both libraries for the 68020, and brotli.library for the 68000. The packer
# also works on a 68000, but is too slow and large.
foreach(cpu 68000 68020)
    set(flags ${FLAGS_${cpu}})
    # The files with a library's init are for any CPU, so that it can check for its own.
    set(init -m68000)
    if(NOT cpu STREQUAL "68000")
        list(APPEND init -DNEEDS_68020)
    endif()
    set(upstream ${flags} ${UPSTREAM_OPTIONS} -fstack-usage -Wno-attributes)

    # noexec.c first: it is what runs if the file is executed.
    objects(dec-init-${cpu} SOURCES library/noexec.c library/lib_main.c library/libmem.c OPTIONS ${init})
    objects(dec-gates-${cpu} SOURCES ${GEN}/gates.c OPTIONS ${flags})
    objects(dec-core-${cpu} SOURCES core/brocore.c OPTIONS ${flags} -DBROC_NO_STDLIB)
    objects(dec-brotli-${cpu} SOURCES ${BROTLI_COMMON} ${BROTLI_DEC} OPTIONS ${upstream})
    amiga_library(brotli-${cpu} ${cpu}/brotli.library ${cpu}
        dec-init-${cpu} dec-gates-${cpu} dec-core-${cpu} dec-brotli-${cpu})

    # softfp.c is part of it, so that the toolchain's floating point is not linked.
    set(enc library/noexec.c encoder/enc_main.c library/libmem.c)
    objects(enc-init-${cpu} SOURCES ${enc} OPTIONS ${init} ${LENT})
    objects(enc-core-${cpu} SOURCES core/brocore.c OPTIONS ${flags} -DBROC_NO_DECODER -DBROC_NO_STDLIB)
    objects(enc-pack-${cpu} SOURCES core/brolog.c core/bropack.c
        OPTIONS ${flags} -DBROTLI_ENCODER_CLEANUP_ON_OOM -fstack-usage)
    objects(enc-softfp-${cpu} SOURCES core/softfp.c OPTIONS ${flags} -fno-builtin)
    objects(enc-brotli-${cpu} SOURCES ${BROTLI_COMMON} ${BROTLI_ENC} OPTIONS ${upstream} ${LENT})
    set(enc enc-core-${cpu} enc-pack-${cpu} enc-softfp-${cpu} enc-brotli-${cpu})
    amiga_library(brotlienc-${cpu} ${cpu}/brotlienc.library ${cpu} enc-init-${cpu} ${enc})

    # For the tests: a packer that says it is from another release.
    objects(other-init-${cpu} SOURCES library/noexec.c encoder/enc_main.c library/libmem.c
        OPTIONS ${init} ${LENT} -DBROTLIENC_RELEASE=0x10063UL)
    amiga_library(other-${cpu} ${cpu}/other/brotlienc.library ${cpu} other-init-${cpu} ${enc})
endforeach()

# ---- Programs that use them ----

# client(TARGET CPU SOURCE)
function(client target cpu source)
    add_executable(${target}-${cpu} ${source})
    set_target_properties(${target}-${cpu} PROPERTIES OUTPUT_NAME ${target}
        RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${cpu})
    target_include_directories(${target}-${cpu} PRIVATE ${BROTLI_INCLUDES} ${CLIENT_INCLUDES})
    target_compile_options(${target}-${cpu} PRIVATE -O2 ${FLAGS_${cpu}} ${WARNINGS} ${BROTLI_OPTIONS})
    target_link_options(${target}-${cpu} PRIVATE ${FLAGS_${cpu}})
    add_dependencies(${target}-${cpu} generated)
endfunction()

foreach(cpu 68000 68020)
    foreach(test test_library test_tasks test_corpus)
        client(${test} ${cpu} tests/${test}.c)
    endforeach()
    client(test_cxx ${cpu} tests/test_cxx.cpp)
endforeach()
# One of each is enough, as they run anywhere. See tools/bench.py for the benchmark.
client(unbrotli 68000 examples/unbrotli.c)
client(bench 68000 tests/bench.c)
client(test_oldcpu 68000 tests/test_oldcpu.c)

# ---- The release archive ----

# `cmake --install` makes its directory, and the target "dist" packs it.
set(DISTNAME brotli_library)
foreach(file 68020/brotli.library 68020/brotlienc.library 68000/brotli.library)
    string(REGEX REPLACE "(.*)/(.*)\\.library" "\\2-\\1" target ${file})
    add_custom_command(
        OUTPUT ${PROJECT_BINARY_DIR}/stripped/${file}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/stripped/68000 ${PROJECT_BINARY_DIR}/stripped/68020
        COMMAND ${CMAKE_STRIP} -o ${PROJECT_BINARY_DIR}/stripped/${file} $<TARGET_FILE:${target}>
        DEPENDS ${target}
        VERBATIM)
    list(APPEND stripped ${PROJECT_BINARY_DIR}/stripped/${file})
endforeach()
add_custom_target(stripped ALL DEPENDS ${stripped})

install(PROGRAMS ${PROJECT_BINARY_DIR}/stripped/68020/brotli.library
                 ${PROJECT_BINARY_DIR}/stripped/68020/brotlienc.library DESTINATION Libs)
install(PROGRAMS ${PROJECT_BINARY_DIR}/stripped/68000/brotli.library DESTINATION Libs/68000)
install(PROGRAMS $<TARGET_FILE:bench-68000> DESTINATION Bench)
install(FILES tests/bench.dat release/BENCH.txt DESTINATION Bench)
install(PROGRAMS $<TARGET_FILE:unbrotli-68000> DESTINATION Example)
install(FILES examples/unbrotli.c DESTINATION Example)
install(DIRECTORY upstream/include/brotli DESTINATION Developer/include FILES_MATCHING PATTERN "*.h")
install(FILES library/include/brotli_amiga.h DESTINATION Developer/include)
foreach(header clib/brotli_protos.h inline/brotli.h proto/brotli.h)
    cmake_path(GET header PARENT_PATH dir)
    install(FILES ${GEN}/${header} DESTINATION Developer/include/${dir})
endforeach()
install(FILES ${SFD} DESTINATION Developer/sfd)
install(FILES ${GEN}/brotli.doc DESTINATION Developer/autodocs)
install(FILES docs/benchmarks.md DESTINATION Docs)
install(FILES LICENSE release/README.txt release/${DISTNAME}.readme DESTINATION .)
install(FILES upstream/LICENSE DESTINATION . RENAME LICENSE-BROTLI)
install(FILES tests/bench.dat.LICENSE DESTINATION . RENAME LICENSE-ZSTD)

set(DIST ${PROJECT_BINARY_DIR}/dist)
add_custom_target(dist
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${DIST}
    COMMAND ${CMAKE_COMMAND} --install ${PROJECT_BINARY_DIR} --prefix ${DIST}/${DISTNAME}
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/release/${DISTNAME}.readme ${DIST}
    COMMAND ${CMAKE_COMMAND} -E chdir ${DIST} ${LHA} aq ${DISTNAME}.lha ${DISTNAME}
    COMMAND ${LHA} l ${DIST}/${DISTNAME}.lha
    VERBATIM)
add_dependencies(dist generated stripped bench-68000 unbrotli-68000)

include(cmake/amiga_tests.cmake)
