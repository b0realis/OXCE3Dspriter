#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Install OXCE3Dspriter into an explicit, clean OXCE3D development checkout."""
import argparse
from pathlib import Path
import shutil
import subprocess

BASE = "33336c0e07f35a4b2135e782c2429c0829dcdf9f"
ROOT = Path(__file__).resolve().parent
SOURCES = ("SpriteLibrary.h", "SpriteLibrary.cpp", "SpriteViewer.cpp")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path, help="directory containing the OXCE3D checkout")
    parser.add_argument("--check", action="store_true", help="check compatibility without writing files")
    args = parser.parse_args()
    engine = args.engine.resolve()

    def git(*args):
        return subprocess.check_output(["git", "-C", str(engine), *args], text=True).strip()

    if not engine.is_dir() or Path(git("rev-parse", "--show-toplevel")).resolve() != engine:
        parser.error("Choose the root of a separate OXCE3D checkout.")
    if git("rev-parse", "HEAD") != BASE:
        parser.error(f"Expected OXCE3D at {BASE}. See README.md for setup.")
    if git("status", "--porcelain", "--untracked-files=no"):
        parser.error("Tracked files have changes. Use a fresh checkout to keep your work safe.")

    files = {ROOT / "src" / name: engine / "src/FirstPerson" / name for name in SOURCES}
    for path in files.values():
        if path.exists() or path.is_symlink():
            parser.error(f"Refusing to overwrite {path}")
    files[ROOT / "assets/Turrets.png"] = engine / "mod/OpenXcom3D/Resources/OpenXcom3D/Turrets.png"
    for src, dst in files.items():
        if not src.is_file() or dst.resolve() != dst:
            parser.error(f"Missing source or redirected destination for {src.name}")

    # Check every hook before writing. No dependency fetch or patching at build time.
    hooks = str(ROOT / "engine.patch")
    git("apply", "--check", hooks)
    if args.check:
        print("OXCE3Dspriter is compatible with this checkout.")
        return
    git("apply", hooks)
    for src, dst in files.items():
        shutil.copyfile(src, dst)
    print(f"OXCE3Dspriter installed in {engine}. Build OXCE3D as described in BUILDING.md.")


if __name__ == "__main__":
    main()
