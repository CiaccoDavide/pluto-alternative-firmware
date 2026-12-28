// Saudade's parts, for the single and the all-in-one firmware.
#pragma once
#include "tape.h"
#include "../drone/drone.h" // its reverb and echo
namespace saudade {
struct Memory { Space::Memory space; Tape::Memory tape; };
}
