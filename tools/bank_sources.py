"""The recordings behind Saudade's sounds. Both libraries are CC0 (public domain), by Versilian Studios."""
REPOS = {
    "VCSL": "7f9e4b50cf48d03092cbcb8091c77bc67cd81409",
    "VSCO-2-CE": "52ceb8232052f43e60090dbdccc6eff7d0252ac2",
}
V = "Aerophones/Edge-blown Aerophones/"
Z = "Chordophones/Zithers/"
# name, kind (hold: loops while the key is down, ring: dies away by itself), library, path with {} for the note, notes as the files name them
SOUNDS = [
    ("Piano", "ring", "VCSL", Z + "Upright Piano, Knight/Sustains/Player_vl2_rr1_{}.wav", "A0 G1 F2 D#3 C#4 B4"),
    ("Strings", "hold", "VSCO-2-CE", "Strings/Violin Section/susVib/VlnEns_susVib_{}_v1.wav", "G2 D3 A3 E4 B4"),
    ("Cellos", "hold", "VSCO-2-CE", "Strings/Cello Section/susvib/susvib_{}_v1_1.wav", "C1 G1 D2 A2 E3 B3"),
    ("Flute", "hold", "VSCO-2-CE", "Woodwinds/Flute/susvib/LDFlute_susvib_{}_v1_1.wav", "C3 A3 E4 C5 A5"),
    ("Clarinet", "hold", "VSCO-2-CE", "Woodwinds/Clarinet/susLong/DCClar_susLong_{}_v1_rr1_sum.wav", "F2 D3 A#3 F4 D5"),
    ("Organ", "hold", "VCSL", V + "Pipe Organ/Quiet/NT5_Man3Quiet_{}_rr1.wav", "C1 A1 F#2 D#3 C4 A4"),
    ("Harmonica", "hold", "VCSL", "Aerophones/Free Aerophones/Harmonica-Hohner-Super64/Sustains/Normal/Hohner-Super64_Normal _{}.wav", "C2 G2 E3 C4 G4 E5"),
    ("Psaltery", "hold", "VCSL", Z + "Psaltery, Bowed and Plucked/LongBow/BowedPsaltery_{}.wav", "C4_Main_LongBow_rr1 E4_Main_LongBow_rr2 G#4_Main_LongBow_rr1 C5_Main_LongBow_rr1"),
    ("Harp", "ring", "VSCO-2-CE", "Strings/Harp/KSHarp_{}_mf.wav", "D2 A2 E3 B3 F4 C5"),
    ("Muted trumpet", "hold", "VSCO-2-CE", "Brass/Trumpet/harmonM-sus/Sum_SHTrumpet_harmonM-sus_{}_v1_rr1.wav", "A#2 D#3 G#3 D4 A4"),
    ("Recorder", "hold", "VCSL", V + "Baroque Tenor Recorder/SusVib/TenRecorder_SusVib_{}_rr1_Main.wav", "C3 F#3 B3 E4 A4"),
    ("FM piano", "ring", "VCSL", "Electrophones/TX81Z/FM Piano/FMPiano_{}_vl2.wav", "C1 G#1 E2 C3 G#3 E4 C5"),
]
SECONDS = {"Psaltery": 3.0}  # the bow leaves the string soon after
TRIM = {"Piano": 1.2, "Cellos": 0.75, "Clarinet": 0.72, "Organ": 0.65, "Psaltery": 1.4, "Harp": 1.1, "Muted trumpet": 0.85, "Recorder": 0.9, "FM piano": 1.15}  # loudness by comparison
