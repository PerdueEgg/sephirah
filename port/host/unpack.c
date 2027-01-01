/* What an update needs: SHA-256, and the files in a .zip or a .tar.gz. */
#include <stdlib.h>
#include <string.h>
#include "unpack.h"

/* ---- SHA-256 (FIPS 180-4) ---- */

static unsigned turned(unsigned x, int n) { return x >> n | x << (32 - n); }

static void sha_block(unsigned h[8], const unsigned char *d) {
    static const unsigned k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    unsigned w[64], s[8], i;
    for (i = 0; i < 16; i++) {
        w[i] = (unsigned)d[4 * i] << 24 | d[4 * i + 1] << 16 | d[4 * i + 2] << 8 | d[4 * i + 3];
    }
    for (; i < 64; i++) {
        unsigned a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + w[i - 7] + (turned(a, 7) ^ turned(a, 18) ^ a >> 3) + (turned(b, 17) ^ turned(b, 19) ^ b >> 10);
    }
    memcpy(s, h, sizeof s);
    for (i = 0; i < 64; i++) {
        unsigned e = s[4], a = s[0], t = s[7] + (turned(e, 6) ^ turned(e, 11) ^ turned(e, 25)) + ((e & s[5]) ^ (~e & s[6])) + k[i] + w[i],
            u = (turned(a, 2) ^ turned(a, 13) ^ turned(a, 22)) + ((a & s[1]) ^ (a & s[2]) ^ (s[1] & s[2]));
        memmove(s + 1, s, 7 * sizeof *s);
        s[4] += t;
        s[0] = t + u;
    }
    for (i = 0; i < 8; i++) {
        h[i] += s[i];
    }
}

void sha256(const unsigned char *d, size_t size, char to[65]) {
    unsigned h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    unsigned char last[128] = {0};
    size_t i, left = size % 64, end = left < 56 ? 64 : 128;
    for (i = 0; i + 64 <= size; i += 64) {
        sha_block(h, d + i);
    }
    memcpy(last, d + i, left);
    last[left] = 0x80;
    for (i = 0; i < 8; i++) {
        last[end - 1 - i] = (unsigned char)((unsigned long long)size * 8 >> 8 * i);
    }
    for (i = 0; i < end; i += 64) {
        sha_block(h, last + i);
    }
    for (i = 0; i < 64; i++) {
        to[i] = "0123456789abcdef"[h[i / 8] >> (28 - i % 8 * 4) & 15];
    }
    to[64] = 0;
}

/* ---- deflate (RFC 1951) ---- */

typedef struct { const unsigned char *d; size_t size, at; unsigned bits, have; int bad; } Bits;
typedef struct { unsigned short count[16], sign[288]; } Code;

static unsigned take(Bits *b, unsigned n) {
    unsigned v;
    while (b->have < n) {
        if (b->at >= b->size) {
            b->bad = 1;
            return 0;
        }
        b->bits |= (unsigned)b->d[b->at++] << b->have;
        b->have += 8;
    }
    v = b->bits & ((1u << n) - 1);
    b->bits >>= n;
    b->have -= n;
    return v;
}

static int code_make(Code *c, const unsigned char *length, int n) {
    unsigned short at[16];
    int i, left = 1;
    memset(c, 0, sizeof *c);
    for (i = 0; i < n; i++) {
        c->count[length[i]]++;
    }
    c->count[0] = 0;
    for (i = 1, at[1] = 0; i < 16; i++) {
        left = 2 * left - c->count[i];
        if (left < 0) {
            return 0;
        }
        if (i < 15) {
            at[i + 1] = at[i] + c->count[i];
        }
    }
    for (i = 0; i < n; i++) {
        if (length[i]) {
            c->sign[at[length[i]]++] = i;
        }
    }
    return 1;
}

static int sign(Bits *b, const Code *c) {
    int code = 0, first = 0, at = 0, i;
    for (i = 1; i < 16 && !b->bad; i++) {
        code |= take(b, 1);
        if (code - first < c->count[i]) {
            return c->sign[at + code - first];
        }
        at += c->count[i];
        first = (first + c->count[i]) << 1;
        code <<= 1;
    }
    b->bad = 1;
    return 0;
}

/* Gives how much came out, or -1. */
static long long inflate(const unsigned char *d, size_t size, unsigned char *to, size_t room) {
    static const unsigned short long_from[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258},
        far_from[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const unsigned char long_bits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0},
        far_bits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13}, order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Bits b = {d, size};
    Code signs, fars;
    unsigned char length[320];
    size_t n = 0;
    int last, kind, i;
    do {
        last = take(&b, 1);
        kind = take(&b, 2);
        if (kind == 0) {
            unsigned count;
            b.bits = b.have = 0;
            if (b.at + 4 > size) {
                return -1;
            }
            count = d[b.at] | d[b.at + 1] << 8;
            if (count != (~(d[b.at + 2] | d[b.at + 3] << 8) & 0xffff) || b.at + 4 + count > size || count > room - n) {
                return -1;
            }
            memcpy(to + n, d + b.at + 4, count);
            n += count;
            b.at += 4 + count;
            continue;
        }
        if (kind == 3) {
            return -1;
        }
        if (kind == 1) {
            for (i = 0; i < 288; i++) {
                length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            }
            code_make(&signs, length, 288);
            memset(length, 5, 30);
            code_make(&fars, length, 30);
        } else {
            int count = take(&b, 5) + 257, far = take(&b, 5) + 1, all = take(&b, 4) + 4;
            if (count > 286 || far > 30) {
                return -1;
            }
            memset(length, 0, 19);
            for (i = 0; i < all; i++) {
                length[order[i]] = take(&b, 3);
            }
            if (!code_make(&signs, length, 19)) {
                return -1;
            }
            for (i = 0; i < count + far && !b.bad; ) {
                int s = sign(&b, &signs), what = 0, times = 1;
                if (s < 16) {
                    what = s;
                } else if (s == 16) {
                    if (!i) {
                        return -1;
                    }
                    what = length[i - 1];
                    times = 3 + take(&b, 2);
                } else {
                    times = s == 17 ? 3 + take(&b, 3) : 11 + take(&b, 7);
                }
                if (i + times > count + far) {
                    return -1;
                }
                while (times--) {
                    length[i++] = what;
                }
            }
            if (b.bad || !length[256] || !code_make(&signs, length, count) || !code_make(&fars, length + count, far)) {
                return -1;
            }
        }
        while (!b.bad) {
            int s = sign(&b, &signs);
            if (s < 256) {
                if (b.bad || n >= room) {
                    return -1;
                }
                to[n++] = s;
            } else if (s == 256) {
                break;
            } else {
                size_t count, back;
                if (s > 285) {
                    return -1;
                }
                count = long_from[s - 257] + take(&b, long_bits[s - 257]);
                s = sign(&b, &fars);
                if (s > 29) {
                    return -1;
                }
                back = far_from[s] + take(&b, far_bits[s]);
                if (b.bad || back > n || count > room - n) {
                    return -1;
                }
                for (; count; count--, n++) {
                    to[n] = to[n - back];
                }
            }
        }
    } while (!last && !b.bad);
    return b.bad ? -1 : (long long)n;
}

/* ---- the two kinds of archive ---- */

static unsigned two(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned four(const unsigned char *p) { return two(p) | two(p + 2) << 16; }

/* A name that stays in the folder: no way up, no drive, no root. */
static int name_good(const char *s) {
    const char *p;
    if (!*s || *s == '/') {
        return 0;
    }
    for (p = s; *p; p++) {
        if (*p == '\\' || *p == ':' || (unsigned char)*p < ' ' || (p[0] == '.' && p[1] == '.')) {
            return 0;
        }
    }
    return 1;
}

static int unzip(const unsigned char *d, size_t size, UnpackFile each, void *own) {
    size_t at = size < 22 ? 0 : size - 22, n, i;
    for (; at && four(d + at) != 0x06054b50; at--) {
    }
    if (!at) {
        return 0;
    }
    n = two(d + at + 10);
    at = four(d + at + 16);
    for (i = 0; i < n; i++) {
        unsigned packed, whole, name_long, from, kind;
        char name[256];
        unsigned char *to;
        int ok;
        if (at + 46 > size || four(d + at) != 0x02014b50) {
            return 0;
        }
        kind = two(d + at + 10), packed = four(d + at + 20), whole = four(d + at + 24), name_long = two(d + at + 28), from = four(d + at + 42);
        if (name_long >= sizeof name || at + 46 + name_long > size || (size_t)from + 30 > size || whole > UNPACK_MOST) {
            return 0;
        }
        memcpy(name, d + at + 46, name_long);
        name[name_long] = 0;
        at += 46 + name_long + two(d + at + 30) + two(d + at + 32);
        if (!name_good(name)) {
            return 0;
        }
        if (name[name_long - 1] == '/') {
            continue;
        }
        from += 30 + two(d + from + 26) + two(d + from + 28);
        if (from > size || packed > size - from || !(to = malloc((size_t)whole + 1))) {
            return 0;
        }
        ok = kind == 8 ? inflate(d + from, packed, to, whole) == whole : kind == 0 && packed == whole;
        if (ok && !kind) {
            memcpy(to, d + from, whole);
        }
        ok = ok && each(own, name, to, whole);
        free(to);
        if (!ok) {
            return 0;
        }
    }
    return n > 0;
}

static int untar(const unsigned char *d, size_t size, UnpackFile each, void *own) {
    size_t at, whole;
    unsigned char *t;
    int ok = 1, files = 0;
    if (size < 18 || d[0] != 31 || d[1] != 139 || d[2] != 8 || d[3]) {       /* as `gzip -n` makes it: nothing between its head and what is packed */
        return 0;
    }
    whole = four(d + size - 4);
    if (whole > UNPACK_MOST || !(t = malloc(whole + 1))) {
        return 0;
    }
    ok = inflate(d + 10, size - 18, t, whole) == (long long)whole;
    for (at = 0; ok && at + 512 <= whole && t[at]; ) {
        char name[101];
        size_t n = 0;
        int i;
        memcpy(name, t + at, 100);
        name[100] = 0;
        for (i = 124; i < 135 && t[at + i] >= '0' && t[at + i] <= '7'; i++) {
            n = n * 8 + t[at + i] - '0';
        }
        ok = !t[at + 345] && name_good(name) && n <= whole - at - 512;
        if (ok && (t[at + 156] == '0' || !t[at + 156])) {
            ok = each(own, name, t + at + 512, n);
            files++;
        } else {
            ok = ok && t[at + 156] == '5';      /* a folder; links and the like are not taken */
        }
        at += 512 + (n + 511) / 512 * 512;
    }
    free(t);
    return ok && files;
}

int unpack(const unsigned char *d, size_t size, UnpackFile each, void *own) { return size > 4 && d[0] == 'P' ? unzip(d, size, each, own) : untar(d, size, each, own); }
