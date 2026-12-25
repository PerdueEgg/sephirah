/* The speakers. So far only the films' sound. */
#include <SDL3/SDL.h>
#include "host.h"

static SDL_AudioStream *film;
static int film_rate, film_channels;

void audio_film(const short *sound, int count, int rate, int channels) {
    SDL_AudioSpec is = {SDL_AUDIO_S16, channels, rate};
    if (options.fast) {
        return;
    }
    if (!film) {
        static const short nothing[4096];
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !(film = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &is, 0, 0))) {
            return;
        }
        SDL_PutAudioStreamData(film, nothing, sizeof nothing);          /* a little in hand, for when a picture comes late */
        SDL_ResumeAudioStreamDevice(film);
    } else if (rate != film_rate || channels != film_channels) {
        SDL_SetAudioStreamFormat(film, &is, 0);
    }
    film_rate = rate;
    film_channels = channels;
    SDL_PutAudioStreamData(film, sound, count * channels * 2);
}

void audio_film_stop(void) {
    if (film) {
        SDL_DestroyAudioStream(film);
        film = 0;
    }
}
