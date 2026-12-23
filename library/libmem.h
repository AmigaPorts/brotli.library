/* Memory and the parts of a library's life that both libraries share. */
#ifndef LIBMEM_H
#define LIBMEM_H
#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/execbase.h>
#include <dos/dos.h>

struct BroLibBase {
    struct Library lib;
    BPTR seglist;
};

/* NULL, with the base freed, on a CPU this build is not for. */
struct Library *broLibSetup(struct BroLibBase *base, BPTR seg, struct ExecBase *sys,
                            const char *name, const char *id);
/* Under Forbid(). */
struct Library *broLibOpen(struct BroLibBase *base __asm("a6"));
BPTR broLibExpunge(struct BroLibBase *base __asm("a6"));
BPTR broLibClose(struct BroLibBase *base __asm("a6"));
ULONG broLibReserved(void);
#endif
