# The portable parts, for the host. The packer is built as for the Amiga, with its own
# log2(), so that both make the same files.
option(SANITIZE "Check memory use and undefined behaviour" OFF)

# Fused multiply-add would round differently from the Amiga.
add_compile_options(-g -Wall -Wextra ${BROTLI_OPTIONS} -Wno-unknown-warning-option -ffp-contract=off)
if(SANITIZE)
    # Brotli adds to a NULL pointer before it checks for lack of memory, which is harmless.
    set(sanitizers -fsanitize=address,undefined -fno-sanitize=pointer-overflow -fno-sanitize-recover=all)
    add_compile_options(-O1 ${sanitizers})
    add_link_options(${sanitizers})
else()
    add_compile_options(-O2)
endif()
include_directories(${BROTLI_INCLUDES})

add_library(upstream OBJECT ${BROTLI_COMMON} ${BROTLI_DEC} ${BROTLI_ENC})
target_compile_options(upstream PRIVATE ${UPSTREAM_OPTIONS})
add_library(core OBJECT core/brocore.c core/brolog.c core/bropack.c)
target_compile_definitions(core PRIVATE BROTLI_ENCODER_CLEANUP_ON_OOM)

add_executable(test_softfp tests/test_softfp.c core/brolog.c)
set_property(SOURCE tests/test_softfp.c APPEND PROPERTY OBJECT_DEPENDS ${PROJECT_SOURCE_DIR}/core/softfp.c)
target_link_libraries(test_softfp PRIVATE m)
# host_client also exchanges files with the Amiga build in its tests.
add_executable(host_client tests/test_library.c)
add_executable(test_core tests/test_core.c)
add_executable(test_corpus tests/test_corpus.c)
foreach(test host_client test_core test_corpus)
    target_sources(${test} PRIVATE $<TARGET_OBJECTS:upstream> $<TARGET_OBJECTS:core>)
endforeach()

add_test(NAME softfp COMMAND test_softfp)
add_test(NAME core COMMAND test_core)
add_test(NAME library COMMAND host_client)
add_test(NAME corpus COMMAND test_corpus ${PROJECT_SOURCE_DIR}/tests/corpus/)
