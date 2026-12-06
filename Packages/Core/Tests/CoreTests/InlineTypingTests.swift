import Foundation
import XCTest
@testable import Core

final class InlineTypingTests: XCTestCase {
    // MARK: - InlineTypingBuffer & timeline

    func testBufferAppendsAndBuildsTimeline() {
        var buffer = InlineTypingBuffer()
        buffer.append("Y", atByte: 32000, speechSinceLast: false)
        buffer.append("a", atByte: 33000, speechSinceLast: false)
        buffer.append("p", atByte: 34001, speechSinceLast: false)

        XCTAssertEqual(buffer.runs, [TypedRun(text: "Yap", startByte: 32000, endByte: 34000)])
        XCTAssertEqual(
            buffer.timeline(totalBytes: 64000),
            [
                .spoken(0..<32000),
                .typed("Yap"),
                .spoken(34000..<64000),
            ])
    }

    func testBufferSplitsIntoSeparateRunsWhenSpeechOccursBetweenThem() {
        var buffer = InlineTypingBuffer()
        buffer.append("foo", atByte: 10000, speechSinceLast: false)
        buffer.append("bar", atByte: 40000, speechSinceLast: true)

        XCTAssertEqual(
            buffer.timeline(totalBytes: 70000),
            [
                .spoken(0..<10000),
                .typed("foo"),
                .spoken(10000..<40000),
                .typed("bar"),
                .spoken(40000..<70000),
            ])
    }

    func testBackspaceEditsAndRemovesEmptyRun() {
        var buffer = InlineTypingBuffer()
        buffer.append("git staus", atByte: 10000, speechSinceLast: false)
        XCTAssertTrue(buffer.backspace(atByte: 11000, speechSinceLast: false))
        XCTAssertTrue(buffer.backspace(atByte: 11500, speechSinceLast: false))
        buffer.append("tus", atByte: 12000, speechSinceLast: false)
        XCTAssertEqual(buffer.runs.first?.text, "git status")

        // Option+Backspace deletes last word.
        XCTAssertTrue(buffer.backspace(word: true, atByte: 13000, speechSinceLast: false))
        XCTAssertEqual(buffer.runs.first?.text, "git ")
        XCTAssertTrue(buffer.backspace(word: true, atByte: 14000, speechSinceLast: false))
        XCTAssertTrue(buffer.isEmpty)
        XCTAssertEqual(buffer.timeline(totalBytes: 20000), [.spoken(0..<20000)])
    }

    func testBackspaceDoesNotReachBackAcrossSpeech() {
        var buffer = InlineTypingBuffer()
        buffer.append("foo", atByte: 10000, speechSinceLast: false)
        XCTAssertFalse(buffer.backspace(atByte: 30000, speechSinceLast: true))
        XCTAssertEqual(buffer.runs.first?.text, "foo")
    }

    // MARK: - SpeechDetector

    func testSpeechDetectorDistinguishesSpeechFromSilenceAndKeyClicks() {
        let rate = 16000.0
        // Silence (1s)
        let silence = Data(count: Int(rate) * 2)
        XCTAssertFalse(SpeechDetector.containsSpeech(in: silence, sampleRate: rate))

        // Brief clip (< 0.3s) even if loud
        let shortLoud = makePCM(seconds: 0.2, sampleRate: rate) { _ in 4000 }
        XCTAssertFalse(SpeechDetector.containsSpeech(in: shortLoud, sampleRate: rate))

        // Repeated loud key clicks (15ms bursts every 220ms over 1s)
        let clicks = makePCM(seconds: 1.0, sampleRate: rate) { sample in
            let pos = sample % Int(rate * 0.22)
            return pos < Int(rate * 0.015) ? 6000 : 0
        }
        XCTAssertFalse(SpeechDetector.containsSpeech(in: clicks, sampleRate: rate))

        // Sustained speech syllable (250ms tone inside 0.6s slice)
        let speech = makePCM(seconds: 0.6, sampleRate: rate) { sample in
            let t = Double(sample) / rate
            guard t >= 0.15 && t < 0.40 else { return 0 }
            return Int16(2000 * sin(2 * .pi * 220 * t))
        }
        XCTAssertTrue(SpeechDetector.containsSpeech(in: speech, sampleRate: rate))
    }

    // MARK: - SegmentAssembler

    func testSegmentAssemblerSpacing() {
        XCTAssertEqual(
            SegmentAssembler.join([
                .spoken("Please open"),
                .typed("App/Yap.swift"),
                .spoken("and check it"),
            ]),
            "Please open App/Yap.swift and check it")

        // Dotfiles and flags keep a leading space rather than fusing to the word before.
        XCTAssertEqual(
            SegmentAssembler.join([.spoken("Read"), .typed(".gitignore"), .spoken("and run"), .typed("--ff-only")]),
            "Read .gitignore and run --ff-only")

        // Closing punctuation after typed text has no extra space.
        XCTAssertEqual(
            SegmentAssembler.join([.spoken("Look at"), .typed("Yap.swift"), .spoken(", please.")]),
            "Look at Yap.swift, please.")

        // Pure typed closing punctuation attaches cleanly.
        XCTAssertEqual(
            SegmentAssembler.join([.spoken("Hello"), .typed(","), .spoken("world")]),
            "Hello, world")

        // Opening delimiter suppresses trailing space.
        XCTAssertEqual(
            SegmentAssembler.join([.spoken("In ("), .typed("Core"), .spoken(")")]),
            "In (Core)")

        // Internal spaces in typed text are preserved; boundary spaces don't double.
        XCTAssertEqual(
            SegmentAssembler.join([.spoken("run "), .typed("git pull --ff-only "), .spoken(" now")]),
            "run git pull --ff-only now")

        // Typed-only works with no surrounding speech.
        XCTAssertEqual(SegmentAssembler.join([.typed("PCMRecorder")]), "PCMRecorder")
    }

    // MARK: - ProtectedText & Refiner protection

    func testProtectedTextRestoresVerbatimAndAppliesDictionaryOnlyToSpoken() {
        let protected = ProtectedText(segments: [
            .spoken("open"),
            .typed("auto blog"),
            .spoken("in auto blog"),
        ])
        XCTAssertEqual(protected.text, "open [[TYPED_0]] in auto blog")

        let dictionary = DictationDictionary(terms: [], fixes: [("auto blog", "autoblog")])
        let restored = protected.restore(
            into: "Open [[TYPED_0]], in auto blog.",
            transformSpoken: { dictionary.apply(to: $0) })
        // Typed "auto blog" stays untouched; spoken "auto blog" gets fixed to "autoblog".
        XCTAssertEqual(restored, "Open auto blog, in autoblog.")
    }

    func testProtectedTextRejectsAlteredMissingOrReorderedPlaceholders() {
        let protected = ProtectedText(segments: [
            .spoken("compare"), .typed("foo"), .spoken("with"), .typed("bar"),
        ])
        XCTAssertNil(protected.restore(into: "Compare [[TYPED_0]] with baz."))
        XCTAssertNil(protected.restore(into: "Compare [[TYPED_1]] with [[TYPED_0]]."))
        XCTAssertNil(protected.restore(into: "Compare [[TYPED_0]] [[TYPED_0]] with [[TYPED_1]]."))
    }

    func testProtectedTextAvoidsCollisionWithSpokenAndTypedContent() {
        let protected = ProtectedText(segments: [
            .spoken("literally [[TYPED_0]] then"),
            .typed("[[TYPED_1]]"),
            .spoken("and"),
            .typed("real"),
        ])
        XCTAssertFalse(protected.placeholders[0] == "[[TYPED_0]]")
        XCTAssertEqual(
            protected.restore(into: protected.text),
            "literally [[TYPED_0]] then [[TYPED_1]] and real")
    }

    func testRefinerProtectsTypedTextWhenCleanupIsOffOrTypedOnly() async {
        let dictionary = DictationDictionary(terms: [], fixes: [("foo", "bar")])
        let typedOnly = await Refiner.refine([.typed("foo")], dictionary: dictionary, with: .appleIntelligence)
        XCTAssertEqual(typedOnly, "foo")

        let mixed = await Refiner.refine(
            [.spoken("foo and"), .typed("foo")],
            dictionary: dictionary,
            with: .off)
        XCTAssertEqual(mixed, "bar and foo")
    }

    // MARK: - InlineKeyPolicy

    func testHoldModeTreatsQuickCmdLettersAndCmdTabAsShortcuts() {
        let rcmd = Hotkey.rightCommand
        let rcmdFlags = InlineKeyPolicy.commandMask | InlineKeyPolicy.rightCommandMask

        // Quick Right-Cmd+C (120ms, no speech) -> shortcut, chord cancels.
        let quickC = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: 8, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 0.12, hasSpeech: false,
                hasActiveTypedRun: false, hasAnyTypedText: false))
        XCTAssertEqual(quickC, .passThrough(chord: true))

        // Right-Cmd+Tab even after 2s of speech -> always shortcut!
        let cmdTab = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: 48, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 2.0, hasSpeech: true,
                hasActiveTypedRun: true, hasAnyTypedText: true))
        XCTAssertEqual(cmdTab, .passThrough(chord: true))

        // Right-Cmd+Space before typing -> Spotlight shortcut!
        let cmdSpace = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: InlineKeyPolicy.spaceKeyCode, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 1.5, hasSpeech: true,
                hasActiveTypedRun: false, hasAnyTypedText: false))
        XCTAssertEqual(cmdSpace, .passThrough(chord: true))

        // Space while actively typing -> captured!
        let midRunSpace = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: InlineKeyPolicy.spaceKeyCode, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 1.5, hasSpeech: true,
                hasActiveTypedRun: true, hasAnyTypedText: true))
        XCTAssertEqual(midRunSpace, .type)

        // Left-Cmd+C while holding Right-Cmd -> real shortcut!
        let bothCmd = rcmdFlags | InlineKeyPolicy.leftCommandMask
        let leftCmdC = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: 8, flags: bothCmd, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 2.0, hasSpeech: true,
                hasActiveTypedRun: true, hasAnyTypedText: true))
        XCTAssertEqual(leftCmdC, .passThrough(chord: true))
    }

    func testHoldModeCapturesTypingAfterSpeechOrDeliberateHold() {
        let rcmd = Hotkey.rightCommand
        let rcmdFlags = InlineKeyPolicy.commandMask | InlineKeyPolicy.rightCommandMask

        // After speech past quick-shortcut window -> capture.
        let afterSpeech = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: 8, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 0.45, hasSpeech: true,
                hasActiveTypedRun: false, hasAnyTypedText: false))
        XCTAssertEqual(afterSpeech, .type)

        // Deliberate hold (>= 0.60s) even before speaking -> capture.
        let deliberateHold = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: 8, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 0.65, hasSpeech: false,
                hasActiveTypedRun: false, hasAnyTypedText: false))
        XCTAssertEqual(deliberateHold, .type)

        // Backspace during an active typed run edits it; Option+Backspace edits word.
        let bs = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: InlineKeyPolicy.backspaceKeyCode, flags: rcmdFlags, isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 1.0, hasSpeech: true,
                hasActiveTypedRun: true, hasAnyTypedText: true))
        XCTAssertEqual(bs, .backspace(word: false))

        let optBs = InlineKeyPolicy.decide(
            hotkey: rcmd, keyCode: InlineKeyPolicy.backspaceKeyCode,
            flags: rcmdFlags | InlineKeyPolicy.optionMask | InlineKeyPolicy.leftOptionMask,
            isHotkeyDown: true,
            context: InlineKeyContext(
                isLatched: false, heldSeconds: 1.0, hasSpeech: true,
                hasActiveTypedRun: true, hasAnyTypedText: true))
        XCTAssertEqual(optBs, .backspace(word: true))
    }

    func testLatchedModeCapturesPlainTypingAndPassesThroughShortcuts() {
        let rcmd = Hotkey.rightCommand
        let ctx = InlineKeyContext(
            isLatched: true, heldSeconds: 0.05, hasSpeech: false,
            hasActiveTypedRun: false, hasAnyTypedText: false)

        // Plain typing works immediately at t=0.
        XCTAssertEqual(
            InlineKeyPolicy.decide(hotkey: rcmd, keyCode: 0, flags: 0, isHotkeyDown: false, context: ctx),
            .type)

        // Left-Cmd+C passes through without chord.
        let lcmdFlags = InlineKeyPolicy.commandMask | InlineKeyPolicy.leftCommandMask
        XCTAssertEqual(
            InlineKeyPolicy.decide(hotkey: rcmd, keyCode: 8, flags: lcmdFlags, isHotkeyDown: false, context: ctx),
            .passThrough(chord: false))

        // Mid-latch Right-Cmd+C passes through with chord: true (so releasing hotkey keeps latch!).
        let rcmdFlags = InlineKeyPolicy.commandMask | InlineKeyPolicy.rightCommandMask
        XCTAssertEqual(
            InlineKeyPolicy.decide(hotkey: rcmd, keyCode: 8, flags: rcmdFlags, isHotkeyDown: true, context: ctx),
            .passThrough(chord: true))
    }

    func testCarbonModifiersStripOnlyTheDictationHotkeySide() {
        let rcmd = Hotkey.rightCommand
        let rcmdShift =
            InlineKeyPolicy.commandMask | InlineKeyPolicy.rightCommandMask
            | InlineKeyPolicy.shiftMask | InlineKeyPolicy.leftShiftMask
        XCTAssertEqual(
            InlineKeyPolicy.carbonModifiers(flags: rcmdShift, hotkey: rcmd, stripHotkey: true),
            0x02)  // Shift preserved, Command stripped

        let rOpt = Hotkey("rightOption")!
        let rOptOnly = InlineKeyPolicy.optionMask | InlineKeyPolicy.rightOptionMask
        XCTAssertEqual(
            InlineKeyPolicy.carbonModifiers(flags: rOptOnly, hotkey: rOpt, stripHotkey: true),
            0x00)  // Right Option stripped

        let bothOpt = rOptOnly | InlineKeyPolicy.leftOptionMask
        XCTAssertEqual(
            InlineKeyPolicy.carbonModifiers(flags: bothOpt, hotkey: rOpt, stripHotkey: true),
            0x08)  // Left Option still active!
    }

    // MARK: - Helpers

    private func makePCM(seconds: Double, sampleRate: Double, sampleAt: (Int) -> Int16) -> Data {
        let count = Int(seconds * sampleRate)
        var samples = [Int16](repeating: 0, count: count)
        for i in 0..<count { samples[i] = sampleAt(i) }
        return samples.withUnsafeBytes { Data($0) }
    }
}
