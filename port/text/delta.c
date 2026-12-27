/* Reads a file through a patch for it: VCDIFF (RFC 3284) with the standard table of instructions and the checksum that xdelta3 adds, without a second compression,
 * which is how xdelta3 writes by default. The target is made in windows (8 MB each in the fans' patch for this game); only the windows that are read are worked out,
 * and the last few are kept. Written from the RFC; nothing of xdelta's code is in here. */
#include <stdlib.h>
#include <string.h>
#include "delta.h"

extern void host_log(const char *format, ...);

typedef struct {
    long long at, source_at, data, inst, addr;  /* in the target; in the base; its three parts in the patch */
    unsigned size, source_size, data_size, inst_size, addr_size, sum;
    int has_sum;
} Window;

#define KEPT 3
struct Delta {
    FILE *patch, *base, *more;
    long long base_size;
    Window *windows;
    int count;
    long long size;
    struct { int window; unsigned char *bytes; unsigned used; } kept[KEPT];
    unsigned uses;
    int told;
};

/* the table of the 256 instructions: one or two of RUN, ADD, COPY each, with a size (0 = it follows) and for COPY a way to say from where */
enum { NONE, RUN, ADD, COPY };
static struct { unsigned char type[2], size[2], mode[2]; } table[256];

static void table_make(void) {
    int i = 0, m, a, c;
    if (table[1].type[0]) {
        return;
    }
    table[i++].type[0] = RUN;
    for (a = 0; a <= 17; a++, i++) {
        table[i].type[0] = ADD;
        table[i].size[0] = a;
    }
    for (m = 0; m < 9; m++) {
        for (c = 3; c <= 18; c++, i++) {
            table[i].type[0] = COPY;
            table[i].size[0] = c == 3 ? 0 : c;
            table[i].mode[0] = m;
        }
    }
    for (m = 0; m < 9; m++) {
        for (a = 1; a <= 4; a++) {
            for (c = 4; c <= (m < 6 ? 6 : 4); c++, i++) {
                table[i].type[0] = ADD;
                table[i].size[0] = a;
                table[i].type[1] = COPY;
                table[i].size[1] = c;
                table[i].mode[1] = m;
            }
        }
    }
    for (m = 0; m < 9; m++, i++) {
        table[i].type[0] = COPY;
        table[i].size[0] = 4;
        table[i].mode[0] = m;
        table[i].type[1] = ADD;
        table[i].size[1] = 1;
    }
}

/* a number, seven bits a byte, the highest first; 0 = the bytes ran out */
static int number(const unsigned char **p, const unsigned char *end, unsigned long long *v) {
    *v = 0;
    while (*p < end) {
        unsigned char b = *(*p)++;
        *v = *v << 7 | (b & 127);
        if (!(b & 128)) {
            return 1;
        }
    }
    return 0;
}

int delta_is(FILE *patch) {
    unsigned char h[5];
    return patch && !_fseeki64(patch, 0, SEEK_SET) && fread(h, 1, 5, patch) == 5 && h[0] == 0xd6 && h[1] == 0xc3 && h[2] == 0xc4;
}

Delta *delta_open(FILE *patch, FILE *base, FILE *more) {
    unsigned char h[128];
    const unsigned char *p, *end;
    unsigned long long v, source_size, source_at, rest, size, data, inst, addr;
    long long at;
    Delta *d = calloc(1, sizeof *d);
    int room = 0, i;
    table_make();
    d->patch = patch;
    d->base = base;
    d->more = more;
    d->base_size = base && !_fseeki64(base, 0, SEEK_END) ? _ftelli64(base) : 0;
    for (i = 0; i < KEPT; i++) {
        d->kept[i].window = -1;
    }
    if (!base || !delta_is(patch) || _fseeki64(patch, 0, SEEK_SET) || fread(h, 1, sizeof h, patch) < 16) {
        goto bad;
    }
    if (h[4] & 3) {                             /* a second compression, or a table of its own */
        host_log("the patch is compressed in a way that is not read here");
        goto bad;
    }
    p = h + 5;
    end = h + sizeof h;
    at = 5;
    if (h[4] & 4) {                             /* a note of the program that made it */
        if (!number(&p, end, &v)) {
            goto bad;
        }
        at = p - h + (long long)v;
    }
    for (;;) {
        Window *w;
        size_t got;
        if (_fseeki64(patch, at, SEEK_SET) || (got = fread(h, 1, sizeof h, patch)) == 0) {
            break;                              /* the end */
        }
        p = h;
        end = h + got;
        i = *p++;
        source_size = source_at = 0;
        if (i & 2 || (i & 1 && (!number(&p, end, &source_size) || !number(&p, end, &source_at)))) {
            goto bad;                           /* (from the target of an earlier window: xdelta does not write that) */
        }
        if (!number(&p, end, &rest)) {          /* how long the window is from here on */
            goto bad;
        }
        rest += p - h;
        if (!number(&p, end, &size) || p >= end || *p++ != 0 || !number(&p, end, &data) || !number(&p, end, &inst) || !number(&p, end, &addr) || p + 4 > end) {
            goto bad;
        }
        if (d->count == room) {
            d->windows = realloc(d->windows, (room = room * 2 + 64) * sizeof *d->windows);
        }
        w = &d->windows[d->count++];
        memset(w, 0, sizeof *w);
        if (i & 4) {
            w->has_sum = 1;
            w->sum = (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
            p += 4;
        }
        w->at = d->size;
        w->size = (unsigned)size;
        w->source_size = (unsigned)source_size;
        w->source_at = (long long)source_at;
        w->data = at + (p - h);
        w->data_size = (unsigned)data;
        w->inst = w->data + (long long)data;
        w->inst_size = (unsigned)inst;
        w->addr = w->inst + (long long)inst;
        w->addr_size = (unsigned)addr;
        if (w->addr + (long long)addr != at + (long long)rest || size > 64 << 20) {
            goto bad;
        }
        d->size += w->size;
        at += (long long)rest;
    }
    if (!d->count) {
        goto bad;
    }
    return d;
bad:
    delta_close(d);
    return 0;
}

void delta_close(Delta *d) {
    int i;
    if (!d) {
        return;
    }
    for (i = 0; i < KEPT; i++) {
        free(d->kept[i].bytes);
    }
    if (d->patch) {
        fclose(d->patch);
    }
    if (d->base) {
        fclose(d->base);
    }
    if (d->more) {
        fclose(d->more);
    }
    free(d->windows);
    free(d);
}

static int part(Delta *d, long long at, unsigned size, unsigned char **to) {
    *to = malloc(size + 16);
    memset(*to + size, 0, 16);
    return *to && !_fseeki64(d->patch, at, SEEK_SET) && fread(*to, 1, size, d->patch) == size;
}

static void from_base(Delta *d, long long at, unsigned char *to, unsigned size) {
    size_t got = 0;
    if (at < d->base_size && !_fseeki64(d->base, at, SEEK_SET)) {
        got = fread(to, 1, size, d->base);
    }
    if (got < size && d->more && !_fseeki64(d->more, at + (long long)got - d->base_size, SEEK_SET)) {
        got += fread(to + got, 1, size - got, d->more);
    }
    memset(to + got, 0, size - got);
}

/* Works one window out. 0 = the patch is damaged. */
static int window_make(Delta *d, const Window *w, unsigned char *out) {
    unsigned char *data = 0, *inst = 0, *addr = 0;
    const unsigned char *dp, *ip, *ap, *dend, *iend, *aend;
    unsigned near[4] = {0, 0, 0, 0}, same[768], next = 0, done = 0, k;
    int good = 0;
    memset(same, 0, sizeof same);
    if (!part(d, w->data, w->data_size, &data) || !part(d, w->inst, w->inst_size, &inst) || !part(d, w->addr, w->addr_size, &addr)) {
        goto end;
    }
    dp = data, dend = data + w->data_size;
    ip = inst, iend = inst + w->inst_size;
    ap = addr, aend = addr + w->addr_size;
    while (ip < iend) {
        unsigned code = *ip++;
        for (k = 0; k < 2; k++) {
            unsigned type = table[code].type[k], size = table[code].size[k], mode = table[code].mode[k];
            unsigned long long v;
            if (type == NONE) {
                continue;
            }
            if (size == 0) {
                if (!number(&ip, iend, &v)) {
                    goto end;
                }
                size = (unsigned)v;
            }
            if (size > w->size - done) {
                goto end;
            }
            if (type == ADD) {
                if (size > (unsigned)(dend - dp)) {
                    goto end;
                }
                memcpy(out + done, dp, size);
                dp += size;
            } else if (type == RUN) {
                if (dp >= dend) {
                    goto end;
                }
                memset(out + done, *dp++, size);
            } else {
                unsigned here = w->source_size + done, from, n;
                if (mode < 6) {
                    if (!number(&ap, aend, &v)) {
                        goto end;
                    }
                    from = mode == 0 ? (unsigned)v : mode == 1 ? here - (unsigned)v : near[mode - 2] + (unsigned)v;
                } else {
                    if (ap >= aend) {
                        goto end;
                    }
                    from = same[(mode - 6) * 256 + *ap++];
                }
                near[next] = from;
                next = (next + 1) & 3;
                same[from % 768] = from;
                if (from >= here) {
                    goto end;
                }
                n = from < w->source_size ? (w->source_size - from < size ? w->source_size - from : size) : 0;      /* so much comes from the base */
                if (n) {
                    from_base(d, w->source_at + from, out + done, n);
                }
                for (; n < size; n++) {         /* and the rest from this window itself, where it may run into what it writes */
                    out[done + n] = out[from + n - w->source_size];
                }
            }
            done += size;
        }
    }
    good = done == w->size;
end:
    free(data);
    free(inst);
    free(addr);
    return good;
}

static unsigned adler(const unsigned char *p, unsigned size) {
    unsigned a = 1, b = 0;
    while (size) {
        unsigned n = size < 5552 ? size : 5552;
        size -= n;
        while (n--) {
            a += *p++;
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    return b << 16 | a;
}

static unsigned char *window_get(Delta *d, int n) {
    int i, oldest = 0;
    for (i = 0; i < KEPT; i++) {
        if (d->kept[i].window == n) {
            d->kept[i].used = ++d->uses;
            return d->kept[i].bytes;
        }
        if (d->kept[i].used < d->kept[oldest].used) {
            oldest = i;
        }
    }
    free(d->kept[oldest].bytes);
    d->kept[oldest].bytes = calloc(1, d->windows[n].size + 1);
    d->kept[oldest].window = n;
    d->kept[oldest].used = ++d->uses;
    if (!d->kept[oldest].bytes) {
        d->kept[oldest].window = -1;
        return 0;
    }
    if (!window_make(d, &d->windows[n], d->kept[oldest].bytes)) {
        if (!d->told) {
            host_log("the patch cannot be read at %lld", d->windows[n].at);
        }
        d->told = 1;
    } else if (d->windows[n].has_sum && adler(d->kept[oldest].bytes, d->windows[n].size) != d->windows[n].sum && !(d->told & 2)) {
        d->told |= 2;                           /* another pressing of the disc differs in a few bytes; whoever reads decides whether it is what was wanted */
        host_log("the patch is for another pressing of this disc: some bytes differ (at %lld)", d->windows[n].at);
    }
    return d->kept[oldest].bytes;
}

unsigned delta_read(Delta *d, long long at, unsigned char *to, unsigned size) {
    unsigned done = 0;
    int n;
    for (n = 0; n < d->count && done < size; n++) {
        const Window *w = &d->windows[n];
        if (at + done >= w->at && at + done < w->at + w->size) {
            unsigned from = (unsigned)(at + done - w->at), some = w->size - from < size - done ? w->size - from : size - done;
            unsigned char *bytes = window_get(d, n);
            if (!bytes) {
                break;
            }
            memcpy(to + done, bytes + from, some);
            done += some;
        }
    }
    return done;
}
