"""The values that all languages share, and the lamps, the horn and the siren of a car, with the siren of your game.

    python tests/lights.py "[game folder]"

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
    archive = game_files.Archive(Path(sys.argv[1]) / "cache" / "root_streaming.pak")
    with tempfile.TemporaryDirectory(dir=PROJECT / "build") as folder:
        siren = Path(folder) / "env_siren.baf"
        siren.write_bytes(archive.read("\\env_siren.baf"))
        return subprocess.run([PROJECT / "build/tests/Release/lights_test.exe", siren]).returncode


if __name__ == "__main__":
    sys.exit(main())
