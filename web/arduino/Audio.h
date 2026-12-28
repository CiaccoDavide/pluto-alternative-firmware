#pragma once
#include "Arduino.h"
#define AUDIO_BLOCK_SAMPLES 128
struct audio_block_t { int16_t data[AUDIO_BLOCK_SAMPLES]; };
class AudioStream {
public:
  AudioStream(int, audio_block_t **);
  virtual void update() = 0;
protected:
  audio_block_t *allocate();
  void transmit(audio_block_t *b, int channel);
  void release(audio_block_t *b);
};
struct AudioOutputI2S {};
struct AudioConnection {
  template <class A, class B> AudioConnection(A &, int, B &, int) {}
};
inline void AudioMemory(int) {}
inline void AudioNoInterrupts() {}
inline void AudioInterrupts() {}
inline float AudioProcessorUsageMax() { return 0; }
inline void AudioProcessorUsageMaxReset() {}
