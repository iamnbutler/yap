import AppKit
import Core
import os

/// Watches the dictation key and captures inline keystrokes during recording.
///
/// Uses an active `CGEventTap` at `.cgSessionEventTap` so printable keys typed
/// while holding or latching the dictation key can be swallowed and turned back
/// into plain text (stripping the dictation key's modifier, such as Right
/// Command), while real shortcuts (`Cmd+Tab`, `Cmd+C`, `Cmd+Space`, chords)
/// pass straight through to macOS.
///
/// Falls back to read-only `NSEvent` monitors until Accessibility permission is
/// granted, then upgrades to the event tap automatically.
@MainActor
final class PushToTalk {
    enum KeyEvent: Sendable {
        case text(String)
        case backspace(word: Bool)
    }

    var hotkey = Hotkey.rightCommand {
        didSet {
            // Mid-hold, the old key's release would never be heard.
            if hotkey != oldValue, isDown {
                isDown = false
                onUp?()
            }
        }
    }

    var onDown: (() -> Void)?
    var onUp: (() -> Void)?
    var onChord: (() -> Void)?
    /// Returns live recording state when a recording is active, or nil when
    /// idle/transcribing. Called synchronously inside the event tap.
    var recordingContext: (() -> InlineKeyContext?)?
    var onInlineKey: ((KeyEvent) -> Void)?

    private var eventTap: CFMachPort?
    private var runLoopSource: CFRunLoopSource?
    private var fallbackMonitors: [Any] = []
    private var isDown = false
    /// Key codes whose keyDown we swallowed so we also swallow their matching
    /// keyUp instead of leaking orphan releases to the frontmost app.
    private var swallowedKeyCodes: Set<UInt16> = []
    private var deadKeyState: UInt32 = 0
    private let myPID = Int64(ProcessInfo.processInfo.processIdentifier)

    /// `log stream --predicate 'subsystem == "dev.yap.Yap"'` shows each press,
    /// so a press that did nothing can be told from one that was never heard.
    private static let log = Logger(subsystem: "dev.yap.Yap", category: "hotkey")

    /// Global key monitoring and event tapping require Accessibility. Prompts
    /// once if not granted.
    @discardableResult
    static func ensureAccessibilityPermission(prompt: Bool = true) -> Bool {
        // The kAXTrustedCheckOptionPrompt global is not concurrency-safe under
        // Swift 6; its value is this literal.
        let options = ["AXTrustedCheckOptionPrompt": prompt]
        return AXIsProcessTrustedWithOptions(options as CFDictionary)
    }

    func start() {
        if installEventTap() { return }
        installFallbackMonitors()
    }

    /// Retries installing the active event tap after Accessibility is granted.
    func ensureEventTap() {
        guard eventTap == nil else { return }
        if installEventTap() {
            removeFallbackMonitors()
        }
    }

    /// Resets transient dead-key state at the start or end of a recording.
    func resetTypingState() {
        deadKeyState = 0
    }

    private func installEventTap() -> Bool {
        guard eventTap == nil else { return true }

        let mask: CGEventMask =
            (1 << CGEventType.flagsChanged.rawValue)
            | (1 << CGEventType.keyDown.rawValue)
            | (1 << CGEventType.keyUp.rawValue)
        let userInfo = Unmanaged.passUnretained(self).toOpaque()

        guard
            let tap = CGEvent.tapCreate(
                tap: .cgSessionEventTap,
                place: .headInsertEventTap,
                options: .defaultTap,
                eventsOfInterest: mask,
                callback: { _, type, event, userInfo in
                    guard let userInfo else { return Unmanaged.passUnretained(event) }
                    let monitor = Unmanaged<PushToTalk>.fromOpaque(userInfo).takeUnretainedValue()
                    let sourcePID = event.getIntegerValueField(.eventSourceUnixProcessID)
                    let keyCode = UInt16(event.getIntegerValueField(.keyboardEventKeycode))
                    let flags = event.flags.rawValue
                    let isRepeat = event.getIntegerValueField(.keyboardEventAutorepeat) != 0
                    let swallow = MainActor.assumeIsolated {
                        monitor.handleTap(
                            type: type,
                            sourcePID: sourcePID,
                            keyCode: keyCode,
                            flags: flags,
                            isRepeat: isRepeat)
                    }
                    return swallow ? nil : Unmanaged.passUnretained(event)
                },
                userInfo: userInfo)
        else {
            Self.log.info("CGEventTap unavailable; falling back to NSEvent monitors")
            return false
        }

        let source = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, tap, 0)
        CFRunLoopAddSource(CFRunLoopGetMain(), source, .commonModes)
        CGEvent.tapEnable(tap: tap, enable: true)
        eventTap = tap
        runLoopSource = source
        Self.log.info("CGEventTap active")
        return true
    }

    private func installFallbackMonitors() {
        guard fallbackMonitors.isEmpty else { return }
        let handler: (NSEvent) -> Void = { [weak self] in self?.handleFallback($0) }
        let events: NSEvent.EventTypeMask = [.flagsChanged, .keyDown, .keyUp]
        fallbackMonitors = [
            NSEvent.addGlobalMonitorForEvents(matching: events, handler: handler),
            NSEvent.addLocalMonitorForEvents(matching: events) { handler($0); return $0 },
        ].compactMap { $0 }
    }

    private func removeFallbackMonitors() {
        for monitor in fallbackMonitors { NSEvent.removeMonitor(monitor) }
        fallbackMonitors.removeAll()
    }

    /// Handles a tap event on the main run loop. Returns `true` to swallow it.
    private func handleTap(
        type: CGEventType,
        sourcePID: Int64,
        keyCode: UInt16,
        flags: UInt64,
        isRepeat: Bool
    ) -> Bool {
        if type == .tapDisabledByTimeout || type == .tapDisabledByUserInput {
            if let eventTap { CGEvent.tapEnable(tap: eventTap, enable: true) }
            Self.log.info("CGEventTap re-enabled after timeout")
            return false
        }

        // Never intercept events synthesized by Yap itself (TextInjector).
        if sourcePID == myPID {
            return false
        }

        let ours = keyCode == hotkey.keyCode

        switch type {
        case .flagsChanged:
            if ours, let flag = hotkey.modifierFlag {
                set(down: UInt(truncatingIfNeeded: flags) & flag != 0)
            }
            return false

        case .keyDown:
            if ours && !hotkey.isModifier {
                if !isRepeat { set(down: true) }
                return false
            }

            if let context = recordingContext?() {
                let action = InlineKeyPolicy.decide(
                    hotkey: hotkey,
                    keyCode: keyCode,
                    flags: flags,
                    isHotkeyDown: isDown,
                    context: context)
                switch action {
                case .passThrough(let chord):
                    if chord {
                        Self.log.info("Chord: key \(keyCode) during the hold")
                        onChord?()
                    }
                    return false

                case .backspace(let word):
                    swallowedKeyCodes.insert(keyCode)
                    deadKeyState = 0
                    onInlineKey?(.backspace(word: word))
                    return true

                case .type:
                    let stripHotkey = !context.isLatched && isDown && hotkey.isModifier
                    let modifiers = InlineKeyPolicy.carbonModifiers(
                        flags: flags, hotkey: hotkey, stripHotkey: stripHotkey)
                    switch KeyboardLayout.translate(
                        keyCode: keyCode, carbonModifiers: modifiers, deadKeyState: &deadKeyState)
                    {
                    case .deadKey:
                        swallowedKeyCodes.insert(keyCode)
                        return true
                    case .text(let string):
                        swallowedKeyCodes.insert(keyCode)
                        onInlineKey?(.text(string))
                        return true
                    case .none:
                        if !context.isLatched && isDown {
                            Self.log.info("Chord: unmapped key \(keyCode) during the hold")
                            onChord?()
                        }
                        return false
                    }
                }
            } else if isDown {
                Self.log.info("Chord: key \(keyCode) during the hold")
                onChord?()
            }
            return false

        case .keyUp:
            if swallowedKeyCodes.remove(keyCode) != nil {
                return true
            }
            if ours && !hotkey.isModifier {
                set(down: false)
            }
            return false

        default:
            return false
        }
    }

    private func handleFallback(_ event: NSEvent) {
        let ours = event.keyCode == hotkey.keyCode
        switch event.type {
        case .flagsChanged:
            guard ours, let flag = hotkey.modifierFlag else { return }
            set(down: event.modifierFlags.rawValue & flag != 0)
        case .keyDown where ours && !hotkey.isModifier:
            guard !event.isARepeat else { return }
            set(down: true)
        case .keyUp where ours && !hotkey.isModifier:
            set(down: false)
        case .keyDown where isDown:
            Self.log.info("Chord: key \(event.keyCode) during the hold")
            onChord?()
        default:
            break
        }
    }

    private func set(down: Bool) {
        guard down != isDown else { return }
        isDown = down
        Self.log.info("\(self.hotkey.name, privacy: .public) \(down ? "down" : "up", privacy: .public)")
        down ? onDown?() : onUp?()
    }
}
