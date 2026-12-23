# Runs sfdc for one file, and corrects what it writes.
cmake_path(GET OUTPUT PARENT_PATH dir)
file(MAKE_DIRECTORY ${dir})
set(ENV{LC_ALL} C)
execute_process(COMMAND ${SFDC} -q --target=m68k-amigaos ${MODE} -o ${OUTPUT}.tmp ${SFD} RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "sfdc failed: ${result}")
endif()
file(READ ${OUTPUT}.tmp text)
file(REMOVE ${OUTPUT}.tmp)

string(REPLACE "**       All Rights Reserved\n" "**   BSD 2-Clause License: see LICENSE\n" text "${text}")
if(text MATCHES "Amiga, Inc|All Rights Reserved")
    message(FATAL_ERROR "${OUTPUT} has a copyright notice that is not ours")
endif()

# Brotli declares its buffers as arrays and sfdc as pointers. GCC warns about that.
if(MODE STREQUAL "--mode=clib")
    set(include "#include <brotli_amiga.h>\n")
    string(REPLACE "${include}" "${include}
#if defined(__GNUC__) && __GNUC__ >= 11
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored \"-Wvla-parameter\"
#endif
" text "${text}")
    string(REPLACE "#endif /* CLIB_" "#if defined(__GNUC__) && __GNUC__ >= 11
#pragma GCC diagnostic pop
#endif

#endif /* CLIB_" text "${text}")
endif()
file(WRITE ${OUTPUT} "${text}")
