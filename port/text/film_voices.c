/* The remake's voices over the films. The films only have music and written lines; the remake made the same scenes anew, with voices. When a line appears was measured by comparing the pictures
 * of the Japanese Saturn disc with those of the one with English subtitles. The PlayStation's films run the same, picture for picture, but for the first one, which is another film there (and see END03B).
 * About 25 of the remake's recordings for its scenes were left in Japanese (1695, 1718, 1859, ...: heard by a speech recognizer): none of them may stand here. */
#include <string.h>
#include "../host/host.h"
#include "../host/settings.h"
#include "text.h"

typedef struct { short when, voice, from, until; } Line;        /* tenths of a second; the recording (voice.c); hundredths */
/* "Don't go crazy" again and again is among the remake's effects, not its voices (sound 161, "SE11_V003ps2.wav"; number 298 for its scenes, which start it with the first of those lines and let it
 * fade out with the last one). LOOPS: under what is said until that time, and it fades out then. UNDER: once, while somebody else still speaks. */
enum { CHANT = 161 - 186, LOOPS = -1, UNDER = -2 };
static const Line op01_saturn[] = {{80, 1685}, {120, 1686}, {160, 1687}, {190, 1688}, {220, 1689}, {0}};
static const Line op01[] = {{60, 1685}, {110, 1686}, {150, 1687}, {210, 1688}, {260, 1689}, {0}};
static const Line end01a[] = {{20, 1690}, {60, 1691}, {80, 1692}, {101, 1693}, {131, 1694}, {161, 1696}, {181, 1697}, {209, 1698}, {229, 1699}, {241, 1700}, {259, 1701}, {279, 1702}, {319, 1703},
    {345, 1704}, {381, 1705}, {409, 1706}, {439, 1707}, {461, 1708}, {501, 1709}, {540, 1710}, {571, 1711}, {0}};
static const Line end01b[] = {{20, 1712}, {40, 1713}, {61, 1714}, {90, 1715}, {120, 1717}, {151, 1696}, {170, 1719}, {199, 1720}, {221, 1721}, {239, 1722}, {270, 1723}, {291, 1725}, {329, 1726},
    {362, 1727}, {401, 1728}, {432, 1729}, {461, 1730}, {510, 1731}, {541, 1732}, {571, 1733}, {0}};
static const Line end02b1[] = {{42, 1769}, {131, 1770}, {166, 1772}, {202, 1776}, {211, 1777}, {220, 1778}, {260, 1779}, {300, 1780}, {0}};
static const Line end02b2[] = {{42, 1782}, {131, 1783}, {166, 1785}, {202, 1789}, {211, 1790}, {220, 1791}, {300, 1792}, {0}};
static const Line end03a[] = {{18, 1827}, {56, 1831}, {83, 1835}, {128, 1836}, {140, 1838}, {171, 1839}, {191, 1841}, {256, 1842}, {291, 1844}, {318, 1845}, {354, 1847}, {371, 1849}, {397, 1850},
    {436, 1852}, {478, 1854}, {0}};
/* Both have the same pictures, but the PlayStation's Japanese lines come at other times: the first ones up to seven seconds later, those of the middle up to four seconds earlier. What the remake says
 * is too long for that. So our lines and the voices keep the Saturn's times there too (film_words.c). Only where the PlayStation's own lines are to be seen the voices go with those, as
 * near as they can one after the other: at most three seconds late. */
static const Line end03b[] = {{25, 1856}, {78, 1857}, {128, 1858}, {161, CHANT, 260, LOOPS}, {176, 1860}, {262, 1862}, {384, 1863}, {423, 1864}, {462, 1866}, {491, 1867}, {518, 1868}, {548, 1870},
    {594, 1871}, {662, 1872}, {0}};
static const Line end03b_saturn[] = {{4, 1856}, {39, 1857}, {69, 1858}, {90, CHANT, 225, LOOPS}, {112, 1860}, {245, 1862}, {362, 1863}, {402, 1864}, {434, 1866}, {456, 1867}, {513, 1868}, {555, 1870}, {594, 1871},
    {652, 1872}, {0}};
/* Its end has lines that the remake recorded and never used. 1899 has two cries, the first one alone is the pain's. */
static const Line end04[] = {{50, 1898}, {93, 1899, 0, 150}, {113, 1908}, {133, 1899, 0, 150}, {198, CHANT, 350, LOOPS}, {220, 1901}, {382, 1902}, {504, 1903}, {541, 1904}, {582, 1905, 0, 110}, {619, 1905, 110, 0}, {662, 1906}, {702, 1907, 0, 170}, {739, 1907, 170, 0},
    {781, 1908}, {802, 1908}, {824, 1908}, {872, 1910}, {952, 1911}, {1080, 1908}, {1119, 1913}, {1160, 1908}, {1230, 1912}, {1290, 1908}, {1331, 1908}, {1369, 1908}, {1630, 1914}, {1662, 1915},
    {1720, 1916}, {1750, 1917}, {1791, 1918}, {1837, 1919}, {1869, 1920}, {1887, 1921}, {1916, 1922}, {1942, 1923}, {1985, 1924}, {2013, 1925}, {2045, 1926}, {2101, 1928}, {2121, 1927}, {2137, 1929},
    {2143, 1930}, {2200, 1931}, {2259, 1932}, {2269, 1933}, {0}};
static const struct { const char *name; const Line *lines, *saturn; } films[] = {
    {"OP01", op01, op01_saturn}, {"END01A", end01a}, {"END01B", end01b}, {"END02B1", end02b1}, {"END02B2", end02b2}, {"END03A", end03a}, {"END03B", end03b, end03b_saturn}, {"END04", end04},
};
static const Line *next;
static int fades_at;                            /* when the chant does */

EITHER_SIDE void film_voices_begin(const char *name, int from_saturn) {
    unsigned i;
    next = 0;
    fades_at = 0;
    voice_under(-1000, 0, 0);
    voice_stop();
    for (i = 0; i < sizeof films / sizeof *films && settings.voices && voice_there(); i++) {
        if (!strcmp(films[i].name, name)) {
            next = from_saturn && films[i].saturn ? films[i].saturn : films[i].lines;
            if (films[i].lines == end03b && film_words_has(name, 0)) {
                next = films[i].saturn;
            }
        }
    }
}

/* for each picture of the film: how much of it has been shown. A line waits until the one before is through. */
EITHER_SIDE void film_voices_at(double seconds) {
    voice_heard();
    while (next && next->when && next->until < 0 && seconds * 10 >= next->when) {
        voice_under(next->voice, next->until == LOOPS, next->until == LOOPS ? 45 : 100);
        fades_at = next->until == LOOPS ? next->from : fades_at;
        if (options.frames) {
            host_log("film voice %d under the others, at %d", next->voice, (int)(seconds * 10));
        }
        next++;
    }
    if (fades_at && seconds * 10 >= fades_at) {
        voice_under_fades(20);
        fades_at = 0;
    }
    if (next && next->when && seconds * 10 >= next->when && !voice_plays()) {
        if (options.frames) {
            host_log("film voice %d, wanted at %d, begins at %d", next->voice, next->when, (int)(seconds * 10));
        }
        if (settings.voices == 2) {             /* what the Japanese actors say was made for another scene too, and often takes longer */
            const Line *after = next + 1;
            int from = next->voice == 1905 ? next->from * 175 / 110 : next->voice == 1907 ? next->from * 160 / 170 : next->from;
            int until = next->voice == 1905 ? next->until * 175 / 110 : next->voice == 1907 ? next->until * 160 / 170 : next->until;
            for (; after->when && after->until < 0; after++) {
            }
            voice_start(next->voice, from, until);
            if (after->when) {
                voice_fit(after->when * 10 - (int)(seconds * 100));
            }
        } else {
            voice_start(next->voice, next->from, next->until);
        }
        next++;
    }
}

EITHER_SIDE void film_voices_end(void) {
    next = 0;
    fades_at = 0;
    voice_under_fades(1);
    voice_stop();
}

/* ---- "Sefirah" ----
 *
 * Two of the fans' subtitles in the Saturn's END03A have the other spelling. They are part of the picture, so the word is made of what is there: the line is moved apart, "h" is that of the
 * end of the word, and "p" is the "d" of "Idea" upside down. */
typedef struct { short begins, ends, top, foot, d, f, i, h, left, right; } Word;
static const Word words[] = {{138, 190, 182, 192, 130, 171, 177, 192, 60, 292}, {352, 393, 27, 37, 125, 166, 172, 187, 62, 290}};

static void brighter(unsigned char *to, const unsigned char *from) {
    int k;
    for (k = 0; k < 3; k++) {
        to[k] = from[k] > to[k] ? from[k] : to[k];
    }
}

void film_respell(const char *name, double seconds, unsigned char *picture, int wide, int top) {
    static unsigned char rows[20][512 * 4];
    unsigned n;
    int x, y, k;
    for (n = 0; n < sizeof words / sizeof *words; n++) {
        const Word *w = &words[n];
        int first = w->top - 3, last = w->foot + 3, p = w->f - 5;
        if (strcmp(name, "END03A") || seconds * 10 < w->begins || seconds * 10 >= w->ends || wide > 512) {
            continue;
        }
#define TO(x, y) (picture + ((y) + top) * wide * 4 + (x) * 4)
#define FROM(x, y) (rows[(y) - first] + (x) * 4)
        for (y = first; y <= last; y++) {
            memcpy(rows[y - first], TO(0, y), wide * 4);
        }
        for (y = first; y <= last; y++) {
            memcpy(TO(w->left - 5, y), FROM(w->left, y), (w->f - w->left) * 4);
            memcpy(TO(w->i + 5, y), FROM(w->i, y), (w->right - w->i) * 4);
            for (x = p; x < w->i + 5; x++) {
                memcpy(TO(x, y), FROM(w->f - 5, w->top + 1), 4);
            }
            for (k = 0; k < 8; k++) {
                brighter(TO(p + 8 + k, y), FROM(w->h + k, y));
            }
        }
        for (y = w->top - 1; y <= w->foot + 1; y++) {
            for (k = 0; k < 8; k++) {
                const unsigned char *d = FROM(w->d + 6 - k, y);
                if (d[0] > 70 || d[1] > 70 || d[2] > 70) {
                    brighter(TO(p + k, w->top + w->foot + 4 - y), d);
                }
            }
        }
    }
}
