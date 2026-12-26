"""Makes the SD card zip with Enaga in it, for a SmplTrek that doesn't have it yet: Enaga's own update file as
released, the app, how to install them (French and English) and the licences.

    python3 -B tools/card_zip.py APP.ENA enaga-v1.0.0-smpltrek.zip -o easydaw-enaga-carte-sd.zip

The second file is the "smpltrek" zip of the Enaga release that enaga-app.json names. Another file is refused
(kEnaga below): a new version of Enaga is tried first, then its line is added here.
"""
import argparse
import hashlib
import json
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CARD = ROOT / "card"
UPDATE = "SmplTrek.bin"   # the bootloader looks for this very name
kEnaga = {   # version: SHA-256 of its SmplTrek.bin
    "1.0.0": "e6d924f3b6eaf6567f253d2a3f65081509a090fd956311c7149af42327696137",
}


def update_file(path, version):
    """Enaga's update file, out of its release zip, checked."""
    with zipfile.ZipFile(path) as z:
        data = z.read(UPDATE)
    if version not in kEnaga:
        sys.exit(f"card_zip: Enaga {version} is not known here; try it, then add its SHA-256 to kEnaga")
    if hashlib.sha256(data).hexdigest() != kEnaga[version]:
        sys.exit(f"card_zip: {path} is not the SmplTrek update of Enaga {version}")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("app", type=Path, help="APP.ENA (or EASYDAW.ENA, the same file)")
    parser.add_argument("enaga", type=Path, help="enaga-v<version>-smpltrek.zip, from Enaga's release")
    parser.add_argument("-o", "--output", type=Path, default=Path("easydaw-enaga-carte-sd.zip"))
    args = parser.parse_args()
    version = json.loads((ROOT / "enaga-app.json").read_text())["enaga"]
    files = {UPDATE: update_file(args.enaga, version), "ENAGA/APPS/EASYDAW/APP.ENA": args.app.read_bytes()}
    for path in sorted(CARD.rglob("*.txt")):
        text = path.read_text(encoding="utf-8").replace("@ENAGA@", version)
        # Notepad reads the accents and the lines right on any Windows.
        files[path.relative_to(CARD).as_posix()] = b"\xef\xbb\xbf" + text.replace("\n", "\r\n").encode()
    with zipfile.ZipFile(args.output, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    for name, data in files.items():
        print(f"{len(data):9} {name}")
    print(f"wrote {args.output}")


if __name__ == "__main__":
    main()
