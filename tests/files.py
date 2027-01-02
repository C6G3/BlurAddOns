"""Tries the tree with the files that plugins, scripts and add-ons share, without starting the game.

    python tests/files.py "[game folder]"

Makes a few add-ons, folders and single files, and a hundred more, and looks for files in them. Build the project first (build.ps1).
"""

import subprocess
import sys
import tempfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT / "tools"))
import make_pak

ADD_ONS = {
    "chiron": {"lua/roof.lua": "chiron roof", "lua/lib/maths.lua": "chiron maths", "lua/_old.lua": "off", "lua/_attic/x.lua": "off",
               "animations/roof.cycle": "chiron clip", "animations/doors/left.cycle": "chiron left", "chiron.bin": "chiron model",
               "loose.lua": "beside the others", "addons/x.txt": "a folder with that name", "_draft.txt": "off",
               "lua/helper.lua": "beside the roof", "lua/lib/helper.lua": "beside the maths", "lua/lib/turn.cycle": "a clip beside a script"},
    "Nissan GT-R (R35)": {"BlurAddOns.json": '{"addon": {"id": "gtr"}}', "lua/gtr_roof.lua": "gtr", "animations/nissan.cycle": "gtr clip"},
    "door pack": {"audio/metal/open.wav": "metal", "audio/open.wav": "open", "about.txt": "doors for all"},
    "second gtr": {"BlurAddOns.json": '{"addon": {"id": "GTR"}}', "lua/roof.lua": "second"},
    "strange": {"BlurAddOns.json": '{"addon": {"id": "../../x"}}', "lua/roof.lua": "strange"},
}
AS_FILE = ("Nissan GT-R (R35)", "door pack")
BASE = {"roof.lua": "my roof", "lib/maths.lua": "my maths", "lib/helper.lua": "beside my maths", "_doors.lua": "switched off", "chiron/roof.lua": "in the way", "chiron/mine.lua": "my own in there"}


def write(folder, files):
    for name, content in files.items():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_text(content)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with tempfile.TemporaryDirectory(dir=PROJECT / "build") as place:
        folder = Path(place)
        for name, files in ADD_ONS.items():
            write(folder / "addons" / name, files)
        for number in range(100):
            write(folder / "addons" / f"many {number:03}", {"lua/part.lua": str(number), "animations/a/b/c.cycle": str(number)})
        for name in (*AS_FILE, *(f"many {number:03}" for number in range(0, 100, 2))):
            add_on = folder / "addons" / name
            (folder / "addons" / f"{name}.pak").write_bytes(make_pak.make_archive(make_pak.read_add_on(add_on)))
            add_on.rename(folder / "addons" / f"_{name}")
        write(folder, {"addons/single.bin": "one file", "secret.txt": "not in the tree"})
        write(folder / "mine", BASE)
        return subprocess.run([PROJECT / "build/tests/Release/blur_files.exe", Path(sys.argv[1]) / "Blur.exe", folder]).returncode


if __name__ == "__main__":
    sys.exit(main())
