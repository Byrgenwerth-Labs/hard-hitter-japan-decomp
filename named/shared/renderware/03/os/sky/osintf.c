#include "rwprivate.h"

#define CTYPE_ALPHA 3

/* Recognize a leading backslash or a drive letter and colon. */
RwBool _rwpathisabsolute(const RwChar *path)
{
    RwBool absolute = FALSE;
    if (path[0] == '\\' || ((_ctype_ + 1)[(int)path[0]] & CTYPE_ALPHA && path[1] == ':'))
        absolute = TRUE;
    return absolute;
}

/* Copy the platform's time string for time zero if it fits. */
RwChar *_rwgetcurrenttime(RwChar *buffer, RwUInt32 length)
{
    RwInt64 time = 0;
    RwChar *str = ctime(&time);
    if (str && ENGINE->stringFuncs.vecStrlen(str) < length - 1) {
        ENGINE->stringFuncs.vecStrcpy(buffer, str);
        return buffer;
    }
    return NULL;
}
