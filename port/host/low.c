/* Memory below 4 GB (low.h). */
#include <windows.h>
#include "host.h"

unsigned low_shared(const void *p) {
    if ((size_t)p >> 16 >> 16) {
        host_end("Internal error: a pointer is too far up.");
    }
    return (unsigned)(size_t)p;
}

#ifdef WIDE_POINTERS
/* A plain heap: blocks one behind the other, each with its size and that of the one before; free ones are joined with their neighbours. */
enum { AT = 0x20000000, ROOM = 0x50000000, STEP = 1 << 24, STACK = 0x1000000 };        /* the stack lies before the heap */
typedef struct Block { size_t size, before; struct Block *next, *last; } Block;        /* size: with this head, bit 0 = it is taken; next, last: of the free ones */
enum { HEAD = 2 * sizeof(size_t), LEAST = sizeof(Block) };
static Block frees;
static char *end, *ready;                       /* where the heap ends; how much of it has memory */
static CRITICAL_SECTION one;

int low_start(void) {
    if (VirtualAlloc((void *)AT, ROOM, MEM_RESERVE, PAGE_READWRITE) != (void *)AT || !VirtualAlloc((void *)AT, STACK, MEM_COMMIT, PAGE_READWRITE)) {
        return 0;
    }
    InitializeCriticalSection(&one);
    end = ready = (char *)(size_t)(AT + STACK);
    frees.next = frees.last = &frees;
    return 1;
}

static Block *behind(Block *b) { return (Block *)((char *)b + (b->size & ~(size_t)1)); }

static void take_out(Block *b) {
    b->last->next = b->next;
    b->next->last = b->last;
}

static void put_in(Block *b) {
    b->next = frees.next;
    b->last = &frees;
    frees.next->last = b;
    frees.next = b;
}

/* Whoever is behind it has to know how large it is. */
static void tell(Block *b) {
    if ((char *)behind(b) < end) {
        behind(b)->before = b->size & ~(size_t)1;
    }
}

static size_t last_size;                        /* of the last block of all */

static void *get(size_t size) {
    Block *b;
    size = (size + HEAD + 15) & ~(size_t)15;
    if (size < LEAST) {
        size = LEAST;
    }
    for (b = frees.next; b != &frees && b->size < size; b = b->next) {
    }
    if (b != &frees) {
        take_out(b);
        if (b->size - size >= 4 * LEAST) {
            Block *rest = (Block *)((char *)b + size);
            rest->size = b->size - size;
            b->size = size;
            rest->before = size;
            if ((char *)behind(rest) >= end) {
                last_size = rest->size;
            }
            tell(rest);
            put_in(rest);
        }
    } else {
        b = (Block *)end;
        if (size > (size_t)AT + ROOM - (size_t)end) {
            return 0;
        }
        if ((size_t)(ready - end) < size) {
            size_t more = (size - (ready - end) + STEP - 1) / STEP * STEP;
            if (more > (size_t)AT + ROOM - (size_t)ready) {
                more = (size_t)AT + ROOM - (size_t)ready;
            }
            if (!VirtualAlloc(ready, more, MEM_COMMIT, PAGE_READWRITE)) {
                return 0;
            }
            ready += more;
        }
        b->size = size;
        b->before = last_size;
        last_size = size;
        end += size;
    }
    b->size |= 1;
    return (char *)b + HEAD;
}

static void give(void *p) {
    Block *b = (Block *)((char *)p - HEAD), *n;
    b->size &= ~(size_t)1;
    n = behind(b);
    if ((char *)n < end && !(n->size & 1)) {
        take_out(n);
        b->size += n->size;
    }
    if (b->before) {
        n = (Block *)((char *)b - b->before);
        if (!(n->size & 1)) {
            take_out(n);
            n->size += b->size;
            b = n;
        }
    }
    tell(b);
    if ((char *)behind(b) >= end) {
        last_size = b->size;
    }
    put_in(b);
}

EITHER_SIDE void *low_malloc_game(unsigned size) { return low_malloc(size); }

void *low_malloc(size_t size) {
    void *p;
    EnterCriticalSection(&one);
    p = get(size);
    LeaveCriticalSection(&one);
    return p;
}

void low_free(void *p) {
    if (p) {
        EnterCriticalSection(&one);
        give(p);
        LeaveCriticalSection(&one);
    }
}

void *low_calloc(size_t count, size_t size) {
    void *p = low_malloc(count * size);
    return p ? memset(p, 0, count * size) : 0;
}

void *low_realloc(void *p, size_t size) {
    size_t had = p ? (((Block *)((char *)p - HEAD))->size & ~(size_t)1) - HEAD : 0;
    void *to;
    if (p && size <= had) {
        return p;
    }
    to = low_malloc(size);
    if (to && p) {
        memcpy(to, p, had);
        low_free(p);
    }
    return to;
}

char *low_strdup(const char *text) {
    char *to = low_malloc(strlen(text) + 1);
    return to ? strcpy(to, text) : 0;
}

void low_stack(void (*go)(void)) {
    size_t from = AT, to = AT + STACK;
#ifdef __linux__
    __asm__ volatile("movq %1, %%rsp\n\tsubq $32, %%rsp\n\tcall *%2\n\tud2" : : "r"(from), "r"(to), "b"(go) : "memory");
#else                                           /* Windows wants to know where the stack is */
    __asm__ volatile("movq %1, %%gs:8\n\tmovq %0, %%gs:16\n\tmovq %0, %%gs:0x1478\n\tmovq %1, %%rsp\n\tsubq $32, %%rsp\n\tcall *%2\n\tud2" : : "r"(from), "r"(to), "b"(go) : "memory");
#endif
    __builtin_unreachable();
}
#endif
