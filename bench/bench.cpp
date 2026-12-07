// strictnum benchmark: strictnum vs a correct strtol/strtoul wrapper vs
// std::from_chars, with IDENTICAL semantics, on reproducible inputs.
//
//   bench [--n COUNT] [--runs RUNS] [--passes PASSES] [--csv]
//
// Methodology (see docs/benchmarks.md):
//  * Inputs are generated from a fixed seed, so every run sees the same data.
//  * Before any timing, every implementation is run on every input and the
//    results (accepted?, value) must be identical; otherwise the benchmark
//    exits with an error. A baseline that is faster only because it checks
//    less would be a misleading comparison.
//  * "raw strtoul" has weaker semantics and is shown for reference only.
//  * Each measurement is RUNS repeats of PASSES passes over the dataset;
//    the minimum and median ns/parse are reported. Results feed a checksum so
//    the compiler cannot discard the work. Nothing here gates CI on timing.
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <system_error>
#include <vector>

#include "strictnum.h"

#ifndef BENCH_FLAGS
#define BENCH_FLAGS "(not recorded)"
#endif

namespace {

// ---- Deterministic generator ------------------------------------------------
struct Rng {
    std::uint64_t s;
    explicit Rng(std::uint64_t seed) : s(seed) {}
    std::uint64_t next() {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return s * 0x2545F4914F6CDD1DULL;
    }
};

// ---- Datasets: one contiguous pool of NUL-terminated strings ---------------
struct Dataset {
    const char *name;
    bool is_signed;
    unsigned base;
    std::vector<char> pool;
    std::vector<std::size_t> off;
    void add(const std::string &str) {
        off.push_back(pool.size());
        pool.insert(pool.end(), str.begin(), str.end());
        pool.push_back('\0');
    }
    std::size_t size() const { return off.size(); }
    const char *at(std::size_t i) const { return pool.data() + off[i]; }
};

std::string to_base(std::uint64_t v, unsigned base) {
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    if (v == 0) return "0";
    std::string r;
    while (v) { r.insert(r.begin(), digits[v % base]); v /= base; }
    return r;
}

std::vector<Dataset> make_datasets(std::size_t n) {
    std::vector<Dataset> sets(5);
    Rng rng(0x5EED1234ABCDEFULL);

    sets[0].name = "short-decimal u32 (0..65535)"; sets[0].is_signed = false; sets[0].base = 10;
    sets[1].name = "full-width decimal u32";       sets[1].is_signed = false; sets[1].base = 10;
    sets[2].name = "signed decimal i32";           sets[2].is_signed = true;  sets[2].base = 10;
    sets[3].name = "hex u32 (8 digits)";           sets[3].is_signed = false; sets[3].base = 16;
    sets[4].name = "mixed u32 (10% invalid)";      sets[4].is_signed = false; sets[4].base = 10;

    static const char *const bad[] = {
        "", "12abc", "-1", " 7", "4294967296", "99999999999999999999", "0x10", "1_0", "+5", "7 "
    };
    for (std::size_t i = 0; i < n; ++i) {
        sets[0].add(to_base(rng.next() & 0xFFFFu, 10));
        sets[1].add(to_base(static_cast<std::uint32_t>(rng.next()), 10));
        std::int32_t sv = static_cast<std::int32_t>(static_cast<std::uint32_t>(rng.next()));
        sets[2].add(sv < 0 ? "-" + to_base(static_cast<std::uint64_t>(-static_cast<std::int64_t>(sv)), 10)
                           : to_base(static_cast<std::uint64_t>(sv), 10));
        sets[3].add(to_base(static_cast<std::uint32_t>(rng.next()) | 0x10000000u, 16));
        if (rng.next() % 10 == 0)
            sets[4].add(bad[rng.next() % (sizeof bad / sizeof bad[0])]);
        else
            sets[4].add(to_base(static_cast<std::uint32_t>(rng.next()), 10));
    }
    return sets;
}

// ---- Implementations with IDENTICAL semantics --------------------------------
// Each returns true on success and stores the value in a 64-bit out parameter
// (so signed and unsigned share one signature).

bool impl_strictnum(const char *s, bool is_signed, unsigned base, std::int64_t &out) {
    if (is_signed) {
        sn_i32 v;
        if (sn_parse_i32_base_z(s, base, &v) != SN_OK) return false;
        out = v; return true;
    }
    sn_u32 v;
    if (sn_parse_u32_base_z(s, base, &v) != SN_OK) return false;
    out = static_cast<std::int64_t>(v); return true;
}

bool leading_ok(const char *s, bool is_signed) {
    // strtol/strtoul accept leading whitespace and '+', and strtoul accepts
    // '-'. strictnum does not; the wrapper must reject them to match.
    if (s[0] == '\0') return false;
    if (s[0] == '+' || s[0] == ' ' || (s[0] >= '\t' && s[0] <= '\r')) return false;
    if (!is_signed && s[0] == '-') return false;
    return true;
}

bool impl_strtol_checked(const char *s, bool is_signed, unsigned base, std::int64_t &out) {
    if (!leading_ok(s, is_signed)) return false;
    char *end = nullptr;
    errno = 0;
    if (is_signed) {
        long v = std::strtol(s, &end, static_cast<int>(base));
        if (end == s || *end != '\0' || errno == ERANGE) return false;
        if (v < -2147483647L - 1L || v > 2147483647L) return false;
        out = v; return true;
    }
    unsigned long v = std::strtoul(s, &end, static_cast<int>(base));
    if (end == s || *end != '\0' || errno == ERANGE) return false;
    if (v > 0xFFFFFFFFUL) return false;
    out = static_cast<std::int64_t>(v); return true;
}

bool impl_from_chars(const char *s, bool is_signed, unsigned base, std::int64_t &out) {
    const char *last = s + std::strlen(s);
    if (is_signed) {
        std::int32_t v = 0;
        std::from_chars_result r = std::from_chars(s, last, v, static_cast<int>(base));
        if (r.ec != std::errc() || r.ptr != last) return false;
        out = v; return true;
    }
    std::uint32_t v = 0;
    std::from_chars_result r = std::from_chars(s, last, v, static_cast<int>(base));
    if (r.ec != std::errc() || r.ptr != last) return false;
    out = static_cast<std::int64_t>(v); return true;
}

// Reference only: NO validation, so NOT equivalent. Shows the cost of nothing.
bool impl_raw_strtoul(const char *s, bool is_signed, unsigned base, std::int64_t &out) {
    out = is_signed ? std::strtol(s, nullptr, static_cast<int>(base))
                    : static_cast<std::int64_t>(std::strtoul(s, nullptr, static_cast<int>(base)));
    return true;
}

struct Impl {
    const char *name;
    bool (*fn)(const char *, bool, unsigned, std::int64_t &);
    bool equivalent;
};

const Impl impls[] = {
    {"strictnum",                impl_strictnum,       true},
    {"strtol/strtoul (checked)", impl_strtol_checked,  true},
    {"std::from_chars",          impl_from_chars,      true},
    {"raw strtoul (no checks)",  impl_raw_strtoul,     false},
};

// ---- Equivalence check -------------------------------------------------------
bool verify(const std::vector<Dataset> &sets) {
    bool ok = true;
    for (const Dataset &d : sets) {
        std::size_t valid = 0;
        for (std::size_t i = 0; i < d.size(); ++i) {
            std::int64_t ref = 0, got = 0;
            bool rok = impls[0].fn(d.at(i), d.is_signed, d.base, ref);
            valid += rok;
            for (const Impl &im : impls) {
                if (!im.equivalent) continue;
                bool gok = im.fn(d.at(i), d.is_signed, d.base, got);
                if (gok != rok || (gok && got != ref)) {
                    std::fprintf(stderr, "SEMANTIC MISMATCH [%s] \"%s\" (%s): strictnum=%d/%lld got=%d/%lld\n",
                                 d.name, d.at(i), im.name, rok, static_cast<long long>(ref),
                                 gok, static_cast<long long>(got));
                    ok = false;
                    if (!ok) return false;
                }
            }
        }
        std::printf("verified %-30s %zu inputs, %zu valid: all equivalent implementations agree\n",
                    d.name, d.size(), valid);
    }
    return ok;
}

// ---- Timing --------------------------------------------------------------------
volatile std::uint64_t g_sink;

double time_once(const Impl &im, const Dataset &d, int passes) {
    std::uint64_t checksum = 0;
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    for (int p = 0; p < passes; ++p) {
        for (std::size_t i = 0; i < d.size(); ++i) {
            std::int64_t v = 0;
            bool ok = im.fn(d.at(i), d.is_signed, d.base, v);
            checksum += ok ? static_cast<std::uint64_t>(v) + 1u : 0u;
        }
    }
    std::chrono::steady_clock::time_point t1 = std::chrono::steady_clock::now();
    g_sink = checksum;
    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
    return ns / (static_cast<double>(d.size()) * passes);
}

}  // namespace

int main(int argc, char **argv) {
    std::size_t n = 200000;
    int runs = 15, passes = 5;
    bool csv = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--n") && i + 1 < argc) n = static_cast<std::size_t>(std::atol(argv[++i]));
        else if (!std::strcmp(argv[i], "--runs") && i + 1 < argc) runs = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--passes") && i + 1 < argc) passes = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--csv")) csv = true;
        else { std::fprintf(stderr, "usage: %s [--n N] [--runs R] [--passes P] [--csv]\n", argv[0]); return 2; }
    }
    if (n == 0 || runs < 1 || passes < 1) { std::fprintf(stderr, "invalid arguments\n"); return 2; }

    std::vector<Dataset> sets = make_datasets(n);
    if (!verify(sets)) return 1;

    std::printf("\nflags: %s\n", BENCH_FLAGS);
    std::printf("n=%zu inputs per dataset, %d runs x %d passes; ns per parse (min / median)\n\n",
                n, runs, passes);
    if (csv) std::printf("dataset,implementation,equivalent,min_ns,median_ns\n");
    for (const Dataset &d : sets) {
        if (!csv) std::printf("%s\n", d.name);
        for (const Impl &im : impls) {
            std::vector<double> samples;
            time_once(im, d, 1);  // warm-up
            for (int r = 0; r < runs; ++r) samples.push_back(time_once(im, d, passes));
            std::sort(samples.begin(), samples.end());
            double mn = samples.front(), med = samples[samples.size() / 2];
            if (csv)
                std::printf("%s,%s,%d,%.2f,%.2f\n", d.name, im.name, im.equivalent, mn, med);
            else
                std::printf("  %-26s %8.2f / %8.2f%s\n", im.name, mn, med,
                            im.equivalent ? "" : "   (not equivalent: reference only)");
        }
        if (!csv) std::printf("\n");
    }
    return 0;
}
