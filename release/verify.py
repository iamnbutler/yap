import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import feed
from dmg.format import require_udzo
from product import ASSETS, BUNDLE, capture, invoke, require, verify_app, verify_signature

def verify_image(image):
    verify_signature(image, False)
    display = subprocess.check_output(["codesign", "-dvv", image], text=True, stderr=subprocess.STDOUT)
    require("\nIdentifier="+BUNDLE+".dmg\n" in display, "Unexpected disk image identifier")
    invoke("xcrun", "stapler", "validate", image)
    invoke("spctl", "--assess", "--type", "open", "--context", "context:primary-signature", "--verbose=2", image)
    invoke("hdiutil", "verify", "-quiet", image)
    require_udzo(image)
    parent = Path(tempfile.mkdtemp())
    volume = parent/"image"
    try:
        invoke("hdiutil", "attach", "-quiet", "-readonly", "-nobrowse", "-noautoopen", "-mountpoint", volume, image)
        require(volume.is_mount() and os.statvfs(volume).f_flag & os.ST_RDONLY, "Image is writable or unavailable")
        require({p.name for p in volume.iterdir() if not p.name.startswith(".")} == {"Applications", "Yap.app"}
                and os.readlink(volume/"Applications") == "/Applications" and
                all((volume/f).is_file() and not (volume/f).is_symlink() for f in (".DS_Store", ".background/Stock.tiff")),
                "Unexpected installer layout")
        verify_app(volume/"Yap.app")
    finally:
        for delay in (0, 1, 2, 4):
            if not volume.is_mount():
                break
            time.sleep(delay)
            if subprocess.call(["hdiutil", "detach", "-quiet", volume]) == 0:
                break
        require(not volume.is_mount(), "Disk image did not detach")
        if volume.exists():
            volume.rmdir()
        parent.rmdir()
    print("Verified the mounted, notarized Yap.app and Finder layout.")

def verify(folder, commit):
    require(set(f.name for f in folder.iterdir()) == set(ASSETS), "Unexpected release asset list")
    feed.verify(folder, commit)
    verify_image(folder/"Yap.dmg")

if __name__ == "__main__":
    verify(Path(sys.argv[1]), sys.argv[2] if len(sys.argv) == 3 else capture("git", "rev-parse", "HEAD"))
