/* Finds the English text for a Japanese one. english.txt explains itself in its first lines. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"

extern const char text_english[], text_english_end[];         /* english.txt, put into the program by tools/build.py */
static Translation *list, by_fans[32];          /* by_fans: what is called otherwise with the fans' translation, but is not on their disc */
static int count, by_fans_count;

static int by_number(const void *a, const void *b) {
    unsigned x = ((const Translation *)a)->number, y = ((const Translation *)b)->number;
    return x < y ? -1 : x > y;
}

static void read(void) {
    char name[600], *all, *p;
    size_t size = text_english_end - text_english;
    FILE *f;
    int room = 0;
    snprintf(name, sizeof name, "%s" SLASH "english.txt", host_folder());
    f = fopen(name, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        all = malloc(size + 1);
        size = fread(all, 1, size, f);
        fclose(f);
        host_log("texts from english.txt");
    } else {
        all = malloc(size + 1);
        memcpy(all, text_english, size);
    }
    all[size] = 0;
    for (p = all; *p;) {
        char *line = p, *end;
        p += strcspn(p, "\r\n");
        while (*p == '\r' || *p == '\n') {
            *p++ = 0;
        }
        if (*line == '#' || !*line) {
            continue;
        }
        if (*line == '~') {
            if (by_fans_count < 32) {
                by_fans[by_fans_count].number = strtoul(line + 1, &end, 16);
                by_fans[by_fans_count].room = *end == '=' ? strtol(end + 1, &end, 10) : 0;
                by_fans[by_fans_count++].text = NARROW(end + (*end == ' '));
            }
            continue;
        }
        if (count == room) {
            list = realloc(list, (room = room * 2 + 512) * sizeof *list);
        }
        list[count].from = *line == '?' ? 3 : *line == '!' ? 4 : *line == '+' ? 5 : 0;
        line += *line == '?' || *line == '!' || *line == '+';
        list[count].number = strtoul(line, &end, 16);
        list[count].room = *end == '=' ? strtol(end + 1, &end, 10) : 0;
        if (*end == ' ') {
            list[count++].text = NARROW(end + 1);
        }
    }
    qsort(list, count, sizeof *list, by_number);
}

/* The number that stands for a Japanese text. */
EITHER_SIDE unsigned text_number(const unsigned char *text) {
    unsigned n = 0x811c9dc5;
    while (*text == 0) {                        /* empty places in front do not count */
        text++;
    }
    while (*text != 0xff) {
        if ((*text & 0xf8) == 0xf8 && *text < 0xfc || *text == 0xfd) {
            n = (n ^ *text++) * 0x01000193;
        }
        n = (n ^ *text++) * 0x01000193;
    }
    return n;
}

EITHER_SIDE int text_is_english(void) { return settings.english || disc_is_patched(); }

EITHER_SIDE const Translation *text_find(const unsigned char *text) {
    Translation want, *own;
    int i;
    if (!text_is_english()) {
        return 0;
    }
    if (!list) {
        read();
    }
    want.number = patched_number(text_number(text));
    own = bsearch(&want, list, count, sizeof *list, by_number);
    for (i = 0; i < by_fans_count && settings.dialogue == 1 && dialogue_have(1); i++) {
        own = by_fans[i].number == want.number ? &by_fans[i] : own;
    }
    return dialogue_find(want.number, own);
}
