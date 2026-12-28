// How the simulators start.
// a pleasant starting point: patch 1, and notes that are not all the same
export const NOTES = { plus: { A1: 0.3, A2: 0.45, A3: 0.38, A4: 0.6, B1: 0.15, B2: 0.25, B3: 0.3, B4: 0.2, SCALE: 0.12, INTENSITY: 0.25, TIME: 0.75, VOICE1: 0.4, VOICE2: 0.35 },
  drone: { A1: 0.25, A2: 0.4, A3: 0.5, A4: 0.6, B1: 0, B2: 0.15, B3: 0.35, B4: 0.7, SCALE: 0.12, INTENSITY: 0.5, TIME: 0.1 },
  techno: { A1: 0.1, A2: 0.2, A3: 0.3, A4: 0.45, SCALE: 0.45 }, turing: { SCALE: 0.12, INTENSITY: 0.3, TIME: 0.75, B1: 0.6, B2: 0.3, B3: 0.25, B4: 0.2, VOICE1: 0.4, VOICE2: 0.3 },
  saudade: { SCALE: 0.04, A1: 0, A2: 0.4, A3: 0.85, A4: 0.5, VOICE1: 0.2, B1: 0, B2: 0, B3: 0, B4: 0, VOICE2: 0.04, CLOCK: 0.55, SPREAD: 0.5, WIDTH: 0.5, TIME: 0.2, INTENSITY: 0.3 },
  kometa: { A1: 0.5, A2: 0.3, A3: 0.6, A4: 0.25, B1: 0, B2: 0.45, B3: 0.6, B4: 0.25, VOICE1: 0.3, VOICE2: 0.58, SCALE: 0, CLOCK: 0.55, SPREAD: 0.5, WIDTH: 0.5, TIME: 0.7, INTENSITY: 0.15 },
  marea: { A1: 0.15, A2: 0.6, A3: 0.65, A4: 0.3, B1: 0.7, B2: 0.55, B3: 0.3, B4: 0.2, VOICE1: 0, VOICE2: 0.1, SCALE: 0, CLOCK: 0.45, SPREAD: 0.5, WIDTH: 0.5, TIME: 0.6, INTENSITY: 0.2 },
  prisma: { A1: 0.3, A2: 0.7, A3: 0, A4: 0, B1: 0.08, B2: 0.35, B3: 0.75, B4: 0.1, VOICE1: 0, VOICE2: 0, SCALE: 0.7, CLOCK: 0.5, SPREAD: 0.7, WIDTH: 0.5, TIME: 0.7, INTENSITY: 0.25 },
  velluto: { A1: 0.5, A2: 0.15, A3: 0.65, A4: 0.5, B1: 0.25, B2: 0.55, B3: 0.7, B4: 0.45, VOICE1: 0.35, VOICE2: 0.35, SCALE: 0.3, CLOCK: 0.5, SPREAD: 0.5, WIDTH: 0.5, TIME: 0.4, INTENSITY: 0.3 },
  orbita: { A1: 0.4, A2: 0.25, A3: 0.5, A4: 0.5, B1: 0.1, B2: 0.25, B3: 0.35, B4: 0.3, VOICE1: 0.8, VOICE2: 0, SCALE: 0, CLOCK: 0.5, SPREAD: 0.5, WIDTH: 0.5, TIME: 0.55, INTENSITY: 0.3 } };
// switch positions, from top (0) to bottom (2), where they are not both at the top: of a firmware, or of one patch of its manual
export const SWITCHES = { saudade: [1, 2], "saudade-1": [1, 1], "marea-2": [1, 0], "marea-4": [0, 1], "prisma-3": [1, 0], "prisma-5": [2, 0], "velluto-5": [0, 1], "orbita-3": [0, 1], "orbita-4": [2, 0] };
