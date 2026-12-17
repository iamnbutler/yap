# Yap disk image

On macOS with Xcode or Command Line Tools, pass a signed app and a new output path in an existing writable directory.

```sh
release/dmg/build.sh build/Yap.app build/Yap.dmg
```

The disk image is unsigned UDZO. Sign, notarize and staple it separately. The build copies the signed app unchanged, draws the cassette from its Board.png and Cassette.png resources and system type, and writes Finder metadata without launching Finder. It verifies the compressed image and remounts it read-only to check the signature, contents, link, layout, background alias and both TIFF resolutions.

The build uses the Apple Python 3 installation. To supply the two pinned wheels offline, run the first command once with network access.

```sh
/usr/bin/python3 -m pip download --require-hashes --only-binary=:all: --no-deps -r release/dmg/requirements.txt -d build/wheels
PIP_NO_INDEX=1 PIP_FIND_LINKS="$PWD/build/wheels" release/dmg/build.sh build/Yap.app build/Yap.dmg
```

## Local proof

```sh
release/dmg/check.sh build/Yap.app build/dmg-proof
```

Choose a new directory. The check rejects a deliberately damaged copy and generates Yap.dmg plus a simulated Yap.png preview. For a live check, open that DMG in Finder, then eject it. Finder supplies the icon captions, alias badge and optional bars. In the 660 × 464 pt window the 104 pt icons should sit over the reels at (158, 177) and (502, 177) relative to the content origin. The labels should sit entirely on the cream paper. With path and status bars hidden, more of the lower casing is visible.
