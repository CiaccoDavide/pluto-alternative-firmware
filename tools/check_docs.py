#!/usr/bin/env python3
"""Checks that every local link and picture in the docs exists, and that every picture is used."""
import re, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
bad, used = [], set()
slug = lambda h: re.sub(r"[^\w\- ]", "", h.strip().lower()).replace(" ", "-")
for md in [root / "README.md", root / "CHANGELOG.md", *root.glob("docs/**/*.md")]:
    text = md.read_text()
    for link in re.findall(r"\]\(([^)\s]+)\)", text) + re.findall(r'src="([^"]+)"', text):
        if link.startswith("http"):
            continue
        path, _, anchor = link.partition("#")
        target = (md.parent / path).resolve() if path else md
        used.add(target)
        if not target.exists():
            bad.append(f"{md.relative_to(root)}: missing {link}")
        elif anchor and anchor not in [slug(h) for h in re.findall(r"^#+ (.+)$", target.read_text(), re.M)]:
            bad.append(f"{md.relative_to(root)}: no heading {link}")
bad += [f"unused picture {p.name}" for p in root.glob("docs/images/*.svg") if p not in used]
# the warning must be in the README, every manual and the website, in the same words
plain = lambda t: re.sub(r"\s+", " ", re.sub(r"<[^>]+>|\]\([^)]*\)|^> ?|[*\[]", "", t, flags=re.M))
part = lambda t, a, z: t[t.index(a):t.index(z, t.index(a)) + len(z)] if a in t and z in t else ""
said = {str(p.relative_to(root)): plain(part(p.read_text(), "Custom firmware: use", "Start with the volume low."))
        for p in [root / "README.md", *root.glob("docs/manuals/*.md"), root / "web/build.mjs"]}
bad += [f"{p}: warning missing or different" for p, t in said.items() if not t or t.strip() != said["README.md"].strip()]
if (root / "web/build.mjs").read_text().count("${warning}") != 2:
    bad.append("web/build.mjs: the warning must be on the home page and the firmware pages")
# each video is linked from the README, its own manual and the website
for fw, video in re.findall(r'(\w+): \["([\w-]{11})", "\d+:\d+"\]', (root / "web/build.mjs").read_text()):
    for p in [root / "README.md", root / f"docs/manuals/{fw}.md"]:
        if not re.search(rf'video-{fw}\.jpg[^\n]*{video}|{video}[^\n]*video-{fw}\.jpg', p.read_text()):
            bad.append(f"{p.relative_to(root)}: video of {fw} missing or different")
# the video about MIDI and audio in is not about one firmware
connected = re.search(r'CONNECTED = "([\w-]{11})"', (root / "web/build.mjs").read_text())[1]
bad += [f"{p}: video about MIDI and audio in missing or different" for p in ["README.md", "CHANGELOG.md", "docs/midi.md", "docs/audio-in.md"] if connected not in (root / p).read_text()]
# the pads that start each firmware: select.h decides, panel.json (website), README picture and manuals must agree
import json
panel = json.loads((root / "docs/images/panel.json").read_text())
starts = {f: [d["pad"]] for f, d in panel["firmwares"].items()} | {f: d["pads"] for f, d in panel["synths"].items()}
pads = {n.lower(): [p + 1 for p in range(4) if int(b, 2) >> p & 1] for n, b in re.findall(r'\{\d+, "(\w+)", 0b(\d+)\}', (root / "firmware/lib/pluto/src/select.h").read_text())}
if set(pads) != set(starts):
    bad.append("select.h and panel.json list different firmwares")
for fw, on in pads.items():
    hold = "Hold **pad" + ("s " if len(on) > 1 else " ") + " and ".join(map(str, on)) + "** while switching"
    if starts.get(fw) != on or hold not in (root / f"docs/manuals/{fw}.md").read_text():
        bad.append(f"{fw}: pads {on} in select.h, but not in panel.json or the manual")
version = re.search(r'PLUTO_VERSION "([\d.]+)"', (root / "firmware/lib/pluto/src/version.h").read_text())[1]
newest = re.search(r"^## ([\d.]+) ", (root / "CHANGELOG.md").read_text(), re.M)[1]
if version != newest:
    bad.append(f"version.h says {version}, but the newest entry in CHANGELOG.md is {newest}")
print("\n".join(bad) or "docs ok")
sys.exit(bool(bad))
