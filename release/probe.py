import http.server
import os
import plistlib
import secrets
import subprocess
import sys
import tempfile
import threading
import time
import uuid
from pathlib import Path

import feed
from product import APP, BUNDLE, ROOT, capture, invoke, metadata, require, sha, signing_identity, stage, verify_app

def prefs(domain):
    return plistlib.loads(subprocess.check_output(["/usr/bin/defaults", "export", domain, "-"])).keys()

def clear_settings(domain, allowed):
    keys = set(prefs(domain))
    if keys and keys.issubset(allowed):
        for key in keys:
            subprocess.run(["/usr/bin/defaults", "delete", domain, key], check=True)
    require(not prefs(domain), "Unexpected preferences after the update rehearsal")

def menu():
    settings = metadata()
    settings["CFBundleIdentifier"] = BUNDLE+".probe."+str(uuid.uuid4())
    with tempfile.TemporaryDirectory(dir=ROOT) as d:
        app = Path(d)/"Yap.app"
        stage(app, ROOT/"probe", signing_identity(), settings, timestamp=False)
        try:
            invoke(app/"Contents/MacOS/yap", "guards", settings["CFBundleVersion"], timeout=15)
        finally:
            clear_settings(settings["CFBundleIdentifier"], {"SUEnableAutomaticChecks", "SUAutomaticallyUpdate", "SUHasLaunchedBefore"})

def manifest(root):
    def entry(f):
        if f.is_symlink():
            return ("link", os.readlink(f))
        if f.is_dir():
            return ("dir",)
        require(f.is_file(), "Unexpected bundle entry")
        return ("file", sha(f), f.stat().st_mode & 0o111)
    return {f.relative_to(root):entry(f) for f in root.rglob("*")}

def rehearse(folder, commit):
    feed.verify(folder, commit)
    verify_app(APP)
    require(not prefs(BUNDLE),
            "Use an isolated macOS test account without existing public Yap settings for this rehearsal")
    require(not (Path.home()/("Library/Caches/"+BUNDLE)).exists(),
            "Use a fresh test account for the first-run update rehearsal")
    version = metadata()["CFBundleVersion"]
    prefix = "/"+secrets.token_hex(18)+"/"
    requests = []
    class Server(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            requests.append(self.path)
            if self.path in redirects:
                self.send_response(302)
                self.send_header("Location", redirects[self.path])
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            file = files.get(self.path)
            if not file:
                self.send_error(404)
                return
            content = file.read_bytes()
            self.send_response(200)
            self.send_header("Content-Length", str(len(content)))
            is_xml = self.path==xml
            self.send_header("Content-Type", "application/xml" if is_xml else "application/x-apple-diskimage")
            self.send_header("Content-Disposition", "attachment; filename="+("appcast.xml" if is_xml else "Yap.dmg"))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)
        def log_message(self, fmt, *args):
            pass
    dmg = folder/"Yap.dmg"
    def local():
        return http.server.ThreadingHTTPServer(("127.0.0.1",0), Server)
    with tempfile.TemporaryDirectory(dir=ROOT) as d, local() as server, local() as assets:
        tmp = Path(d).resolve()
        base = f"http://127.0.0.1:{server.server_port}"
        storage = f"http://127.0.0.1:{assets.server_port}"
        url, versioned = prefix+"latest/download/appcast.xml", prefix+"release/appcast.xml"
        package, xml, image = prefix+"release/Yap.dmg", prefix+"first", prefix+"second"
        redirects = {url:base+versioned, versioned:storage+xml, package:storage+image}
        adjusted = tmp/"install.xml"
        root = feed.XML.parse(folder/"appcast.xml").getroot()
        enclosure = root.find("./channel/item/enclosure")
        enclosure.set("url", base+package)
        feed.sign_xml(adjusted, root)
        wrong = tmp/"signature.xml"
        key = feed.S+"edSignature"
        sig = enclosure.get(key)
        enclosure.set(key, ("A" if sig[0]!="A" else "B")+sig[1:])
        feed.sign_xml(wrong, root)
        changed = tmp/"changed.dmg"
        data = bytearray(dmg.read_bytes())
        data[len(data)//2] ^= 1
        changed.write_bytes(data)
        files = {xml:folder/"appcast.xml", image:dmg}
        identity = signing_identity()
        for service in (server, assets):
            threading.Thread(target=service.serve_forever, daemon=True).start()
        try:
            for mode in ("current","discover","corrupt","signature","install"):
                app = tmp/mode/"Yap.app"
                info = metadata()
                info["SUFeedURL"] = base+url
                if mode!="current":
                    info["CFBundleVersion"] = str(int(version)-1)
                    info["CFBundleShortVersionString"] = "0.0.1"
                invalid = mode in ("corrupt","signature")
                download = invalid or mode=="install"
                if download:
                    files[xml] = wrong if mode=="signature" else adjusted
                    files[image] = changed if mode=="corrupt" else dmg
                requests.clear()
                stage(app, ROOT/"probe", identity, info, timestamp=False)
                exe = app/"Contents/MacOS/yap"
                if invalid:
                    prior = manifest(app)
                    result = subprocess.run([exe, "install", version], timeout=90, capture_output=True, text=True)
                    require(result.returncode==45 and "Sparkle SUSparkleErrorDomain 3002" in result.stderr.splitlines()
                            and prior==manifest(app), "Expected a validation failure with the older app intact")
                    print("Rejected",mode,"without changing the previous app.")
                else:
                    invoke(exe, mode, version, timeout=90)
                require(requests == [url,versioned,xml]+([package,image] if download else []), "Unexpected request pattern")
                if mode=="install":
                    deadline = time.monotonic()+40
                    while time.monotonic() < deadline:
                        if exe.exists() and sha(exe)==sha(APP/"Contents/MacOS/yap"):
                            break
                        time.sleep(.25)
                    require(sha(exe)==sha(APP/"Contents/MacOS/yap"), "Sparkle did not install the expected executable")
                    verify_app(app)
                    require(manifest(app)==manifest(APP), "The installed bundle differs from the signed release")
                    print("Update on quit installed the notarized executable byte for byte with no relaunch.")
        finally:
            server.shutdown()
            assets.shutdown()
            clear_settings(BUNDLE, {"SUHasLaunchedBefore", "SULastCheckTime", "SUUpdateGroupIdentifier"})
            cache = Path.home()/"Library/Caches"/BUNDLE
            sub = cache/"org.sparkle-project.Sparkle"
            for path in (sub/"PersistentDownloads", sub/"Installation", sub, cache):
                if path.is_dir() and not any(path.iterdir()):
                    path.rmdir()
            require(not cache.exists(), "Test updater cache still present")

if __name__ == "__main__":
    if len(sys.argv)==1:
        menu()
    else:
        rehearse(Path(sys.argv[1]), sys.argv[2] if len(sys.argv)==3 else capture("git","rev-parse","HEAD"))
