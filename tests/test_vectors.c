/* Runs the language-neutral vectors (tests/vectors/strictnum-vectors-v1.csv)
 * against every public parser entry point.
 *
 *   test_vectors <path-to-csv>
 *
 * Each row is executed through every applicable entry point:
 *   variant 0  sn_parse_<t>            (decimal, explicit length)   base 10 only
 *   variant 1  sn_parse_<t>_base       (explicit length)
 *   variant 2  sn_parse_<t>_z          (decimal, NUL-terminated)    base 10 only
 *   variant 3  sn_parse_<t>_base_z     (NUL-terminated)
 * Variants 2 and 3 run only for rows whose form is "both" or "z".
 *
 * The run FAILS if any (type, variant, status) combination that this build
 * provides is never exercised, so the vectors cannot silently stop covering
 * a public entry point. Written in C89 so it also builds in the fallback
 * configurations (STRICTNUM_NO_STDINT, STRICTNUM_NO_64). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../strictnum.h"

#define SCHEMA_EXPECTED 1
#define LINE_MAX_LEN 8192
#define INPUT_MAX 2048
#define NTYPES 8
#define NVARIANTS 4
#define NSTATUS 5

#ifdef SN_HAVE_64
typedef sn_i64 max_s;
typedef sn_u64 max_u;
#else
typedef long max_s;
typedef unsigned long max_u;
#endif

static const char *const type_names[NTYPES] = {
    "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64"
};
static const char *const status_names[NSTATUS] = {
    "OK", "EMPTY", "SYNTAX", "RANGE", "ARG"
};
static const sn_status status_values[NSTATUS] = {
    SN_OK, SN_ERR_EMPTY, SN_ERR_SYNTAX, SN_ERR_RANGE, SN_ERR_ARG
};

typedef struct {
    char id[32];
    int type;
    unsigned long base;
    int form_z;   /* row allows the _z entry points */
    int form_len; /* row allows the explicit-length entry points */
    int is_null;
    size_t len;
    unsigned char buf[INPUT_MAX + 1];
    int status;
    char value[32];
} row;

static unsigned long g_rows, g_checks, g_fails, g_skipped;
static unsigned long g_cover[NTYPES][NVARIANTS][NSTATUS];

static void fmt_unsigned(max_u v, char *out)
{
    char tmp[32];
    int n = 0, i;
    if (v == 0) { strcpy(out, "0"); return; }
    while (v != 0) { tmp[n++] = (char)('0' + (int)(v % 10u)); v /= 10u; }
    for (i = 0; i < n; ++i) out[i] = tmp[n - 1 - i];
    out[n] = '\0';
}

static void fmt_signed(max_s v, char *out)
{
    if (v < 0) {
        /* magnitude of v without overflow: -(v+1) + 1 */
        max_u m = (max_u)(-(v + 1)) + 1u;
        out[0] = '-';
        fmt_unsigned(m, out + 1);
    } else {
        fmt_unsigned((max_u)v, out);
    }
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static void report(const row *r, int variant, const char *what, const char *got)
{
    ++g_fails;
    if (g_fails <= 25)
        fprintf(stderr, "FAIL %s (%s base %lu, variant %d): %s; got %s\n",
                r->id, type_names[r->type], r->base, variant, what, got);
}

/* One runner per public type. T is the sn_* type, SIGNED selects formatting. */
#define RUNNER(TN, T, IDX, SIGNED)                                              \
static void run_##TN(const row *r)                                              \
{                                                                               \
    int variant;                                                                \
    for (variant = 0; variant < NVARIANTS; ++variant) {                         \
        T out = (T)85;                                                          \
        sn_status st;                                                           \
        const char *p = r->is_null ? NULL : (const char *)r->buf;               \
        char got[32];                                                           \
        if (variant >= 2 && !r->form_z) continue;                               \
        if (variant < 2 && !r->form_len) continue;                              \
        if ((variant == 0 || variant == 2) && r->base != 10ul) continue;        \
        if (variant == 0)      st = sn_parse_##TN(p, r->len, &out);             \
        else if (variant == 1) st = sn_parse_##TN##_base(p, r->len, (unsigned)r->base, &out); \
        else if (variant == 2) st = sn_parse_##TN##_z(p, &out);                 \
        else                   st = sn_parse_##TN##_base_z(p, (unsigned)r->base, &out); \
        ++g_checks;                                                             \
        ++g_cover[IDX][variant][r->status];                                     \
        if (st != status_values[r->status]) {                                   \
            report(r, variant, status_names[r->status], sn_status_string(st));  \
            continue;                                                           \
        }                                                                       \
        if (st == SN_OK) {                                                      \
            if (SIGNED) fmt_signed((max_s)out, got);                            \
            else fmt_unsigned((max_u)out, got);                                 \
            if (strcmp(got, r->value) != 0)                                     \
                report(r, variant, r->value, got);                              \
        } else if (out != (T)85) {                                              \
            report(r, variant, "output must be unchanged on error", "modified"); \
        }                                                                       \
    }                                                                           \
}

RUNNER(i8, sn_i8, 0, 1)
RUNNER(i16, sn_i16, 1, 1)
RUNNER(i32, sn_i32, 2, 1)
RUNNER(u8, sn_u8, 4, 0)
RUNNER(u16, sn_u16, 5, 0)
RUNNER(u32, sn_u32, 6, 0)
#ifdef SN_HAVE_64
RUNNER(i64, sn_i64, 3, 1)
RUNNER(u64, sn_u64, 7, 0)
#endif

static int type_available(int t)
{
#ifdef SN_HAVE_64
    (void)t;
    return 1;
#else
    return t != 3 && t != 7;
#endif
}

static int lookup(const char *s, const char *const *names, int n)
{
    int i;
    for (i = 0; i < n; ++i)
        if (strcmp(s, names[i]) == 0) return i;
    return -1;
}

/* Splits `line` on commas into exactly 7 fields; returns 0 on success. */
static int split7(char *line, char *f[7])
{
    int n = 0;
    char *p = line;
    f[n++] = p;
    while (*p != '\0') {
        if (*p == ',') {
            *p = '\0';
            if (n == 7) return -1;
            f[n++] = p + 1;
        }
        ++p;
    }
    return n == 7 ? 0 : -1;
}

static int parse_row(char *line, row *r)
{
    char *f[7];
    char *end;
    size_t i, hl;
    if (split7(line, f) != 0) return -1;
    if (strlen(f[0]) >= sizeof r->id) return -1;
    strcpy(r->id, f[0]);
    r->type = lookup(f[1], type_names, NTYPES);
    if (r->type < 0) return -1;
    r->base = strtoul(f[2], &end, 10);
    if (*f[2] == '\0' || *end != '\0') return -1;
    if (strcmp(f[3], "both") == 0)     { r->form_len = 1; r->form_z = 1; }
    else if (strcmp(f[3], "len") == 0) { r->form_len = 1; r->form_z = 0; }
    else if (strcmp(f[3], "z") == 0)   { r->form_len = 0; r->form_z = 1; }
    else return -1;
    r->is_null = 0;
    r->len = 0;
    if (strncmp(f[4], "NULL", 4) == 0) {
        /* "NULL" is (NULL, 0); "NULL:<n>" is (NULL, n) for the length API. */
        r->is_null = 1;
        if (f[4][4] == ':') {
            r->len = (size_t)strtoul(f[4] + 5, &end, 10);
            if (f[4][5] == '\0' || *end != '\0') return -1;
        } else if (f[4][4] != '\0') {
            return -1;
        }
    } else {
        hl = strlen(f[4]);
        if (hl % 2u != 0 || hl / 2u > INPUT_MAX) return -1;
        for (i = 0; i < hl; i += 2) {
            int hi = hexval(f[4][i]), lo = hexval(f[4][i + 1]);
            if (hi < 0 || lo < 0) return -1;
            r->buf[i / 2u] = (unsigned char)(hi * 16 + lo);
        }
        r->len = hl / 2u;
        r->buf[r->len] = 0; /* terminator for the _z entry points */
    }
    r->status = lookup(f[5], status_names, NSTATUS);
    if (r->status < 0) return -1;
    if (strlen(f[6]) >= sizeof r->value) return -1;
    strcpy(r->value, f[6]);
    return 0;
}

int main(int argc, char **argv)
{
    FILE *fp;
    static char line[LINE_MAX_LEN];
    static row r;
    int schema_seen = 0, t, v, s;
    unsigned long lineno = 0, holes = 0;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <vectors.csv>\n", argv[0]);
        return 2;
    }
    fp = fopen(argv[1], "rb");
    if (fp == NULL) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 2;
    }
    while (fgets(line, (int)sizeof line, fp) != NULL) {
        size_t n = strlen(line);
        ++lineno;
        if (n == 0 || line[n - 1] != '\n') {
            fprintf(stderr, "line %lu: missing newline or line too long\n", lineno);
            return 1;
        }
        line[--n] = '\0';
        if (n > 0 && line[n - 1] == '\r') {
            fprintf(stderr, "line %lu: CR found; vectors must use LF\n", lineno);
            return 1;
        }
        if (line[0] == '#') {
            int schema;
            if (sscanf(line, "# strictnum semantic test vectors. schema: %d", &schema) == 1) {
                if (schema != SCHEMA_EXPECTED) {
                    fprintf(stderr, "unsupported vector schema %d (expected %d)\n",
                            schema, SCHEMA_EXPECTED);
                    return 1;
                }
                schema_seen = 1;
            }
            continue;
        }
        if (!schema_seen) {
            fprintf(stderr, "line %lu: data before the schema line\n", lineno);
            return 1;
        }
        if (parse_row(line, &r) != 0) {
            fprintf(stderr, "line %lu: malformed vector row\n", lineno);
            return 1;
        }
        ++g_rows;
        if (!type_available(r.type)) { ++g_skipped; continue; }
        switch (r.type) {
        case 0: run_i8(&r); break;
        case 1: run_i16(&r); break;
        case 2: run_i32(&r); break;
        case 4: run_u8(&r); break;
        case 5: run_u16(&r); break;
        case 6: run_u32(&r); break;
#ifdef SN_HAVE_64
        case 3: run_i64(&r); break;
        case 7: run_u64(&r); break;
#endif
        default: break;
        }
    }
    fclose(fp);
    if (!schema_seen) {
        fprintf(stderr, "no schema line found\n");
        return 1;
    }

    /* Coverage matrix: every provided type x entry point x status. */
    for (t = 0; t < NTYPES; ++t) {
        if (!type_available(t)) continue;
        for (v = 0; v < NVARIANTS; ++v)
            for (s = 0; s < NSTATUS; ++s)
                if (g_cover[t][v][s] == 0) {
                    ++holes;
                    fprintf(stderr, "COVERAGE HOLE: %s variant %d status %s never exercised\n",
                            type_names[t], v, status_names[s]);
                }
    }
    printf("vectors: %lu rows (%lu skipped: 64-bit API not provided), %lu checks, "
           "%lu coverage holes, %lu failures\n",
           g_rows, g_skipped, g_checks, holes, g_fails);
    return (g_fails == 0 && holes == 0) ? 0 : 1;
}
