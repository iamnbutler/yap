import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest.mock import patch

import feed
import github
from product import ASSETS, capture, invoke, require, sha, tag

def promotion(folder, oid, draft, seal):
    env = dict(GITHUB_ACTIONS="true", GITHUB_REPOSITORY=github.REPO, GITHUB_EVENT_NAME="workflow_dispatch",
               GITHUB_REF="refs/heads/main", GITHUB_SHA=oid, PUBLISH="true")
    events = []
    returned_tag = draft["tag_name"]
    def pretend(resource, data=None):
        if resource=="releases/"+str(draft["id"]) and data==dict(tag_name=draft["tag_name"],target_commitish=oid,
                                                                 draft=False,prerelease=False,make_latest="true"):
            events.append("publish")
            return dict(draft,draft=False,tag_name=returned_tag,html_url="test")
        if resource=="commits/"+tag():
            return {"sha":oid}
        if resource=="releases/latest":
            return {"id":draft["id"]}
        raise AssertionError(resource)
    def copy(command):
        target=Path(command[-2])
        url=github.FEED if target.suffix==".xml" else github.LINK+"download/"+tag()+"/"+target.name
        require(command[0]=="curl" and command[-1]==url, "Unexpected public download")
        shutil.copyfile(folder/target.name,target)
        events.append(target.name)
        return subprocess.CompletedProcess(command,0)
    with patch.object(github,"source",return_value=oid), patch.object(github,"draft",return_value=draft), \
         patch.object(github,"api",side_effect=pretend), patch.object(github,"check_history"), \
         patch("subprocess.run",side_effect=copy), patch("subprocess.check_output",side_effect=AssertionError):
        for key in list(env)+["seal"]:
            with patch.dict(os.environ,{**env,key:"wrong"}):
                try:
                    github.publish("bad" if key=="seal" else seal)
                except SystemExit:
                    pass
                else:
                    raise SystemExit("Accepted invalid workflow input: "+key)
                require(not events,"Publishing started with incorrect "+key)
        returned_tag = "untagged-test"
        with patch.dict(os.environ,env):
            rejected("substituted GitHub tag", lambda:github.publish(seal),
                     "Published release identity changed. Check GitHub before announcing.")
        require(events==["publish"], "Unrecognized release went to public checks")
        events.clear()
        returned_tag = draft["tag_name"]
        with patch.dict(os.environ,env), contextlib.redirect_stdout(io.StringIO()):
            github.publish(seal)
        require(events==["publish",*ASSETS],"Incomplete publication verification")
    print("Offline publish simulation rejected 7 invalid workflow states and checked 3 download URLs.")

def rejected(label, action, message):
    try:
        action()
    except SystemExit as e:
        require(str(e) == message, f"{label} failed for the wrong reason: {e}")
    else:
        raise SystemExit("Accepted " + label)
    print("Rejected", label)

def check(folder, oid):
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        exe = tmp/"signatures"
        invoke("xcrun", "swiftc", "-O", "release/signature.swift", "-o", exe)
        for file in ASSETS:
            shutil.copyfile(folder/file, tmp/file)
        xml = tmp/"appcast.xml"
        dmg = tmp/"Yap.dmg"
        checks = tmp/"SHA256SUMS"
        original = xml.read_bytes()
        previous = "1"*40 if oid != "1"*40 else "2"*40
        def inspect():
            feed.verify(tmp, oid, exe)
        def refresh():
            checks.write_text(feed.checksums(tmp))
        inspect()
        checks.write_text("")
        rejected("bad checksums", inspect, "Release checksum mismatch")
        refresh()
        rejected("another commit", lambda: feed.verify(tmp, previous, exe), "Appcast metadata mismatch")
        for name, data, message in (
            ("trailing data", original+b"x", "Unsigned or incompletely signed feed"),
            ("unsigned XML", original[:feed.FOOTER.search(original).start()], "Unsigned or incompletely signed feed"),
            ("changed URL", original.replace(b"/Yap.dmg", b"/Zap.dmg"), "Appcast metadata mismatch"),
            ("wrong bundle", original.replace(b"com.iamnbutler.yap", b"com.iamnbutler.zap"), "Appcast metadata mismatch")):
            xml.write_bytes(data)
            refresh()
            rejected(name, inspect, message)
        xml.write_bytes(original)
        match = feed.FOOTER.search(original)
        sig = feed.XML.fromstring(original).find("./channel/item/enclosure").get(feed.S+"edSignature")
        args = [exe, feed.metadata()["SUPublicEDKey"], xml, match[2].decode(), match[1].decode(), dmg, sig]
        for label, file, index, error in (
            ("altered feed", xml, original.index(b"IMPORTANT"), b"Invalid feed signature"),
            ("altered archive", dmg, dmg.stat().st_size//2, b"Invalid disk image signature")):
            data = bytearray(file.read_bytes())
            data[index] ^= 1
            file.write_bytes(data)
            refresh()
            proc = subprocess.run(args, capture_output=True)
            require(proc.returncode == 1 and proc.stderr.strip() == error, "Missing signature failure: "+label)
            try:
                inspect()
            except subprocess.CalledProcessError as e:
                require(e.returncode == 1 and e.cmd[0] == exe, "Wrong signature failure")
            else:
                raise SystemExit("Accepted "+label)
            shutil.copyfile(folder/file.name, file)
            refresh()
            print("Rejected", label, "with recalculated checksums")
        inspect()
        for version, build in (("v0.2.1", 8), ("v0.2.0", 9), ("v0.3.0", 7)):
            rejected("non-increasing release", lambda: github.newer(version,build,"v0.2.0",8),
                     "Both the release version and Sparkle build number must increase")
        github.newer("v0.10.0", 9, "v0.2.0", 8)
        assets = [dict(name=name, id=i, state="uploaded", size=(folder/name).stat().st_size,
                       digest="sha256:"+sha(folder/name)) for i, name in enumerate(ASSETS)]
        draft = dict(id=17,draft=True,prerelease=False,name=github.title(),body=feed.notes(),assets=assets,
                     tag_name=tag(),target_commitish=oid)
        seal = github.fingerprint(draft,oid)
        promotion(folder,oid,draft,seal)
        rejected("retargeted draft", lambda:github.fingerprint(draft,previous), "Unexpected draft metadata")
        for attr, value in (("id",999),("size",1),("digest","sha256:"+"0"*64),("state","new")):
            changed = [dict(assets[0], **{attr:value})]+assets[1:]
            require(github.fingerprint(dict(draft,assets=changed),oid) != seal, "Undetected draft change: "+attr)
        rejected("extra draft asset", lambda:github.fingerprint(dict(draft,assets=assets+[assets[0]]),oid),
                 "Unexpected draft assets")
        print("Draft identity, order, asset changes and version checks passed.")

if __name__ == "__main__":
    check(Path(sys.argv[1]),sys.argv[2] if len(sys.argv)>2 else capture("git","rev-parse","HEAD"))
