import http.server
import secrets
import subprocess
import sys
import tempfile
import threading
import time
import uuid
from pathlib import Path

import feed
from product import APP, BUNDLE, ROOT, capture, invoke, metadata, plist, require, sha, signing_identity, stage, verify_app

def prefs(domain):
    f = Path.home()/"Library/Preferences"/(domain+".plist")
    return plist(f) if f.is_file() else {}

def clear_settings(domain, allowed):
    keys = set(prefs(domain))
    if keys and keys.issubset(allowed):
        for key in keys:
            subprocess.run(["/usr/bin/defaults", "delete", domain, key], check=True)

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
            file = files.get(self.path)
            requests.append(self.path)
            if not file:
                self.send_error(404)
                return
            content = file.read_bytes()
            self.send_response(200)
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Content-Type", "application/xml" if file.suffix==".xml" else "application/octet-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)
        def log_message(self, fmt, *args):
            pass
    dmg = folder/"Yap.dmg"
    with tempfile.TemporaryDirectory(dir=ROOT) as d, http.server.ThreadingHTTPServer(("127.0.0.1",0), Server) as server:
        tmp = Path(d).resolve()
        base = f"http://127.0.0.1:{server.server_port}"
        url = prefix+"appcast.xml"
        package = prefix+"Yap.dmg"
        adjusted = tmp/"install.xml"
        root = feed.XML.parse(folder/"appcast.xml").getroot()
        root.find("./channel/item/enclosure").set("url", base+package)
        feed.sign_xml(adjusted, root)
        files = {url:folder/"appcast.xml", package:dmg}
        threading.Thread(target=server.serve_forever, daemon=True).start()
        identity = signing_identity()
        try:
            for mode in ("current","discover","install"):
                app = tmp/mode/"Yap.app"
                info = metadata()
                info["SUFeedURL"] = base+url
                if mode!="current":
                    info["CFBundleVersion"] = str(int(version)-1)
                    info["CFBundleShortVersionString"] = "0.0.1"
                if mode=="install":
                    files[url] = adjusted
                requests.clear()
                stage(app, ROOT/"probe", identity, info, timestamp=False)
                exe = app/"Contents/MacOS/yap"
                invoke(exe, mode, version, timeout=90)
                require(requests == ([url,package] if mode=="install" else [url]), "Unexpected request pattern")
                if mode=="install":
                    deadline = time.monotonic()+40
                    while time.monotonic() < deadline:
                        if exe.exists() and sha(exe)==sha(APP/"Contents/MacOS/yap"):
                            break
                        time.sleep(.25)
                    require(sha(exe)==sha(APP/"Contents/MacOS/yap"), "Sparkle did not install the expected executable")
                    verify_app(app)
                    print("Update on quit installed the notarized executable byte for byte with no relaunch.")
        finally:
            server.shutdown()
            clear_settings(BUNDLE, {"SUHasLaunchedBefore", "SULastCheckTime", "SUUpdateGroupIdentifier"})
            cache = Path.home()/"Library/Caches"/BUNDLE
            sub = cache/"org.sparkle-project.Sparkle"
            for path in (sub/"PersistentDownloads", sub/"Installation", sub, cache):
                if path.is_dir() and not any(path.iterdir()):
                    path.rmdir()

if __name__ == "__main__":
    if len(sys.argv)==1:
        menu()
    else:
        rehearse(Path(sys.argv[1]), sys.argv[2] if len(sys.argv)==3 else capture("git","rev-parse","HEAD"))
