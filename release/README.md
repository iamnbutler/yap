# Release Yap

One signed **Yap.dmg** serves Finder installs and Sparkle updates. The update feed is a GitHub Release asset at [the latest stable release URL](https://github.com/iamnbutler/yap/releases/latest/download/appcast.xml). The site uses the same release for downloads. Both URLs become available on first publication. A draft cannot change the public update channel.

## Prepare the signing Mac

Use an Apple silicon Mac with macOS 26 or later, Xcode and the Metal Toolchain, English Apple Speech assets and the Samantha voice, Python 3, CBMC 6.11.0 and the GitHub CLI. Use a terminal signed in to the publishing account. The Apple and Sparkle signing keys stay in the login Keychain. The GitHub workflow uses the repository token to check the draft and, only on request, publish it.

- Use a Developer ID Application identity for the team in `product.py`. If more than one matches, set `DEVELOPER_ID_SHA1` to the selected identity’s public fingerprint.
- Use an existing [Apple notarytool](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution) Keychain profile. Set `NOTARY_PROFILE` or save just the profile name once per checkout. Use `git config --local yap.notaryProfile PROFILE_NAME`.
- The [Sparkle](https://sparkle-project.org/documentation/) Ed25519 key must match `SUPublicEDKey` in `updates.plist`. Check the public half with the commands below. Keep the original signing account available. Generating a new key will not sign an upgrade for existing installations.
- Place CBMC on the executable search path, set `CBMC` to its path or put it at `build/checker`. The [DMG builder](dmg/README.md) pins its two temporary Python dependencies. Set `SPARKLE_ARCHIVE` to an existing pinned tarball to skip downloading Sparkle.

```sh
make sparkle
build/shipping/sparkle/bin/generate_keys --account com.iamnbutler.yap -p
```

## Build a candidate

Increase both `CFBundleShortVersionString` and `CFBundleVersion` in `assets/Info.plist`. Update `release/notes.md`, commit the changes and use a clean checkout. This is a Mac app release for Apple silicon and macOS 26 or later.

```sh
make release
make verify-release
```

The first command builds the exact committed source under `build/releases/<commit>/tree` and runs the host, recovery, replay, rendering, updater, delivery, PCM, diagnostics and CBMC checks. It signs every nested component and the app with the hardened runtime and secure timestamps. The app and disk image have separate notarization submissions and stapled tickets. Each successful step is recorded locally. Rerun the same command to resume after a timeout. Submission receipts and the upload ZIP stay in the build directory.

The result in `dist/vX.Y.Z/` contains exactly three files.

| File | Use |
| --- | --- |
| Yap.dmg | Stapled, signed disk image containing the signed app and a shortcut to Applications |
| appcast.xml | Signed Sparkle feed bound to the bundle ID, build number, source commit and final DMG bytes |
| SHA256SUMS | Checksums for both files |

The independent check uses the pinned Ed25519 public key, validates Apple tickets and signatures and mounts the image read-only. Negative controls change the feed and image and recompute their checksums. Only generated input is used for automated dictation tests. These checks cannot grant microphone or Accessibility permissions or certify what a third-party editor displays.

For an end-to-end rehearsal, run `make update-rehearsal` on the signing Mac in a fresh test account with no existing public Yap settings or cache. It uses disposable copies in the build directory and two local servers to simulate GitHub’s download redirects. It checks discovery and the current version against the exact signed feed. For installation it re-signs a local copy of the feed with a loopback download URL. Sparkle must reject a damaged disk image and a wrong enclosure signature while leaving the previous app intact. The original stapled image must then install on quit without relaunching. The test compares every installed file and symbolic link with the signed build.

## Stage and publish

Run these commands from the exact GitHub main commit. The draft target creates an unpublished release and compares its uploaded assets to the local originals.

```sh
make draft
gh workflow run release.yml --repo iamnbutler/yap --ref main -f publish=false
```

Use `make draft-check` to check an existing draft locally. The [Release Yap workflow](https://github.com/iamnbutler/yap/actions/workflows/release.yml) defaults to verification only. The macOS runner retrieves the draft directly from GitHub, checks the signed feed and archive, validates the mounted app and records the exact draft and asset identities.

GitHub [only lists drafts for callers with push access](https://docs.github.com/en/rest/releases/releases#list-releases). The verification job therefore needs `contents: write` on the built-in repository token even when publication is off. It runs only on manual dispatch on this repository’s main branch and reads release data. A separate job performs publication.

**Only when ready to publish**, run the workflow with publication enabled.

```sh
gh workflow run release.yml --repo iamnbutler/yap --ref main -f publish=true
```

The publish job checks that main, the draft and its assets still match the verified inputs. It promotes the release to latest, then checks the version tag, public downloads and the live feed. The orphan GitHub Pages site discovers stable releases automatically. Leave older release assets in place so prior download URLs continue to work.

If verification fails before publication, keep the public release unchanged. Fix the failure and rebuild from the correct commit. If a public download check fails after publication, inspect the published URLs and the workflow log before announcing availability. Ship fixes with both version numbers increased. Sparkle will not downgrade existing installations.
