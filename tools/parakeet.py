import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def manifest():
    data = json.loads(Path(__file__).with_suffix(".json").read_text())
    if data["source"] != "FluidInference/parakeet-unified-en-0.6b-coreml" or not re.fullmatch("[0-9a-f]{40}", data["revision"]):
        raise ValueError("Unexpected model source")
    for name, size, digest in data["files"]:
        if not re.fullmatch(r"[a-z0-9_.]+(/[a-z0-9_.]+)*", name) or ".." in name or not re.fullmatch("[0-9a-f]{64}", digest) or not 0 < size < 700000000:
            raise ValueError("Invalid model entry")
    return data


def valid(path, size, expected):
    if path.is_symlink() or not path.is_file() or path.stat().st_size != size:
        return False
    sha = hashlib.sha256()
    with path.open("rb") as file:
        for block in iter(lambda: file.read(1 << 20), b""):
            sha.update(block)
    return sha.hexdigest() == expected


def matches(root, files):
    return root.is_dir() and not root.is_symlink() and all(valid(root / name, size, sha) for name, size, sha in files)


def download(url, dest, size):
    subprocess.run(["/usr/bin/curl", "-q", "--proto", "=https", "--proto-redir", "=https",
                    "--fail", "--location", "--silent", "--show-error", "--retry", "3",
                    "--connect-timeout", "20", "--max-time", "1800", "--max-filesize", str(max(65536, size)),
                    "--output", str(dest), url], check=True)


def install(root, shared, meta, check, fetch=download):
    files = meta["files"]
    if matches(root, files):
        print("Verified Yap’s local Parakeet model.")
        return 0
    if root.exists() or root.is_symlink():
        print(f"Existing model did not verify. Left unchanged at {root}.", file=sys.stderr)
        return 2
    if matches(shared, files):
        print("Verified the existing FluidAudio model. Yap can use it directly.")
        return 0
    if check:
        print("No matching model installed. Run make parakeet to download it.", file=sys.stderr)
        return 1
    url = "https://huggingface.co/{source}/resolve/{revision}/".format(**meta)
    print(f"Downloading {sum(x[1] for x in files) / 1e6:.1f} MB from {meta['source']} at {meta['revision']}.", flush=True)
    root.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix=".pending-", dir=root.parent) as work:
        staged = Path(work) / root.name
        for i, (name, size, sha) in enumerate(files, 1):
            dest = staged / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            print(f"{i}/{len(files)}   {name}", flush=True)
            fetch(url + name, dest, size)
            if not valid(dest, size, sha):
                raise ValueError("File did not verify. No model installed.")
        if root.exists() or root.is_symlink():
            raise FileExistsError("Model destination changed. Left unchanged.")
        staged.rename(root)
    print("Verified the complete model. Relaunch Yap to use it.")
    return 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    os.umask(0o077)
    base = Path.home() / "Library" / "Application Support"
    model = "parakeet-unified-en-0.6b"
    try:
        sys.exit(install(base / "com.iamnbutler.yap" / "Models" / model, base / "FluidAudio" / "Models" / model, manifest(), args.check))
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print("Parakeet installation stopped.", error, file=sys.stderr)
        sys.exit(2)
