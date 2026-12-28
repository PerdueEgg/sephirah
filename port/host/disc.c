/* Reads the player's own disc image: Track 1 as a raw .bin (2,352 bytes a sector), or the .cue that names it. */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "host.h"
#include "controls.h"
#include "../text/text.h"

extern void image_base(const char *path);

static FILE *disc;

typedef struct { char name[64]; unsigned sector, size; } File;
static File files[1024];
static int file_count;
static int patched;                             /* it is the one with the English patch (port/text/patched.c) */
EITHER_SIDE int disc_is_patched(void) { return patched; }

static void sector_read(unsigned n, unsigned char *to) {
    if (_fseeki64(disc, (long long)n * 2352 + 24, SEEK_SET) || fread(to, 1, 2048, disc) != 2048) {
        memset(to, 0, 2048);
    }
}

static unsigned word(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }

static void folder(unsigned sector, unsigned size, const char *at) {
    unsigned char d[2048];
    unsigned s, i;
    for (s = 0; s < (size + 2047) / 2048; s++) {
        sector_read(sector + s, d);
        for (i = 0; i < 2048 && d[i]; i += d[i]) {
            const unsigned char *r = d + i;
            char name[64];
            if (r[32] == 1 && r[33] <= 1) {
                continue;
            }
            snprintf(name, sizeof name, "%s\\%.*s", at, r[32], (const char *)r + 33);
            if (r[25] & 2) {
                folder(word(r + 2), word(r + 10), name);
            } else if (file_count < 1024) {
                strcpy(files[file_count].name, name);
                files[file_count].sector = word(r + 2);
                files[file_count++].size = word(r + 10);
            }
        }
    }
}

EITHER_SIDE int disc_find(const char *name, unsigned *sector, unsigned *size) {
    int i;
    if (options.region >= 0 && strstr(name, ".STR")) {
        return 0;
    }
    for (i = 0; i < file_count; i++) {
        if (!_stricmp(files[i].name, name)) {
            *sector = files[i].sector;
            *size = files[i].size;
            return 1;
        }
    }
    return 0;
}

int disc_open(const char *path, char *why, int size) {
    char bin[1024], line[1024];
    unsigned char head[2048];
    unsigned at, length;
    const char *end = strrchr(path, '.');
    int i;
    snprintf(bin, sizeof bin, "%s", path);
    if (end && !_stricmp(end, ".cue")) {
        FILE *cue = fopen(path, "r");
        char *a, *b;
        if (!cue || !fgets(line, sizeof line, cue)) {
            snprintf(why, size, "Failed to read the .cue file.");
            return 0;
        }
        while (!(a = strstr(line, "FILE \"")) && fgets(line, sizeof line, cue)) {
        }
        fclose(cue);
        if (!a || !(b = strchr(a + 6, '"'))) {
            snprintf(why, size, "The .cue file does not reference a .bin file.");
            return 0;
        }
        *b = 0;
        end = strrchr(path, '\\') > strrchr(path, '/') ? strrchr(path, '\\') : strrchr(path, '/');
        snprintf(bin, sizeof bin, "%.*s%s", end ? (int)(end + 1 - path) : 0, path, a + 6);
    }
    if (disc) {
        fclose(disc);
    }
    file_count = 0;
    disc = fopen(bin, "rb");
    if (!disc) {
        snprintf(why, size, "Failed to open file:\n%s", bin);
        return 0;
    }
    sector_read(16, head);
    if (memcmp(head + 1, "CD001", 5)) {
        snprintf(why, size, "Not a raw PS1 disc image. Select the .cue, or the .bin of Track 1.");
        return 0;
    }
    folder(word(head + 158), word(head + 166), "");
    patched = 0;
    if (!disc_find("\\SLPM_863.41;1", &at, &length)) {
        static unsigned char font[72 * 1024];
        for (i = 0; i < file_count && strcmp(files[i].name, "\\SLPM_863.28;1"); i++) {
        }
        if (i == file_count) {
            snprintf(why, size, "Wrong disc. Baroque for PS1 (Japan, SLPM-86341 or SLPM-86328) is required, with or without the English patch.");
            return 0;
        }
        if (!disc_find("\\MSG\\MSG0.MSB;1", &at, &length)) {       /* SLPM-86328, the limited edition of the same day, as it is: the same game under another number */
            strcpy(files[i].name, "\\SLPM_863.41;1");
            host_log("the disc is SLPM-86328");
        } else {
            if (dialogue_open(1, bin) <= 0) {
                snprintf(why, size, "Unsupported version of the English patch. Version 1.0.2 is required.");
                return 0;
            }
            strcpy(files[i].name, "\\SLPM_863.41;1");
            disc_find("\\ETC\\FONT.BIN;1", &at, &length);
            disc_read(at, length / 2048, font);
            patched_open(font);
            patched = 1;
            host_log("the disc has the English patch");
        }
    }
    image_base(patched ? "" : bin);              /* the fans' patch by itself is read through this disc (port/text/delta.c) */
    return 1;
}

EITHER_SIDE void disc_read(unsigned sector, unsigned count, void *to) {
    unsigned char *p = to;
    int i;
    while (count--) {
        sector_read(sector, p);
        for (i = 0; i < file_count && patched; i++) {
            if (sector >= files[i].sector && sector < files[i].sector + (files[i].size + 2047) / 2048) {
                patched_sector(files[i].name, (sector - files[i].sector) * 2048, p);
                break;
            }
        }
        sector++;
        p += 2048;
    }
}

static int in_film(unsigned sector) {
    int i;
    for (i = 0; i < file_count; i++) {
        if (sector >= files[i].sector && sector < files[i].sector + (files[i].size + 2047) / 2048) {
            return strstr(files[i].name, ".STR") != 0;
        }
    }
    return 0;
}

EITHER_SIDE void disc_read_raw(unsigned sector, unsigned char to[2336]) {
    if (in_film(sector) && dialogue_film_sector(sector, to)) {
        return;
    }
    if (_fseeki64(disc, (long long)sector * 2352 + 16, SEEK_SET) || fread(to, 1, 2336, disc) != 2336) {
        memset(to, 0, 2336);
    }
}

static const char *last_program = "";
EITHER_SIDE const char *disc_program(void) { return last_program; }
EITHER_SIDE void disc_loaded(unsigned sector, void *to) {
    int i, k;
    for (i = 0; i < file_count; i++) {
        if (files[i].sector == sector) {
            const char *last = strrchr(files[i].name, '\\');
            for (k = 0; port_programs[k].file; k++) {
                if (!strcmp(last, port_programs[k].file)) {
                    host_log("%s at %08x", files[i].name, NARROW(to));
                    controls_left();
                    last_program = last + 1;
                    patch_program(port_programs[k].functions);
                    if (to != (void *)0x800cc200) {
                        options.region = -1;    /* a floor */
                    }
                }
            }
        }
    }
}
