# The libraries have their own memory functions and, in core/softfp.c, floating point,
# so that packing gives the same on every CPU. Neither may come from the toolchain.
file(STRINGS ${MAP} found REGEX "libc_a-(malloc|impure|[a-z]*exit)|mathieee|libgcc\\.a\\([^)]*([sd]f|fpu)")
if(found)
    file(REMOVE ${LIBRARY})
    list(JOIN found "\n" found)
    message(FATAL_ERROR "The toolchain's malloc, exit or floating point was linked in:\n${found}")
endif()
