#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "intro_assets.h"

#define AUDIO_BUFFERS 4
#define AUDIO_SAMPLES 4096
#define CSND_CHANNEL 8

enum Backend { AUDIO_NONE, AUDIO_CSND, AUDIO_NDSP };
static enum Backend backend;
static const char *status = "AUDIO: UNAVAILABLE";
static bool looping;
static FILE *stream;
static s16 *pcm[AUDIO_BUFFERS];
static s16 *csnd_pcm;
static ndspWaveBuf waves[AUDIO_BUFFERS];
static ndspWaveBuf samples[4];
static s16 *sample_pcm[4];
static int levels[3] = {10, 10, 10};

int audio_level(int channel) {
  return levels[channel];
}

void audio_set_level(int channel, int level) {
  levels[channel] = level < 0 ? 0 : level > 10 ? 10 : level;
  if(!channel)
    music_volume(1);
}

static void sample_stop(int channel) {
  if(!sample_pcm[channel])
    return;
  if(backend == AUDIO_CSND) {
    CSND_SetPlayStateR(CSND_CHANNEL + channel, 0);
    csndExecCmds(true);
  } else if(backend == AUDIO_NDSP) {
    ndspChnWaveBufClear(channel);
  }
  linearFree(sample_pcm[channel]);
  sample_pcm[channel] = NULL;
}

static void sample_play(int channel, const char *path, float volume) {
  sample_stop(channel);
  int level = levels[channel == 1 ? 1 : 2];
  if(backend == AUDIO_NONE || !path || !level)
    return;
  volume *= level * .1f;
  FILE *file = fopen(path, "rb");
  if(!file)
    return;
  fseek(file, 0, SEEK_END);
  long bytes = ftell(file);
  rewind(file);
  s16 *voice_pcm = bytes > 0 && !(bytes & 1) ? linearAlloc(bytes) : NULL;
  bool ready = voice_pcm && fread(voice_pcm, 1, bytes, file) == (size_t)bytes;
  fclose(file);
  if(!ready) {
    if(voice_pcm)
      linearFree(voice_pcm);
    return;
  }
  if(channel == 1) {
    int smooth = voice_pcm[0];
    for(long i = 0; i < bytes / 2; i++) {
      int dry = voice_pcm[i];
      smooth = (dry + smooth) / 2;
      voice_pcm[i] = (3 * smooth + dry) / 4;
    }
  }
  sample_pcm[channel] = voice_pcm;
  if(backend == AUDIO_CSND) {
    GSPGPU_FlushDataCache(voice_pcm, bytes);
    if(R_FAILED(csndPlaySound(CSND_CHANNEL + channel, SOUND_FORMAT_16BIT | SOUND_ONE_SHOT, AUDIO_RATE, volume,
         0, voice_pcm, NULL, bytes)))
      sample_stop(channel);
  } else {
    ndspChnReset(channel);
    ndspChnSetFormat(channel, NDSP_FORMAT_MONO_PCM16);
    ndspChnSetInterp(channel, NDSP_INTERP_LINEAR);
    ndspChnSetRate(channel, AUDIO_RATE);
    float mix[12] = {volume, volume};
    ndspChnSetMix(channel, mix);
    samples[channel] = (ndspWaveBuf){.data_vaddr = voice_pcm, .nsamples = bytes / 2};
    DSP_FlushDataCache(voice_pcm, bytes);
    ndspChnWaveBufAdd(channel, &samples[channel]);
  }
}

void voice_stop(void) {
  sample_stop(1);
}

void voice_play(const char *path) {
  sample_play(1, path, .68f);
}

void effect_play(const char *path) {
  sample_play(2, path, .5f);
}

void tally_sound(bool completed, bool level, bool stats) {
  char path[48];
  snprintf(path, sizeof path, "romfs:/story_XP%s%s.pcm", completed ? "Done" : "",
    stats     ? "Stats"
      : level ? "Level"
      : "Fill");
  sample_play(2, path, .75f);
}

void choice_sound(bool okay) {
  sample_play(3, okay ? "romfs:/story_ClickRightHand2.pcm" : "romfs:/story_ClickLeftHand2.pcm", .45f);
}

const char *music_status(void) {
  return status;
}

static void queue_buffer(int index) {
  if(!stream)
    return;
  size_t count = fread(pcm[index], sizeof(s16), AUDIO_SAMPLES, stream);
  if(count < AUDIO_SAMPLES && looping) {
    rewind(stream);
    count += fread(pcm[index] + count, sizeof(s16), AUDIO_SAMPLES - count, stream);
  }
  if(count == 0)
    return;
  memset(&waves[index], 0, sizeof(waves[index]));
  waves[index].data_vaddr = pcm[index];
  waves[index].nsamples = count;
  DSP_FlushDataCache(pcm[index], count * sizeof(s16));
  ndspChnWaveBufAdd(0, &waves[index]);
}

static bool start_ndsp(void) {
  if(R_FAILED(ndspInit()))
    return false;
  backend = AUDIO_NDSP;
  for(int i = 0; i < AUDIO_BUFFERS; ++i) {
    pcm[i] = linearAlloc(AUDIO_SAMPLES * sizeof(s16));
    if(!pcm[i]) {
      music_exit();
      return false;
    }
  }
  ndspChnReset(0);
  ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
  ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
  ndspChnSetRate(0, AUDIO_RATE);
  float mix[12] = {1.0f, 1.0f};
  ndspChnSetMix(0, mix);
  status = "AUDIO: NDSP";
  return true;
}

bool music_init(void) {
  if(R_SUCCEEDED(csndInit())) {
    backend = AUDIO_CSND;
    status = "AUDIO: CSND";
    return true;
  }
  return start_ndsp();
}

void music_stop(void) {
  voice_stop();
  sample_stop(2);
  sample_stop(3);
  if(backend == AUDIO_CSND) {
    CSND_SetPlayStateR(CSND_CHANNEL, 0);
    csndExecCmds(true);
    if(csnd_pcm)
      linearFree(csnd_pcm);
    csnd_pcm = NULL;
  } else if(backend == AUDIO_NDSP) {
    ndspChnWaveBufClear(0);
    if(stream)
      fclose(stream);
    stream = NULL;
    memset(waves, 0, sizeof(waves));
  }
}

void music_volume(float volume) {
  volume *= levels[0] * .1f;
  if(backend == AUDIO_CSND) {
    CSND_SetVol(CSND_CHANNEL, CSND_VOL(volume, 0), 0);
    csndExecCmds(false);
  } else if(backend == AUDIO_NDSP) {
    float mix[12] = {volume, volume};
    ndspChnSetMix(0, mix);
  }
}

bool music_play(const char *path, bool loop) {
  if(backend == AUDIO_NONE)
    return false;
  music_stop();
  if(backend == AUDIO_NDSP)
    music_volume(1);
  looping = loop;
  if(backend == AUDIO_CSND) {
    FILE *file = fopen(path, "rb");
    if(!file) {
      status = "AUDIO: FILE MISSING";
      return false;
    }
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    rewind(file);
    if(length <= 0 || (length & 1) || !(csnd_pcm = linearAlloc(length))) {
      fclose(file);
      status = "AUDIO: NO MEMORY";
      if(start_ndsp()) {
        csndExit();
        return music_play(path, loop);
      }
      backend = AUDIO_CSND;
      return false;
    }
    size_t bytes = fread(csnd_pcm, 1, length, file);
    fclose(file);
    if(bytes != (size_t)length) {
      linearFree(csnd_pcm);
      csnd_pcm = NULL;
      status = "AUDIO: FILE READ ERROR";
      return false;
    }
    GSPGPU_FlushDataCache(csnd_pcm, bytes);
    Result result = csndPlaySound(CSND_CHANNEL, SOUND_FORMAT_16BIT | (loop ? SOUND_REPEAT : SOUND_ONE_SHOT),
      AUDIO_RATE, levels[0] * .1f, 0.0f, csnd_pcm, loop ? csnd_pcm : NULL, bytes);
    if(R_FAILED(result)) {
      linearFree(csnd_pcm);
      csnd_pcm = NULL;
      csndExit();
      backend = AUDIO_NONE;
      if(start_ndsp()) {
        return music_play(path, loop);
      }
      status = "AUDIO: PLAY FAILED";
      return false;
    } else {
      status = "AUDIO: CSND";
    }
  } else {
    stream = fopen(path, "rb");
    if(!stream) {
      status = "AUDIO: FILE MISSING";
      return false;
    }
    for(int i = 0; i < AUDIO_BUFFERS; ++i)
      queue_buffer(i);
    status = "AUDIO: NDSP";
  }
  return true;
}

void music_update(void) {
  if(backend != AUDIO_NDSP || !stream)
    return;
  for(int i = 0; i < AUDIO_BUFFERS; ++i)
    if(waves[i].status == NDSP_WBUF_DONE)
      queue_buffer(i);
}

void music_exit(void) {
  if(backend == AUDIO_NONE)
    return;
  music_stop();
  if(backend == AUDIO_CSND) {
    csndExit();
  } else {
    ndspExit();
    for(int i = 0; i < AUDIO_BUFFERS; ++i) {
      if(pcm[i])
        linearFree(pcm[i]);
      pcm[i] = NULL;
    }
  }
  backend = AUDIO_NONE;
}
