# The libraries have their own memory functions, and must do without a maths library.
file(STRINGS ${MAP} found REGEX "libc_a-(malloc|impure|[a-z]*exit)|mathieee")
if(found)
    file(REMOVE ${LIBRARY})
    list(JOIN found "\n" found)
    message(FATAL_ERROR "newlib malloc, exit or a maths library was linked in:\n${found}")
endif()
