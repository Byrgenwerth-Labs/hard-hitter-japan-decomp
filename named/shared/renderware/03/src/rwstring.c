#include "rwprivate.h"

static int StrICmp(const RwChar *left, const RwChar *right);
static RwChar *StrUpr(RwChar *str);
static RwChar *StrLwr(RwChar *str);
static RwChar *StrChr(const RwChar *str, int ch);
static RwChar *StrRChr(const RwChar *str, int ch);

/* Install the C library and local string routines in the engine. */
RwBool _rwStringOpen(void)
{
    ENGINE->stringFuncs.vecSprintf = (vecSprintfFunc)sprintf;
    ENGINE->stringFuncs.vecVsprintf = vsprintf;
    ENGINE->stringFuncs.vecStrcpy = strcpy;
    ENGINE->stringFuncs.vecStrncpy = strncpy;
    ENGINE->stringFuncs.vecStrcat = strcat;
    ENGINE->stringFuncs.vecStrncat = strncat;
    ENGINE->stringFuncs.vecStrrchr = StrRChr;
    ENGINE->stringFuncs.vecStrchr = StrChr;
    ENGINE->stringFuncs.vecStrstr = strstr;
    ENGINE->stringFuncs.vecStrcmp = strcmp;
    ENGINE->stringFuncs.vecStricmp = StrICmp;
    ENGINE->stringFuncs.vecStrlen = strlen;
    ENGINE->stringFuncs.vecStrupr = StrUpr;
    ENGINE->stringFuncs.vecStrlwr = StrLwr;
    ENGINE->stringFuncs.vecStrtok = strtok;
    ENGINE->stringFuncs.vecSscanf = (vecSscanfFunc)sscanf;
    return TRUE;
}

/* The string table requires no cleanup. */
void _rwStringClose(void)
{
}

/* Compare two strings after folding ASCII letters to lowercase. */
static int StrICmp(const RwChar *left, const RwChar *right)
{
    RwChar a, b;
    if (!left || !right)
        return 0;
    do {
        a = *left;
        b = *right;
        if (a >= 'A' && a <= 'Z')
            a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z')
            b += 'a' - 'A';
        if (a != b)
            return a - b;
        left++;
        right++;
    } while (a);
    return 0;
}

/* Convert ASCII letters to uppercase in place. */
static RwChar *StrUpr(RwChar *str)
{
    RwChar *p = str;
    if (p) {
        while (*p) {
            RwChar c = *p;
            if (c >= 'a' && c <= 'z')
                *p = c - ('a' - 'A');
            p++;
        }
    }
    return str;
}

/* Convert ASCII letters to lowercase in place. */
static RwChar *StrLwr(RwChar *str)
{
    RwChar *p = str;
    if (p) {
        while (*p) {
            RwChar c = *p;
            if (c >= 'A' && c <= 'Z')
                *p = c + ('a' - 'A');
            p++;
        }
    }
    return str;
}

/* Find the first occurrence, including a possible terminator. */
static RwChar *StrChr(const RwChar *str, int ch)
{
    const RwChar *found = NULL;
    do {
        if (*str == (RwChar)ch) {
            found = str;
            break;
        }
    } while (*str++);
    return (RwChar *)found;
}

/* Retain the last matching position through the end of the string. */
static RwChar *StrRChr(const RwChar *str, int ch)
{
    const RwChar *last = NULL;
    do {
        if (*str == (RwChar)ch)
            last = str;
    } while (*str++);
    return (RwChar *)last;
}
