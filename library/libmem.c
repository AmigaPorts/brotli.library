/* What both libraries do the same way. The only writable data is what broLibSetup()
 * sets, before anyone can call in. Always compiled for the 68000, so that the 68020
 * build can refuse to open there instead of crashing. */
#include <exec/memory.h>
#include <proto/exec.h>
#include "brocore.h"
#include "libmem.h"
#include "version.h"

struct ExecBase *SysBase;

/* AllocMem() rather than AllocVec(), which needs V36. The header keeps the
 * caller's block on exec's 8-byte alignment. */
#define HEADER 8UL

static void *libAlloc(size_t size)
{
    ULONG *p;
    if (size > 0x7FFFFFFFUL - HEADER) return NULL;
    p = AllocMem(size + HEADER, MEMF_PUBLIC);
    if (!p) return NULL;
    p[0] = size + HEADER;
    return (char *)p + HEADER;
}

static void libFree(void *ptr)
{
    ULONG *p = (ULONG *)((char *)ptr - HEADER);
    FreeMem(p, p[0]);
}

static const broc_allocator execHooks = { libAlloc, libFree };

static void freeBase(struct BroLibBase *base)
{
    FreeMem((char *)base - base->lib.lib_NegSize,
            base->lib.lib_NegSize + base->lib.lib_PosSize);
}

struct Library *broLibSetup(struct BroLibBase *base, BPTR seg, struct ExecBase *sys,
                            const char *name, const char *id)
{
    SysBase = sys;
#ifdef NEEDS_68020
    if (!(sys->AttnFlags & AFF_68020)) {
        freeBase(base);
        return NULL;
    }
#endif
    base->seglist = seg;
    base->lib.lib_Node.ln_Type = NT_LIBRARY;
    base->lib.lib_Node.ln_Name = (char *)name;
    base->lib.lib_Flags = LIBF_SUMUSED | LIBF_CHANGED;
    base->lib.lib_Version = LIB_VERSION;
    base->lib.lib_Revision = LIB_REVISION;
    base->lib.lib_IdString = (APTR)id;
    broc_set_allocator(&execHooks);
    return &base->lib;
}

struct Library *broLibOpen(struct BroLibBase *base __asm("a6"))
{
    base->lib.lib_OpenCnt++;
    base->lib.lib_Flags &= ~LIBF_DELEXP;
    return &base->lib;
}

BPTR broLibExpunge(struct BroLibBase *base __asm("a6"))
{
    BPTR seg;
    if (base->lib.lib_OpenCnt) {
        base->lib.lib_Flags |= LIBF_DELEXP;
        return 0;
    }
    seg = base->seglist;
    Remove(&base->lib.lib_Node);
    freeBase(base);
    return seg;
}

BPTR broLibClose(struct BroLibBase *base __asm("a6"))
{
    if (--base->lib.lib_OpenCnt == 0 && (base->lib.lib_Flags & LIBF_DELEXP))
        return broLibExpunge(base);
    return 0;
}

ULONG broLibReserved(void) { return 0; }
