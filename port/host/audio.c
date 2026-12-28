/* The speakers: runs the sound chip (port/spu) along with the game, and gives what it makes to the PC. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../spu/spu.h"
#include "host.h"
#include "settings.h"
#include "../text/text.h"

#define RATE 44100
#define BLANKS 59.826
#define TICKS 240                               /* so often a second the game's sound library goes on (port/sdk/sound.c) */
EITHER_SIDE extern void sound_tick(void);

/* ---- sound from the disc: 37,800 or 18,900 samples a second become 44,100 ---- */

#define HELD 32768                              /* samples that wait for the chip */
#define TAPS 16
static short waiting[HELD][2];
static unsigned from, to;
static int flows;                               /* enough has come to begin */
static short last[TAPS][2];                     /* the last ones before, for the next sector */
static double place;

EITHER_SIDE void audio_cd_stop(void) {
    from = to = 0;
    flows = 0;
    place = 0;
    memset(last, 0, sizeof last);
}

EITHER_SIDE void audio_cd(const short *sound, int count, int rate, int channels) {
    static float weights[64][TAPS];
    static short all[TAPS + 18 * 224][2];
    double step = (double)rate / RATE;
    int i, k;
    if (weights[0][TAPS / 2 - 1] == 0) {        /* a low pass: sin(x)/x under a bell */
        for (i = 0; i < 64; i++) {
            double sum = 0;
            for (k = 0; k < TAPS; k++) {
                double x = k - (TAPS / 2 - 1) - i / 64.0, w = x / (TAPS / 2);
                double y = fabs(x) < 1e-9 ? 1 : sin(M_PI * x) / (M_PI * x);
                weights[i][k] = fabs(w) >= 1 ? 0 : y * (0.5 + 0.5 * cos(M_PI * w));
                sum += weights[i][k];
            }
            for (k = 0; k < TAPS; k++) {
                weights[i][k] /= sum;
            }
        }
    }
    memcpy(all, last, sizeof last);
    for (i = 0; i < count; i++) {
        all[TAPS + i][0] = sound[i * channels];
        all[TAPS + i][1] = sound[i * channels + channels - 1];
    }
    for (; place < count; place += step) {
        int at = (int)place, c;
        const float *w = weights[(int)((place - at) * 64)];
        if (to - from >= HELD) {
            from++;
        }
        for (c = 0; c < 2; c++) {
            float r = 0;
            for (k = 0; k < TAPS; k++) {
                r += w[k] * all[at + k + 1][c];
            }
            waiting[to % HELD][c] = r > 32767 ? 32767 : r < -32768 ? -32768 : (short)lrintf(r);
        }
        to++;
    }
    place -= count;
    memcpy(last, all + count, sizeof last);
}

/* a setting from 0 to 100, for the ear: 65536 = as it is */
static int loud(int setting) { return setting * setting * 65536 / 10000; }

/* The chip asks for one sample at a time. A sector comes every 53 thousandths of a second, more or less: it begins when a second one is there. */
static void cd_sample(spu_s16 *left, spu_s16 *right, spu_s16 *heard_left, spu_s16 *heard_right) {
    if (!flows && to - from >= 3500) {
        flows = 1;
    }
    if (flows && from == to) {
        flows = 0;
    }
    *left = *right = 0;
    if (flows) {
        *left = waiting[from % HELD][0];
        *right = waiting[from++ % HELD][1];
    }
    {
        static int lower;                       /* somebody speaks: the music steps back a little, within a third of a second */
        int music;
        lower += voice_plays() ? lower < 16384 : -(lower > 0);
        music = (int)((long long)loud(settings.music) * (65536 - lower * 27 / 16) >> 16);
        *heard_left = *left * music >> 16;
        *heard_right = *right * music >> 16;
    }
}

/* ---- the PC ---- */

static SDL_AudioStream *speakers;
static SDL_AtomicInt drops;
static SDL_AtomicInt begun;                     /* something has been played, and it is to go on */

/* The PC wants more than there is: that is to be heard. (Called while the speakers' thread takes its next piece.) */
static void SDLCALL speakers_empty(void *data, SDL_AudioStream *stream, int more, int all) {
    if (more > 0 && SDL_GetAtomicInt(&begun)) {
        SDL_AddAtomicInt(&drops, 1);
        SDL_SetAtomicInt(&begun, 0);            /* once, until there is something again */
    }
}
int audio_drops(void) { return SDL_GetAtomicInt(&drops); }

static void speakers_open(void) {
    static int tried;
    SDL_AudioSpec is = {SDL_AUDIO_S16, 2, RATE};
    if (tried) {
        return;
    }
    tried = 1;
    spu_set_cd_source(cd_sample);
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !(speakers = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &is, 0, 0))) {
        host_log("no sound: %s", SDL_GetError());
        return;
    }
    SDL_SetAudioStreamGetCallback(speakers, speakers_empty, 0);
    SDL_ResumeAudioStreamDevice(speakers);
}

/* The PC's sound runs by another clock than the game's pictures, so what waits to be played slowly grows or shrinks. It is played a little faster or slower
 * (half a percent at most) to keep it at a certain length: 7 hundredths of a second, and more if the PC turns out to need it.
 * (Zeptar's way, port/audio/rate.c there.) */
static void speakers_play(const short *sound, int count) {
    enum { LEAST = RATE * 7 / 100, MOST = RATE * 15 / 100 };
    static const short nothing[MOST * 2];
    static double average, aim = LEAST;
    static int known;
    double queued, off;
    if (!speakers || options.fast) {
        return;
    }
    queued = SDL_GetAudioStreamQueued(speakers) / 4.0;
    if (audio_drops() != known) {
        known = audio_drops();
        aim = aim * 1.25 > MOST ? MOST : aim * 1.25;
    }
    if (queued <= 0) {
        SDL_PutAudioStreamData(speakers, nothing, (int)(aim - count) * 4);
        average = aim;
    } else if (queued > RATE / 4) {
        return;
    } else {
        average += (queued - average) / 32;
    }
    off = (average - aim) / aim;
    SDL_SetAudioStreamFrequencyRatio(speakers, (float)(1 + 0.005 * (off > 1 ? 1 : off < -1 ? -1 : off)));
    SDL_PutAudioStreamData(speakers, sound, count * 4);
    SDL_SetAtomicInt(&begun, 1);
}

EITHER_SIDE void audio_blank(void) {
    static short sound[2048 * 2];
    static double samples, until_tick;
    int left, done = 0, n;
    speakers_open();
    spu_set_voice_gain(loud(settings.effects));
    if (speakers) {
        SDL_SetAudioStreamGain(speakers, loud(settings.volume) / 65536.0f);
    }
    samples += RATE / BLANKS;
    left = (int)samples;
    samples -= left;
    while (left > 0) {
        if (until_tick < 1) {
            sound_tick();
            until_tick += (double)RATE / TICKS;
        }
        n = (int)until_tick < left ? (int)until_tick : left;
        spu_render(sound + done * 2, n);
        until_tick -= n;
        done += n;
        left -= n;
    }
    voice_mix(sound, done, loud(settings.voice));
    for (n = 0; settings.mono && n < done; n++) {
        sound[2 * n] = sound[2 * n + 1] = (sound[2 * n] + sound[2 * n + 1]) / 2;
    }
    speakers_play(sound, done);
    if (options.sound) {                        /* --sound FILE: everything that is to be heard, for tests */
        static FILE *file;
        if (!file) {
            file = fopen(options.sound, "wb");
        }
        if (file) {
            fwrite(sound, 4, done, file);
        }
    }
}

/* While the menu is open: nothing is to be heard. */
void audio_pause(int on) {
    if (speakers) {
        SDL_SetAtomicInt(&begun, 0);
        if (on) {
            SDL_PauseAudioStreamDevice(speakers);
        } else {
            SDL_ResumeAudioStreamDevice(speakers);
        }
    }
}
