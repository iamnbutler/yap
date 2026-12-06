import Foundation

/// A contiguous run of text typed by hand during a recording, anchored to the
/// byte range in the PCM16 audio stream where it was typed.
public struct TypedRun: Equatable, Sendable {
    public var text: String
    /// Even-aligned byte offset in the PCM16 recording when this run began.
    public var startByte: Int
    /// Even-aligned byte offset in the PCM16 recording at the latest keystroke.
    public var endByte: Int

    public init(text: String, startByte: Int, endByte: Int) {
        self.text = text
        self.startByte = startByte & ~1
        self.endByte = max(self.startByte, endByte & ~1)
    }
}

/// An item in the recording timeline: either an audio byte range to transcribe
/// or text typed verbatim by the user.
public enum TimelineItem: Equatable, Sendable {
    case spoken(Range<Int>)
    case typed(String)
}

/// A resolved piece of the final or live transcript.
public enum ResolvedSegment: Equatable, Sendable {
    case spoken(String)
    case typed(String)
}

/// Tracks runs of inline typed text during a single recording and turns them
/// into an ordered audio/text timeline.
public struct InlineTypingBuffer: Equatable, Sendable {
    public private(set) var runs: [TypedRun] = []

    public init() {}

    public var isEmpty: Bool { runs.isEmpty }
    public var lastEndByte: Int? { runs.last?.endByte }

    /// Records typed text at `byte`. If speech was heard since the previous
    /// keystroke, starts a new run so the intervening speech stays between them.
    public mutating func append(_ text: String, atByte byte: Int, speechSinceLast: Bool) {
        guard !text.isEmpty else { return }
        let aligned = max(0, byte & ~1)
        if !runs.isEmpty, !speechSinceLast {
            runs[runs.count - 1].text.append(text)
            runs[runs.count - 1].endByte = max(runs[runs.count - 1].endByte, aligned)
        } else {
            runs.append(TypedRun(text: text, startByte: aligned, endByte: aligned))
        }
    }

    /// Deletes the last character (or word) of the active typed run.
    /// Returns false when there is no active run to edit (empty, or the user
    /// has already spoken since the last typed run).
    @discardableResult
    public mutating func backspace(
        word: Bool = false, atByte byte: Int, speechSinceLast: Bool
    ) -> Bool {
        guard !runs.isEmpty, !speechSinceLast else { return false }
        let aligned = max(0, byte & ~1)
        let index = runs.count - 1
        if word {
            runs[index].text = Self.dropLastWord(from: runs[index].text)
        } else {
            runs[index].text.removeLast()
        }
        runs[index].endByte = max(runs[index].endByte, aligned)
        if runs[index].text.isEmpty {
            runs.removeLast()
        }
        return true
    }

    public mutating func reset() {
        runs.removeAll()
    }

    /// Builds an ordered timeline of spoken audio slices and typed runs across
    /// `0..<totalBytes`. Audio recorded during a typed run (`startByte..<endByte`)
    /// is skipped so keyboard clicks aren't transcribed.
    public func timeline(totalBytes: Int) -> [TimelineItem] {
        let total = max(0, totalBytes & ~1)
        var items: [TimelineItem] = []
        var cursor = 0
        for run in runs where !run.text.isEmpty {
            let start = max(cursor, min(run.startByte, total))
            if start > cursor {
                items.append(.spoken(cursor..<start))
            }
            items.append(.typed(run.text))
            cursor = max(start, min(run.endByte, total))
        }
        if total > cursor {
            items.append(.spoken(cursor..<total))
        }
        return items
    }

    private static func dropLastWord(from text: String) -> String {
        var result = text
        while let last = result.last, last.isWhitespace {
            result.removeLast()
        }
        while let last = result.last, !last.isWhitespace {
            result.removeLast()
        }
        return result
    }
}

/// Distinguishes sustained speech from silence and brief key clicks in mono
/// PCM16 audio.
public enum SpeechDetector {
    /// Window size matching `Chunker.window`.
    static let windowSeconds = 0.02
    /// Shorter than this cannot reliably distinguish a spoken word from typing.
    public static let minimumDuration = 0.30
    /// RMS floor for a 20ms window to count as vocal energy (silencePeak is 500
    /// peak, ~350 RMS for a sine wave; quiet rooms sit well below 150).
    static let rmsThreshold = 350.0
    /// Sliding span (10 windows = 200ms) and required active windows inside it
    /// (5 windows = 100ms). Key clicks spike 1-2 windows; a spoken syllable
    /// sustains energy across 5+.
    static let spanWindows = 10
    static let requiredActiveWindows = 5

    public static func containsSpeech(in samples: Data, sampleRate: Double) -> Bool {
        let sampleCount = samples.count / MemoryLayout<Int16>.size
        let minSamples = Int(sampleRate * minimumDuration)
        guard sampleCount >= minSamples else { return false }

        let windowSize = max(1, Int(sampleRate * windowSeconds))
        let active: [Bool] = samples.withUnsafeBytes { raw in
            let ints = raw.bindMemory(to: Int16.self)
            return stride(from: 0, to: ints.count - windowSize + 1, by: windowSize).map { start in
                var sum = 0.0
                for i in start..<(start + windowSize) {
                    let s = Double(ints[i])
                    sum += s * s
                }
                return (sum / Double(windowSize)).squareRoot() >= rmsThreshold
            }
        }
        guard active.count >= requiredActiveWindows else { return false }

        var count = 0
        for i in 0..<active.count {
            if active[i] { count += 1 }
            if i >= spanWindows, active[i - spanWindows] { count -= 1 }
            if count >= requiredActiveWindows { return true }
        }
        return false
    }
}

/// Joins spoken and typed segments into one string with natural spacing.
public enum SegmentAssembler {
    private static let closingPunctuation: Set<Character> = [".", ",", "!", "?", ";", ":", ")", "]", "}"]
    private static let openingDelimiters: Set<Character> = ["(", "[", "{", "$"]

    public static func join(_ segments: [ResolvedSegment]) -> String {
        parts(segments).map(\.text).joined()
    }

    /// Returns display/assembly spans with boundary spacing inserted between
    /// segments, preserving whether each span was typed verbatim.
    public static func parts(_ segments: [ResolvedSegment]) -> [(text: String, isTyped: Bool)] {
        var out: [(text: String, isTyped: Bool)] = []
        var assembled = ""
        for segment in segments {
            let piece: String
            let isTyped: Bool
            switch segment {
            case .spoken(let text):
                piece = text.trimmingCharacters(in: .whitespacesAndNewlines)
                isTyped = false
            case .typed(let text):
                piece = text
                isTyped = true
            }
            guard !piece.isEmpty else { continue }
            if assembled.isEmpty {
                out.append((piece, isTyped))
                assembled = piece
            } else {
                let (separator, adjusted) = joinPiece(piece, isTyped: isTyped, after: assembled)
                if !separator.isEmpty {
                    out.append((separator, false))
                    assembled.append(separator)
                }
                if !adjusted.isEmpty {
                    out.append((adjusted, isTyped))
                    assembled.append(adjusted)
                }
            }
        }
        return out
    }

    static func isPureClosingPunctuation(_ text: String) -> Bool {
        !text.isEmpty && text.allSatisfy { closingPunctuation.contains($0) }
    }

    private static func joinPiece(
        _ right: String, isTyped: Bool, after left: String
    ) -> (separator: String, right: String) {
        let leftEndsWithSpace = left.last?.isWhitespace ?? false
        let rightStartsWithSpace = right.first?.isWhitespace ?? false

        if leftEndsWithSpace && rightStartsWithSpace {
            // Avoid doubling whitespace at a segment boundary while keeping
            // any internal whitespace intact.
            return ("", String(right.drop(while: \.isWhitespace)))
        }
        if leftEndsWithSpace || rightStartsWithSpace {
            return ("", right)
        }
        if let last = left.last, openingDelimiters.contains(last) {
            return ("", right)
        }
        if !isTyped, let first = right.first, closingPunctuation.contains(first) {
            return ("", right)
        }
        if isTyped, isPureClosingPunctuation(right) {
            return ("", right)
        }
        return (" ", right)
    }
}

/// Replaces typed segments with unique placeholders so `Refiner` (and
/// dictionary post-fixes) can clean up the surrounding speech without ever
/// modifying a character of the typed text.
public struct ProtectedText: Equatable, Sendable {
    public let text: String
    public let placeholders: [String]
    public let typedValues: [String]

    public init(segments: [ResolvedSegment]) {
        let spokenText = segments.compactMap { segment -> String? in
            if case .spoken(let text) = segment { return text }
            return nil
        }.joined(separator: " ")

        var prefix = "[[TYPED_"
        while spokenText.contains(prefix) {
            prefix = "[[YAP_\(prefix.dropFirst(2))"
        }

        var placeholders: [String] = []
        var typedValues: [String] = []
        var tokenized: [ResolvedSegment] = []

        for segment in segments {
            switch segment {
            case .spoken(let text):
                tokenized.append(.spoken(text))
            case .typed(let text) where !text.isEmpty:
                let token = "\(prefix)\(typedValues.count)]]"
                placeholders.append(token)
                typedValues.append(text)
                tokenized.append(.typed(token))
            case .typed:
                break
            }
        }

        self.placeholders = placeholders
        self.typedValues = typedValues
        self.text = SegmentAssembler.join(tokenized)
    }

    /// The subset of `placeholders` present in `chunk`, in their expected order.
    public func placeholders(in chunk: String) -> [String] {
        placeholders.filter { chunk.contains($0) }
    }

    /// Returns true when every token in `expected` appears exactly once in
    /// `candidate`, in strictly ascending order.
    public static func containsInOrder(_ expected: [String], in candidate: String) -> Bool {
        var searchStart = candidate.startIndex
        for token in expected {
            guard let first = candidate.range(of: token, range: searchStart..<candidate.endIndex) else {
                return false
            }
            // Reject duplicate occurrences anywhere in the candidate.
            if candidate.range(of: token, range: first.upperBound..<candidate.endIndex) != nil {
                return false
            }
            // Also verify no earlier occurrence before searchStart (out of order).
            if candidate.range(of: token, range: candidate.startIndex..<first.lowerBound) != nil {
                return false
            }
            searchStart = first.upperBound
        }
        return true
    }

    /// Substitutes the original typed strings back into `refined`, applying
    /// `transformSpoken` only to the spoken spans between placeholders.
    /// Returns nil if any placeholder was altered, dropped, duplicated, or
    /// reordered.
    public func restore(
        into refined: String, transformSpoken: (String) -> String = { $0 }
    ) -> String? {
        guard Self.containsInOrder(placeholders, in: refined) else { return nil }
        guard !placeholders.isEmpty else { return transformSpoken(refined) }

        var output = ""
        var cursor = refined.startIndex
        for (index, token) in placeholders.enumerated() {
            guard let range = refined.range(of: token, range: cursor..<refined.endIndex) else {
                return nil
            }
            let spokenSpan = transformSpoken(String(refined[cursor..<range.lowerBound]))
            let typed = typedValues[index]

            if !spokenSpan.isEmpty {
                output.append(spokenSpan)
            }
            // Clean up boundary spacing when splicing typed text back in.
            if SegmentAssembler.isPureClosingPunctuation(typed), output.last == " " {
                output.removeLast()
            } else if output.last?.isWhitespace == true, typed.first?.isWhitespace == true {
                output.append(contentsOf: typed.drop(while: \.isWhitespace))
                cursor = range.upperBound
                continue
            }
            output.append(typed)
            cursor = range.upperBound
        }
        let tail = transformSpoken(String(refined[cursor..<refined.endIndex]))
        if output.last?.isWhitespace == true, tail.first?.isWhitespace == true {
            output.append(contentsOf: tail.drop(while: \.isWhitespace))
        } else {
            output.append(tail)
        }
        return output.trimmingCharacters(in: .whitespacesAndNewlines)
    }
}

/// Recording state queried synchronously inside the key event tap.
public struct InlineKeyContext: Equatable, Sendable {
    public let isLatched: Bool
    public let heldSeconds: Double
    public let hasSpeech: Bool
    public let hasActiveTypedRun: Bool
    public let hasAnyTypedText: Bool

    public init(
        isLatched: Bool,
        heldSeconds: Double,
        hasSpeech: Bool,
        hasActiveTypedRun: Bool,
        hasAnyTypedText: Bool
    ) {
        self.isLatched = isLatched
        self.heldSeconds = heldSeconds
        self.hasSpeech = hasSpeech
        self.hasActiveTypedRun = hasActiveTypedRun
        self.hasAnyTypedText = hasAnyTypedText
    }
}

/// Decision for a single key-down event during a recording.
public enum InlineKeyAction: Equatable, Sendable {
    /// Let the event reach the frontmost app; if `chord` is true, report a
    /// hotkey chord so a held dictation cancels.
    case passThrough(chord: Bool)
    /// Swallow the key and append its translated plain text.
    case type
    /// Swallow the key and delete from the active typed run.
    case backspace(word: Bool)
}

/// Pure rules that separate real macOS shortcuts (`Cmd+Tab`, `Cmd+C`,
/// `Cmd+Space`, chords) from inline typing while holding or latching the
/// dictation key.
public enum InlineKeyPolicy {
    // CGEventFlags bits (portable constants so Core needs no AppKit/Carbon).
    public static let alphaShiftMask: UInt64 = 1 << 16
    public static let shiftMask: UInt64 = 1 << 17
    public static let controlMask: UInt64 = 1 << 18
    public static let optionMask: UInt64 = 1 << 19
    public static let commandMask: UInt64 = 1 << 20

    // Low 16-bit IOKit NX_DEVICE*KEYMASK values carried in CGEventFlags.
    public static let leftControlMask: UInt64 = 0x0001
    public static let leftShiftMask: UInt64 = 0x0002
    public static let rightShiftMask: UInt64 = 0x0004
    public static let leftCommandMask: UInt64 = 0x0008
    public static let rightCommandMask: UInt64 = 0x0010
    public static let leftOptionMask: UInt64 = 0x0020
    public static let rightOptionMask: UInt64 = 0x0040
    public static let rightControlMask: UInt64 = 0x2000

    public static let backspaceKeyCode: UInt16 = 51
    public static let spaceKeyCode: UInt16 = 49

    /// Printable keys pressed sooner than this after holding a modifier hotkey
    /// (before any typing has started) are treated as shortcuts like Cmd+C.
    public static let minimumHoldBeforeSpeechTyping = 0.35
    /// Past this hold duration, printable keys are captured even before speech
    /// so you can start a held dictation with a typed filename or symbol.
    public static let holdTypingThreshold = 0.60

    /// Virtual key codes that never produce inline text (navigation, control,
    /// modifiers, function keys). Backspace is handled explicitly before this.
    public static let nonPrintableKeyCodes: Set<UInt16> = [
        36, 76,                     // Return, Keypad Enter
        48,                         // Tab
        53,                         // Escape
        54, 55, 56, 57, 58, 59, 60, 61, 62, 63,  // Modifiers & Caps Lock
        71,                         // Clear
        114,                        // Help / Insert
        115, 116, 117, 119, 121,    // Home, Page Up, Forward Delete, End, Page Down
        123, 124, 125, 126,         // Arrow keys
        122, 120, 99, 118, 96, 97, 98, 100, 101, 109,  // F1-F10
        103, 111, 105, 107, 113, 106, 64, 79, 80, 90,  // F11-F20
    ]

    public static func decide(
        hotkey: Hotkey,
        keyCode: UInt16,
        flags: UInt64,
        isHotkeyDown: Bool,
        context: InlineKeyContext?
    ) -> InlineKeyAction {
        guard let context else {
            return .passThrough(chord: false)
        }
        if keyCode == hotkey.keyCode {
            return .passThrough(chord: false)
        }

        // Mid-latch, pressing the dictation key again with another key (e.g.
        // Right-Cmd+C) is a shortcut chord; keep existing latch behavior.
        if context.isLatched && isHotkeyDown {
            return .passThrough(chord: true)
        }

        let inHoldMode = !context.isLatched && isHotkeyDown
        let stripHotkey = inHoldMode && hotkey.isModifier
        let shortcutModifiers = hasShortcutModifiers(
            flags: flags, hotkey: hotkey, stripHotkey: stripHotkey)

        if keyCode == backspaceKeyCode {
            if shortcutModifiers {
                return .passThrough(chord: inHoldMode)
            }
            if context.hasActiveTypedRun {
                let word = isOptionActive(flags: flags, hotkey: hotkey, stripHotkey: stripHotkey)
                return .backspace(word: word)
            }
            return .passThrough(chord: inHoldMode)
        }

        if shortcutModifiers {
            return .passThrough(chord: inHoldMode)
        }

        if nonPrintableKeyCodes.contains(keyCode) {
            return .passThrough(chord: inHoldMode)
        }

        // Space before typing has started passes through (keeps Cmd+Space for
        // Spotlight and avoids accidental leading spaces).
        if keyCode == spaceKeyCode && !context.hasActiveTypedRun {
            return .passThrough(chord: inHoldMode)
        }

        if context.isLatched {
            return .type
        }

        if !hotkey.isModifier {
            return .type
        }

        // Held modifier hotkey (e.g. Right Command): capture once typing has
        // already begun, after speech has started past the quick-shortcut
        // window, or after a deliberate hold.
        let pastQuickShortcut =
            context.hasAnyTypedText
            || (context.hasSpeech && context.heldSeconds >= minimumHoldBeforeSpeechTyping)
            || context.heldSeconds >= holdTypingThreshold
        return pastQuickShortcut ? .type : .passThrough(chord: true)
    }

    /// Carbon `modifierKeyState` (`EventModifiers >> 8`) for `UCKeyTranslate`,
    /// preserving Shift, Caps Lock, and Option while stripping Command,
    /// Control, and the dictation hotkey itself.
    public static func carbonModifiers(
        flags: UInt64, hotkey: Hotkey, stripHotkey: Bool
    ) -> UInt32 {
        var state: UInt32 = 0
        if isShiftActive(flags: flags, hotkey: hotkey, stripHotkey: stripHotkey) {
            state |= 0x02  // shiftKey >> 8
        }
        if flags & alphaShiftMask != 0 {
            state |= 0x04  // alphaLock >> 8
        }
        if isOptionActive(flags: flags, hotkey: hotkey, stripHotkey: stripHotkey) {
            state |= 0x08  // optionKey >> 8
        }
        return state
    }

    /// Whether Command or Control is held independently of the dictation hotkey.
    static func hasShortcutModifiers(
        flags: UInt64, hotkey: Hotkey, stripHotkey: Bool
    ) -> Bool {
        let commandHeld = isModifierFamilyActive(
            flags: flags, familyMask: commandMask,
            leftMask: leftCommandMask, rightMask: rightCommandMask,
            hotkeyMask: stripHotkey ? hotkey.modifierFlag.map(UInt64.init) : nil)
        let controlHeld = isModifierFamilyActive(
            flags: flags, familyMask: controlMask,
            leftMask: leftControlMask, rightMask: rightControlMask,
            hotkeyMask: stripHotkey ? hotkey.modifierFlag.map(UInt64.init) : nil)
        return commandHeld || controlHeld
    }

    static func isShiftActive(flags: UInt64, hotkey: Hotkey, stripHotkey: Bool) -> Bool {
        isModifierFamilyActive(
            flags: flags, familyMask: shiftMask,
            leftMask: leftShiftMask, rightMask: rightShiftMask,
            hotkeyMask: stripHotkey ? hotkey.modifierFlag.map(UInt64.init) : nil)
    }

    static func isOptionActive(flags: UInt64, hotkey: Hotkey, stripHotkey: Bool) -> Bool {
        isModifierFamilyActive(
            flags: flags, familyMask: optionMask,
            leftMask: leftOptionMask, rightMask: rightOptionMask,
            hotkeyMask: stripHotkey ? hotkey.modifierFlag.map(UInt64.init) : nil)
    }

    private static func isModifierFamilyActive(
        flags: UInt64,
        familyMask: UInt64,
        leftMask: UInt64,
        rightMask: UInt64,
        hotkeyMask: UInt64?
    ) -> Bool {
        guard flags & familyMask != 0 else { return false }
        guard let hotkeyMask, hotkeyMask == leftMask || hotkeyMask == rightMask else {
            return true
        }
        let otherSide = hotkeyMask == leftMask ? rightMask : leftMask
        return flags & otherSide != 0
    }
}
