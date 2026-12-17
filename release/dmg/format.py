import plistlib
import subprocess
import sys

def require_udzo(file):
    query = subprocess.run(["/usr/sbin/diskutil", "image", "info", "--plist", file], capture_output=True)
    if query.returncode == 0:
        kind = plistlib.loads(query.stdout).get("Image Format")
    else:
        data = subprocess.check_output(["/usr/bin/hdiutil","imageinfo","-plist",file])
        kind = plistlib.loads(data).get("Format")
    if kind != "UDZO":
        raise SystemExit("Expected a compressed read-only disk image")

if __name__ == "__main__":
    require_udzo(sys.argv[1])
