// mem.c -- draft

#include "common.h"

static int mem_FindMemInfo(void *adr);
static void mem_DynInit(void);
static MemStatLink *mem_DynAlloc(int size);
static MemStatLink *mem_DynReAlloc(MemStatLink *u, int size);
static MemStatLink *mem_DynSizeReduce(MemStatLink *u, int size);
static int mem_DynFree(MemStatLink *u);
static void mem_DynUnLink(MemStatLink *p, MemStatLink **top);
static void mem_DynLink(MemStatLink *p, MemStatLink **top);

MemMng MEM_info[5000];
MemStatLink *MEM_use_top;
MemStatLink *MEM_empty_top;
int MEM_mng_max;
int MEM_cur_idx;
static int mem_type;
static int mem_type2;
static int pre_mem_type;
static int pre_mem_type2;
static void *mem_cb_adr;
static MemCbFunc *mem_cb_func;
static MemCbFunc *mem_bor_cb_func;
MemStatLink mem_stat[5000];
static char *mem_blk;
static int mem_blk_ofst;
static int mem_blk_pre_ofst;
static int mem_blk_size;
static int mem_backward_search_sw;

/*
================
MEM_Init
================
*/
void MEM_Init(void)
{
    int i;

    for (i = 0; i < 5000; i++) {
        MEM_info[i].type = MEM_info[i].type2 = -1;
        MEM_info[i].adr = NULL;
        MEM_info[i].size = 0;
    }
    mem_DynInit();
    mem_type = -1;
    mem_type2 = 0;
    mem_cb_func = MEM_CbFunc;
    mem_cb_adr = NULL;
    mem_bor_cb_func = MEM_BORCbFunc;
    mem_blk = NULL;
    MEM_mng_max = 0;
    MEM_cur_idx = 0;
    mem_backward_search_sw = 0;
}

/*
================
mem_DispMemInfoInError
================
*/
void mem_DispMemInfoInError(void)
{
    int i;

    printf("\n//////// Type1 ////////\n", MEM_GetFree());
    for (i = -15; i <= 0; i++) {
        MEM_DispInfo(i, -99, 0, 0, NULL, NULL);
    }
    printf("\nMem Free = %x\n", MEM_GetFree());
    printf("Max Free = %x\n", MEM_GetMaxFree());
    MEM_DispSeparateInfo(0);
}

/*
================
MEM_Alloc
================
*/
void *MEM_Alloc(int size)
{
    void *adr;
    int i;

    if (size == 0) {
        return NULL;
    }
    if (mem_blk && size < 0x1000) {
        i = 0;
        if (size >= 16) {
            i = 15;
        } else if (size >= 4) {
            i = 3;
        }
        mem_blk_ofst = (mem_blk_ofst + i) & ~i;
        if (mem_blk_ofst + size > mem_blk_size) {
            return NULL;
        }
        mem_blk_pre_ofst = mem_blk_ofst;
        mem_blk_ofst += size;
        adr = mem_blk + mem_blk_pre_ofst;
        return adr;
    }
    adr = NULL;
    for (i = 0; i <= MEM_mng_max; i++) {
        if (!MEM_info[i].adr) {
            break;
        }
    }
    if (i == MEM_mng_max) {
        MEM_mng_max++;
    }
    if (i < MEM_mng_max) {
        size = (size + 127) & ~0x7F;
        MEM_info[i].type = mem_type;
        MEM_info[i].type2 = mem_type2;
        MEM_info[i].size = size;
        MEM_cur_idx = i;
        if (0) {
            // nothing under this test in the release
        }

        MEM_info[i].adr = mem_DynAlloc(size);
        MEM_info[i].size = 0;
        if (!MEM_info[i].adr) {
            MEM_info[i].type = MEM_info[i].type2 = -1;
        } else {
            adr = ((MemStatLink *) MEM_info[i].adr)->adr;
        }

        if (adr == mem_cb_adr && mem_cb_func) {
            mem_cb_func(&MEM_info[i]);
        }
    }

    if (mem_type == -7 && mem_type2 == 0) {
        size++;
    }
    return adr;
}

/*
================
MEM_ReAlloc
================
*/
void *MEM_ReAlloc(void *adr, int size)
{
    int i;
    int dyn;
    int old_size;
    MemStatLink *nsp;
    void *np;

    if (size == 0) {
        return NULL;
    }
    if (!adr) {
        return MEM_Alloc(size);
    }
    i = mem_FindMemInfo(adr);
    if (i < 0) {
        if (mem_blk) {
            if (adr == mem_blk + mem_blk_pre_ofst) {
                if (mem_blk_pre_ofst + size > mem_blk_size) {
                    return NULL;
                }
                mem_blk_ofst = mem_blk_pre_ofst + size;
                return adr;
            } else {
                i = 0;
                if (size >= 16) {
                    i = 15;
                } else if (size >= 4) {
                    i = 3;
                }
                mem_blk_ofst = (mem_blk_ofst + i) & ~i;
                if (mem_blk_ofst + size > mem_blk_size) {
                    return NULL;
                }
                mem_blk_pre_ofst = mem_blk_ofst;
                mem_blk_ofst += size;
                memmove(mem_blk + mem_blk_pre_ofst, adr, size);
                return mem_blk + mem_blk_pre_ofst;
            }
        } else {
            np = MEM_Alloc(size);
            if (np) {
                memmove(np, adr, size);
                return np;
            }
        }
    } else {
        old_size = MEM_info[i].size;
        if (old_size == 0) {
            old_size = ((MemStatLink *) MEM_info[i].adr)->size;
            dyn = 1;
        } else {
            dyn = 0;
        }

        size = (size + 127) & ~0x7F;
        if (old_size == size) {
            if (dyn) {
                return ((MemStatLink *) MEM_info[i].adr)->adr;
            } else {
                return MEM_info[i].adr;
            }
        }
        if (old_size > size) {
            if (dyn) {
                mem_DynSizeReduce(MEM_info[i].adr, size);
            } else {
                MEM_info[i].size = size;
            }

            return ((MemStatLink *) MEM_info[i].adr)->adr;
        }
        if (dyn) {
            if (!mem_DynReAlloc(MEM_info[i].adr, size)) {
                nsp = mem_DynAlloc(size);
                if (nsp) {
                    np = nsp->adr;
                    if (np != adr) {
                        memmove(np, adr, MIN(size, old_size));
                    }
                } else {
                    return NULL;
                }
                mem_DynFree(MEM_info[i].adr);
                MEM_info[i].adr = nsp;
            } else {
                np = ((MemStatLink *) MEM_info[i].adr)->adr;
            }
        } else {
            MEM_info[i].size = size;
            np = MEM_info[i].adr;
        }
        if (np == mem_cb_adr && mem_cb_func) {
            mem_cb_func(&MEM_info[i]);
        }

        return np;
    }
    printf("Realloc failed --- adr = %x, size = %x\n", adr, size);

    return NULL;
}

/*
================
MEM_Free
================
*/
int MEM_Free(void *adr)
{
    int i;
    char *p;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    if (!adr) {
        return 0;
    }
    if (mem_blk) {
        if (adr == mem_blk + mem_blk_pre_ofst) {
            mem_blk_ofst = mem_blk_pre_ofst;

            return 0;
        }
    }
    i = mem_FindMemInfo(adr);
    if (i >= 0) {
        if (adr == mem_cb_adr && mem_cb_func) {
            mem_cb_func(&MEM_info[i]);
        }

        if (MEM_info[i].size == 0) {
            mem_DynFree(MEM_info[i].adr);
        }
        MEM_info[i].type = MEM_info[i].type2 = -1;
        MEM_info[i].adr = NULL;
        MEM_info[i].size = 0;
        if (i + 1 == MEM_mng_max) {
            MEM_mng_max--;
        }

        return 0;
    }

    return 0;
}

/*
================
MEM_Term
================
*/
void MEM_Term(void)
{
    int i;

    for (i = 0; i < MEM_mng_max; i++) {
        if (MEM_info[i].adr) {
            MEM_Free(MEM_info[i].adr);
        }
    }
}

/*
================
mem_FindMemInfo
================
*/
static int mem_FindMemInfo(void *adr)
{
    int i;

    for (i = MEM_cur_idx; i >= 0; i--) {
        if (MEM_info[i].adr) {
            if (MEM_info[i].size == 0) {
                if (adr == ((MemStatLink *) MEM_info[i].adr)->adr) {
                    break;
                }
                continue;
            }
            if (adr == MEM_info[i].adr) {
                break;
            }
        }
    }
    if (i < 0) {
        for (i = MEM_cur_idx + 1; i < MEM_mng_max; i++) {
            if (MEM_info[i].adr) {
                if (MEM_info[i].size == 0) {
                    if (adr == ((MemStatLink *) MEM_info[i].adr)->adr) {
                        break;
                    }
                    continue;
                }
                if (adr == MEM_info[i].adr) {
                    break;
                }
            }
        }
    }
    if (i < MEM_mng_max) {
        return i;
    }
    return -1;
}

/*
================
mem_DynInit
================
*/
static void mem_DynInit(void)
{
    int i;

    for (i = 0; i < 5000; i++) {
        mem_stat[i].size = 0;
    }
    MEM_use_top = NULL;
    MEM_empty_top = mem_stat;
    MEM_empty_top->adr = (void *) 0x350000;
    MEM_empty_top->size = 0x1C90000;
    MEM_empty_top->next = NULL;
}

/*
================
mem_DynAlloc
================
*/
static MemStatLink *mem_DynAlloc(int size)
{
    MemStatLink *e;
    MemStatLink *best_e;
    int i;
    int backward;
    char *adr;

    if (!MEM_empty_top) {
        return NULL;
    }
    size = (size + 127) & ~0x7F;

    if (mem_backward_search_sw == 0 || size < 0x80000) {
        backward = 0;
        e = MEM_empty_top;
        best_e = NULL;
        for (i = 0; i < 1000; i++) {
            if (!e) {
                break;
            }
            if (best_e && (int) e->adr > 0x1198000) {
                break;
            }
            if (e->size >= size) {
                if (e->size == size) {
                    best_e = e;
                    break;
                } else if (!best_e) {
                    best_e = e;
                } else if (e->size < best_e->size && e->size < size * 5 / 4) {
                    best_e = e;
                }
            }
            e = e->next;
        }
    } else {
        backward = 1;
        e = MEM_empty_top;
        while (e->next) {
            e = e->next;
        }
        best_e = NULL;
        for (i = 0; i < 1000; i++) {
            if (!e) {
                break;
            }
            if (best_e && (int) e->adr < 0x1198000) {
                break;
            }
            if (e->size >= size) {
                if (e->size == size) {
                    best_e = e;
                    break;
                } else if (!best_e) {
                    best_e = e;
                } else if (e->size < best_e->size && e->size < size * 5 / 4) {
                    best_e = e;
                }
            }
            e = e->prev;
        }
    }

    if (!best_e) {
        return NULL;
    }
    e = best_e;

    for (i = 0; i < 5000; i++) {
        if (mem_stat[i].size == 0) {
            break;
        }
    }
    if (i >= 5000) {
        return NULL;
    }

    if (backward == 0) {
        adr = e->adr;
        e->size -= size;
        if (e->size == 0) {
            mem_DynUnLink(e, &MEM_empty_top);
        } else {
            e->adr = (void *) ((int) e->adr + size);
        }
    } else {
        e->size -= size;
        adr = (char *) ((int) e->adr + e->size);
        if (e->size == 0) {
            mem_DynUnLink(e, &MEM_empty_top);
        }
    }
    mem_stat[i].adr = adr;
    mem_stat[i].size = size;
    mem_DynLink(&mem_stat[i], &MEM_use_top);

    return &mem_stat[i];
}

/*
================
mem_DynReAlloc
================
*/
static MemStatLink *mem_DynReAlloc(MemStatLink *u, int size)
{
    MemStatLink *e;
    int just;
    void *new_p;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int d;

    if (!u) {
        return NULL;
    }
    e = MEM_empty_top;
    just = 0;
    while (e) {
        if (e->adr > u->adr) {
            break;
        }
        e = e->next;
    }
    if (e) {
        if (e->adr == u->adr + u->size) {
            just = 1;
        }
    } else {
        just = 0;
    }
    if (u->size > size) {
        if (just) {
            e->adr -= u->size - size;
            e->size += u->size - size;
        } else {
            mem_DynSizeReduce(u, size);
        }
    } else {
        if (!e) {
            return NULL;
        }
        d = size - u->size;
        if (just && d <= e->size) {
            e->adr += d;
            e->size -= d;
            u->size = size;
            if (e->size == 0) {
                mem_DynUnLink(e, &MEM_empty_top);
            }
        } else {
            return NULL;
        }
    }
    return u;
}

/*
================
mem_DynSizeReduce
================
*/
static MemStatLink *mem_DynSizeReduce(MemStatLink *u, int size)
{
    MemStatLink *e;
    MemStatLink *ee;
    int d;
    int i;

    if (!u) {
        return NULL;
    }
    d = u->size - size;
    if (d <= 0) {
        return NULL;
    }
    ee = NULL;
    e = MEM_empty_top;
    if (!e) {
        return NULL;
    }
    while (e) {
        if ((int) e->adr >= (int) u->adr + u->size) {
            break;
        }
        ee = e;
        e = e->next;
    }

    for (i = 0; i < 5000; i++) {
        if (mem_stat[i].size == 0) {
            break;
        }
    }
    if (i >= 5000) {
        return NULL;
    }
    u->size -= d;
    mem_stat[i].prev = ee;
    mem_stat[i].next = e;
    if (!ee) {
        MEM_empty_top = &mem_stat[i];
    } else {
        ee->next = &mem_stat[i];
        if (e) {
            e->prev = &mem_stat[i];
        } else {
            // nothing under this test in the release
        }
    }

    mem_stat[i].size = d;
    mem_stat[i].adr = (void *) ((int) u->adr + u->size);

    return u;
}

/*
================
mem_DynFree
================
*/
static int mem_DynFree(MemStatLink *u)
{
    MemStatLink *prev;
    int flag;

    if (!u) {
        return -1;
    }
    mem_DynUnLink(u, &MEM_use_top);
    mem_DynLink(u, &MEM_empty_top);
    flag = 0;

    if (u->prev) {
        if (u->prev->adr + u->prev->size == u->adr) {
            u->prev->size += u->size;
            flag = 1;
        }
    }

    if (u->next) {
        if (u->adr + u->size == u->next->adr) {
            if (!flag) {
                u->next->size += u->size;
                u->next->adr = u->adr;
                flag = 1;
            } else {
                prev = u->prev;
                u->size = 0;
                mem_DynUnLink(u, &MEM_empty_top);
                prev->size += prev->next->size;
                prev->next->size = 0;
                mem_DynUnLink(prev->next, &MEM_empty_top);
                return 0;
            }
        }
    }
    if (flag) {
        u->size = 0;
        mem_DynUnLink(u, &MEM_empty_top);
    }
    return 0;
}

/*
================
mem_DynUnLink
================
*/
static void mem_DynUnLink(MemStatLink *p, MemStatLink **top)
{
    MemStatLink *prev;
    MemStatLink *next;

    prev = p->prev;
    next = p->next;
    if (!prev) {
        *top = next;
        if (next) {
            next->prev = NULL;
        }
    } else {
        prev->next = next;
        if (next) {
            next->prev = prev;
        }
    }
    p->prev = p->next = NULL;
}

/*
================
mem_DynLink
================
*/
static void mem_DynLink(MemStatLink *p, MemStatLink **top)
{
    MemStatLink *prev;
    MemStatLink *next;
    int pos;

    pos = 1;
    if (!*top) {
        pos = 0;
    } else if ((*top)->adr > p->adr) {
        pos = 0;
    }
    if (pos == 0) {
        if (*top) {
            (*top)->prev = p;
        }
        p->prev = NULL;
        p->next = *top;
        *top = p;
    } else {
        prev = *top;
        if (prev->next) {
            while (prev->next->adr < p->adr) {
                prev = prev->next;
                if (!prev->next) {
                    break;
                }
            }
        }
        if (!prev->next) {
            prev->next = p;
            p->prev = prev;
            p->next = NULL;
        } else {
            next = prev->next;
            p->next = next;
            p->prev = prev;
            prev->next = p;
            next->prev = p;
        }
    }
}

/*
================
MEM_GetMemMngAdr
================
*/
MemMng *MEM_GetMemMngAdr(int idx)
{
    return &MEM_info[idx];
}

/*
================
MEM_IdxGetFree
================
*/
int MEM_IdxGetFree(int idx)
{
    int i;
    MemStatLink *p;

    p = MEM_empty_top;
    for (i = 0; i < idx; i++) {
        if (!p) {
            return 0;
        } else {
            p = p->next;
        }
    }
    if (!p) {
        return 0;
    } else {
        return p->size;
    }
}

/*
================
MEM_GetFree
================
*/
int MEM_GetFree(void)
{
    int size;
    MemStatLink *p;

    p = MEM_empty_top;
    size = 0;
    while (p) {
        size += p->size;
        p = p->next;
    }
    return size;
}

/*
================
MEM_GetMaxFree
================
*/
int MEM_GetMaxFree(void)
{
    int maxsize;
    MemStatLink *p;

    p = MEM_empty_top;
    maxsize = 0;
    while (p) {
        if (maxsize < p->size) {
            maxsize = p->size;
        }
        p = p->next;
    }
    return maxsize;
}

/*
================
MEM_SetType
================
*/
int MEM_SetType(int type)
{
    pre_mem_type = mem_type;
    mem_type = type;

    return pre_mem_type;
}

/*
================
MEM_ReturnType
================
*/
void MEM_ReturnType(void)
{
    mem_type = pre_mem_type;
}

/*
================
MEM_SetType2
================
*/
int MEM_SetType2(int type)
{
    pre_mem_type2 = mem_type2;
    mem_type2 = type;

    return pre_mem_type2;
}

/*
================
MEM_ReturnType2
================
*/
void MEM_ReturnType2(void)
{
    mem_type2 = pre_mem_type2;
}

/*
================
MEM_FreeAll
================
*/
int MEM_FreeAll(int type, int type2)
{
    int i;
    int n;
    int max;
    MemStatLink *link;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    n = 0;
    max = 0;
    for (i = 0; i < MEM_mng_max; i++) {
        if (MEM_info[i].adr) {
            if ((type == -99 || MEM_info[i].type == type) && (type2 == -99 || MEM_info[i].type2 == type2)) {
                if (MEM_info[i].size == 0) {
                    MEM_Free(((MemStatLink *) MEM_info[i].adr)->adr);
                } else {
                    MEM_Free(MEM_info[i].adr);
                }
                n++;
                continue;
            }
            max = i;
        }
    }

    MEM_mng_max = max + 1;
    mem_blk = NULL;
    return n;
}

/*
================
MEM_CbFunc
================
*/
void MEM_CbFunc(MemMng *MEM_info)
{
    printf("/ / / / malloc cb : (%x) / / / /\n", MEM_info);
}

/*
================
MEM_SetCbFunc
================
*/
void MEM_SetCbFunc(MemCbFunc *func)
{
    mem_cb_func = func;
}

/*
================
MEM_SetCbPtr
================
*/
void MEM_SetCbPtr(void *ptr)
{
    mem_cb_adr = ptr;
}

/*
================
MEM_BORCbFunc
================
*/
void MEM_BORCbFunc(MemMng *MEM_info)
{
    printf("/ / / / buffer over run : (%x) / / / /\n", MEM_info);
}

/*
================
MEM_SetBORCbFunc
================
*/
void MEM_SetBORCbFunc(MemCbFunc *func)
{
    mem_bor_cb_func = func;
}

/*
================
MEM_BlockModeStart
================
*/
void *MEM_BlockModeStart(int size)
{
    if (mem_blk) {
        return NULL;
    }
    mem_blk = MEM_Alloc(size);
    mem_blk_ofst = 127;
    mem_blk_pre_ofst = 127;
    mem_blk_size = size;
    printf("<<< start : blk = %x >>>\n", mem_blk);
    return mem_blk;
}

/*
================
MEM_BlockModeEnd
================
*/
int MEM_BlockModeEnd(void)
{
    if (!mem_blk) {
        return -1;
    }
    printf("<<< end   : blk = %x >>>\n", mem_blk + mem_blk_ofst);
    MEM_ReAlloc(mem_blk, mem_blk_ofst);
    mem_blk = NULL;
    return 0;
}

/*
================
MEM_BackwardSearchSw
================
*/
int MEM_BackwardSearchSw(int sw)
{
    int old_sw;

    old_sw = mem_backward_search_sw;
    mem_backward_search_sw = sw;

    return old_sw;
}

/*
================
MEM_AllocWithType
================
*/
void *MEM_AllocWithType(int type, int size)
{
    int mt;
    void *p;

    mt = MEM_SetType(type);
    p = MEM_Alloc(size);
    MEM_SetType(mt);

    return p;
}

/*
================
MEM_DispSeparateInfo
================
*/
void MEM_DispSeparateInfo(int size)
{
    MemStatLink *p;
    int s;
    MemMng *m1;
    MemMng *m2;

    if (size <= 0) {
        size = 0x20000;
    }
    p = MEM_use_top;
    while (p) {
        if (p->next) {
            s = (int) p->next->adr - ((int) p->adr + p->size);
            if (s >= size) {
                m1 = &MEM_info[mem_FindMemInfo(p->adr)];
                m2 = &MEM_info[mem_FindMemInfo(p->next->adr)];
                printf("Sepate : %x bytes \n", s);
                printf("   tp(%3d,%2d) %8x(%6x) --- tp(%3d-%2d) %8x(%6x)\n", m1->type, m1->type2, p->adr, p->size,
                        m2->type, m2->type2, p->next->adr, p->next->size);
            }
        }

        p = p->next;
    }
}

/*
================
MEM_DispInfo
================
*/
void MEM_DispInfo(int type, int type2, int size, int detail, char **str_tbl, char **str_tbl2)
{
    int i;
    int s;
    int sum;
    unsigned long j;
    char *str1;
    char *str2;
    static char *mem_type_str[16] = {
        "GAME     ", "DEFAULT  ", "MEM      ", "FILEREAD ", "SPRITE   ", "3D_ENGINE", "MODEL    ", "TEXTURE  ",
        "LIGHT    ", "CAMERA   ", "INIT FONT", "TMPBUF   ", "2D RENDER", "3D RENDER", "FONT     ", "CAM CLEAR"
    };

    sum = 0;
    for (i = 0; i < MEM_mng_max; i++) {
        if (MEM_info[i].adr) {
            s = MEM_info[i].size;
            if (s == 0) {
                s = ((MemStatLink *) MEM_info[i].adr)->size;
            }
            if (type != -99 && MEM_info[i].type != type) {
                continue;
            }
            if (type2 != -99 && MEM_info[i].type2 != type2) {
                continue;
            }
            if (MEM_info[i].size >= size) {
                sum += s;
                if (detail) {
                    printf("%4d: adr(%8x) size(%8x) type(%3d) type2(%3d)\n", i, MEM_info[i].adr, s, MEM_info[i].type,
                            MEM_info[i].type2);
                    for (j = 0; j <= 99999; j++) {
                    }
                }
            }
        }
    }
    if (type == -99) {
        str1 = "---";
    } else if (type < 0) {
        str1 = mem_type_str[-type];
    } else if (str_tbl) {
        str1 = str_tbl[type];
    } else {
        str1 = mem_type_str[0];
    }
    str2 = "---";
    if (str_tbl2 && type2 >= 0) {
        str2 = str_tbl2[type2];
    }
    if (detail) {
        for (j = 0; j <= 9999999; j++) {
        }
        printf("  \n");
        printf("------------------------------------------------------------\n");
        printf("  \nTotal = %8x  (Type=%2d <%s> Type2=%2d <%s>)\n", sum, type, str1, type2, str2);
        printf("------------------------------------------------------------\n");
        printf("  \n\n");
        for (j = 0; j <= 9999999; j++) {
        }
        return;
    }
    if (sum > 0) {
        printf("------------------------------------------------------------\n");
        printf("  Total = %8x  (Type=%2d <%s> Type2=%2d <%s>)\n", sum, type, str1, type2, str2);
    }
}

/*
================
malloc
================
*/
void *malloc(size_t __size)
{
    void *__ptr;
    void *bt_p;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int i;    // unused as well
    int s;    // unused as well

    if (__size == 0) {
        printf("    malloc - size 0\n");
        __size = 128;
    }
    __ptr = MEM_Alloc(__size);
    if (!__ptr) {
        printf("\n\n\n\n\n\n\n\n\n\n\n\n< < < < < < < < malloc error > > > > > > > > > > \n\n\n\n");
        MEM_DispInfo(-99, -99, 0, 1, NULL, NULL);
        printf("\n\n\n\n\n");
        printf("Mem Free = %x\n", MEM_GetFree());
        printf("Max Free = %x\n", MEM_GetMaxFree());
        printf("\n\n\n\n\n");
        for (;;) {
        }
    }

    return __ptr;
}

/*
================
free
================
*/
void free(void *__ptr)
{
    MEM_Free(__ptr);
}

/*
================
realloc
================
*/
void *realloc(void *__r, size_t __size)
{
    void *__ptr;

    __ptr = MEM_ReAlloc(__r, __size);
    if (!__ptr) {
        printf("\n\n\n\n\n\n\n\n\n\n\n\n< < < < < < < < realloc error > > > > > > > > > > \n\n\n\n");
        MEM_DispInfo(-99, -99, 0, 1, NULL, NULL);
        printf("\n\n\n\n\n");
        for (;;) {
        }
    }

    return __ptr;
}

/*
================
calloc
================
*/
void *calloc(size_t __nmemb, size_t __size)
{
    void *__ptr;

    __ptr = MEM_Alloc(__nmemb * __size);
    memset(__ptr, 0, __nmemb * __size);

    return __ptr;
}
