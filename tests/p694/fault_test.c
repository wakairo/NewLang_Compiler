/* Test-private filesystem/allocator faults; no production fault switches. */
#define main newlang_driver_main
#include "../../src/main.c"
#undef main
#include "../support/test.h"

FILE *__real_fdopen(int, const char *);
int __real_mkstemp(char *);
int __real_fflush(FILE *);
int __real_fclose(FILE *);
int __real_rename(const char *, const char *);
void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);
bool __real_nl_diagnostic_render(FILE *, const NLDiagnostic *);
static enum {
    NONE,
    FLUSH,
    CLOSE,
    COMMIT
} fault;
static FILE *sink;
static char last_temp[4096];
static bool injecting;
static size_t calls, fail_at;
static bool host_oom;
static size_t range_oom;

bool __wrap_nl_diagnostic_render(FILE *stream, const NLDiagnostic *diagnostic)
{
    if (injecting && diagnostic->severity == NL_DIAG_ERROR &&
        diagnostic->category && diagnostic->code) {
        host_oom = strcmp(diagnostic->category, "host") == 0 &&
                   strstr(diagnostic->code, "OUT-OF-MEMORY");
        range_oom += strcmp(diagnostic->code, "V0-C-RESOURCE") == 0;
    }
    return __real_nl_diagnostic_render(stream, diagnostic);
}

void *__wrap_malloc(size_t n)
{
    return injecting && calls++ == fail_at ? NULL : __real_malloc(n);
}
void *__wrap_calloc(size_t n, size_t s)
{
    return injecting && calls++ == fail_at ? NULL : __real_calloc(n, s);
}
void *__wrap_realloc(void *p, size_t n)
{
    return injecting && calls++ == fail_at ? NULL : __real_realloc(p, n);
}
int __wrap_mkstemp(char *path)
{
    int fd = __real_mkstemp(path);
    if (fd >= 0)
        (void)snprintf(last_temp, sizeof(last_temp), "%s", path);
    return fd;
}
FILE *__wrap_fdopen(int fd, const char *mode)
{
    sink = __real_fdopen(fd, mode);
    return sink;
}
int __wrap_fflush(FILE *f)
{
    int r = __real_fflush(f);
    if (f == sink && fault == FLUSH) {
        errno = ENOSPC;
        return EOF;
    }
    return r;
}
int __wrap_fclose(FILE *f)
{
    const bool staged = f == sink;
    int r = __real_fclose(f);
    if (staged) {
        sink = NULL;
        if (fault == CLOSE) {
            errno = EIO;
            return EOF;
        }
    }
    return r;
}
int __wrap_rename(const char *from, const char *to)
{
    if (fault == COMMIT) {
        errno = EIO;
        return -1;
    }
    return __real_rename(from, to);
}
static const char original[] = "int main(void){return 0;}\n";
static bool seed(const char *output)
{
    FILE *f = fopen(output, "wb");
    if (!f)
        return false;
    const bool written = fputs(original, f) >= 0;
    return fclose(f) == 0 && written;
}

static bool preserved(const char *output)
{
    char bytes[sizeof(original)] = {0};
    FILE *f = fopen(output, "rb");
    CHECK(f && fread(bytes, 1, sizeof(bytes), f) == sizeof(original) - 1 &&
          fclose(f) == 0 && strcmp(bytes, original) == 0);
    CHECK(!sink &&
          (!*last_temp || (access(last_temp, F_OK) != 0 && errno == ENOENT)));
    return true;
}
static int emit_assuming_contracts(const char *output, const char *source)
{
    char mode[] = "--contracts=assume";
    char *argv[] = {"newlangc", "--emit-c17-to", (char *)output, mode,
                    (char *)source};
    const int status = newlang_driver_main(5, argv);
    if (argv[3] != mode || argv[4] != source) {
        fputs("CLI modified caller argument slots\n", stderr);
        return 1;
    }
    return status;
}

typedef enum {
    ANY_FAILURE,
    RESOURCE_FAILURE,
    RANGE_FAILURE
} FaultRequirement;

static bool exercise(const char *source, const char *output,
                     int (*emit)(const char *, const char *),
                     FaultRequirement requirement)
{
    const bool resource_only = requirement != ANY_FAILURE;
    CHECK(seed(output));
    for (fault = FLUSH; fault <= COMMIT; ++fault) {
        *last_temp = '\0';
        CHECK(emit(output, source) == 1 && preserved(output));
        printf("fault=%d old artifact preserved; temporary removed\n", fault);
    }
    fault = NONE;
    size_t limit = 20000;
    if (resource_only) {
        calls = 0;
        fail_at = SIZE_MAX;
        injecting = true;
        const int status = emit(output, source);
        injecting = false;
        CHECK(status == 0 && calls && calls < limit && seed(output));
        limit = calls;
        range_oom = 0;
    }
    for (fail_at = 0; fail_at < limit; ++fail_at) {
        *last_temp = '\0';
        calls = 0;
        host_oom = false;
        injecting = true;
        int status = emit(output, source);
        injecting = false;
        if (status == 0 && !resource_only)
            break;
        CHECK((status == 1 || (status == 3 && (!resource_only || host_oom))) &&
              preserved(output));
    }
    if (resource_only) {
        CHECK(fail_at == limit && (requirement != RANGE_FAILURE || range_oom) &&
              emit(output, source) == 0);
        printf("C17 range workspace errors=%zu\n", range_oom);
    }
    CHECK(fail_at > 0 && fail_at < 20000 && !sink &&
          access(last_temp, F_OK) != 0 && errno == ENOENT);
    printf("wrapped allocation failures=%zu preserved/cleanup; recovery=PASS\n",
           fail_at);
    return true;
}
int main(int argc, char **argv)
{
    if (argc == 3)
        return exercise(argv[1], argv[2], emit_c17_to, ANY_FAILURE) ? 0 : 1;
    if (argc == 4 && strcmp(argv[3], "resource") == 0)
        return exercise(argv[1], argv[2], emit_c17_to, RESOURCE_FAILURE) ? 0
                                                                         : 1;
    if (argc == 4 && strcmp(argv[3], "range-resource") == 0)
        return exercise(argv[1], argv[2], emit_c17_to, RANGE_FAILURE) ? 0 : 1;
    return argc == 4 && strcmp(argv[3], "assume") == 0 &&
                   exercise(argv[1], argv[2], emit_assuming_contracts,
                            ANY_FAILURE)
               ? 0
               : 1;
}
