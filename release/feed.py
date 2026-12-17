import re
import xml.etree.ElementTree as XML
from pathlib import Path

from product import BUNDLE, LINK, SPARKLE, capture, invoke, metadata, require, sha, tag, verify_key

NS = "http://www.andymatuschak.org/xml-namespaces/sparkle"
XML.register_namespace("sparkle", NS)
S = "{" + NS + "}"
SIGNER = SPARKLE/"bin/sign_update"
FOOTER = re.compile(rb"<!-- sparkle-signatures:\nedSignature: ([A-Za-z0-9+/]{86}==)\nlength: ([1-9][0-9]*)\n-->\n?\Z")

def notes():
    return Path("release/notes.md").read_text(encoding="utf-8").strip()

def feed(commit, signature, length):
    require(re.fullmatch("[0-9a-f]{40}", commit), "Expected a commit ID")
    settings = metadata()
    version = settings["CFBundleShortVersionString"]
    root = XML.Element("rss", version="2.0")
    channel = XML.SubElement(root, "channel")
    XML.SubElement(channel, "title").text = "Yap"
    XML.SubElement(channel, S+"bundleIdentifier").text = BUNDLE
    item = XML.SubElement(channel, "item")
    XML.SubElement(item, "title").text = "Yap " + version
    XML.SubElement(item, "guid", isPermaLink="false").text = "git:" + commit
    XML.SubElement(item, S+"version").text = settings["CFBundleVersion"]
    XML.SubElement(item, S+"shortVersionString").text = version
    XML.SubElement(item, S+"minimumSystemVersion").text = settings["LSMinimumSystemVersion"]
    XML.SubElement(item, S+"hardwareRequirements").text = "arm64"
    XML.SubElement(item, "description", {S+"format": "markdown"}).text = notes()
    XML.SubElement(item, "enclosure", {
        "url": LINK+"download/"+tag()+"/Yap.dmg", "length": str(length),
        "type": "application/octet-stream", S+"edSignature": signature})
    return root

def checksums(folder):
    return "".join(sha(folder/name)+"  "+name+"\n" for name in ("Yap.dmg", "appcast.xml"))

def sign_xml(xml, data):
    xml.write_bytes(XML.tostring(data, encoding="utf-8", xml_declaration=True))
    invoke(SIGNER, "--account", BUNDLE, xml)
    invoke(SIGNER, "--account", BUNDLE, "--verify", xml)

def sign(folder, commit):
    verify_key()
    dmg = folder/"Yap.dmg"
    xml = folder/"appcast.xml"
    signature = capture(SIGNER, "--account", BUNDLE, "-p", dmg)
    invoke(SIGNER, "--account", BUNDLE, "--verify", dmg, signature)
    sign_xml(xml, feed(commit, signature, dmg.stat().st_size))
    (folder/"SHA256SUMS").write_text(checksums(folder))
    verify(folder, commit)

def normalized(element):
    return (element.tag, element.attrib, (element.text or "").strip(), (element.tail or "").strip(),
            [normalized(child) for child in element])

def verify(folder, commit, verifier=None):
    dmg, xml, sums = (folder/s for s in ("Yap.dmg", "appcast.xml", "SHA256SUMS"))
    for file in (dmg, xml, sums):
        require(file.is_file() and not file.is_symlink(), "Missing release file")
    require(0 < xml.stat().st_size < 100000 and 0 < dmg.stat().st_size < 256*1024*1024, "Unexpected release size")
    require(sums.read_bytes() == checksums(folder).encode(), "Release checksum mismatch")
    content = xml.read_bytes()
    found = FOOTER.search(content)
    require(found and found.start() == int(found[2]) and content.count(b"<!-- sparkle-signatures:") == 1,
            "Unsigned or incompletely signed feed")
    require(b"<!DOCTYPE" not in content and b"<!ENTITY" not in content, "Unexpected XML declaration")
    root = XML.fromstring(content)
    enclosure = root.find("./channel/item/enclosure")
    require(enclosure is not None, "Missing update enclosure")
    sig = enclosure.get(S+"edSignature", "")
    require(re.fullmatch("[A-Za-z0-9+/]{86}==", sig), "Invalid enclosure signature")
    require(normalized(root) == normalized(feed(commit, sig, dmg.stat().st_size)), "Appcast metadata mismatch")
    command = [verifier] if verifier else ["xcrun", "swift", "release/signature.swift"]
    invoke(*command, metadata()["SUPublicEDKey"], xml, found[2].decode(), found[1].decode(), dmg, sig)
