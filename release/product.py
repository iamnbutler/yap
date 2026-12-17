import hashlib
import os
import plistlib
import re
import shutil
import subprocess
from pathlib import Path

from deps import ROOT, SPARKLE, VERSION

BUNDLE = "com.iamnbutler.yap"
TEAM = "8S43JJMN6B"
REPO = "iamnbutler/yap"
LINK = "https://github.com/" + REPO + "/releases/"
FEED = LINK + "latest/download/appcast.xml"
APP = ROOT/"Yap.app"
RESOURCES = ("Board.png", "Cassette.png", "Margin.png", "Deck.lzfse", "Wave.metal", "Wave.metallib", "Yap.icns")
FRAMEWORK = Path("Contents/Frameworks/Sparkle.framework")
PARTS = ("XPCServices/Downloader.xpc", "XPCServices/Installer.xpc", "Autoupdate", "Updater.app")
ASSETS = ("Yap.dmg", "appcast.xml", "SHA256SUMS")

def require(ok, why):
    if not ok:
        raise SystemExit(why)

def invoke(*args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)

def capture(*args):
    return subprocess.check_output(args, text=True).strip()

def sha(file):
    return hashlib.sha256(Path(file).read_bytes()).hexdigest()

def plist(file):
    return plistlib.loads(Path(file).read_bytes())

def metadata():
    info = plist("assets/Info.plist")
    updates = plist("release/updates.plist")
    require(info["CFBundleIdentifier"] == BUNDLE and info["CFBundleExecutable"] == "yap" and
            info["CFBundleName"] == info["CFBundleDisplayName"] == "Yap", "Wrong release identity")
    require(re.fullmatch(r"(?:0|[1-9]\d*)(?:\.(?:0|[1-9]\d*)){2}", info["CFBundleShortVersionString"]) and
            re.fullmatch("[1-9][0-9]*", info["CFBundleVersion"]), "Need x.y.z and an increasing build number")
    require(updates["SUFeedURL"] == FEED and all(updates[k] is True for k in
            ("SURequireSignedFeed", "SURequireFeedBundleIdentifier", "SUVerifyUpdateBeforeExtraction",
             "SUEnableAutomaticChecks", "SUAutomaticallyUpdate")) and all(updates[k] is False for k in
            ("SUAllowsPackageUpdates", "SUEnableSystemProfiling", "SUAllowsKeyRotationBeforeExtraction")) and
            updates["SUSignedFeedFailureExpirationInterval"] == 0, "Unsafe updater configuration")
    return {**info, **updates}

def tag():
    return "v" + metadata()["CFBundleShortVersionString"]

def signing_identity():
    text = capture("security", "find-identity", "-v", "-p", "codesigning")
    matches = re.findall(r'([0-9A-Fa-f]{40}) "Developer ID Application: [^"]+ \(' + TEAM + r'\)"', text)
    selected = os.getenv("DEVELOPER_ID_SHA1")
    if selected:
        matches = [m for m in matches if m.lower() == selected.lower()]
    require(len(matches) == 1, "Select a valid Developer ID Application identity with DEVELOPER_ID_SHA1")
    return matches[0]

def verify_key():
    key = capture(SPARKLE/"bin/generate_keys", "--account", BUNDLE, "-p")
    require(key == metadata()["SUPublicEDKey"], "Wrong update key in the signing Keychain")

def verify_signature(file, binary=True):
    invoke("codesign", "--verify", "--strict", "--verbose=1", file)
    display = subprocess.check_output(["codesign", "-dvvv", file], stderr=subprocess.STDOUT, text=True)
    require(f"TeamIdentifier={TEAM}\n" in display and "\nAuthority=Developer ID Application: " in display
            and "\nTimestamp=" in display, "Expected timestamped Developer ID signature on " + str(file))
    require(not binary or "(runtime)" in display, "Hardened runtime missing on " + str(file))

def components(app):
    framework = app/FRAMEWORK
    return [framework/"Versions/B"/sub for sub in PARTS]+[framework, app]

def stage(target, executable, identity, info, *, timestamp=True):
    require(not target.exists(), f"Destination exists: {target}")
    c = target/"Contents"
    (c/"MacOS").mkdir(parents=True)
    (c/"Resources").mkdir()
    (c/"Frameworks").mkdir()
    (c/"Info.plist").write_bytes(plistlib.dumps(info))
    shutil.copy(executable, c/"MacOS/yap")
    for name in RESOURCES:
        shutil.copyfile(Path("build/Yap.app/Contents/Resources")/name, c/"Resources"/name)
    shutil.copyfile(SPARKLE/"LICENSE", c/"Resources/Sparkle-LICENSE.txt")
    framework = target/FRAMEWORK
    invoke("ditto", "--noextattr", "--norsrc", SPARKLE/"Sparkle.framework", framework)
    for folder in ("Headers", "Modules", "PrivateHeaders"):
        link = framework/folder
        if link.is_symlink():
            link.unlink()
        shutil.rmtree(framework/"Versions/B"/folder)
    for part in components(target):
        flags = ["--timestamp"] if timestamp else ["--timestamp=none"]
        if part == target:
            flags += ["--entitlements", "assets/audio.plist"]
        invoke("codesign", "--force", "--options", "runtime", "-s", identity, *flags, part)
    invoke("codesign", "--verify", "--deep", "--strict", target)

def verify_app(app, *, stapled=True):
    require(app.name == "Yap.app" and not app.is_symlink(), "Expected a regular Yap.app")
    c = app/"Contents"
    require(plist(c/"Info.plist") == metadata(), "Bundle settings or release version mismatch")
    require(capture("lipo", "-archs", c/"MacOS/yap") == "arm64", "Expected an Apple silicon binary")
    require(plist(app/FRAMEWORK/"Resources/Info.plist")["CFBundleShortVersionString"] == VERSION,
            "Unexpected Sparkle version")
    require(set(p.name for p in (c/"Resources").iterdir()) == set(RESOURCES) | {"Sparkle-LICENSE.txt"},
            "Unexpected app resources")
    require("@rpath/Sparkle.framework/Versions/B/Sparkle " in capture("otool", "-L", c/"MacOS/yap"),
            "Updater not linked")
    invoke("codesign", "--verify", "--deep", "--strict", app)
    for part in components(app):
        verify_signature(part)
    entitlements = plistlib.loads(subprocess.check_output(
        ["codesign", "-d", "--entitlements", "-", "--xml", app], stderr=subprocess.DEVNULL))
    require(entitlements == {"com.apple.security.device.audio-input": True}, "Unexpected app entitlements")
    if stapled:
        invoke("xcrun", "stapler", "validate", app)
        invoke("spctl", "--assess", "--type", "execute", "--verbose=2", app)
        invoke("syspolicy_check", "distribution", app)

if __name__ == "__main__":
    verify_key()
    stage(APP, ROOT/"yap", signing_identity(), metadata())
    verify_app(APP, stapled=False)
