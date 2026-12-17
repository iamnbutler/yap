import json
import os
import subprocess
import time
import uuid

from product import APP, ROOT, invoke, require, sha, verify_app, verify_signature

def notarytool(action, *args):
    require(os.getenv("NOTARY_PROFILE"), "Set NOTARY_PROFILE to the name of your notarytool Keychain profile")
    result = subprocess.run(["xcrun", "notarytool", action, *args, "--keychain-profile", os.environ["NOTARY_PROFILE"],
                             "--output-format", "json"], capture_output=True)
    if result.returncode:
        raise SystemExit(f"Apple notarytool {action} exited {result.returncode}. Check the profile or resume the same submission.")
    return json.loads(result.stdout)

def submit(file, target):
    receipts = ROOT/"notary"
    receipts.mkdir(exist_ok=True, mode=0o700)
    digest = sha(file)
    receipt = receipts/(digest+".json")
    if receipt.exists():
        reply = json.loads(receipt.read_bytes())
    else:
        reply = notarytool("submit", file, "--no-wait")
        require(reply.get("id"), "No submission ID")
        receipt.write_text(json.dumps(reply))
    token = str(uuid.UUID(reply["id"]))
    print(f"Notarizing {target.name} using submission {token}", flush=True)
    reply = notarytool("wait", token, "--timeout", "30m")
    require(reply["id"] == token and reply["status"] == "Accepted", "Notarization did not pass for " + target.name)
    log = notarytool("log", token)
    require(log["sha256"].lower() == digest and log["status"] == "Accepted" and not log.get("issues"),
            "Notarization log reported issues or a different artifact")
    require(sha(file) == digest, "File changed while waiting for Apple")
    receipt.write_text(json.dumps(reply))
    for delay in (0, 5, 15, 30, 60):
        time.sleep(delay)
        if not subprocess.call(["xcrun", "stapler", "staple", target]):
            break
    else:
        raise SystemExit("Apple accepted the submission but its ticket could not yet be attached")
    invoke("xcrun", "stapler", "validate", target)

def notarize_app():
    verify_app(APP, stapled=False)
    archive = ROOT/"Yap.zip"
    if not archive.exists():
        temp = ROOT/"upload.zip"
        require(not temp.exists(), "Incomplete Apple upload archive")
        invoke("ditto", "-c", "-k", "--keepParent", "--sequesterRsrc", APP, temp)
        temp.rename(archive)
    submit(archive, APP)
    verify_app(APP)

def notarize_image(file):
    verify_signature(file, False)
    submit(file, file)
    verify_signature(file, False)
    invoke("spctl", "--assess", "--type", "open", "--context", "context:primary-signature", "--verbose=2", file)

if __name__ == "__main__":
    notarize_app()
