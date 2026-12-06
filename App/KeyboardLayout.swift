import Carbon.HIToolbox
import Foundation

/// Translates a hardware key code plus stripped Carbon modifiers back into
/// plain text under the user's active keyboard layout.
///
/// Used while holding a modifier dictation key (such as Right Command) so
/// keystrokes become plain characters instead of shortcuts, while preserving
/// Shift, Caps Lock, Option, and dead-key accents.
@MainActor
enum KeyboardLayout {
    enum Translation {
        /// A dead key (such as Option+E) was consumed; wait for the next key.
        case deadKey
        /// Printable characters to insert.
        case text(String)
        /// Nothing printable (control character or unmapped key).
        case none
    }

    static func translate(
        keyCode: UInt16,
        carbonModifiers: UInt32,
        deadKeyState: inout UInt32
    ) -> Translation {
        guard let layout = currentLayoutData() else { return .none }
        guard let rawPtr = CFDataGetBytePtr(layout) else { return .none }
        let keyLayout = UnsafeRawPointer(rawPtr).assumingMemoryBound(to: UCKeyboardLayout.self)

        var chars = [UniChar](repeating: 0, count: 8)
        var length = 0
        let status = UCKeyTranslate(
            keyLayout,
            keyCode,
            UInt16(kUCKeyActionDown),
            carbonModifiers,
            UInt32(LMGetKbdType()),
            0,
            &deadKeyState,
            chars.count,
            &length,
            &chars)
        guard status == noErr else {
            deadKeyState = 0
            return .none
        }
        if length == 0 {
            return deadKeyState != 0 ? .deadKey : .none
        }
        let string = String(utf16CodeUnits: chars, count: length)
        guard isPrintable(string) else { return .none }
        return .text(string)
    }

    private static func currentLayoutData() -> CFData? {
        if let source = TISCopyCurrentKeyboardLayoutInputSource()?.takeRetainedValue(),
            let raw = TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData)
        {
            return Unmanaged<CFData>.fromOpaque(raw).takeUnretainedValue()
        }
        // CJK and other IMEs don't expose a uchr table directly; fall back to
        // the active ASCII-capable layout.
        if let source = TISCopyCurrentASCIICapableKeyboardLayoutInputSource()?.takeRetainedValue(),
            let raw = TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData)
        {
            return Unmanaged<CFData>.fromOpaque(raw).takeUnretainedValue()
        }
        return nil
    }

    private static func isPrintable(_ string: String) -> Bool {
        guard !string.isEmpty else { return false }
        for scalar in string.unicodeScalars {
            // Reject ASCII control characters, DEL, and macOS Private Use Area
            // function/navigation key codes (0xF700..0xF8FF).
            if scalar.value < 0x20 || scalar.value == 0x7F { return false }
            if (0xF700...0xF8FF).contains(scalar.value) { return false }
        }
        return true
    }
}
