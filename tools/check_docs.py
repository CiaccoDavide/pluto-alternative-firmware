#!/usr/bin/env python3
"""Checks that every local link and picture in the docs exists, and that every picture is used."""
import re, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
bad, used = [], set()
slug = lambda h: re.sub(r"[^\w\- ]", "", h.strip().lower()).replace(" ", "-")
for md in [root / "README.md", *root.glob("docs/**/*.md")]:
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
print("\n".join(bad) or "docs ok")
sys.exit(bool(bad))
