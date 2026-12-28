#pragma once
struct SimCrash { operator bool() const { return false; } operator const char *() const { return ""; } };
inline SimCrash CrashReport;
