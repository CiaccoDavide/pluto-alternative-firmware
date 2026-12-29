// Sends MIDI to Pluto over USB from a Mac, and shows what comes back.
// Build: clang -O2 -framework CoreMIDI -framework CoreFoundation -o send_midi tools/send_midi.c
// Usage: send_midi "90 3C 64" 500 "80 3C 00" ...   hex messages, and pauses in milliseconds (a number without spaces)
//        clock:120:10       10 seconds of clock at 120 bpm; clock:120:10:3 makes each pulse up to 3 ms late
//        listen             first argument: afterwards, prints a summary of what Pluto sent; "listen+" prints every message
#include <CoreMIDI/CoreMIDI.h>
#include <mach/mach_time.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
typedef struct { double t; Byte b[3]; } Heard;
static Heard heard[100000];
static volatile int heardCount = 0;
static double perTick;
static double now(void) { return mach_absolute_time() * perTick; }
static void receive(const MIDIPacketList *list, void *a, void *b) {
  const MIDIPacket *p = &list->packet[0];
  double t = now();
  for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIPacketNext(p))
    for (int k = 0; k < p->length;) {
      int n = p->data[k] >= 0xF4 ? 1 : (p->data[k] & 0xE0) == 0xC0 ? 2 : 3;
      if (heardCount < 100000) { Heard *h = &heard[heardCount]; h->t = t; memset(h->b, 0, 3); for (int j = 0; j < n && k + j < p->length; j++) h->b[j] = p->data[k + j]; heardCount++; }
      k += n;
    }
}
static MIDIEndpointRef find(int source, int show) {
  MIDIEndpointRef found = 0;
  for (ItemCount i = 0; i < (source ? MIDIGetNumberOfSources() : MIDIGetNumberOfDestinations()); i++) {
    CFStringRef s = NULL; char name[200] = "";
    MIDIEndpointRef e = source ? MIDIGetSource(i) : MIDIGetDestination(i);
    MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s);
    if (s) { CFStringGetCString(s, name, sizeof name, kCFStringEncodingUTF8); CFRelease(s); }
    if (show) printf("%s\n", name);
    if (strstr(name, "Teensy") || strstr(name, "Pluto")) found = e;
  }
  return found;
}
static MIDIPortRef port;
static MIDIEndpointRef to;
static void sendAt(double when, const Byte *data, int n) { // seconds; 0 = now

  Byte buffer[256]; MIDIPacketList *list = (MIDIPacketList *)buffer;
  MIDIPacketListAdd(list, sizeof buffer, MIDIPacketListInit(list), (MIDITimeStamp)(when / perTick), n, data);
  MIDISend(port, to, list);
}
static void send(const Byte *data, int n) { sendAt(0, data, n); }
int main(int argc, char **argv) {
  mach_timebase_info_data_t base; mach_timebase_info(&base); perTick = 1e-9 * base.numer / base.denom;
  MIDIClientRef client; MIDIPortRef in;
  MIDIClientCreate(CFSTR("pluto"), NULL, NULL, &client);
  MIDIOutputPortCreate(client, CFSTR("out"), &port);
  to = find(0, argc < 2);
  if (!to) { fprintf(stderr, "No Pluto among the MIDI outputs\n"); return 1; }
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
  int first = 1, all = 0;
  if (argc > 1 && !strncmp(argv[1], "listen", 6)) { MIDIInputPortCreate(client, CFSTR("in"), receive, NULL, &in); MIDIPortConnectSource(in, find(1, 0), NULL); all = argv[1][6] == '+'; first = 2; }
  double t0 = now();
  for (int i = first; i < argc; i++) {
    double bpm, seconds, late = 0;
    if (sscanf(argv[i], "clock:%lf:%lf:%lf", &bpm, &seconds, &late) >= 2) {
      double start = now() + 0.1; Byte f8 = 0xF8; // handed over 100 ms ahead, as music software does: macOS keeps the time
      for (int k = 0; k * 2.5 / bpm < seconds; k++) {
        double due = start + k * 2.5 / bpm + late * 0.001 * drand48();
        mach_wait_until((uint64_t)((due - 0.1) / perTick));
        sendAt(due, &f8, 1);
      }
      usleep(100000);
      continue;
    }
    if (!strchr(argv[i], ' ') && strlen(argv[i]) != 2) { usleep(atoi(argv[i]) * 1000); continue; }
    if (!strchr(argv[i], ' ') && strtol(argv[i], NULL, 16) < 0x80) { usleep(atoi(argv[i]) * 1000); continue; }
    Byte data[64]; int n = 0; char *p = argv[i], *end;
    while (n < 64) { long v = strtol(p, &end, 16); if (end == p) break; data[n++] = (Byte)v; p = end; }
    send(data, n);
  }
  usleep(100000);
  if (first == 1) return 0;
  int clocks = 0, on = 0, off = 0, other = 0; double last = 0, least = 9, most = 0, begin = 0;
  for (int i = 0; i < heardCount; i++) {
    Heard *h = &heard[i];
    if (all) printf("%.4f %02X %d %d\n", h->t - t0, h->b[0], h->b[1], h->b[2]);
    if (h->b[0] == 0xF8) { if (clocks++) { double d = h->t - last; least = fmin(least, d); most = fmax(most, d); } else begin = h->t; last = h->t; }
    else if ((h->b[0] & 0xF0) == 0x90 && h->b[2]) on++;
    else if ((h->b[0] & 0xF0) == 0x80 || (h->b[0] & 0xF0) == 0x90) off++;
    else other++;
  }
  printf("heard: notes on %d off %d other %d clocks %d", on, off, other, clocks);
  if (clocks > 1) printf(" = %.2f bpm, gaps %.1f to %.1f ms", (clocks - 1) / (last - begin) * 2.5, least * 1000, most * 1000);
  printf("\n");
  return 0;
}
