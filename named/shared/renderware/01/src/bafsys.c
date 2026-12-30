#include "rwprivate.h"

void *fopen(const char *, const char *);
int fclose(void *);
size_t fread(void *, size_t, size_t, void *);
size_t fwrite(const void *, size_t, size_t, void *);
char *fgets(char *, int, void *);
int fputs(const char *, void *);
int feof(void *);
int fseek(void *, long, int);
int fflush(void *);
int ftell(void *);

static RwBool rwfexist(const RwChar *name);

/* Install the standard file operations. */
RwBool _rwFileSystemOpen(void)
{
    GLOBALS->fileFuncs.rwfexist = rwfexist;
    GLOBALS->fileFuncs.rwfopen = fopen;
    GLOBALS->fileFuncs.rwfclose = fclose;
    GLOBALS->fileFuncs.rwfread = fread;
    GLOBALS->fileFuncs.rwfwrite = fwrite;
    GLOBALS->fileFuncs.rwfgets = fgets;
    GLOBALS->fileFuncs.rwfputs = fputs;
    GLOBALS->fileFuncs.rwfeof = feof;
    GLOBALS->fileFuncs.rwfseek = fseek;
    GLOBALS->fileFuncs.rwfflush = fflush;
    GLOBALS->fileFuncs.rwftell = ftell;
    return TRUE;
}

/* The default file interface owns no resources. */
void _rwFileSystemClose(void)
{
}

/* Expose the installed file hooks. */
RwFileFunctions *RwOsGetFileInterface(void)
{
    return &GLOBALS->fileFuncs;
}

/* Probe for a readable file through the installed hooks. */
static RwBool rwfexist(const RwChar *name)
{
    void *file = GLOBALS->fileFuncs.rwfopen(name, "rb");
    RwBool exists = file != NULL;
    if (file)
        GLOBALS->fileFuncs.rwfclose(file);
    return exists;
}
