/* png_struct starts with one: 44 bytes in this library. */
typedef int jmp_buf[11];
int setjmp(jmp_buf);
void longjmp(jmp_buf, int) __attribute__((noreturn));
