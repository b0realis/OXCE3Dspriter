#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a private source tree without patching any game checkout."""
import argparse
from pathlib import Path
import shutil
import subprocess

BASE = "33336c0e07f35a4b2135e782c2429c0829dcdf9f"
ROOT = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", help="optional local OXCE3D clone containing the pinned revision")
    parser.add_argument("--output", type=Path, default=ROOT / "build/engine")
    args = parser.parse_args()
    dest = args.output.resolve()
    if dest.exists():
        parser.error(f"{dest} already exists. Choose a new build folder with --output.")
    dest.mkdir(parents=True)
    git = ["git", "-C", str(dest)]

    def run(*cmd):
        subprocess.run(cmd, check=True)

    if args.source:
        run("git", "clone", "--local", "--no-checkout", str(Path(args.source).resolve()), str(dest))
    else:
        run(*git, "init", "-q")
        run(*git, "fetch", "--depth=1", "https://github.com/b0realis/OXCE3D.git", BASE)
    run(*git, "checkout", "--detach", BASE)
    run(*git, "apply", "--check", str(ROOT / "engine.patch"))
    run(*git, "apply", str(ROOT / "engine.patch"))
    for source in (ROOT / "src").glob("Sprite*"):
        shutil.copy2(source, dest / "src/FirstPerson" / source.name)
    shutil.copytree(ROOT / "assets", dest / "bin/common/Spriter")


if __name__ == "__main__":
    main()
