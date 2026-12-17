import hashlib
import json
import stat
import os
import shutil
import signal
import subprocess
import sys
import time
from contextlib import contextmanager
from pathlib import Path
from tempfile import mkdtemp

src = Path(__file__).resolve().parent
app = Path(sys.argv[1]).resolve(strict=True)
out = Path(sys.argv[2]).absolute()
preview = out.with_suffix(".png") if os.getenv("YAP_DMG_PREVIEW") == "1" else None
if preview and (preview.exists() or preview.is_symlink()):
    sys.exit("Preview already exists")
if out.exists() or out.is_symlink() or app in out.resolve().parents:
    sys.exit("Choose a new DMG path outside the app")
res = app / "Contents/Resources"
art = ".background/Stock.tiff"

def run(*args):
    subprocess.run(args, check=True)

def signature(bundle):
    run("/usr/bin/codesign", "--verify", "--deep", "--strict", bundle)

def tree(bundle):
    result = {}
    for entry in bundle.rglob("*"):
        mode = entry.lstat().st_mode
        if stat.S_ISLNK(mode):
            value = os.readlink(entry)
        elif stat.S_ISREG(mode):
            value = hashlib.sha256(entry.read_bytes()).digest()
        elif stat.S_ISDIR(mode):
            value = None
        else:
            sys.exit("Unexpected file type in app")
        result[entry.relative_to(bundle)] = (stat.S_IFMT(mode), mode & 0o111, value)
    return result

def hdi(*args):
    run("/usr/bin/hdiutil", *args, "-quiet")

@contextmanager
def mounted(image, mode):
    root = work / "volume"
    try:
        hdi("attach", image, mode, "-mountpoint", root, "-noautoopen", "-nobrowse", "-owners", "off")
        if not root.is_mount():
            sys.exit("Image did not mount")
        yield root
    finally:
        for delay in (0, 1, 2, 4):
            if not root.is_mount():
                break
            time.sleep(delay)
            if subprocess.call(["/usr/bin/hdiutil", "detach", "-quiet", root]) == 0:
                break
        else:
            sys.exit(f"Cannot detach {root}")

def metadata(root, write):
    width, height, left, right, y, size = layout
    bounds = "{{150, 120}, {%d, %d}}" % (width, height)
    window = dict(ShowStatusBar=False, ShowTabView=False, ShowToolbar=False,
                  ShowPathbar=False, ShowSidebar=False, ContainerShowSidebar=False,
                  SidebarWidth=0, PreviewPaneVisibility=False, WindowBounds=bounds)
    view = dict(viewOptionsVersion=1, arrangeBy="none", backgroundType=2, backgroundColorRed=1., backgroundColorGreen=1., backgroundColorBlue=1.,
                gridOffsetX=0., gridOffsetY=0., gridSpacing=100., iconSize=float(size),
                labelOnBottom=True, showIconPreview=True, showItemInfo=False,
                scrollPositionX=0., scrollPositionY=0., textSize=13.)
    alias = Alias.for_file(str(root / art))
    alias.volume.posix_path = b"/Volumes/Yap"
    view["backgroundImageAlias"] = alias.to_bytes()
    records = {(".","vSrn"):(b"long",1), (".","icvl"):(b"type",b"icnv"),
               (".","bwsp"):window, (".","icvp"):view,
               ("Yap.app","Iloc"):(left,y), ("Applications","Iloc"):(right,y)}
    with DSStore.open(str(root / ".DS_Store"), "w+" if write else "r") as db:
        if not write:
            saved = db["."]["icvp"]
            if any(saved.get("backgroundColor"+c) != 1. for c in ("Red","Green","Blue")):
                sys.exit("Missing Finder background color components")
            if saved["backgroundType"] != 2 or saved["iconSize"] != 104 or db["."]["bwsp"]["WindowBounds"] != "{{150, 120}, {660, 464}}":
                sys.exit("Finder view differs from measured cassette layout")
            for item, point in (("Yap.app",(158,177)), ("Applications",(502,177))):
                if db[item]["Iloc"] != point:
                    sys.exit(f"Misaligned reel for {item}")
        for (name, key), value in records.items():
            if write:
                db[name][key] = value
            elif db[name][key] != value:
                sys.exit(f"Mounted {name} {key} does not match layout")

def package():
    run(sys.executable, "-I", "-m", "pip", "--disable-pip-version-check", "install",
        "-q", "--no-compile", "--no-deps", "--only-binary=:all:", "--require-hashes",
        "--target", work / "lib", "-r", src / "requirements.txt")
    sys.path.insert(0, str(work / "lib"))
    global DSStore, Alias, layout
    from ds_store import DSStore
    from mac_alias import Alias
    painter = work / "art"
    run("xcrun", "--sdk", "macosx", "clang++", "-std=c++20", "-O2", "-fobjc-arc",
        "-framework", "AppKit", src / "art.mm", "-o", painter)
    layout = json.loads(subprocess.check_output([painter, res, work] + (["preview"] if preview else [])))
    run(painter, work / "Stock.tiff")
    raw, final = work / "raw.dmg", work / "Yap.dmg"
    kib = int(subprocess.check_output(["du","-sk",app]).split()[0])
    hdi("create", "-fs", "HFS+", "-volname", "Yap", "-size", f"{kib*2//1024+48}m", raw)
    with mounted(raw, "-readwrite") as root:
        run("ditto", "--noqtn", app, root / "Yap.app")
        (root / "Applications").symlink_to("/Applications")
        (root / art).parent.mkdir()
        run("cp", work / "Stock.tiff", root / art)
        metadata(root, True)
    hdi("convert", raw, "-format", "UDZO", "-imagekey", "zlib-level=9", "-o", final)
    hdi("verify", final)
    with mounted(final, "-readonly") as root:
        if (not os.statvfs(root).f_flag & os.ST_RDONLY or
            {f.name for f in root.iterdir() if not f.name.startswith(".")} != {"Yap.app","Applications"} or
            os.readlink(root / "Applications") != "/Applications"):
            sys.exit("Wrong volume contents or access mode")
        signature(root / "Yap.app")
        if tree(app) != tree(root / "Yap.app"):
            sys.exit("Mounted app differs from signed input")
        metadata(root, False)
        run("cmp", work / "Stock.tiff", root / art)
        run(painter, root / art)
    if preview:
        os.link(work / "preview.png", preview)
    os.link(final, out)
    print(f"{out}   UDZO   {out.stat().st_size} bytes   layout {layout}")

def interrupt(*_):
    raise KeyboardInterrupt

signal.signal(signal.SIGTERM, interrupt)
signal.signal(signal.SIGHUP, interrupt)
try:
    signature(app)
    work = Path(mkdtemp(prefix=".yap-dmg-", dir=out.parent)).resolve()
    try:
        package()
    finally:
        if not (work / "volume").is_mount():
            shutil.rmtree(work)
except subprocess.CalledProcessError as e:
    sys.exit(f"{e.cmd[0]} failed ({e.returncode})")
