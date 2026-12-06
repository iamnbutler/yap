import XCTest
@testable import Core

final class CaretContextTests: XCTestCase {
    // MARK: Fallback (no context)

    func testNilContextMatchesDefaultBehavior() {
        XCTAssertEqual(
            CaretContext.format("Went to the store.", in: nil, submit: false),
            "Went to the store. ")
        XCTAssertEqual(
            CaretContext.format("Went to the store.", in: nil, submit: true),
            "Went to the store.")
        XCTAssertEqual(
            CaretContext.format("", in: nil, submit: false),
            "")
    }

    // MARK: Mid-sentence capitalization

    func testLowercasesSentenceStarterMidSentence() {
        let ctx = CaretContext(before: "and then I", after: "")
        XCTAssertEqual(
            CaretContext.format("Went to the store.", in: ctx),
            " went to the store. ")
    }

    func testLowercasesAfterCommaAndOtherMidSentencePunctuation() {
        XCTAssertEqual(
            CaretContext.format("That makes sense.", in: CaretContext(before: "well, ", after: "")),
            "that makes sense. ")
        XCTAssertEqual(
            CaretContext.format("That makes sense.", in: CaretContext(before: "well,", after: "")),
            " that makes sense. ")
        XCTAssertEqual(
            CaretContext.format("Check the logs.", in: CaretContext(before: "note: ", after: "")),
            "check the logs. ")
        XCTAssertEqual(
            CaretContext.format("Then we left.", in: CaretContext(before: "it worked; ", after: "")),
            "then we left. ")
        XCTAssertEqual(
            CaretContext.format("Actually never mind.", in: CaretContext(before: "well - ", after: "")),
            "actually never mind. ")
    }

    func testLowercasesFirstPersonPluralAndContractionsMidSentence() {
        XCTAssertEqual(
            CaretContext.format("We should ship it.", in: CaretContext(before: "so ", after: "")),
            "we should ship it. ")
        XCTAssertEqual(
            CaretContext.format("We're ready now.", in: CaretContext(before: "so ", after: "")),
            "we're ready now. ")
        XCTAssertEqual(
            CaretContext.format("It's working.", in: CaretContext(before: "and ", after: "")),
            "it's working. ")
        XCTAssertEqual(
            CaretContext.format("Don't forget.", in: CaretContext(before: "please ", after: "")),
            "don't forget. ")
    }

    func testLowercasesDeterminerAButPreservesGradeA() {
        XCTAssertEqual(
            CaretContext.format("A dog ran by.", in: CaretContext(before: "I saw ", after: "")),
            "a dog ran by. ")
        XCTAssertEqual(
            CaretContext.format("A on the test.", in: CaretContext(before: "she got an ", after: "")),
            "A on the test. ")
    }

    func testKeepsCapitalAtSentenceBoundaries() {
        XCTAssertEqual(
            CaretContext.format("Hello there.", in: CaretContext(before: "", after: "")),
            "Hello there. ")
        XCTAssertEqual(
            CaretContext.format("Next sentence.", in: CaretContext(before: "First. ", after: "")),
            "Next sentence. ")
        XCTAssertEqual(
            CaretContext.format("Next sentence.", in: CaretContext(before: "First.", after: "")),
            " Next sentence. ")
        XCTAssertEqual(
            CaretContext.format("Next sentence.", in: CaretContext(before: "Really? ", after: "")),
            "Next sentence. ")
        XCTAssertEqual(
            CaretContext.format("Next sentence.", in: CaretContext(before: "Wow! ", after: "")),
            "Next sentence. ")
        XCTAssertEqual(
            CaretContext.format("New line.", in: CaretContext(before: "First line\n", after: "")),
            "New line. ")
        XCTAssertEqual(
            CaretContext.format("Then he left.", in: CaretContext(before: "He said \"Hi.\" ", after: "")),
            "Then he left. ")
        XCTAssertEqual(
            CaretContext.format("Also check this.", in: CaretContext(before: "Done. (", after: ")")),
            "Also check this")
    }

    func testKeepsCapitalAfterLineLeadingBulletsAndHeadings() {
        XCTAssertEqual(
            CaretContext.format("Buy milk.", in: CaretContext(before: "- ", after: "")),
            "Buy milk. ")
        XCTAssertEqual(
            CaretContext.format("Buy milk.", in: CaretContext(before: "List:\n  - ", after: "")),
            "Buy milk. ")
        XCTAssertEqual(
            CaretContext.format("Ship it.", in: CaretContext(before: "- [ ] ", after: "")),
            "Ship it. ")
        XCTAssertEqual(
            CaretContext.format("Overview.", in: CaretContext(before: "## ", after: "")),
            "Overview. ")
        XCTAssertEqual(
            CaretContext.format("Quoted line.", in: CaretContext(before: "> ", after: "")),
            "Quoted line. ")
    }

    func testPreservesPronounIAndContractions() {
        let ctx = CaretContext(before: "and then ", after: "")
        XCTAssertEqual(CaretContext.format("I went home.", in: ctx), "I went home. ")
        XCTAssertEqual(CaretContext.format("I'm ready.", in: ctx), "I'm ready. ")
        XCTAssertEqual(CaretContext.format("I’ll check.", in: ctx), "I’ll check. ")
        XCTAssertEqual(CaretContext.format("I've seen it.", in: ctx), "I've seen it. ")
        XCTAssertEqual(CaretContext.format("I'd agree.", in: ctx), "I'd agree. ")
    }

    func testPreservesAcronymsMixedCaseProperNounsAndUnknownWords() {
        XCTAssertEqual(
            CaretContext.format("API returned 500.", in: CaretContext(before: "the ", after: "")),
            "API returned 500. ")
        XCTAssertEqual(
            CaretContext.format("JSON payload.", in: CaretContext(before: "in a ", after: "")),
            "JSON payload. ")
        XCTAssertEqual(
            CaretContext.format("GitHub already.", in: CaretContext(before: "pushed to ", after: "")),
            "GitHub already. ")
        XCTAssertEqual(
            CaretContext.format("Nate about it.", in: CaretContext(before: "talked to ", after: "")),
            "Nate about it. ")
        XCTAssertEqual(
            CaretContext.format("Paris yesterday.", in: CaretContext(before: "flew to ", after: "")),
            "Paris yesterday. ")
        XCTAssertEqual(
            CaretContext.format("Google now.", in: CaretContext(before: "works at ", after: "")),
            "Google now. ")
        XCTAssertEqual(
            CaretContext.format("Monday morning.", in: CaretContext(before: "meet on ", after: "")),
            "Monday morning. ")
        XCTAssertEqual(
            CaretContext.format("January.", in: CaretContext(before: "born in ", after: "")),
            "January. ")
        XCTAssertEqual(
            CaretContext.format("Supabase.", in: CaretContext(before: "backed by ", after: "")),
            "Supabase. ")
        XCTAssertEqual(
            CaretContext.format("Kowalski.", in: CaretContext(before: "ask ", after: "")),
            "Kowalski. ")
    }

    func testPreservesCapitalizedDictionaryTerms() {
        let ctx = CaretContext(before: "open the PR for ", after: "")
        XCTAssertEqual(
            CaretContext.format("Parade tomorrow.", in: ctx, protectedTerms: ["Parade", "autoblog"]),
            "Parade tomorrow. ")
        // A lowercase dictionary term does not block normal lowercasing.
        XCTAssertEqual(
            CaretContext.format("Check the build.", in: ctx, protectedTerms: ["check"]),
            "check the build. ")
    }

    // MARK: Leading space

    func testLeadingSpaceRules() {
        // Non-space before caret -> add space
        XCTAssertEqual(
            CaretContext.format("Went home.", in: CaretContext(before: "and then I", after: "")),
            " went home. ")
        // Already whitespace -> no double space
        XCTAssertEqual(
            CaretContext.format("Went home.", in: CaretContext(before: "and then I ", after: "")),
            "went home. ")
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "line 1\n", after: "")),
            "Hello. ")
        // Start of field -> no space
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "", after: "")),
            "Hello. ")
        // Opening brackets & quotes -> no space
        XCTAssertEqual(
            CaretContext.format("For example.", in: CaretContext(before: "see (", after: ")")),
            "for example")
        XCTAssertEqual(
            CaretContext.format("Item.", in: CaretContext(before: "list [", after: "]")),
            "item")
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "He said \"", after: "\"")),
            "hello.")
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "He said \u{201C}", after: "\u{201D}")),
            "hello.")
        // Closing quote -> add space
        XCTAssertEqual(
            CaretContext.format("And left.", in: CaretContext(before: "He said \"hi\"", after: "")),
            " and left. ")
        // Dictated text starting with punctuation -> no leading space
        XCTAssertEqual(
            CaretContext.format(", right?", in: CaretContext(before: "that works", after: "")),
            ", right? ")
    }

    // MARK: Trailing punctuation & trailing space

    func testDropsTrailingPeriodWhenSentenceContinues() {
        XCTAssertEqual(
            CaretContext.format("Really.", in: CaretContext(before: "I ", after: "went home.")),
            "really ")
        XCTAssertEqual(
            CaretContext.format("Really.", in: CaretContext(before: "I ", after: " went home.")),
            "really")
        XCTAssertEqual(
            CaretContext.format("Quickly.", in: CaretContext(before: "I left ", after: ", before rain.")),
            "quickly")
        // Caret right before an existing period: no double period and no extra space.
        XCTAssertEqual(
            CaretContext.format("To the store.", in: CaretContext(before: "I went ", after: ".")),
            "to the store")
        // Mid-sentence before "I" or a proper noun.
        XCTAssertEqual(
            CaretContext.format("Suddenly.", in: CaretContext(before: "when ", after: "I got home.")),
            "suddenly ")
        XCTAssertEqual(
            CaretContext.format("Visit.", in: CaretContext(before: "going to ", after: "Paris soon.")),
            "visit ")
        // Mid-sentence before a number.
        XCTAssertEqual(
            CaretContext.format("Roughly.", in: CaretContext(before: "takes ", after: "5 minutes.")),
            "roughly ")
    }

    func testKeepsTrailingPunctuationWhenAppropriate() {
        // New sentence after caret
        XCTAssertEqual(
            CaretContext.format("Second sentence.", in: CaretContext(before: "First. ", after: "Third sentence.")),
            "Second sentence. ")
        // Newline after caret
        XCTAssertEqual(
            CaretContext.format("End of line.", in: CaretContext(before: "At the ", after: "\nNext line")),
            "end of line.")
        // Question, exclamation, ellipsis are intentional and kept
        XCTAssertEqual(
            CaretContext.format("Really?", in: CaretContext(before: "Wait ", after: "are you sure")),
            "really? ")
        XCTAssertEqual(
            CaretContext.format("No!", in: CaretContext(before: "Wait ", after: "stop that")),
            "no! ")
        XCTAssertEqual(
            CaretContext.format("Wait...", in: CaretContext(before: "Hold on ", after: "maybe")),
            "wait... ")
        // Abbreviations keep their period
        XCTAssertEqual(
            CaretContext.format("Dr.", in: CaretContext(before: "ask ", after: "Smith tomorrow")),
            "Dr. ")
        XCTAssertEqual(
            CaretContext.format("e.g.", in: CaretContext(before: "tools ", after: "git and make")),
            "e.g. ")
    }

    func testTrailingSpaceBehavior() {
        // Space before opening bracket/quote
        XCTAssertEqual(
            CaretContext.format("Home.", in: CaretContext(before: "I went ", after: "(yesterday)")),
            "home. ")
        XCTAssertEqual(
            CaretContext.format("Quietly.", in: CaretContext(before: "He said ", after: "\"hello\"")),
            "quietly. ")
        // No trailing space before space, newline, punctuation, or when submitting
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "", after: " world"), submit: false),
            "Hello")
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "", after: ""), submit: true),
            "Hello.")
        XCTAssertEqual(
            CaretContext.format("Hello.", in: CaretContext(before: "", after: "\nNext"), submit: false),
            "Hello.")
    }

    // MARK: UTF-16 slicing

    func testSliceHandlesEmojiSelectionsAndBounds() {
        // "Hi 👋 there" -> "Hi " (3) + "👋" (2 UTF-16 units) + " there" (6) = 11 UTF-16 units
        let value = "Hi 👋 there"
        // Caret right after the emoji (UTF-16 offset 5)
        XCTAssertEqual(
            CaretContext.slice(value: value, location: 5, length: 0),
            CaretContext(before: "Hi 👋", after: " there"))
        // Selecting "👋" (location 3, length 2) excludes the selected emoji
        XCTAssertEqual(
            CaretContext.slice(value: value, location: 3, length: 2),
            CaretContext(before: "Hi ", after: " there"))
        // Window limit clamps cleanly without splitting a surrogate pair
        let clamped = CaretContext.slice(value: value, location: 5, length: 0, beforeLimit: 1, afterLimit: 3)
        XCTAssertEqual(clamped, CaretContext(before: "👋", after: " th"))
        // Out of bounds returns nil
        XCTAssertNil(CaretContext.slice(value: value, location: -1, length: 0))
        XCTAssertNil(CaretContext.slice(value: value, location: 12, length: 0))
        XCTAssertNil(CaretContext.slice(value: value, location: 9, length: 5))
    }
}
