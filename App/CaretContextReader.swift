import ApplicationServices
import Core
import Foundation
import os

/// Reads text around the caret from another app's focused text input using the
/// macOS Accessibility API.
///
/// Always uses a short messaging timeout so a hung or unresponsive app can
/// never stall typing. Returns `nil` whenever the app does not expose an
/// editable text control and caret range (terminals, secure fields, many
/// Electron/custom views), letting the caller fall back to standalone typing.
enum CaretContextReader {
    /// Short per-call IPC timeout so an unresponsive target never slows typing.
    private static let messagingTimeout: Float = 0.15
    /// Bounded window around the caret (UTF-16 units) to avoid copying large documents.
    private static let beforeLimit = 200
    private static let afterLimit = 80

    private static let log = Logger(subsystem: "dev.yap.Yap", category: "context")

    /// Reads the caret context off the main actor so synchronous Accessibility
    /// IPC never blocks the hotkey monitor or UI.
    static func read(from pid: pid_t, appName: String?, phase: String) async -> CaretContext? {
        await Task.detached(priority: .userInitiated) {
            readSync(from: pid, appName: appName, phase: phase)
        }.value
    }

    private static func readSync(from pid: pid_t, appName: String?, phase: String) -> CaretContext? {
        let label = appName ?? "pid \(pid)"
        let started = CFAbsoluteTimeGetCurrent()
        let elapsedMs = { Int(((CFAbsoluteTimeGetCurrent() - started) * 1000).rounded()) }

        guard AXIsProcessTrusted() else {
            log.notice("[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: Accessibility not trusted")
            return nil
        }

        let app = AXUIElementCreateApplication(pid)
        AXUIElementSetMessagingTimeout(app, messagingTimeout)

        var focusedRef: CFTypeRef?
        let focusedError = AXUIElementCopyAttributeValue(
            app, kAXFocusedUIElementAttribute as CFString, &focusedRef)
        guard focusedError == .success, let focused = focusedRef,
            CFGetTypeID(focused) == AXUIElementGetTypeID()
        else {
            log.notice(
                "[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: no focused element (err=\(focusedError.rawValue), \(elapsedMs())ms)"
            )
            return nil
        }

        let element = unsafeDowncast(focused, to: AXUIElement.self)
        AXUIElementSetMessagingTimeout(element, messagingTimeout)

        // Fetch role, subrole, selected range, and character count in one IPC round trip.
        let attributes = [
            kAXRoleAttribute,
            kAXSubroleAttribute,
            kAXSelectedTextRangeAttribute,
            kAXNumberOfCharactersAttribute,
        ] as CFArray
        var valuesRef: CFArray?
        let multiError = AXUIElementCopyMultipleAttributeValues(element, attributes, [], &valuesRef)
        let values = (valuesRef as? [Any]) ?? []
        let role = (values.count > 0 ? values[0] as? String : nil) ?? "?"
        let subrole = values.count > 1 ? values[1] as? String : nil

        if subrole == kAXSecureTextFieldSubrole {
            log.notice(
                "[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: secure field (role=\(role, privacy: .public), \(elapsedMs())ms)"
            )
            return nil
        }

        // Terminals (Terminal.app, Ghostty, etc.) expose their scrollback as a
        // read-only AXTextArea with a caret range, which would make every
        // dictation look mid-sentence. Requiring AXValue to be settable filters
        // out scrollback and static views while keeping real text inputs
        // (TextEdit, Notes, Safari inputs/contenteditable, Messages).
        var valueSettable: DarwinBoolean = false
        let settableError = AXUIElementIsAttributeSettable(
            element, kAXValueAttribute as CFString, &valueSettable)
        guard settableError == .success, valueSettable.boolValue else {
            log.notice(
                "[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: value not settable (role=\(role, privacy: .public), err=\(settableError.rawValue), \(elapsedMs())ms)"
            )
            return nil
        }

        guard values.count > 2,
            let cfRange = extractCFRange(values[2] as CFTypeRef),
            cfRange.location >= 0, cfRange.length >= 0
        else {
            log.notice(
                "[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: no selected text range (role=\(role, privacy: .public), multiErr=\(multiError.rawValue), \(elapsedMs())ms)"
            )
            return nil
        }

        let totalCharacters = values.count > 3 ? (values[3] as? NSNumber)?.intValue : nil

        // Fast path for empty inputs (some fields like Messages report 0 chars
        // and no AXValue until text is typed).
        if cfRange.location == 0, cfRange.length == 0, totalCharacters == 0 {
            let context = CaretContext(before: "", after: "")
            logRead(label: label, phase: phase, role: role, range: cfRange, via: "empty", ms: elapsedMs(), context: context)
            return context
        }

        if let context = readViaStringForRange(
            element: element, range: cfRange, totalCharacters: totalCharacters)
        {
            logRead(label: label, phase: phase, role: role, range: cfRange, via: "strForRange", ms: elapsedMs(), context: context)
            return context
        }

        var valueRef: CFTypeRef?
        let valueError = AXUIElementCopyAttributeValue(
            element, kAXValueAttribute as CFString, &valueRef)
        if valueError == .success, let value = valueRef as? String,
            let context = CaretContext.slice(
                value: value,
                location: cfRange.location,
                length: cfRange.length,
                beforeLimit: beforeLimit,
                afterLimit: afterLimit)
        {
            logRead(label: label, phase: phase, role: role, range: cfRange, via: "value", ms: elapsedMs(), context: context)
            return context
        }

        log.notice(
            "[\(label, privacy: .public)] (\(phase, privacy: .public)) fallback: unreadable text (role=\(role, privacy: .public), range=(\(cfRange.location),\(cfRange.length)), valErr=\(valueError.rawValue), \(elapsedMs())ms)"
        )
        return nil
    }

    /// Reads only the bounded slices before and after `range` using
    /// `kAXStringForRangeParameterizedAttribute`, avoiding full-document IPC
    /// copies on long notes or documents.
    private static func readViaStringForRange(
        element: AXUIElement,
        range: CFRange,
        totalCharacters: Int?
    ) -> CaretContext? {
        let before: String
        if range.location == 0 {
            before = ""
        } else {
            let start = max(0, range.location - beforeLimit)
            let length = range.location - start
            guard let chunk = stringForRange(element: element, location: start, length: length) else {
                return nil
            }
            before = chunk
        }

        let afterStart = range.location + range.length
        let after: String
        if let totalCharacters {
            guard afterStart <= totalCharacters else { return nil }
            let length = min(afterLimit, totalCharacters - afterStart)
            if length == 0 {
                after = ""
            } else {
                guard let chunk = stringForRange(element: element, location: afterStart, length: length)
                else {
                    return nil
                }
                after = chunk
            }
        } else {
            // Without character count, ask for up to `afterLimit`; if the app
            // rejects an out-of-bounds length, fall back to `kAXValueAttribute`.
            guard let chunk = stringForRange(element: element, location: afterStart, length: afterLimit)
            else {
                return nil
            }
            after = chunk
        }

        return CaretContext(before: before, after: after)
    }

    private static func stringForRange(element: AXUIElement, location: Int, length: Int) -> String? {
        var cfRange = CFRange(location: location, length: length)
        guard let axRange = AXValueCreate(.cfRange, &cfRange) else { return nil }
        var result: CFTypeRef?
        let error = AXUIElementCopyParameterizedAttributeValue(
            element, kAXStringForRangeParameterizedAttribute as CFString, axRange, &result)
        guard error == .success, let text = result as? String else { return nil }
        return text
    }

    private static func extractCFRange(_ ref: CFTypeRef) -> CFRange? {
        guard CFGetTypeID(ref) == AXValueGetTypeID() else { return nil }
        let axValue = unsafeDowncast(ref, to: AXValue.self)
        guard AXValueGetType(axValue) == .cfRange else { return nil }
        var range = CFRange(location: 0, length: 0)
        guard AXValueGetValue(axValue, .cfRange, &range) else { return nil }
        return range
    }

    private static func logRead(
        label: String,
        phase: String,
        role: String,
        range: CFRange,
        via: String,
        ms: Int,
        context: CaretContext
    ) {
        let beforePreview = escape(String(context.before.suffix(24)))
        let afterPreview = escape(String(context.after.prefix(24)))
        log.notice(
            "[\(label, privacy: .public)] (\(phase, privacy: .public)) role=\(role, privacy: .public) range=(\(range.location),\(range.length)) via=\(via, privacy: .public) (\(ms)ms) before=\"\(beforePreview, privacy: .public)\" after=\"\(afterPreview, privacy: .public)\""
        )
    }

    private static func escape(_ text: String) -> String {
        text
            .replacingOccurrences(of: "\\", with: "\\\\")
            .replacingOccurrences(of: "\n", with: "\\n")
            .replacingOccurrences(of: "\r", with: "\\r")
            .replacingOccurrences(of: "\t", with: "\\t")
            .replacingOccurrences(of: "\"", with: "\\\"")
    }
}
