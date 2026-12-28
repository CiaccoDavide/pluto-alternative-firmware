# Pluto+ controls

Page, length, chance and ratchet controls work while **SEQ1 STEP is patched**. Otherwise the pads are a keyboard for steps 1-4.
Both sequences have 4 pages of 4 steps. The magenta knobs edit Sequence 1, the cyan knobs Sequence 2 (top left, top right, bottom left, bottom right).

| Do this | Result |
|---|---|
| Tap a pad | Toggle a reverse point on that step of the selected page (Sequence 1) |
| Hold one pad for 0.3 s | Select page 1-4; it stays selected after release |
| Hold a pad, add a second one | Second layer for the first pad's page, while both are held |
| ... and turn a sequence knob | Noon: plain step. Left: chance, down to never. Right: 2, 3, 4 ratchets |
| ... and turn VOICE 1 / VOICE 2 | Length of Sequence 1 / 2, from 1 to 16 steps |
| Hold all four pads for 3 s | Reset both sequences: 4 steps, no extras, notes from the knobs |

- **Pickup:** after a page change or power-up, a knob acts only once it passes the stored value.
- Sequence knob fully right: random note each time.
- Ratchets need LEVEL unpatched. Chance also works with LEVEL patched.
- Saved: notes, chance/ratchets, lengths and reverse points, 3 s after the last change.

## LEDs under the sequence knobs
- Sequence 1: bright = current step, on the selected page; dimmer = playing another page; faint = reverse point.
- Holding a pad shows the selected page; blinking means second layer.
- Setting length: Sequence 1 LEDs = pages used, Sequence 2 LEDs = steps in the last page.
- Setting ratchets: that many bright LEDs. Setting chance: a dim bar.

EEPROM: two alternating slots from byte 256. Stock settings (bytes 48-59) are not touched.
