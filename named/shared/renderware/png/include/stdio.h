/* EE newlib declarations. Only the leading fields of _reent are needed. */
#ifndef EE_STDIO_H
#define EE_STDIO_H
#include <stddef.h>
typedef struct __sFILE FILE;
struct _reent {
    int _errno;
    FILE *_stdin, *_stdout, *_stderr;
};
extern struct _reent *_impure_ptr;
#define stderr (_impure_ptr->_stderr)
int fprintf(FILE *, const char *, ...);
int sprintf(char *, const char *, ...);
size_t fread(void *, size_t, size_t, FILE *);
#endif
