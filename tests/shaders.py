"""Puts the lamps of a cabin into every pixel shader of the game, and lets the graphics card check them.

    python tests/shaders.py "[game folder]"

Build the project first (build.ps1). Nothing in the folder of the game changes.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT / "tools"))

import game_files


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    archive = game_files.Archive(Path(sys.argv[1]) / "cache" / "shaders-speed.pak")
    with tempfile.TemporaryDirectory(dir=PROJECT / "build") as folder:
        for name in archive.names:
            if name.lower().endswith(".fxb"):
                (Path(folder) / Path(name.replace("\\", "/")).name).write_bytes(archive.read(name))
        return subprocess.run([PROJECT / "build/tests/Release/shaders_test.exe", folder]).returncode


if __name__ == "__main__":
    sys.exit(main())
