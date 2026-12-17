from pathlib import Path
from subprocess import run
import hashlib
import os
import shutil
import tempfile

VERSION = "2.11.0"
SHA = "34940e60a4f8a0b1c3bcbb8a6ecc15a0708b55d0b667e9a3bfc732df354bb89e"
ROOT = Path("build/shipping")
SPARKLE = ROOT / "sparkle"

def prepare():
    ROOT.mkdir(parents=True, exist_ok=True)
    name = f"Sparkle-{VERSION}.tar.xz"
    file = Path(os.environ.get("SPARKLE_ARCHIVE", ROOT/name)).resolve()
    with tempfile.TemporaryDirectory(dir=ROOT) as d:
        directory = Path(d)
        if not file.exists() and "SPARKLE_ARCHIVE" not in os.environ:
            run(["curl", "-fsSL", "--retry", "3", "--proto", "=https", "--proto-redir", "=https",
                 f"https://github.com/sparkle-project/Sparkle/releases/download/{VERSION}/{name}",
                 "-o", directory/name], check=True)
            if hashlib.sha256((directory/name).read_bytes()).hexdigest() != SHA:
                raise SystemExit("Sparkle download checksum mismatch")
            (directory/name).replace(file)
        archive = file.read_bytes()
        if hashlib.sha256(archive).hexdigest() != SHA:
            raise SystemExit("Sparkle archive checksum mismatch")
        temp = directory/"unpacked"
        temp.mkdir()
        run(["/usr/bin/tar", "-xf", "-", "-C", temp, "./Sparkle.framework", "./LICENSE",
             "./bin/sign_update", "./bin/generate_keys"], check=True, input=archive)
        run(["codesign", "--verify", "--deep", "--strict", temp/"Sparkle.framework"], check=True)
        if SPARKLE.exists():
            shutil.rmtree(SPARKLE)
        temp.rename(SPARKLE)

if __name__ == "__main__":
    prepare()
