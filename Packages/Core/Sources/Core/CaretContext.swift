import Foundation
import NaturalLanguage

/// Text immediately around the caret in the focused input, used to fit a
/// dictated transcript into existing prose instead of typing every dictation
/// as a standalone sentence.
public struct CaretContext: Sendable, Equatable {
    /// Text immediately before the caret (or before the selected range).
    public var before: String
    /// Text immediately after the caret (or after the selected range).
    public var after: String

    public init(before: String, after: String) {
        self.before = before
        self.after = after
    }

    /// Formats `text` to fit the surrounding `context`.
    ///
    /// When `context` is `nil` (an app that does not expose its focused text
    /// field or caret), returns Yap's default standalone formatting (`text`
    /// plus a trailing space unless `submit` is true).
    public static func format(
        _ text: String,
        in context: CaretContext?,
        submit: Bool = false,
        protectedTerms: [String] = []
    ) -> String {
        guard !text.isEmpty else { return "" }
        guard let context else {
            return submit ? text : text + " "
        }

        var body = text
        let midSentence = isMidSentence(before: context.before)
        if midSentence,
            shouldLowercaseFirstWord(
                of: body, after: context.before, protectedTerms: protectedTerms)
        {
            body = body.prefix(1).lowercased() + body.dropFirst()
        }

        if shouldDropTrailingPeriod(of: body),
            continuesSentence(after: context.after, midSentenceBefore: midSentence)
        {
            body.removeLast()
        }

        let leading = needsLeadingSpace(before: context.before, startingWith: body) ? " " : ""
        let trailing = needsTrailingSpace(after: context.after, submit: submit) ? " " : ""
        return leading + body + trailing
    }

    /// Extracts a bounded window before `location` and after `location + length`
    /// using UTF-16 offsets (matching `AXSelectedTextRange`). Returns `nil` if
    /// the range falls outside `value`.
    public static func slice(
        value: String,
        location: Int,
        length: Int,
        beforeLimit: Int = 200,
        afterLimit: Int = 80
    ) -> CaretContext? {
        let ns = value as NSString
        let total = ns.length
        guard location >= 0, length >= 0, location + length <= total else { return nil }

        let rawBeforeStart = max(0, location - beforeLimit)
        let beforeSeq = ns.rangeOfComposedCharacterSequences(
            for: NSRange(location: rawBeforeStart, length: location - rawBeforeStart))
        let beforeStart = min(beforeSeq.location, location)
        let before = ns.substring(
            with: NSRange(location: beforeStart, length: location - beforeStart))

        let afterStart = location + length
        let rawAfterEnd = min(total, afterStart + afterLimit)
        let afterSeq = ns.rangeOfComposedCharacterSequences(
            for: NSRange(location: afterStart, length: rawAfterEnd - afterStart))
        let afterEnd = min(total, max(afterStart, afterSeq.location + afterSeq.length))
        let after = ns.substring(
            with: NSRange(location: afterStart, length: afterEnd - afterStart))

        return CaretContext(before: before, after: after)
    }

    // MARK: Sentence & casing rules

    /// Whether `before` places the caret inside an ongoing sentence rather than
    /// at the start of a field, line, list item, or new sentence.
    public static func isMidSentence(before: String) -> Bool {
        let trimmed = before.trimmingTrailingHorizontalWhitespace()
        guard let last = trimmed.last, !last.isNewline else { return false }

        if isLineLeadingPrefix(trimmed) { return false }

        if endsWithSentenceBoundary(trimmed) { return false }

        // Unwrap trailing opening brackets/quotes so `(` or `"` at the start of
        // a field/line or immediately after a sentence end (`Hello. (`) starts a
        // sentence, whereas `and then (` stays mid-sentence.
        var unwrapped = trimmed
        while let ch = unwrapped.last, sentenceOpeningWrappers.contains(ch) {
            unwrapped = unwrapped.dropLast().trimmingTrailingHorizontalWhitespace()
        }
        guard let unwrappedLast = unwrapped.last, !unwrappedLast.isNewline else { return false }
        if isLineLeadingPrefix(unwrapped) { return false }
        if endsWithSentenceBoundary(unwrapped) { return false }

        return true
    }

    /// Conservatively decides whether the first word of `text` was capitalized
    /// only because the transcriber treated it as a sentence start.
    ///
    /// Preserves "I" and its contractions, acronyms/mixed-case words, dictionary
    /// terms that start with a capital, proper nouns, and unknown words.
    public static func shouldLowercaseFirstWord(
        of text: String,
        after before: String,
        protectedTerms: [String] = []
    ) -> Bool {
        guard let first = text.first, first.isUppercase else { return false }

        let word = leadingWord(of: text)
        guard !word.isEmpty else { return false }

        let normalizedLower = word.lowercased().replacingOccurrences(of: "\u{2019}", with: "'")
        if normalizedLower == "i" || normalizedLower.hasPrefix("i'") {
            return false
        }
        // Acronyms (`API`, `JSON`, `PR`) and mixed/camelCase (`GitHub`, `OAuth`, `McDonald`).
        if word.dropFirst().contains(where: \.isUppercase) {
            return false
        }
        // Single-letter words other than "A" are almost always labels, grades, or initials.
        if word.count == 1 && word != "A" {
            return false
        }
        // Respect capitalized terms from the user's dictation dictionary.
        if matchesCapitalizedProtectedTerm(word, in: protectedTerms) {
            return false
        }

        let tagger = NLTagger(tagSchemes: [.nameTypeOrLexicalClass, .lemma])
        let properNameTags: Set<NLTag> = [.personalName, .placeName, .organizationName]

        // Check standalone first: if it already parses as a named entity, keep the capital.
        tagger.string = text
        let (soloTag, _) = tagger.tag(
            at: text.startIndex, unit: .word, scheme: .nameTypeOrLexicalClass)
        if let soloTag, properNameTags.contains(soloTag) {
            return false
        }

        // Now evaluate in mid-sentence context with the preceding text.
        let prefix = String(before.suffix(80)).trimmingTrailingHorizontalWhitespace()
        let contextPrefix = prefix.isEmpty ? "and" : prefix
        let combined = contextPrefix + " " + text
        let startIndex = combined.index(combined.startIndex, offsetBy: contextPrefix.count + 1)

        tagger.string = combined
        var (capTag, _) = tagger.tag(
            at: startIndex, unit: .word, scheme: .nameTypeOrLexicalClass)
        var (capLemma, _) = tagger.tag(at: startIndex, unit: .word, scheme: .lemma)

        if let capTag, properNameTags.contains(capTag) {
            return false
        }
        // Unusual boundaries like `list [` or a leading capital word (`Wait No!`)
        // can make NLTagger return `.other` with no lemma; re-check in a neutral
        // mid-sentence frame before treating the word as unknown.
        if capLemma == nil, capTag == nil || capTag == .other, contextPrefix != "and" {
            let neutral = "and " + text
            let neutralStart = neutral.index(neutral.startIndex, offsetBy: 4)
            tagger.string = neutral
            (capTag, _) = tagger.tag(
                at: neutralStart, unit: .word, scheme: .nameTypeOrLexicalClass)
            (capLemma, _) = tagger.tag(at: neutralStart, unit: .word, scheme: .lemma)
            if let capTag, properNameTags.contains(capTag) {
                return false
            }
        }
        // Unknown words (no lemma) are often product names, surnames, or jargon: keep capital.
        guard let capLemma else { return false }

        // Apple's lemmatizer maps first-person plural pronouns ("we", "our", "us") to "I".
        if capLemma.rawValue == "I" && firstPersonPluralWords.contains(normalizedLower) {
            return true
        }

        if let lemmaFirst = capLemma.rawValue.first, lemmaFirst.isLowercase {
            // Only lowercase single-letter "A" when it functions as a determiner ("a dog"),
            // not as a grade or label ("got an A").
            if word == "A" && capTag != .determiner {
                return false
            }
            return true
        }

        // Ambiguous words whose capitalized form keeps a capitalized lemma (e.g. "Will", "May"):
        // lowercase only when parsed as a verb/function word whose lowercased lemma is lowercase.
        if let capTag, functionWordTags.contains(capTag) {
            let lowerText = text.prefix(1).lowercased() + text.dropFirst()
            let lowerCombined = contextPrefix + " " + lowerText
            let lowerStart = lowerCombined.index(
                lowerCombined.startIndex, offsetBy: contextPrefix.count + 1)
            tagger.string = lowerCombined
            let (lowLemma, _) = tagger.tag(at: lowerStart, unit: .word, scheme: .lemma)
            if let lowLemma, let lowFirst = lowLemma.rawValue.first, lowFirst.isLowercase {
                return true
            }
        }

        return false
    }

    // MARK: Spacing & trailing punctuation

    /// Whether to insert a space between `before` and `text`.
    static func needsLeadingSpace(before: String, startingWith text: String) -> Bool {
        guard let lastBefore = before.last else { return false }
        if lastBefore.isWhitespace || lastBefore.isNewline { return false }
        if let firstText = text.first, noSpaceBeforeCharacters.contains(firstText) { return false }
        if unambiguousOpeningCharacters.contains(lastBefore) { return false }
        if straightQuoteCharacters.contains(lastBefore) {
            let preceding = before.dropLast().last
            if preceding == nil
                || preceding!.isWhitespace
                || preceding!.isNewline
                || unambiguousOpeningCharacters.contains(preceding!)
            {
                return false
            }
        }
        return true
    }

    /// Whether `after` continues the sentence rather than starting a new one or
    /// ending the field/line.
    static func continuesSentence(after: String, midSentenceBefore: Bool) -> Bool {
        let trimmed = after.trimmingLeadingHorizontalWhitespace()
        guard let first = trimmed.first, !first.isNewline else { return false }
        if first.isLowercase { return true }
        if continuingPunctuation.contains(first) { return true }
        if first.isNumber {
            let rest = trimmed.drop(while: \.isNumber)
            if let punct = rest.first, punct == "." || punct == ")" {
                let afterPunct = rest.dropFirst()
                if afterPunct.isEmpty || afterPunct.first?.isWhitespace == true {
                    return false
                }
            }
            return true
        }
        if first.isUppercase, midSentenceBefore {
            // Mid-sentence before "I" or a proper noun ("when |I got home", "went to |Paris").
            return !shouldLowercaseFirstWord(of: String(trimmed), after: "and")
        }
        return false
    }

    /// Whether `text` ends with a standalone sentence period added by the
    /// transcriber (not an ellipsis, question/exclamation, or abbreviation).
    static func shouldDropTrailingPeriod(of text: String) -> Bool {
        guard text.count > 1, text.hasSuffix(".") else { return false }
        let beforeDot = text.dropLast()
        if beforeDot.last == "." { return false }

        // Extract the trailing word before the period to preserve abbreviations.
        let token = beforeDot.reversed().prefix { !$0.isWhitespace && !unambiguousOpeningCharacters.contains($0) }
        let word = String(token.reversed())
        if word.contains(".") { return false }
        if abbreviations.contains(word.lowercased()) { return false }
        return true
    }

    /// Whether to append Yap's usual trailing space after the dictated text.
    static func needsTrailingSpace(after: String, submit: Bool) -> Bool {
        guard !submit else { return false }
        guard let firstAfter = after.first else { return true }
        if firstAfter.isWhitespace || firstAfter.isNewline { return false }
        if unambiguousOpeningCharacters.contains(firstAfter) { return true }
        if straightQuoteCharacters.contains(firstAfter) {
            let following = after.dropFirst().first
            return following.map { $0.isLetter || $0.isNumber } ?? false
        }
        if noSpaceBeforeCharacters.contains(firstAfter) || firstAfter == "%" {
            return false
        }
        return true
    }

    // MARK: Private helpers

    private static let sentenceEnders: Set<Character> = [".", "!", "?"]
    private static let closingBoundaryWrappers: Set<Character> = [
        "\"", "'", "\u{201D}", "\u{2019}", ")", "]", "}", "\u{00BB}",
    ]
    private static let sentenceOpeningWrappers: Set<Character> = [
        "(", "[", "{", "\"", "'", "\u{201C}", "\u{2018}", "\u{00AB}",
    ]
    private static let unambiguousOpeningCharacters: Set<Character> = [
        "(", "[", "{", "\u{201C}", "\u{2018}", "\u{00AB}", "\u{2039}",
        "\u{FF08}", "\u{FF3B}", "\u{FF5B}", "\u{300C}", "\u{300E}",
    ]
    private static let straightQuoteCharacters: Set<Character> = ["\"", "'", "`"]
    private static let noSpaceBeforeCharacters: Set<Character> = [
        ",", ".", "!", "?", ";", ":", ")", "]", "}",
        "\u{201D}", "\u{2019}", "\u{00BB}", "\u{203A}", "\u{2026}",
    ]
    private static let continuingPunctuation: Set<Character> = [
        ",", ";", ":", ".", "!", "?", ")", "]", "}",
        "\u{2013}", "\u{2014}", "\u{2026}", "%",
    ]
    private static let firstPersonPluralWords: Set<String> = [
        "we", "we're", "we'll", "we've", "we'd", "us", "our", "ours", "ourselves",
    ]
    private static let functionWordTags: Set<NLTag> = [
        .verb, .determiner, .pronoun, .preposition, .conjunction, .adverb, .particle, .interjection,
    ]
    private static let abbreviations: Set<String> = [
        "dr", "mr", "mrs", "ms", "prof", "sr", "jr", "st", "etc", "vs",
        "fig", "no", "vol", "inc", "ltd", "co", "corp",
        "jan", "feb", "mar", "apr", "aug", "sep", "sept", "oct", "nov", "dec",
    ]

    private static func endsWithSentenceBoundary(_ text: Substring) -> Bool {
        var cursor = text
        while let ch = cursor.last, closingBoundaryWrappers.contains(ch) {
            cursor = cursor.dropLast()
        }
        guard let end = cursor.last else { return false }
        return sentenceEnders.contains(end)
    }

    /// Recognizes a line that holds only a bullet, task box, heading, or quote
    /// prefix (`- `, `* `, `• `, `> `, `## `, `- [ ] `).
    private static func isLineLeadingPrefix(_ trimmed: Substring) -> Bool {
        let line: Substring
        if let newline = trimmed.lastIndex(where: \.isNewline) {
            line = trimmed[trimmed.index(after: newline)...]
        } else {
            line = trimmed
        }
        let content = line.trimmingLeadingHorizontalWhitespace()
        guard !content.isEmpty else { return false }
        if content == "-" || content == "*" || content == "\u{2022}"
            || content == "\u{2013}" || content == "\u{2014}" || content == ">"
        {
            return true
        }
        if content.allSatisfy({ $0 == "#" }) { return true }
        if content == "- [ ]" || content == "- [x]" || content == "- [X]"
            || content == "* [ ]" || content == "* [x]" || content == "* [X]"
        {
            return true
        }
        return false
    }

    private static func leadingWord(of text: String) -> String {
        var end = text.startIndex
        while end < text.endIndex {
            let ch = text[end]
            if ch.isLetter {
                end = text.index(after: end)
            } else if ch == "'" || ch == "\u{2019}" {
                let next = text.index(after: end)
                if next < text.endIndex, text[next].isLetter {
                    end = next
                } else {
                    break
                }
            } else {
                break
            }
        }
        return String(text[..<end])
    }

    private static func matchesCapitalizedProtectedTerm(_ word: String, in terms: [String]) -> Bool {
        for term in terms {
            let firstToken = leadingWord(of: term.trimmingCharacters(in: .whitespaces))
            guard let first = firstToken.first, first.isUppercase else { continue }
            if firstToken.caseInsensitiveCompare(word) == .orderedSame {
                return true
            }
        }
        return false
    }
}

private extension StringProtocol where SubSequence == Substring {
    func trimmingTrailingHorizontalWhitespace() -> Substring {
        var end = endIndex
        while end > startIndex {
            let prev = index(before: end)
            let ch = self[prev]
            if ch.isWhitespace && !ch.isNewline {
                end = prev
            } else {
                break
            }
        }
        return self[startIndex..<end]
    }

    func trimmingLeadingHorizontalWhitespace() -> Substring {
        var start = startIndex
        while start < endIndex {
            let ch = self[start]
            if ch.isWhitespace && !ch.isNewline {
                start = index(after: start)
            } else {
                break
            }
        }
        return self[start..<endIndex]
    }
}
