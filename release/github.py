import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as XML
from pathlib import Path

import feed
import verify
from product import ASSETS, FEED, LINK, REPO, capture, invoke, metadata, require, sha, tag

def api(resource, data=None):
    command = ["gh", "api", "repos/"+REPO+"/"+resource]
    if data is None:
        return json.loads(capture(*command))
    return json.loads(subprocess.check_output([*command, "--method", "PATCH", "--input", "-"],
                                             input=json.dumps(data).encode()))

def source():
    oid = capture("git", "rev-parse", "HEAD")
    require(not capture("git", "status", "--porcelain", "--untracked-files=normal"), "Use a clean checkout")
    require(api("commits/main")["sha"] == oid, "Use the current GitHub main commit")
    return oid

def release_list():
    return json.loads(capture("gh", "api", "--paginate", "--slurp", "repos/"+REPO+"/releases?per_page=100"))

def newer(version, build, old_version, old_build):
    def parts(value):
        require(re.fullmatch(r"v\d+\.\d+\.\d+", value), "Expected a stable release tag")
        return tuple(int(n) for n in value[1:].split("."))
    require(parts(version) > parts(old_version) and int(build) > int(old_build),
            "Both the release version and Sparkle build number must increase")

def check_history():
    prior = [item for page in release_list() for item in page if not (item["draft"] or item["prerelease"])]
    if prior:
        latest = api("releases/latest")
        require(any(latest["id"] == old["id"] for old in prior), "Latest release changed")
        assets = [a for a in latest["assets"] if a["name"] == "appcast.xml"]
        require(len(assets) == 1, "Previous appcast missing")
        root = XML.fromstring(download(assets[0]))
        current = root.findtext("./channel/item/"+feed.S+"version")
        require(current and current.isdigit(), "Previous build missing")
        for item in prior:
            newer(tag(), metadata()["CFBundleVersion"], item["tag_name"], current)
    require(all(obj["ref"] != "refs/tags/"+tag() for obj in api("git/matching-refs/tags/"+tag())),
            "The tag already exists")

def draft():
    candidates = [item for page in release_list() for item in page if item["tag_name"] == tag()]
    require(len(candidates) == 1 and candidates[0]["draft"] and not candidates[0]["prerelease"],
            f"Expected a single stable draft for {tag()}")
    return candidates[0]

def download(asset):
    require(asset["state"] == "uploaded" and 0 < asset["size"] < 256*1024*1024, "Incomplete release asset")
    data = subprocess.check_output(["gh", "api", "repos/"+REPO+"/releases/assets/"+str(asset["id"]),
                                    "-H", "Accept: application/octet-stream"])
    require(len(data) == asset["size"] and asset.get("digest") == "sha256:"+hashlib.sha256(data).hexdigest(),
            "GitHub asset digest mismatch")
    return data

def title():
    return "Yap " + tag()[1:]

def fingerprint(item, oid):
    require(item["draft"] and not item["prerelease"] and item["target_commitish"] == oid and
            item["tag_name"] == tag() and item["name"] == title() and
            item["body"].replace("\r\n","\n").strip() == feed.notes(), "Unexpected draft metadata")
    require(sorted(a["name"] for a in item["assets"]) == sorted(ASSETS), "Unexpected draft assets")
    values = [(a["name"], a["id"], a["state"], a["size"], a["digest"]) for a in item["assets"]]
    return hashlib.sha256(json.dumps([item["id"], oid, sorted(values)]).encode()).hexdigest()

def check_draft(oid, expected=None):
    item = draft()
    seal = fingerprint(item, oid)
    with tempfile.TemporaryDirectory() as d:
        folder = Path(d)
        for asset in item["assets"]:
            file = folder/asset["name"]
            file.write_bytes(download(asset))
            if expected:
                require(sha(file) == sha(expected/file.name), "Remote release differs from local release")
        verify.verify(folder, oid)
        print("Verified", tag(), oid, sha(folder/"Yap.dmg"))
    require(fingerprint(draft(), oid) == seal, "Draft changed during verification")
    print("Draft verified at", item["html_url"])
    return seal

def create(folder):
    oid = source()
    verify.verify(folder, oid)
    check_history()
    require(not any(item["tag_name"] == tag() for page in release_list() for item in page),
            "A release for this tag already exists")
    invoke("gh", "release", "create", tag(), "--repo", REPO, "--draft", "--target", oid,
           "--title", title(), "--notes-file", "release/notes.md", *(folder/file for file in ASSETS))
    return check_draft(oid, folder)

def publish(seal):
    require(os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("GITHUB_REPOSITORY") == REPO
            and os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
            and os.environ.get("GITHUB_REF") == "refs/heads/main" and os.environ.get("PUBLISH") == "true",
            "Publish through the Release workflow on main")
    oid = source()
    require(oid == os.environ.get("GITHUB_SHA"), "Workflow checkout mismatch")
    check_history()
    item = draft()
    require(fingerprint(item, oid) == seal, "Draft changed after the macOS checks")
    require(all(asset["state"] == "uploaded" for asset in item["assets"]), "Assets not ready")
    public = api("releases/"+str(item["id"]), {"tag_name":tag(), "target_commitish":oid,
                 "draft":False, "prerelease":False, "make_latest":"true"})
    require(not public["draft"] and not public["prerelease"] and public["id"]==item["id"]
            and public["tag_name"]==tag(), "Published release identity changed. Check GitHub before announcing.")
    print("Published", public["html_url"])
    public_checks(oid, item)

def public_checks(oid, item):
    with tempfile.TemporaryDirectory() as d:
        for delay in (0, 5, 10, 20, 40, 60, 90):
            time.sleep(delay)
            try:
                require(api("commits/"+tag())["sha"] == oid, "Published tag points to a different commit")
                if api("releases/latest")["id"] != item["id"]:
                    continue
            except subprocess.CalledProcessError:
                continue
            for asset in item["assets"]:
                file = Path(d)/asset["name"]
                url = FEED if asset["name"] == "appcast.xml" else LINK+"download/"+tag()+"/"+asset["name"]
                result = subprocess.run(["curl", "-fsSL", "--max-time", "90", "--proto", "=https",
                                         "--proto-redir", "=https", "-o", file, url])
                if result.returncode or "sha256:"+sha(file) != asset["digest"]:
                    break
            else:
                print("Anonymous download and latest update feed match the verified assets.")
                return
    raise SystemExit("Published. Check the public links before announcing the release.")

if __name__ == "__main__":
    command = sys.argv[1]
    if command == "create":
        create(Path(sys.argv[2]))
    elif command == "check":
        oid = source()
        check_history()
        seal = check_draft(oid)
        if "GITHUB_OUTPUT" in os.environ:
            with open(os.environ["GITHUB_OUTPUT"], "a") as out:
                print("seal="+seal, file=out)
    elif command == "publish":
        publish(os.environ["VERIFIED_DRAFT"])
    else:
        raise SystemExit("Expected create, check, or publish")
