// The judge for blood/pkg/x87: runs the same deterministic random stream as check_x87 through
// the processor's own x87 instructions and prints two hashes and the nanoseconds for each
// operation. It is never linked into Blood or the game; it only measures and compares.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

struct A {
    uint64_t sig;
    uint16_t se;
};

static const uint64_t INT_BIT = 0x8000000000000000ULL;
static const uint16_t SIGN_BIT = 0x8000;

struct Rng { uint64_t s; };

static uint64_t next(Rng& r) {
    r.s += 0x9e3779b97f4a7c15ULL;
    uint64_t z = r.s;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

struct H { uint64_t a; uint64_t b; };

static void feed(H& h, uint64_t v) {
    h.a = (h.a ^ v) * 1099511628211ULL;
    h.b = h.b ^ (v + 0x9e3779b97f4a7c15ULL);
    h.b = (h.b ^ (h.b >> 29)) * 0xbf58476d1ce4e5b9ULL;
    h.b = h.b ^ (h.b >> 32);
}

static void feed_x(H& h, A x) {
    feed(h, x.sig);
    feed(h, (uint64_t)x.se);
}

static A mk(uint16_t se, uint64_t sig) { A a; a.se = se; a.sig = sig; return a; }

static A special(uint64_t i) {
    switch (i) {
    case 0: return mk(0x0000, 0);
    case 1: return mk(0x8000, 0);
    case 2: return mk(0x7fff, INT_BIT);
    case 3: return mk(0xffff, INT_BIT);
    case 4: return mk(0x7fff, 0xc000000000000000ULL);
    case 5: return mk(0x7fff, 0xc000000000000005ULL);
    case 6: return mk(0xffff, 0xc000000000000010ULL);
    case 7: return mk(0x7fff, 0x8000000000000002ULL);
    case 8: return mk(0x0000, 1);
    case 9: return mk(0x7ffe, 0xffffffffffffffffULL);
    case 10: return mk(0x0001, INT_BIT);
    case 11: return mk(0xffff, 0xc000000000000000ULL);
    case 12: return mk(0x3fff, INT_BIT);
    case 13: return mk(0xbfff, INT_BIT);
    case 14: return mk(0x4000, 0xc90fdaa22168c235ULL);
    default: return mk(0x8000, 0x7fffffffffffffffULL);
    }
}

static A from_f32_bits(uint32_t bits) {
    float f;
    memcpy(&f, &bits, 4);
    A o;
    asm volatile("flds %1; fstpt %0" : "=m"(o) : "m"(f) : "st", "st(1)");
    return o;
}

static A from_f64_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, 8);
    A o;
    asm volatile("fldl %1; fstpt %0" : "=m"(o) : "m"(d) : "st", "st(1)");
    return o;
}

static A rand_x80(Rng& r) {
    uint64_t a = next(r);
    uint64_t b = next(r);
    uint64_t pick = a & 63;
    if (pick == 0) return special((a >> 6) & 15);
    if (pick < 24) return from_f32_bits((uint32_t)b);
    if (pick < 34) return from_f64_bits(b);
    bool sign = ((a >> 20) & 1) != 0;
    uint64_t kind = (a >> 21) & 7;
    uint16_t sbit = sign ? SIGN_BIT : 0;
    if (kind == 0) {
        uint64_t sig = ((a >> 24) & 1) == 0 ? 0 : (b & 0x7fffffffffffffffULL);
        return mk(sbit, sig);
    }
    if (kind == 1) {
        if (((a >> 24) & 3) == 0) return mk((uint16_t)(sbit | 0x7fff), INT_BIT);
        uint64_t payload = b & 0x3fffffffffffffffULL;
        if (payload == 0) payload = 1;
        return mk((uint16_t)(sbit | 0x7fff), INT_BIT | payload);
    }
    uint16_t e = (uint16_t)(((a >> 25) & 0x7ffd) + 1);
    uint64_t sig = b | INT_BIT;
    return mk((uint16_t)(sbit | e), sig);
}

static A j_from_i32(int32_t x) {
    A o;
    asm volatile("fildl %1; fstpt %0" : "=m"(o) : "m"(x) : "st", "st(1)");
    return o;
}

static A j_from_u32(uint32_t x) {
    uint64_t v = x;
    A o;
    asm volatile("fildq %1; fstpt %0" : "=m"(o) : "m"(v) : "st", "st(1)");
    return o;
}

static A j_from_i64(int64_t x) {
    A o;
    asm volatile("fildq %1; fstpt %0" : "=m"(o) : "m"(x) : "st", "st(1)");
    return o;
}

static uint32_t j_to_f32_bits(A a) {
    float f;
    asm volatile("fldt %1; fstps %0" : "=m"(f) : "m"(a) : "st", "st(1)");
    uint32_t bits;
    memcpy(&bits, &f, 4);
    return bits;
}

static uint64_t j_to_f64_bits(A a) {
    double d;
    asm volatile("fldt %1; fstpl %0" : "=m"(d) : "m"(a) : "st", "st(1)");
    uint64_t bits;
    memcpy(&bits, &d, 8);
    return bits;
}

static int32_t j_to_i32(A a) {
    int32_t o;
    asm volatile("fldt %1; fisttpl %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static int64_t j_to_i64(A a) {
    int64_t o;
    asm volatile("fldt %1; fisttpq %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static A j_negate(A a) {
    A o;
    asm volatile("fldt %1; fchs; fstpt %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static A j_abs(A a) {
    A o;
    asm volatile("fldt %1; fabs; fstpt %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static A j_round(A a) {
    A o;
    asm volatile("fldt %1; frndint; fstpt %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static A j_trunc(A a) {
    A o;
    uint16_t cw;
    asm volatile("fnstcw %0" : "=m"(cw));
    uint16_t nw = (uint16_t)((cw & ~0x0c00u) | 0x0c00u);
    asm volatile("fldcw %1; fldt %2; frndint; fstpt %0; fldcw %3"
                 : "=m"(o) : "m"(nw), "m"(a), "m"(cw) : "st", "st(1)");
    return o;
}

static A j_sqrt(A a) {
    A o;
    asm volatile("fldt %1; fsqrt; fstpt %0" : "=m"(o) : "m"(a) : "st", "st(1)");
    return o;
}

static A j_add(A a, A b) {
    A o;
    asm volatile("fldt %1; fldt %2; faddp %%st, %%st(1); fstpt %0"
                 : "=m"(o) : "m"(a), "m"(b) : "st", "st(1)");
    return o;
}

static A j_sub(A a, A b) {
    A o;
    asm volatile("fldt %1; fldt %2; fsubrp %%st, %%st(1); fstpt %0"
                 : "=m"(o) : "m"(a), "m"(b) : "st", "st(1)");
    return o;
}

static A j_mul(A a, A b) {
    A o;
    asm volatile("fldt %1; fldt %2; fmulp %%st, %%st(1); fstpt %0"
                 : "=m"(o) : "m"(a), "m"(b) : "st", "st(1)");
    return o;
}

static A j_div(A a, A b) {
    A o;
    asm volatile("fldt %1; fldt %2; fdivrp %%st, %%st(1); fstpt %0"
                 : "=m"(o) : "m"(a), "m"(b) : "st", "st(1)");
    return o;
}

static uint64_t j_compare_bits(A a, A b) {
    uint8_t lt = 0, eq = 0, un = 0;
    asm volatile("fldt %4; fldt %3; fucomip %%st(1), %%st; setb %0; sete %1; setp %2; fstp %%st(0)"
                 : "=m"(lt), "=m"(eq), "=m"(un) : "m"(a), "m"(b) : "st", "st(1)", "cc");
    bool unordered = un != 0;
    bool less = !unordered && lt != 0;
    bool equal = !unordered && eq != 0;
    bool greater = !unordered && lt == 0 && eq == 0;
    bool less_eq = less || equal;
    bool greater_eq = greater || equal;
    bool ordered = !unordered;
    uint64_t bits = 0;
    if (less) bits |= 1;
    if (less_eq) bits |= 2;
    if (greater) bits |= 4;
    if (greater_eq) bits |= 8;
    if (unordered) bits |= 16;
    if (ordered) bits |= 32;
    if (less) bits |= 64;
    if (greater) bits |= 128;
    if (!less) bits |= 256;
    if (!less_eq) bits |= 512;
    return bits;
}

static uint64_t seed_for(uint32_t which) {
    return 0x123456789abcdef0ULL + (uint64_t)which * 0x9e3779b97f4a7c15ULL;
}

static uint64_t now_ns() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ULL + (uint64_t)t.tv_nsec;
}

static void run_op(uint32_t which, uint64_t count) {
    Rng r{seed_for(which)};
    H h{14695981039346656037ULL, 0x6a09e667f3bcc908ULL};
    uint64_t t0 = now_ns();
    for (uint64_t i = 0; i < count; i++) {
        switch (which) {
        case 0: feed_x(h, from_f32_bits((uint32_t)next(r))); break;
        case 1: feed_x(h, from_f64_bits(next(r))); break;
        case 2: feed_x(h, j_from_i32((int32_t)(uint32_t)next(r))); break;
        case 3: feed_x(h, j_from_u32((uint32_t)next(r))); break;
        case 4: feed_x(h, j_from_i64((int64_t)next(r))); break;
        case 5: feed(h, (uint64_t)j_to_f32_bits(rand_x80(r))); break;
        case 6: feed(h, j_to_f64_bits(rand_x80(r))); break;
        case 7: feed(h, (uint32_t)j_to_i32(rand_x80(r))); break;
        case 8: feed(h, (uint32_t)j_to_i64(rand_x80(r))); break;
        case 9: feed(h, (uint64_t)j_to_i64(rand_x80(r))); break;
        case 10: { A a = rand_x80(r); A b = rand_x80(r); feed_x(h, j_add(a, b)); break; }
        case 11: { A a = rand_x80(r); A b = rand_x80(r); feed_x(h, j_sub(a, b)); break; }
        case 12: { A a = rand_x80(r); A b = rand_x80(r); feed_x(h, j_mul(a, b)); break; }
        case 13: { A a = rand_x80(r); A b = rand_x80(r); feed_x(h, j_div(a, b)); break; }
        case 14: feed_x(h, j_sqrt(rand_x80(r))); break;
        case 15: { A a = rand_x80(r); A b = rand_x80(r); feed(h, j_compare_bits(a, b)); break; }
        case 16: feed_x(h, j_negate(rand_x80(r))); break;
        case 17: feed_x(h, j_abs(rand_x80(r))); break;
        case 18: feed_x(h, j_round(rand_x80(r))); break;
        default: feed_x(h, j_trunc(rand_x80(r))); break;
        }
    }
    uint64_t ns = now_ns() - t0;
    printf("%u %llu %llu %llu\n", which, (unsigned long long)h.a, (unsigned long long)h.b,
           (unsigned long long)ns);
}

int main(int argc, char** argv) {
    uint64_t count = argc > 1 ? strtoull(argv[1], nullptr, 10) : 10000000ULL;
    for (uint32_t which = 0; which < 20; which++) run_op(which, count);
    return 0;
}
