/* Sortie audio PC du mixeur (host_audio_mix) : waveOut, 44 100 Hz stéréo 16 bits.
 *
 *   PES5_MUTE=1          : pas de sortie (le mixeur tourne quand même au rythme réel)
 *   PES5_WAV=fichier.wav : enregistre aussi le son mixé (contrôle sans écouter)
 *
 * La version Vita remplacera ce fichier par une boucle sceAudioOut. */
#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

void host_audio_mix(int16_t *out, int frames, int out_rate);

#define RATE  44100
#define BLOCK 1024
#define NBUF  6

static HWAVEOUT s_wo;
static WAVEHDR s_hdr[NBUF];
static int16_t s_pcm[NBUF][BLOCK * 2];
static HANDLE s_event;
static FILE *s_wav;
static uint32_t s_wav_bytes;
static double s_peak;

static void wav_write(const int16_t *pcm, int frames) {
    for (int i = 0; i < frames * 2; i++) {
        double a = pcm[i] < 0 ? -(double)pcm[i] : (double)pcm[i];
        if (a > s_peak) s_peak = a;
    }
    if (!s_wav) return;
    fwrite(pcm, 4, (size_t)frames, s_wav);
    s_wav_bytes += (uint32_t)frames * 4u;
    uint32_t riff = 36u + s_wav_bytes;
    long here = ftell(s_wav);
    fseek(s_wav, 4, SEEK_SET); fwrite(&riff, 4, 1, s_wav);
    fseek(s_wav, 40, SEEK_SET); fwrite(&s_wav_bytes, 4, 1, s_wav);
    fseek(s_wav, here, SEEK_SET);
}

static void wav_open(const char *path) {
    s_wav = fopen(path, "wb");
    if (!s_wav) return;
    uint8_t h[44] = {'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0, 1,0, 2,0};
    *(uint32_t *)(h + 24) = RATE;
    *(uint32_t *)(h + 28) = RATE * 4;
    *(uint16_t *)(h + 32) = 4;
    *(uint16_t *)(h + 34) = 16;
    memcpy(h + 36, "data", 4);
    fwrite(h, 1, 44, s_wav);
    host_log("  son : enregistrement dans %s", path);
}

static DWORD WINAPI audio_thread(LPVOID arg) {
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    uint32_t blocks = 0;
    for (;;) {
        if (!s_wo) {                                       /* sortie muette : rythme réel */
            int16_t tmp[BLOCK * 2];
            host_audio_mix(tmp, BLOCK, RATE);
            wav_write(tmp, BLOCK);
            Sleep(BLOCK * 1000 / RATE);
        } else {
            WaitForSingleObject(s_event, 100);
            for (int i = 0; i < NBUF; i++) {
                if (!(s_hdr[i].dwFlags & WHDR_DONE)) continue;
                host_audio_mix(s_pcm[i], BLOCK, RATE);
                wav_write(s_pcm[i], BLOCK);
                s_hdr[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(s_wo, &s_hdr[i], sizeof s_hdr[i]);
            }
        }
        if (++blocks % 2000 == 0) {
            host_log("  son : %u blocs mixés, crête %.0f / 32767", blocks, s_peak);
            void host_dmsynth_report(void);
            host_dmsynth_report();
        }
        if (blocks % 430 == 0) { void host_dsound_report(void); host_dsound_report(); }   /* ~10 s */
    }
    return 0;
}

void host_audio_start(void) {
    const char *wav = getenv("PES5_WAV");
    if (wav) wav_open(wav);
    if (!getenv("PES5_MUTE")) {
        WAVEFORMATEX f = {0};
        f.wFormatTag = WAVE_FORMAT_PCM;
        f.nChannels = 2;
        f.nSamplesPerSec = RATE;
        f.wBitsPerSample = 16;
        f.nBlockAlign = 4;
        f.nAvgBytesPerSec = RATE * 4;
        s_event = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (waveOutOpen(&s_wo, WAVE_MAPPER, &f, (DWORD_PTR)s_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            host_log("  son : impossible d'ouvrir la sortie audio, son coupé");
            s_wo = NULL;
        } else {
            for (int i = 0; i < NBUF; i++) {
                memset(s_pcm[i], 0, sizeof s_pcm[i]);
                s_hdr[i].lpData = (LPSTR)s_pcm[i];
                s_hdr[i].dwBufferLength = sizeof s_pcm[i];
                waveOutPrepareHeader(s_wo, &s_hdr[i], sizeof s_hdr[i]);
                waveOutWrite(s_wo, &s_hdr[i], sizeof s_hdr[i]);    /* amorçage avec du silence */
            }
        }
    }
    host_log("  son : sortie %s, %d Hz stéréo, blocs de %d trames", s_wo ? "waveOut" : "muette", RATE, BLOCK);
    CreateThread(NULL, 0, audio_thread, NULL, 0, NULL);
}
