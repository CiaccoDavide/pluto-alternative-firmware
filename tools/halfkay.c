// Carries reports from tools/install.mjs to a Teensy 4.1 in its bootloader. macOS only.
// Reads 1088 bytes at a time, answers "1" if the chip took them, "0" if not.
#include <IOKit/hid/IOHIDManager.h>
#include <stdio.h>
int main(void) {
  IOHIDManagerRef m = IOHIDManagerCreate(kCFAllocatorDefault, 0);
  int vendor = 0x16c0, product = 0x0478;
  CFNumberRef v = CFNumberCreate(0, kCFNumberIntType, &vendor), p = CFNumberCreate(0, kCFNumberIntType, &product);
  const void *k[] = {CFSTR(kIOHIDVendorIDKey), CFSTR(kIOHIDProductIDKey)}, *x[] = {v, p};
  IOHIDManagerSetDeviceMatching(m, CFDictionaryCreate(0, k, x, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
  IOHIDManagerOpen(m, 0);
  CFSetRef all = IOHIDManagerCopyDevices(m);
  if (!all || CFSetGetCount(all) != 1) { fprintf(stderr, "No Teensy in its bootloader, or more than one\n"); return 1; }
  const void *d;
  CFSetGetValues(all, &d);
  if (IOHIDDeviceOpen((IOHIDDeviceRef)d, 0) != kIOReturnSuccess) { fprintf(stderr, "Cannot open the bootloader\n"); return 1; }
  static uint8_t report[1088];
  while (fread(report, 1, sizeof report, stdin) == sizeof report) {
    putchar(IOHIDDeviceSetReport((IOHIDDeviceRef)d, kIOHIDReportTypeOutput, 0, report, sizeof report) == kIOReturnSuccess ? '1' : '0');
    fflush(stdout);
  }
  return 0;
}
