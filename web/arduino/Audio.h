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
  audio_block_t *receiveReadOnly(unsigned int channel); // what plays into the simulated AUDIO IN
};
struct AudioInputI2S {};
struct AudioOutputI2S {};
enum { AUDIO_INPUT_LINEIN = 0 };
struct AudioControlSGTL5000 {
  bool enable() { delay(405); return true; }
  bool volume(float) { return true; }
  bool inputSelect(int) { return true; }
  bool lineInLevel(int) { return true; }
protected:
  unsigned int read(unsigned int) { return 0x40FF; }
};
struct AudioConnection {
  template <class A, class B> AudioConnection(A &, int, B &, int) {}
};
inline void AudioMemory(int) {}
inline void AudioNoInterrupts() {}
inline void AudioInterrupts() {}
inline float AudioProcessorUsageMax() { return 0; }
inline void AudioProcessorUsageMaxReset() {}
