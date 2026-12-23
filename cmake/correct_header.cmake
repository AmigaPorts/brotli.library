# Corrects a header made by sfdc:  cmake -DINPUT=... -DOUTPUT=... -P correct_header.cmake
file(READ ${INPUT} text)

string(REPLACE "**       All Rights Reserved\n" "**   BSD 2-Clause License: see LICENSE\n" text "${text}")
if(text MATCHES "Amiga, Inc|All Rights Reserved")
    message(FATAL_ERROR "${INPUT} has a copyright notice that is not ours")
endif()

# Brotli declares its buffers as arrays and sfdc as pointers. GCC warns about that.
if(INPUT MATCHES "_protos\\.h$")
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
    if(NOT text MATCHES "diagnostic push.*diagnostic pop")
        message(FATAL_ERROR "sfdc has changed the layout of ${INPUT}")
    endif()
endif()
file(WRITE ${OUTPUT} "${text}")
