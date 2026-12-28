// Sends MIDI to Pluto over USB from a Mac.  Build: clang -framework CoreMIDI -framework CoreFoundation -o send_midi tools/send_midi.c
// Usage: send_midi "90 3C 64" 500 "80 3C 00" ...   hex messages, and pauses in milliseconds (a number without spaces)
#include <CoreMIDI/CoreMIDI.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
  MIDIClientRef client; MIDIPortRef port; MIDIEndpointRef to = 0;
  MIDIClientCreate(CFSTR("pluto"), NULL, NULL, &client);
  MIDIOutputPortCreate(client, CFSTR("out"), &port);
  for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++) {
    CFStringRef s = NULL; char name[200] = "";
    MIDIEndpointRef e = MIDIGetDestination(i);
    MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s);
    if (s) { CFStringGetCString(s, name, sizeof name, kCFStringEncodingUTF8); CFRelease(s); }
    if (argc < 2) printf("%s\n", name);
    if (strstr(name, "Teensy") || strstr(name, "Pluto")) to = e;
  }
  if (!to) { fprintf(stderr, "No Pluto among the MIDI outputs\n"); return 1; }
  for (int i = 1; i < argc; i++) {
    if (!strchr(argv[i], ' ')) { usleep(atoi(argv[i]) * 1000); continue; }
    Byte data[64]; int n = 0; char *p = argv[i], *end;
    while (n < 64) { long v = strtol(p, &end, 16); if (end == p) break; data[n++] = (Byte)v; p = end; }
    Byte buffer[256]; MIDIPacketList *list = (MIDIPacketList *)buffer;
    MIDIPacket *q = MIDIPacketListInit(list);
    MIDIPacketListAdd(list, sizeof buffer, q, 0, n, data);
    MIDISend(port, to, list);
  }
  usleep(100000);
  return 0;
}
