@preconcurrency import AVFoundation
import AppKit
import Core
import Observation
import Synchronization

/// Hold the key (Right Command unless config.json says otherwise), speak, release: the clip is
/// transcribed and Yap types the text into whatever app was frontmost when the key went down.
///
/// Or tap it: a press shorter than `tapLimit` latches the recording on, hands
/// free, and the next tap sends it. Holding a key through a long thought is
/// tiring, and one key with two gestures needs no mode setting.
///
/// Transcribed by `config.engine`: on this Mac (SpeechAnalyzer) or by OpenAI,
/// which is better on technical speech, and either falls back to the other
/// when it fails. Then cleaned up by `config.cleanup`: Apple Intelligence, an
/// OpenAI model, or nothing.
@MainActor
@Observable
final class Yap {
    enum State: String {
        case idle, recording, transcribing
    }

    private(set) var state: State = .idle
    private(set) var detail = ""
    /// Recording hands free, after a tap, rather than for as long as the key
    /// is held.
    private(set) var latched = false

    /// The dictation key's name, for the menu and status text.
    private(set) var keyName = Hotkey.rightCommand.name

    private var ready: String { "Hold \(keyName) to dictate, or tap to start and tap to send" }

    /// The newest transcripts, newest first, whether or not they are kept on
    /// disk. What the menu copies from.
    private(set) var recent: [Transcript] = []
    static let recentLimit = 5

    /// Re-read before every clip, so a hand edit to config.json applies to the
    /// next dictation; the menu writes it back through `keepsTranscripts`.
    private(set) var config: Config

    var engine: Config.Engine {
        get { config.engine }
        set {
            config.engine = newValue
            do { try config.save() } catch { detail = "Couldn't save settings: \(error.localizedDescription)" }
            if newValue == .onDevice { prepareSpeechModel() }
        }
    }

    var cleanup: Config.Cleanup {
        get { config.cleanup }
        set {
            config.cleanup = newValue
            do { try config.save() } catch { detail = "Couldn't save settings: \(error.localizedDescription)" }
        }
    }

    /// Whether Apple's speech model for this language is on the Mac; nil
    /// until checked.
    private(set) var speechModel: OnDeviceTranscription.Availability?
    /// Why Apple Intelligence can't clean up transcripts, or nil when it can.
    /// Re-read when the menu opens: it changes in System Settings.
    private(set) var refinerUnavailable: String?
    /// Whether there is an OpenAI key, which its engine and clean-up need.
    private(set) var hasOpenAIKey = false
    @ObservationIgnored private var installing = false

    var keepsTranscripts: Bool {
        get { config.keepTranscripts }
        set {
            config.keepTranscripts = newValue
            do { try config.save() } catch { detail = "Couldn't save settings: \(error.localizedDescription)" }
        }
    }

    @ObservationIgnored private let log = TranscriptLog()

    var enabled: Bool {
        didSet {
            UserDefaults.standard.set(enabled, forKey: Self.enabledKey)
            if !enabled { cancel() }
        }
    }

    /// Press Return after typing, so the dictation is sent rather than left to
    /// review.
    var submits: Bool {
        didSet { UserDefaults.standard.set(submits, forKey: Self.submitsKey) }
    }

    private static let enabledKey = "enabled"
    private static let submitsKey = "submits"
    /// Overrides the model: `defaults write dev.yap.Yap model ...`. Spellings
    /// live in `DictationDictionary.file`, not here.
    private static let modelKey = "model"

    /// 16 kHz mono PCM16 is what the transcription models resample to anyway;
    /// sending more is upload time for nothing.
    private static let sampleRate = 16000.0
    /// A press shorter than this is a tap, which latches the recording on.
    private static let tapLimit = Duration.milliseconds(300)
    /// Shorter than this is not worth a round trip.
    private static let minimumSeconds = 0.3
    /// A latched recording sends itself after this. Ten minutes of 16 kHz
    /// PCM16 is about 19 MB, under the endpoint's 25 MB limit, and a latch
    /// that is still on after that long was most likely forgotten.
    private static let latchLimit = Duration.seconds(600)
    /// Peak below this is a room with nobody talking. Transcription models fill
    /// silence with stock phrases ("Thank you."), and typing one into a prompt
    /// is worse than typing nothing.
    private static let silencePeak: Int16 = 500

    @ObservationIgnored private let key = PushToTalk()
    @ObservationIgnored private let capture = AudioCapture()
    @ObservationIgnored private let recorder = PCMRecorder()
    @ObservationIgnored private lazy var overlay = Overlay { [recorder] in recorder.level }
    /// Transcribes chunks for the overlay while recording. Display only: the
    /// typed text always comes from the whole clip.
    @ObservationIgnored private var live: Task<Void, Never>?
    /// Transcribes on the Mac as you talk, when that is the engine; its
    /// preview feeds the overlay, and its result is what gets typed.
    @ObservationIgnored private var clip: OnDeviceClip?
    /// Tracks inline typed runs and segmented transcription for the active
    /// recording.
    @ObservationIgnored private var inline: InlineSession?
    @ObservationIgnored private var demo: Overlay?
    @ObservationIgnored private var target: NSRunningApplication?
    /// Caret context captured at key-down as a fallback if the target app loses
    /// focus before typing; a fresh read right before typing takes precedence.
    @ObservationIgnored private var contextSnapshot: Task<CaretContext?, Never>?
    @ObservationIgnored private var chorded = false
    @ObservationIgnored private var pressedAt = ContinuousClock.now
    /// Bumped by every recording, so the latch limit never ends a newer one.
    @ObservationIgnored private var recording = 0
    /// Bumped by a cancel, so a transcript already in flight is dropped
    /// instead of typed. Not by a new press: dictating again while the last
    /// clip is still transcribing must not lose it.
    @ObservationIgnored private var turn = 0

    init() {
        let defaults = UserDefaults.standard
        defaults.register(defaults: [Self.enabledKey: true, Self.submitsKey: false])
        enabled = defaults.bool(forKey: Self.enabledKey)
        submits = defaults.bool(forKey: Self.submitsKey)

        config = Config()
        reloadConfig()
        if config.keepTranscripts {
            log.prune(keepingDays: config.retentionDays)
            recent = log.recent(Self.recentLimit)
        }
    }

    func copy(_ transcript: Transcript) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(transcript.text, forType: .string)
    }

    func openTranscriptsFolder() {
        try? FileManager.default.createDirectory(
            at: log.directory, withIntermediateDirectories: true,
            attributes: [.posixPermissions: 0o700])
        NSWorkspace.shared.open(log.directory)
    }

    /// Saves the OpenAI key to the login Keychain item Yap reads, changing
    /// it in place when it exists so `security` can still read it too.
    func setOpenAIKey(_ key: String) {
        do {
            try Secrets.keychainItem.save(key)
            hasOpenAIKey = Secrets.hasOpenAIAPIKey()
            detail = "Saved the OpenAI key to the Keychain"
        } catch {
            detail = "Couldn't save the OpenAI key: \(error.localizedDescription)"
        }
    }

    /// Writes the defaults out first if there is no file yet, so there is
    /// always something to edit.
    func openConfig() {
        if !FileManager.default.fileExists(atPath: Config.file.path) {
            try? config.save()
        }
        NSWorkspace.shared.open(Config.file)
    }

    /// Kept before anything else can go wrong with it. Typing is the step that
    /// fails (a focus change, an app that will not come forward), and a long
    /// dictation lost to that is the reason this exists.
    private func remember(_ transcript: Transcript) {
        recent.insert(transcript, at: 0)
        recent = Array(recent.prefix(Self.recentLimit))
        guard config.keepTranscripts else { return }
        do {
            try log.append(transcript)
            log.prune(keepingDays: config.retentionDays)
        } catch {
            detail = "Couldn't save the transcript: \(error.localizedDescription)"
        }
    }

    /// Without Accessibility the key monitor hears nothing and typing is
    /// refused, so the menu says so rather than looking merely inert.
    private(set) var trusted = false

    func start() {
        trusted = PushToTalk.ensureAccessibilityPermission()
        // A native menu has no "on open" hook to re-measure from, so poll
        // until the grant lands; the warning item disappears when it does.
        if !trusted {
            Task {
                while !trusted {
                    try? await Task.sleep(for: .seconds(2))
                    refreshTrust()
                }
            }
        }
        // YAP_OVERLAY_DEMO=1 plays the overlay on a loop with made-up audio,
        // to look at it without talking.
        if ProcessInfo.processInfo.environment["YAP_OVERLAY_DEMO"] != nil {
            demo = Overlay.demo()
        }
        key.onDown = { [weak self] in self?.begin() }
        key.onUp = { [weak self] in self?.end() }
        key.onChord = { [weak self] in self?.chorded = true }
        key.recordingContext = { [weak self] in
            guard let self, self.state == .recording, let inline = self.inline else { return nil }
            let held = Self.seconds(self.pressedAt.duration(to: .now))
            return inline.keyContext(recorder: self.recorder, latched: self.latched, heldSeconds: held)
        }
        key.onInlineKey = { [weak self] event in self?.handleInlineKey(event) }
        key.start()
        watchConfig()
        refreshModels()
        if config.engine == .onDevice { prepareSpeechModel() }
    }

    /// Downloads Apple's speech model for this language if the Mac doesn't
    /// have it. Only on-device needs it, so only then.
    func prepareSpeechModel() {
        guard !installing else { return }
        installing = true
        Task {
            defer { installing = false }
            speechModel = await OnDeviceTranscription.availability()
            guard speechModel == .downloadable || speechModel == .downloading else { return }
            speechModel = .downloading
            do {
                try await OnDeviceTranscription.install()
            } catch {
                detail = "Couldn't download the speech model: \(error.localizedDescription)"
            }
            speechModel = await OnDeviceTranscription.availability()
        }
    }

    /// Re-measured when the menu opens, like Accessibility.
    func refreshModels() {
        refinerUnavailable = Refiner.unavailableReason
        hasOpenAIKey = Secrets.hasOpenAIAPIKey()
        guard !installing else { return }
        Task { speechModel = await OnDeviceTranscription.availability() }
    }

    /// Reads config.json and applies it: the key changes at once, everything
    /// else at the next dictation. A file that won't parse, or a key name Yap
    /// doesn't know, keeps the last good setting and says so in the menu.
    private func reloadConfig() {
        let loaded: Config
        do {
            loaded = try Config.load()
        } catch {
            detail = "config.json won't parse, keeping the last settings: \(error.localizedDescription)"
            return
        }
        config = loaded
        guard let hotkey = loaded.hotkey else {
            detail = "config.json: no key called \"\(loaded.key)\", still using \(keyName)"
            return
        }
        key.hotkey = hotkey
        keyName = hotkey.name
        if state == .idle { detail = ready }
    }

    /// Polls config.json's modification date, so a hand edit applies without
    /// a relaunch, and Apple Intelligence, which is turned on in System
    /// Settings. A file watch would miss editors that save in place, and a
    /// stat every two seconds costs nothing.
    private func watchConfig() {
        let modified = { () -> Date? in
            try? FileManager.default.attributesOfItem(atPath: Config.file.path)[.modificationDate]
                as? Date
        }
        var last = modified()
        Task { [weak self] in
            while true {
                try? await Task.sleep(for: .seconds(2))
                guard let self else { return }
                self.refinerUnavailable = Refiner.unavailableReason
                self.hasOpenAIKey = Secrets.hasOpenAIAPIKey()
                let now = modified()
                guard now != last else { continue }
                last = now
                self.reloadConfig()
            }
        }
    }

    /// Re-measured when the menu opens: you have often just come back from
    /// System Settings.
    func refreshTrust() {
        trusted = PushToTalk.ensureAccessibilityPermission(prompt: false)
        if trusted { key.ensureEventTap() }
    }

    private func begin() {
        guard enabled else { return }
        chorded = false
        pressedAt = .now
        // The press that will end a latched recording; key-up does the rest.
        guard state != .recording else { return }

        key.ensureEventTap()
        key.resetTypingState()
        recording += 1
        target = NSWorkspace.shared.frontmostApplication
        contextSnapshot?.cancel()
        if let target {
            let pid = target.processIdentifier
            let name = target.localizedName
            contextSnapshot = Task {
                await CaretContextReader.read(from: pid, appName: name, phase: "key-down")
            }
        } else {
            contextSnapshot = nil
        }
        recorder.reset()

        guard
            let format = AVAudioFormat(
                commonFormat: .pcmFormatInt16, sampleRate: Self.sampleRate, channels: 1,
                interleaved: true)
        else { return }
        do {
            try capture.start(format: format) { [recorder] buffer in
                recorder.append(buffer)
            }
            state = .recording
            detail = "Listening…"
            let terms = DictationDictionary.load().terms
            let session = InlineSession(
                sampleRate: Self.sampleRate, silencePeak: Self.silencePeak,
                minimumSeconds: Self.minimumSeconds, format: format,
                terms: terms, engine: config.engine)
            inline = session
            if config.overlay { overlay.begin(recording) }
            if config.engine == .onDevice {
                let shown = recording
                let showing = config.overlay
                clip = OnDeviceClip(
                    recorder: recorder, format: format, terms: terms
                ) { [weak self] text in
                    guard let self, self.recording == shown, self.state == .recording else { return }
                    session.setSpokenPreview(text, segment: 0)
                    guard showing else { return }
                    if session.hasTyped {
                        self.overlay.update(shown, segments: session.previewSegments())
                    } else {
                        self.overlay.update(shown, text: text)
                    }
                }
            } else if config.overlay {
                startLive()
            }
        } catch {
            contextSnapshot?.cancel()
            contextSnapshot = nil
            detail = "Microphone failed: \(error.localizedDescription)"
            state = .idle
        }
    }

    private func handleInlineKey(_ event: PushToTalk.KeyEvent) {
        guard state == .recording, let session = inline else { return }
        let shown = recording
        let showing = config.overlay
        session.handleKey(
            event,
            recorder: recorder,
            takeInitialClip: {
                let initial = self.clip
                self.clip = nil
                return initial
            },
            onPreview: { [weak self] segments in
                guard showing, let self, self.recording == shown, self.state == .recording else { return }
                self.overlay.update(shown, segments: segments)
            })
    }

    private func end() {
        guard state == .recording else { return }
        if chorded {
            // A shortcut. Mid-latch it is just you using the keyboard, and the
            // recording carries on; otherwise there was never a dictation.
            if latched { return }
            capture.stop()
            recorder.reset()
            contextSnapshot?.cancel()
            contextSnapshot = nil
            stopLive()
            return finish(ready)
        }
        if !latched, pressedAt.duration(to: .now) < Self.tapLimit {
            latched = true
            detail = "Recording hands free. Tap \(keyName) to send."
            NSSound(named: "Tink")?.play()
            overlay.update(recording, phase: .handsFree)
            let recording = recording
            Task {
                try? await Task.sleep(for: Self.latchLimit)
                guard recording == self.recording, latched, state == .recording else { return }
                send()
            }
            return
        }
        send()
    }

    private func send() {
        if latched {
            latched = false
            NSSound(named: "Pop")?.play()
        }
        capture.stop()
        live?.cancel()
        live = nil
        let clip = clip
        self.clip = nil
        let contextSnapshot = contextSnapshot
        self.contextSnapshot = nil
        let inline = inline
        self.inline = nil
        key.resetTypingState()
        let hasTyped = inline?.hasTyped == true
        let sendJob = hasTyped ? inline?.finishForSend() : nil
        if !hasTyped { inline?.cancel() }
        state = .idle
        let samples = recorder.take()
        let seconds = Double(samples.count) / 2 / Self.sampleRate
        let shown = recording
        let overlay = overlay

        if !hasTyped {
            guard seconds >= Self.minimumSeconds else {
                clip?.cancel()
                contextSnapshot?.cancel()
                overlay.hide(shown)
                return finish("Too short to send")
            }
            guard PCMRecorder.peak(of: samples) >= Self.silencePeak else {
                clip?.cancel()
                contextSnapshot?.cancel()
                overlay.hide(shown)
                return finish("Heard nothing")
            }
        }
        guard let pid = target?.processIdentifier else {
            clip?.cancel()
            sendJob?.cancelClips()
            contextSnapshot?.cancel()
            overlay.hide(shown)
            return finish("No app to type into")
        }

        state = .transcribing
        overlay.update(shown, phase: .transcribing)
        detail = "Transcribing \(String(format: "%.1f", seconds))s…"
        let turn = turn
        let defaults = UserDefaults.standard
        let model = defaults.string(forKey: Self.modelKey) ?? OpenAITranscription.defaultModel
        // Read per clip, like the key, so an edit applies to the next dictation.
        let dictionary = DictationDictionary.load()
        let submits = submits
        let app = target?.localizedName
        let config = config

        let onDevice = { () async throws -> String in
            let heard =
                if let clip {
                    try await clip.finish(samples)
                } else {
                    try await OnDeviceTranscription.transcribe(
                        pcm16: samples, sampleRate: Self.sampleRate, terms: dictionary.terms)
                }
            return dictionary.apply(to: heard)
        }
        let openAI = { () async throws -> String in
            // Read per clip, so a key changed in the Keychain needs no relaunch.
            let client = OpenAITranscription(
                apiKey: try Secrets.openAIAPIKey(), model: model, prompt: dictionary.prompt)
            let heard = try await client.transcribe(
                wav: WAV.pcm16(samples, sampleRate: Int(Self.sampleRate)))
            return dictionary.apply(to: heard)
        }
        // The chosen engine, then the other: the clip was loud enough to be
        // speech, so an empty result is a failure worth a second opinion.
        let engines: [(Config.Engine, () async throws -> String)] =
            config.engine == .onDevice
            ? [(.onDevice, onDevice), (.openAI, openAI)] : [(.openAI, openAI), (.onDevice, onDevice)]

        Task {
            do {
                let started = ContinuousClock.now
                var failure: (any Error)?
                var text = ""
                var used = config.engine
                if let sendJob {
                    (text, used, failure) = try await sendJob.transcribe(
                        samples: samples, primary: config.engine, dictionary: dictionary,
                        model: model, cleanup: config.cleanup
                    ) { self.detail = $0 }
                } else {
                    for (engine, transcribe) in engines {
                        do {
                            text = try await transcribe().trimmingCharacters(in: .whitespacesAndNewlines)
                            used = engine
                            if !text.isEmpty { break }
                        } catch {
                            if failure == nil { failure = error }
                        }
                    }
                    guard !text.isEmpty else {
                        overlay.hide(shown)
                        if let failure { throw failure }
                        return finish("Heard nothing")
                    }
                    if config.cleanup != .off {
                        detail = "Cleaning up…"
                        let refined = await Refiner.refine(
                            text, terms: dictionary.terms, with: config.cleanup,
                            // Only for OpenAI's clean-up: reading the Keychain
                            // can ask the user, and Apple Intelligence needs no key.
                            apiKey: config.cleanup == .openAIFast || config.cleanup == .openAISmart
                                ? try? Secrets.openAIAPIKey() : nil)
                        // Fixes again after: the refiner may respell a word they fix.
                        text = dictionary.apply(to: refined).trimmingCharacters(in: .whitespacesAndNewlines)
                    }
                }
                guard !text.isEmpty else {
                    overlay.hide(shown)
                    if let failure { throw failure }
                    return finish("Heard nothing")
                }
                let elapsed = started.duration(to: .now)

                var transcript = Transcript(text: text, app: app)
                // Cancelled while in flight: not typed, but still kept.
                guard turn == self.turn else {
                    contextSnapshot?.cancel()
                    return remember(transcript)
                }
                overlay.update(shown, text: text)
                // Apply context rules after Refiner + dictionary rather than
                // feeding surrounding text into the LLM: works when cleanup is
                // off or rejected by Refiner.accepts, never leaks document text
                // to OpenAI, and uses fresh caret context right before typing.
                let liveContext = await CaretContextReader.read(
                    from: pid, appName: app, phase: "pre-type")
                let caretContext: CaretContext?
                if let liveContext {
                    contextSnapshot?.cancel()
                    caretContext = liveContext
                } else if let contextSnapshot {
                    caretContext = await contextSnapshot.value
                } else {
                    caretContext = nil
                }
                guard turn == self.turn else { return remember(transcript) }
                let protectedTerms =
                    dictionary.terms
                    + dictionary.fixes.map(\.written)
                    + (sendJob?.buffer.runs.map(\.text) ?? [])
                let toType = CaretContext.format(
                    text, in: caretContext, submit: submits, protectedTerms: protectedTerms)
                do {
                    try await TextInjector.type(toType, into: pid, submit: submits)
                    transcript.typed = true
                    overlay.update(shown, phase: .typed)
                    overlay.hide(shown, after: .seconds(1.5))
                    let how =
                        used == config.engine
                        ? used == .onDevice ? "on this Mac" : "round trip"
                        : Self.fellBack(to: used, after: failure)
                    finish("Typed \(text.count) characters (\(Self.format(elapsed)) \(how))")
                } catch {
                    NSSound(named: "Basso")?.play()
                    overlay.update(shown, phase: .failed)
                    overlay.hide(shown, after: .seconds(4))
                    finish("Couldn't type it (\(error.localizedDescription)). It's in Recent Transcripts.")
                }
                remember(transcript)
            } catch {
                overlay.hide(shown)
                guard turn == self.turn else { return }
                finish(error.localizedDescription)
            }
        }
    }

    /// Every quarter second, cuts what has been said since the last cut at a
    /// pause and transcribes it, appending to the overlay's text.
    ///
    /// One chunk at a time, so they arrive in order. If one is slow, the next
    /// takes everything since, up to the longest chunk, which is also better
    /// context for the model.
    private func startLive() {
        live?.cancel()
        let shown = recording
        let model = UserDefaults.standard.string(forKey: Self.modelKey)
            ?? OpenAITranscription.defaultModel
        let dictionary = DictationDictionary.load()
        live = Task { [weak self] in
            var offset = 0
            var heard: [String] = []
            while !Task.isCancelled {
                try? await Task.sleep(for: .milliseconds(250))
                guard let self, self.recording == shown, self.state == .recording else { return }

                let segment: Int
                let chunk: Data
                let nextOffset: Int
                if let session = self.inline, session.hasTyped {
                    switch session.liveSpan(from: offset) {
                    case .skipTo(let target):
                        offset = target
                        continue
                    case .flushBeforeRun(let seg, let endByte, let afterRun):
                        segment = seg
                        chunk = self.recorder.recorded(in: offset..<endByte)
                        nextOffset = afterRun
                    case .open(let seg):
                        var pending = self.recorder.recorded(after: offset)
                        var taken = 0
                        while let cut = Chunker.boundary(in: pending, sampleRate: Self.sampleRate) {
                            taken += cut * 2
                            pending = pending.subdata(in: cut * 2..<pending.count)
                        }
                        guard taken > 0 else { continue }
                        segment = seg
                        chunk = Data(self.recorder.recorded(after: offset).prefix(taken))
                        nextOffset = offset + taken
                    }
                } else {
                    var pending = self.recorder.recorded(after: offset)
                    var taken = 0
                    while let cut = Chunker.boundary(in: pending, sampleRate: Self.sampleRate) {
                        taken += cut * 2
                        pending = pending.subdata(in: cut * 2..<pending.count)
                    }
                    guard taken > 0 else { continue }
                    segment = 0
                    chunk = Data(self.recorder.recorded(after: offset).prefix(taken))
                    nextOffset = offset + taken
                }
                offset = nextOffset
                self.overlay.mark(shown, at: Double(offset) / 2 / Self.sampleRate)
                guard Double(chunk.count) / 2 / Self.sampleRate >= Self.minimumSeconds,
                    PCMRecorder.peak(of: chunk) >= Self.silencePeak,
                    let apiKey = try? Secrets.openAIAPIKey()
                else { continue }

                let previous = self.inline?.livePromptContext(before: segment) ?? heard.joined(separator: " ")
                let client = OpenAITranscription(
                    apiKey: apiKey, model: model,
                    prompt: Self.livePrompt(dictionary, after: previous))
                guard
                    let text = try? await client.transcribe(
                        wav: WAV.pcm16(chunk, sampleRate: Int(Self.sampleRate)))
                else { continue }
                let fixed = dictionary.apply(to: text).trimmingCharacters(in: .whitespacesAndNewlines)
                guard !Task.isCancelled, self.recording == shown, !fixed.isEmpty else { continue }
                heard.append(fixed)
                if let session = self.inline {
                    session.appendOpenAIPreview(fixed, segment: segment)
                    if session.hasTyped {
                        self.overlay.update(shown, segments: session.previewSegments())
                    } else {
                        self.overlay.update(shown, text: heard.joined(separator: " "))
                    }
                } else {
                    self.overlay.update(shown, text: heard.joined(separator: " "))
                }
            }
        }
    }

    private func stopLive() {
        live?.cancel()
        live = nil
        clip?.cancel()
        clip = nil
        inline?.cancel()
        inline = nil
        key.resetTypingState()
        overlay.hide(recording)
    }

    /// The dictionary prompt plus the end of what came before, so a chunk
    /// that starts mid-sentence is read as the rest of it.
    private static func livePrompt(_ dictionary: DictationDictionary, after previous: String)
        -> String?
    {
        guard !previous.isEmpty else { return dictionary.prompt }
        let context = "Continues from: \"" + previous.suffix(200) + "\""
        return [dictionary.prompt, context].compactMap { $0 }.joined(separator: " ")
    }

    private func cancel() {
        turn += 1
        latched = false
        contextSnapshot?.cancel()
        contextSnapshot = nil
        if state == .recording { capture.stop() }
        stopLive()
        state = .idle
        detail = ready
    }

    /// Ends a clip. A transcript can land after the next recording has
    /// started, and must not knock that one back to idle.
    private func finish(_ detail: String) {
        self.detail = detail
        if state != .recording { state = .idle }
    }

    private static func fellBack(to engine: Config.Engine, after failure: (any Error)?) -> String {
        let reason = failure.map { ": \($0.localizedDescription)" } ?? ""
        return switch engine {
        case .openAI: "by OpenAI, on-device failed\(reason)"
        case .onDevice: "on this Mac, OpenAI failed\(reason)"
        }
    }

    private static func format(_ duration: Duration) -> String {
        let ms = duration.components.seconds * 1000
            + duration.components.attoseconds / 1_000_000_000_000_000
        return "\(ms)ms"
    }

    private static func seconds(_ duration: Duration) -> Double {
        Double(duration.components.seconds) + Double(duration.components.attoseconds) / 1e18
    }
}
