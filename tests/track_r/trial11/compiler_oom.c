/* Linux/glibc interposer. Fail one actual allocation during the compiler's
 * dynamic execution. Numbers enumerate calls after this DSO is initialized. */
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

extern void *__libc_malloc(size_t size);
extern void *__libc_calloc(size_t count, size_t size);
extern void *__libc_realloc(void *address, size_t size);

static unsigned long ordinal;
static unsigned long target;
static int active;

__attribute__((constructor))
static void start(void)
{
    const char *value = getenv("R11_COMPILER_ALLOC");
    if (value == NULL) {
        return;
    }
    while (*value >= '0' && *value <= '9') {
        target = target * 10 + (unsigned long)(*value++ - '0');
    }
    active = 1;
}

__attribute__((destructor))
static void finish(void)
{
    char buffer[32];
    size_t start = sizeof(buffer) - 1;
    buffer[start] = '\n';
    unsigned long count = ordinal;
    do {
        buffer[--start] = (char)('0' + count % 10);
        count /= 10;
    } while (count != 0);
    if (active) {
        (void)write(STDERR_FILENO, "R11 compiler allocation count ", 30);
        (void)write(STDERR_FILENO, buffer + start, sizeof(buffer) - start);
    }
}

static int fail(void)
{
    if (active && ++ordinal == target) {
        (void)write(STDERR_FILENO, "R11 compiler ENOMEM injected\n", 29);
        errno = ENOMEM;
        return 1;
    }
    return 0;
}

void *malloc(size_t size)
{
    return fail() ? NULL : __libc_malloc(size);
}

void *calloc(size_t count, size_t size)
{
    return fail() ? NULL : __libc_calloc(count, size);
}

void *realloc(void *address, size_t size)
{
    return size != 0 && fail() ? NULL : __libc_realloc(address, size);
}
