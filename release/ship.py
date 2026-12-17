import fcntl
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import apple
import deps
import faults
import feed
import github
import probe
import verify
from product import (APP, BUNDLE, ROOT, capture, invoke, metadata, require, sha, signing_identity, stage,
                     tag, verify_app, verify_key)

def config():
    if not os.getenv("NOTARY_PROFILE"):
        profile = subprocess.run(["git", "config", "--local", "--get", "yap.notaryProfile"],
                                 capture_output=True, text=True).stdout.strip()
        require(profile, "Set NOTARY_PROFILE to the name of an Apple notarytool Keychain profile")
        os.environ["NOTARY_PROFILE"] = profile
    checker = shutil.which(os.environ.get("CBMC") or "cbmc")
    if not checker and Path("build/checker").is_file():
        checker = "build/checker"
    require(checker and capture(checker,"--version").startswith("6.11.0 "), "Use CBMC 6.11.0 (CBMC=/path/to/cbmc)")
    os.environ["CBMC"] = str(Path(checker).resolve())
    for name in list(os.environ):
        if name.startswith("YAP_") or name in ("OPENAI_API_KEY", "MAKEFLAGS", "MFLAGS", "MAKELEVEL"):
            del os.environ[name]
    require(capture("uname","-m") == "arm64", "Use an Apple silicon Mac")
    deps.prepare()
    os.environ["SPARKLE_ARCHIVE"] = str(Path(os.environ.get("SPARKLE_ARCHIVE",
        ROOT/f"Sparkle-{deps.VERSION}.tar.xz")).resolve())
    verify_key()
    return signing_identity()

def snapshot(oid, job):
    tree = job/"tree"
    if not tree.exists():
        with tempfile.TemporaryDirectory(dir=job) as d:
            work = Path(d)
            archive = work/"source.tar"
            invoke("git", "archive", "-o", archive, oid)
            (work/"src").mkdir()
            invoke("tar", "-xf", archive, "-C", work/"src")
            (work/"src").rename(tree)
    records = subprocess.check_output(["git", "ls-tree", "-rz", oid]).split(b"\0")
    import hashlib
    files = set()
    for line in filter(None,records):
        fields, name = line.split(b"\t", 1)
        mode, kind, digest = fields.split()
        path = tree/os.fsdecode(name)
        require(kind==b"blob" and path.is_file() and not path.is_symlink(), "Unexpected source entry")
        data = path.read_bytes()
        actual = hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
        require(actual == digest.decode() and (mode==b"100755") == bool(path.stat().st_mode&0o111),
                f"Checkout differs from commit at {path}")
        files.add(path)
    for path in tree.rglob("*"):
        if path.relative_to(tree).parts[0] != "build" and not path.is_dir():
            require(path in files, f"Unexpected source entry at {path}")
    return tree

def step(job, name, action):
    done = job/(name+".ok")
    if not done.exists():
        print(name, flush=True)
        action()
        done.touch()
    else:
        print("Resuming after", name, flush=True)

def gates(job):
    logs = job/"logs"
    logs.mkdir(exist_ok=True)
    def check(name,*cmd):
        print("Checking", name, flush=True)
        with (logs/(name+".log")).open("wb") as out:
            proc = subprocess.run(cmd, stdout=out, stderr=subprocess.STDOUT)
        require(proc.returncode==0, f"Failed {name}. See {out.name}")
    with (logs/"verify.log").open("wb") as out, subprocess.Popen(["make","verify"],stdout=out,stderr=subprocess.STDOUT) as cbmc:
        check("build","make","-j3","check","delivery-faults","release-binaries","build/shipping/probe")
        check("host","make","replay","shots","recovery-check","hostcheck")
        for test in ("pcm", "delivery", "take"):
            check(test,sys.executable,"-B",f"tools/test_{test}_faults.py")
        check("updater", sys.executable,"-B","release/probe.py")
        print("Waiting for the transition proofs and their negative controls",flush=True)
        require(cbmc.wait()==0,f"Failed verification. See {out.name}")
    print("All gates passed. Evidence in",logs,flush=True)

def release(oid, job, destination):
    if destination.exists():
        verify.verify(destination, oid)
        return
    identity = config()
    tree = snapshot(oid, job)
    source = Path.cwd()
    os.chdir(tree)
    try:
        step(job, "tests", lambda:gates(job))
        def sign_app():
            temp = ROOT/"stage"/"Yap.app"
            if temp.exists():
                shutil.rmtree(temp)
            stage(temp, ROOT/"yap", identity, metadata())
            verify_app(temp,stapled=False)
            info = metadata()
            require(capture(temp/"Contents/MacOS/yap","--version") ==
                    f"Yap {info['CFBundleShortVersionString']} ({info['CFBundleVersion']})", "Signed executable did not load")
            temp.rename(APP)
        step(job, "signed-app", sign_app)
        step(job, "notarized-app", apple.notarize_app)
        verify_app(APP)
        image = ROOT/"Yap.dmg"
        def sign_image():
            temp = ROOT/"package"
            if temp.exists():
                require(not any(p.is_mount() for p in temp.glob(".yap-dmg-*/volume")),
                        "A previous disk image is still mounted")
                shutil.rmtree(temp)
            invoke("release/dmg/check.sh",APP,temp)
            invoke("codesign","--sign",identity,"--timestamp","--identifier",BUNDLE+".dmg",temp/"Yap.dmg")
            (temp/"Yap.dmg").rename(image)
        step(job,"signed-image",sign_image)
        step(job,"notarized-image",lambda:apple.notarize_image(image))
        verify.verify_image(image)
        destination.parent.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=destination.parent) as d:
            folder=Path(d)/tag()
            folder.mkdir()
            shutil.copyfile(image,folder/"Yap.dmg")
            feed.sign(folder, oid)
            verify.verify(folder, oid)
            faults.check(folder, oid)
            folder.rename(destination)
    finally:
        os.chdir(source)

def main(command):
    require(command in ("release","draft","verify","rehearse"), "Unknown release step")
    oid = capture("git","rev-parse","HEAD")
    require(not capture("git","status","--porcelain"), "Commit changes or use a clean release checkout")
    destination = Path("dist").resolve()/tag()
    job = Path("build/releases").resolve()/oid
    job.mkdir(parents=True,exist_ok=True)
    with (job.parent/".lock").open("w") as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        if command=="verify":
            verify.verify(destination, oid)
            faults.check(destination, oid)
            return
        if command=="rehearse":
            tree = snapshot(oid, job)
            os.chdir(tree)
            probe.rehearse(destination,oid)
            return
        if command=="draft":
            require(github.source()==oid,"Draft only the landed commit")
            github.check_history()
        release(oid,job,destination)
        require(capture("git","rev-parse","HEAD")==oid and not capture("git","status","--porcelain"),
                "Checkout changed during release")
        print(destination,sha(destination/"Yap.dmg"),flush=True)
        if command=="draft":
            github.create(destination)

if __name__=="__main__":
    main(sys.argv[1])
