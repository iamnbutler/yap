# Yap C++

Speak into the app you’re already using. Pause to type a filename, select a word to fix it, then keep talking. The tape deck shows the sentence as it takes shape.

<img src="assets/preview.png" width="630" alt="Yap recording a spoken sentence around a typed source path. A blue waveform runs between two reels above the transcript.">

## Get started

You need a Mac with macOS 26 or later, Xcode with its Metal Toolchain, and an on-device language supported by Apple Speech. This build has been tested on Apple silicon. Run the following in the project directory.

```sh
make run
```

This builds, signs, installs and opens **/Applications/Yap C++.app**. Quit an earlier copy before updating. If Xcode cannot find the Metal compiler, run `xcodebuild -downloadComponent MetalToolchain`. The build uses an Apple Development identity if available. Use `make run ID=-` to sign locally.

1. Open the tape deck in the menu bar. Choose **Prepare Apple Speech Model** if the speech asset is missing.
2. Choose **Allow Accessibility** or **Allow Device Control and Data Access** in that menu and enable Yap in **System Settings → Privacy & Security**. To work without direct insertion, use **Start Dictation** and **Copy Last Transcript** from the menu.
3. Click into an editable field. Tap **Option**, allow microphone access on the first attempt, then tap again to begin.

| Gesture | What happens |
| --- | --- |
| Tap Option | Start dictating. Tap again to finish. |
| Hold Option for at least 300 ms | Dictate a short message. Release to insert it. |
| Type or drag across text | Edit the live draft, then continue speaking. |
| Return in the deck | Finish and insert at the destination caret. |
| Escape in the deck | Cancel the take. |

If a short, unedited recording sounds like steady background noise, Yap can hold the result and leave the field alone. A very quiet reply can look like noise. Choose **Copy Last Transcript** in the menu to recover it. This check uses changes in sound level on your Mac and skips typed or edited takes and Voice Check.

When you finish, Yap checks the active window and field. It replaces the selection when possible. It never presses Return in the destination. If a field cannot confirm an insertion, check the field before using **Copy Last Transcript**. Yap won’t retry an uncertain write automatically.

## Recognition

Apple Speech runs locally. For the optional English recognizer, run the following and relaunch Yap.

```sh
make parakeet
make parakeet-check
```

The first command downloads approximately 609 MB of [Parakeet Unified English Core ML files](https://huggingface.co/FluidInference/parakeet-unified-en-0.6b-coreml) at a pinned revision, or reuses a verified FluidAudio installation. The second checks all 13 files offline. See [NVIDIA’s original model](https://huggingface.co/nvidia/parakeet-unified-en-0.6b) and the linked conversion for their terms. Model weights are separate from the app.

**Dictionary** keeps custom spellings and aliases on this Mac. Add one per line, such as `pine desk => PineDesk`. Imported terms can be reviewed before you save. **Voice Check** lets you read 50 short prompts at your own pace. It scores each stage of recognition without inserting the results into another app. Choose **View Scores → Compare** to see which local model made fewer word errors on the same recordings. Apple’s fast recognizer can finish up to two seconds after the take. Ordinary dictation never waits for that comparison.

With **Live OpenAI Corrections** on, **Compare** also counts word errors in completed OpenAI replies and in Yap’s result for the same readings. These totals may cover fewer readings than the local comparison. After Yap finishes, Voice Check can listen for the reply to a single, already submitted segment for up to two seconds from stop. It sends no extra audio for scoring. A late reply changes only the numbers. Starting another take, closing Voice Check or turning off live corrections ends the comparison.

When a spelling has an everyday meaning, Yap checks nearby words. For example, adding README to **Dictionary** lets you say “Can you read me the README for this project?” A pair you enter explicitly, such as “read me => README”, can override that preference. Quotes and typed text stay protected.

In an unedited take, Yap can restore missing spaces between two known products. For example, it can turn “Yapin Hive” into “Yap in Hive” if the live draft already says “Yap in” and the earlier words agree. It never waits for that draft.

**First word misses** groups new readings by when the first strong sound began. **First 40 ms** means the recording starts with little quiet time. **Later** means the first sustained sound started at least 40 ms in. **Unclear** covers short takes and low contrast. Background sounds can count, so this check alone cannot establish that the mic missed any words. Only the category is saved for this comparison. Older readings still count toward word errors.

If Parakeet returns an uncertain C and the local recognizers have evidence of plus signs, Yap can check Apple’s final transcript until 96 ms after you stop speaking. It restores C++ only with both signs and matching nearby words. This check is limited to one unedited speech segment. It uses no network. The “Yap ready” time includes this check.

Yap keeps repetitions, filler words and spacing inside quoted speech when the recognizer supplies quote marks or backticks. You can type an exact phrase or replace selected words during a recording. Selecting a full word can also replace the rest of that word when the recognizer finishes it. Selecting just a few letters leaves the others open to correction. If the recognizer rewrites a whole sentence, check the result before sending it.

**Last Take Timings** separates Option down, the microphone request, the [system timestamp on the first audio buffer](https://developer.apple.com/documentation/avfaudio/avaudiosinknodereceiverblock), and when Yap reads that buffer. Voice Check reports both delays from Option down with sample counts. Unavailable measurements are omitted from medians. The first [Metal timestamp](https://developer.apple.com/documentation/metal/mtldrawable/presentedtime) is the earliest nonzero presentation time reported to Yap. The opening frame can already be in the window when Metal first supplies a time for a later frame. The handoff time measures when Yap sends text. Only the destination can observe when that text appears.

## Privacy

- Yap keeps the last transcript in memory until another replaces it or the app quits. It saves dictionary entries and numeric Voice Check results (word errors, timing, duration, level and recognition source) under `~/Library/Application Support/Yap C++/`. It does not log audio or transcripts.
- A bare Option press can start a short local buffer after 65 ms. A shortcut or click cancels that buffer. Recognition and optional streaming begin after the recording gesture is confirmed.
- **Live OpenAI Corrections** is optional. Enabling it streams new speech and a fixed set of technical spellings to [OpenAI Realtime transcription](https://developers.openai.com/api/docs/guides/realtime-transcription/). Typed edits, personal dictionary entries, surrounding text and previous takes stay local. Spoken words are part of the audio. Leave this off for local-only dictation.
- The optional connection can use an existing `OPENAI_API_KEY` item in the login keychain for the current account, or an environment value when launched with `YAP_OPENAI=1`. Yap saves only the preference and finishes without waiting for the network.

## Verify

The offline checks use Python 3 and CBMC. The native speech suite also needs ffmpeg, the English voice assets, and the optional model. Tests can briefly show the editor.

```sh
make check           # sanitized C++ tests and offline installer checks
make verify          # CBMC on the decision functions, including fault controls
make test            # both checks, simulated delivery, editor, speech replay and renders
make visible         # self-only window captures, draw IDs, dismissal and seven faults
make native-check    # local Parakeet replays with the optional model installed
YAP_NATIVE_TEST=1 YAP_LONG_PACING=1 make pacing  # 60 seconds of generated speech and animation
```

The checks run with CBMC 6.11.0. Set `CBMC=/path/to/cbmc` on the make command if needed. The proofs cover the C++ decisions about recording, corrections and delivery. Speech and app integration tests use generated voices. The separate `make follow-check` uses a configured API key and sends two generated clips to the live service.
