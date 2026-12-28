/* The C library for the game's side of the 64-bit program, as far as it is used there (tools/build.py: LIBRARY). The PC's own one has pointers of 8 bytes. */
#include <stdarg.h>
typedef unsigned int size;
extern void host_log_line(const char *line);
extern void *low_malloc_game(size n);

void *plain_malloc(size n) { return low_malloc_game(n); }

void *plain_memset(void *to, int with, size n) {
    void *at = to;
    __asm__ volatile("rep stosb" : "+D"(at), "+c"(n) : "a"(with) : "memory");
    return to;
}

void *plain_memmove(void *to, const void *from, size n) {
    char *t = to;
    const char *f = from;
    if (t <= f || t >= f + n) {
        __asm__ volatile("rep movsb" : "+D"(t), "+S"(f), "+c"(n) : : "memory");
    } else {
        while (n--) {
            t[n] = f[n];
        }
    }
    return to;
}

int plain_memcmp(const void *a, const void *b, size n) {
    const unsigned char *x = a, *y = b;
    for (; n; n--, x++, y++) {
        if (*x != *y) {
            return *x - *y;
        }
    }
    return 0;
}

size plain_strlen(const char *s) {
    size n = 0;
    while (s[n]) {
        n++;
    }
    return n;
}

char *plain_strchr(const char *s, int c) {
    for (; *s != (char)c; s++) {
        if (!*s) {
            return 0;
        }
    }
    return (char *)s;
}

size plain_strcspn(const char *s, const char *any) {
    size n = 0;
    while (s[n] && !plain_strchr(any, s[n])) {
        n++;
    }
    return n;
}

char *plain_strstr(const char *s, const char *what) {
    size n = plain_strlen(what);
    for (;; s++) {
        size i = 0;
        while (i < n && s[i] == what[i]) {
            i++;
        }
        if (i == n) {
            return (char *)s;
        }
        if (!*s) {
            return 0;
        }
    }
}

unsigned plain_strtoul(const char *s, char **end, int base) {
    unsigned v = 0;
    int less = 0, d;
    const char *from = s;
    while (*s == ' ' || *s >= 9 && *s <= 13) {
        s++;
    }
    if (*s == '-' || *s == '+') {
        less = *s++ == '-';
    }
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] | 32) == 'x') {
        s += 2;
        base = 16;
    }
    for (base = base ? base : 10;; s++) {
        d = *s >= '0' && *s <= '9' ? *s - '0' : (*s | 32) >= 'a' && (*s | 32) <= 'z' ? (*s | 32) - 'a' + 10 : 99;
        if (d >= base) {
            break;
        }
        v = v * base + d;
        from = 0;
    }
    if (end) {
        *end = (char *)(from ? from : s);
    }
    return less ? -v : v;
}

int plain_atoi(const char *s) { return plain_strtoul(s, 0, 10); }

/* %d %u %x %c %s %f with widths, zeros, "-" and precisions */
static int print(char *to, size room, const char *how, va_list a) {
    size n = 0;
#define PUT(c) do { char put_ = (c); if (n + 1 < room) to[n] = put_; n++; } while (0)
    for (; *how; how++) {
        char made[48];
        const char *say = made;
        int wide = 0, exact = -1, zeros = 0, left = 0, count = 0, i, less = 0;
        unsigned v;
        if (*how != '%') {
            PUT(*how);
            continue;
        }
        for (how++; *how == '0' || *how == '-' || *how == '+' || *how == ' '; how++) {
            zeros |= *how == '0';
            left |= *how == '-';
        }
        if (*how == '*') {
            wide = va_arg(a, int);
            how++;
        }
        for (; *how >= '0' && *how <= '9'; how++) {
            wide = wide * 10 + *how - '0';
        }
        if (*how == '.') {
            how++;
            exact = 0;
            if (*how == '*') {
                exact = va_arg(a, int);
                how++;
            }
            for (; *how >= '0' && *how <= '9'; how++) {
                exact = exact * 10 + *how - '0';
            }
        }
        while (*how == 'l' || *how == 'h' || *how == 'z') {
            how++;
        }
        if (*how == 's') {
            say = va_arg(a, const char *);
            say = say ? say : "(null)";
            while ((exact < 0 || count < exact) && say[count]) {
                count++;
            }
            zeros = 0;
        } else if (*how == 'c') {
            made[count++] = va_arg(a, int);
            zeros = 0;
        } else if (*how == 'f' || *how == 'g') {
            double d = va_arg(a, double), by = 1;
            unsigned rest;
            exact = exact < 0 ? 6 : exact > 9 ? 9 : exact;
            less = d < 0;
            d = less ? -d : d;
            for (i = 0; i < exact; i++) {
                by *= 10;
            }
            v = d;
            rest = (d - v) * by + 0.5;
            if (rest >= by) {
                rest -= by;
                v++;
            }
            count = sizeof made;
            for (i = 0; i < exact; i++, rest /= 10) {
                made[--count] = '0' + rest % 10;
            }
            if (exact) {
                made[--count] = '.';
            }
            goto number;
        } else if (*how == '%') {
            made[count++] = '%';
        } else {
            unsigned base = *how == 'x' || *how == 'X' || *how == 'p' ? 16 : 10;
            v = va_arg(a, unsigned);
            if (*how == 'd' || *how == 'i') {
                less = (int)v < 0;
                v = less ? -v : v;
            }
            count = sizeof made;
            if (base == 16) {
                do {
                    made[--count] = (*how == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[v & 15];
                } while (v >>= 4);
            } else {
number:
                do {
                    made[--count] = '0' + v % 10;
                } while (v /= 10);
            }
            say = made + count;
            count = sizeof made - count;
        }
        wide -= count + less;
        if (less && zeros) {
            PUT('-');
        }
        for (; !left && wide > 0; wide--) {
            PUT(zeros ? '0' : ' ');
        }
        if (less && !zeros) {
            PUT('-');
        }
        for (i = 0; i < count; i++) {
            PUT(say[i]);
        }
        for (; wide > 0; wide--) {
            PUT(' ');
        }
    }
    if (room) {
        to[n < room ? n : room - 1] = 0;
    }
    return n;
}

int plain_sprintf(char *to, const char *how, ...) {
    va_list a;
    int n;
    va_start(a, how);
    n = print(to, 0x7fffffff, how, a);
    va_end(a);
    return n;
}

int plain_snprintf(char *to, size room, const char *how, ...) {
    va_list a;
    int n;
    va_start(a, how);
    n = print(to, room, how, a);
    va_end(a);
    return n;
}

void plain_host_log(const char *how, ...) {
    char line[1024];
    va_list a;
    va_start(a, how);
    print(line, sizeof line, how, a);
    va_end(a);
    host_log_line(line);
}
