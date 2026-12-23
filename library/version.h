#ifndef BROTLI_LIBRARY_VERSION_H
#define BROTLI_LIBRARY_VERSION_H
/* The numbers of brotli.library and brotlienc.library, which are always released
 * together. They are not Brotli's own. The version goes up only when functions are
 * added, so OpenLibrary("brotli.library", n) guarantees those of version n. The
 * revision goes up for every other release, Brotli updates included, and restarts
 * at 0 with a new version. The date is day.month.year. */
#define LIB_VERSION  1
#define LIB_REVISION 0
#define LIB_DATE     "23.12.2026"

/* Brotli has its version only as a number. The build checks this. */
#define BROTLI_VERSION_TEXT "1.2.1"
#define BROTLI_VERSION_CHECK 0x1002001

#define LIB_STR2(x) #x
#define LIB_STR(x) LIB_STR2(x)
#ifdef NEEDS_68020
#define LIB_BUILD "68020"
#else
#define LIB_BUILD "68000"
#endif
#define LIB_IDSTRING(name) name " " LIB_STR(LIB_VERSION) "." LIB_STR(LIB_REVISION) \
                           " (" LIB_DATE ") Brotli " BROTLI_VERSION_TEXT " " LIB_BUILD "\r\n"
#endif
