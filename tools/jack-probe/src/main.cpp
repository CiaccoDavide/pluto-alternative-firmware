// One stereo 3.5 mm cable from MIDI OUT to MIDI IN, or from AUDIO OUT to AUDIO IN. Commands over USB serial:
//   m  MIDI: 2 s of bytes at full speed, then single bytes for the delay
//   q  audio: 1 s of silence        1-6  audio: 1 s of two tones, left 1000 Hz, right 1700 Hz, louder and louder
//   d  audio: delay from out to in  l / c  line input / microphone input  L  line input at its least sensitive
#include <Arduino.h>
#include <Audio.h>

static constexpr int N = 44100; // 1 s, so every whole number of Hz fits exactly
static const int HZ[8] = {1000, 1700, 2000, 3000, 3400, 5100, 50, 100};
static const float LEVEL[7] = {0, 0.01f, 0.03f, 0.1f, 0.2f, 0.4f, 0.6f};

class Probe : public AudioStream {
public:
  Probe() : AudioStream(2, queue) {}
  volatile int left = 0, skip = 0, clickAt = -1, heard = -1;
  volatile float level = 0;
  double re[2][8], im[2][8], sum[2], square[2];
  float peak[2], loudest = 0;
  uint32_t got[2] = {}, clipped[2], t = 0;
  void start(float l) {
    left = 0;
    memset(re, 0, sizeof re); memset(im, 0, sizeof im);
    for (int c = 0; c < 2; c++) sum[c] = square[c] = peak[c] = clipped[c] = 0;
    level = l;
    skip = N / 2; // let everything settle
    left = N;
  }
  void update() override {
    audio_block_t *in[2] = {receiveReadOnly(0), receiveReadOnly(1)}, *out[2] = {allocate(), allocate()};
    for (int c = 0; c < 2; c++) if (in[c]) got[c]++;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
      t = (t + 1) % N;
      for (int c = 0; c < 2; c++) {
        float s = now * sinf(6.2831853f * (float)((uint64_t)t * HZ[c] % N) / N);
        if (clickAt >= 0) s = clickAt < 8 ? 0.3f : 0;
        if (out[c]) out[c]->data[i] = (int16_t)(s * 32000);
      }
      now += 0.001f * (level - now);
      if (clickAt >= 0) {
        for (int c = 0; c < 2; c++) if (in[c]) { float x = fabsf(in[c]->data[i] / 32768.0f); if (x > loudest) { loudest = x; heard = clickAt; } }
        if (++clickAt > 8000) clickAt = -1;
      }
      if (skip > 0) { skip = skip - 1; continue; }
      if (left <= 0) continue;
      left = left - 1;
      for (int c = 0; c < 2; c++) {
        if (!in[c]) continue;
        int raw = in[c]->data[i];
        float x = raw / 32768.0f;
        sum[c] += x; square[c] += x * x;
        if (fabsf(x) > peak[c]) peak[c] = fabsf(x);
        if (raw > 32700 || raw < -32700) clipped[c]++;
        for (int k = 0; k < 8; k++) {
          float p = 6.2831853f * (float)((uint64_t)t * HZ[k] % N) / N;
          re[c][k] += x * cosf(p); im[c][k] += x * sinf(p);
        }
      }
    }
    for (int c = 0; c < 2; c++) {
      if (in[c]) release(in[c]);
      if (out[c]) { transmit(out[c], c); release(out[c]); }
    }
  }
private:
  audio_block_t *queue[2];
  float now = 0;
};
static AudioInputI2S input;
static Probe probe;
static AudioOutputI2S output;
static AudioConnection a(input, 0, probe, 0), b(input, 1, probe, 1), c(probe, 0, output, 0), d(probe, 1, output, 1);
static AudioControlSGTL5000 codec;

static float db(double x) { return x > 1e-9 ? 20 * log10(x) : -180; }
static void measure(int n) {
  probe.start(LEVEL[n]);
  uint32_t t = millis();
  while (probe.left > 0 && millis() - t < 4000) delay(5);
  probe.level = 0;
  for (int i = 0; i < 2; i++) {
    double mean = probe.sum[i] / N, rms = sqrt(max(0.0, probe.square[i] / N - mean * mean));
    Serial.printf("AUDIO out %.2f in %s blocks %lu rms %.1f dB peak %.4f mean %.5f clipped %lu |", LEVEL[n], i ? "right" : "left", probe.got[i], db(rms), probe.peak[i], mean, probe.clipped[i]);
    for (int k = 0; k < 8; k++) Serial.printf(" %dHz %.1f", HZ[k], db(2 * sqrt(probe.re[i][k] * probe.re[i][k] + probe.im[i][k] * probe.im[i][k]) / N));
    Serial.println();
  }
}
static void midi() {
  auto byteAt = [](uint32_t i) { return (uint8_t)(i * 37 + 11); };
  while (Serial8.available()) Serial8.read();
  uint32_t sent = 0, got = 0, wrong = 0, t = millis();
  while (millis() - t < 2100) {
    if (millis() - t < 2000 && Serial8.availableForWrite() > 2) Serial8.write(byteAt(sent++));
    while (Serial8.available()) if (Serial8.read() != byteAt(got++)) wrong++;
  }
  uint32_t worst = 0, best = 1000000, answers = 0;
  for (int i = 0; i < 20; i++) {
    uint32_t u = micros();
    Serial8.write(0x55);
    while (!Serial8.available() && micros() - u < 20000) {}
    if (Serial8.available()) { Serial8.read(); u = micros() - u; answers++; worst = max(worst, u); best = min(best, u); }
    delay(3);
  }
  Serial.printf("MIDI sent %lu got %lu wrong %lu, single bytes %lu of 20, %lu to %lu us, pin level %d\n", sent, got, wrong, answers, best, worst, digitalRead(34));
}
void setup() {
  Serial.begin(115200);
  Serial8.begin(31250);
  AudioMemory(20);
  codec.enable();
  codec.inputSelect(AUDIO_INPUT_LINEIN);
  codec.volume(0.8f); // as in the firmwares
}
void loop() {
  if (!Serial.available()) return;
  int k = Serial.read();
  if (k == 'm') midi();
  if (k == 'q') measure(0);
  if (k >= '1' && k <= '6') measure(k - '0');
  if (k == 'l') { codec.inputSelect(AUDIO_INPUT_LINEIN); Serial.println("LINE IN"); }
  if (k == 'L') { codec.inputSelect(AUDIO_INPUT_LINEIN); codec.lineInLevel(0); Serial.println("LINE IN, least sensitive"); }
  if (k == 'c') { codec.inputSelect(AUDIO_INPUT_MIC); Serial.println("MICROPHONE"); }
  if (k == 'd') {
    probe.loudest = 0; probe.heard = -1; probe.clickAt = 0;
    delay(300);
    Serial.printf("DELAY %d samples, %.1f ms, height %.3f\n", probe.heard, probe.heard / 44.1f, probe.loudest);
  }
}
