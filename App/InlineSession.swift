@preconcurrency import AVFoundation
import Core
import Foundation

/// Coordinates inline typing for a single recording: captures keystrokes in
/// audio-timeline order, hands off live `OnDeviceClip` segments around typed
/// runs, keeps the overlay preview ordered, and runs segmented transcription
/// with primary/fallback engines and protected LLM clean-up.
@MainActor
final class InlineSession {
    let sampleRate: Double
    let silencePeak: Int16
    let minimumSeconds: Double
    private let format: AVAudioFormat
    private let terms: [String]
    private let engine: Config.Engine

    private(set) var buffer = InlineTypingBuffer()
    var hasTyped: Bool { !buffer.isEmpty }

    private var spokenPreviews: [Int: String] = [:]
    private var openAIChunks: [Int: [String]] = [:]

    /// Live on-device clips already frozen when a typed run started, keyed by
    /// their exact audio byte range so Backspace-merged timelines never reuse a
    /// stale slice.
    private var frozenClips: [Range<Int>: Task<String, any Error>] = [:]
    /// Currently streaming post-typing on-device clip, if speech has resumed.
    private var activeClip: (segmentIndex: Int, startByte: Int, clip: OnDeviceClip)?
    private var speechWatcher: Task<Void, Never>?

    init(
        sampleRate: Double,
        silencePeak: Int16,
        minimumSeconds: Double,
        format: AVAudioFormat,
        terms: [String],
        engine: Config.Engine
    ) {
        self.sampleRate = sampleRate
        self.silencePeak = silencePeak
        self.minimumSeconds = minimumSeconds
        self.format = format
        self.terms = terms
        self.engine = engine
    }

    /// Snapshot of recording state for the synchronous key event tap.
    func keyContext(
        recorder: PCMRecorder, latched: Bool, heldSeconds: Double
    ) -> InlineKeyContext {
        let speechSinceLast: Bool
        let hasSpeech: Bool
        if let prevEnd = buffer.lastEndByte {
            let tail = recorder.recorded(after: prevEnd)
            speechSinceLast = SpeechDetector.containsSpeech(in: tail, sampleRate: sampleRate)
            hasSpeech = true
        } else {
            speechSinceLast = false
            hasSpeech = SpeechDetector.containsSpeech(
                in: recorder.recorded(after: 0), sampleRate: sampleRate)
        }
        return InlineKeyContext(
            isLatched: latched,
            heldSeconds: heldSeconds,
            hasSpeech: hasSpeech,
            hasActiveTypedRun: !buffer.isEmpty && !speechSinceLast,
            hasAnyTypedText: !buffer.isEmpty)
    }

    /// Updates live spoken preview text for `segment` (used by on-device live
    /// transcription).
    func setSpokenPreview(_ text: String, segment: Int) {
        spokenPreviews[segment] = text
    }

    /// Appends a live OpenAI preview chunk for `segment`.
    func appendOpenAIPreview(_ text: String, segment: Int) {
        openAIChunks[segment, default: []].append(text)
        spokenPreviews[segment] = openAIChunks[segment, default: []].joined(separator: " ")
    }

    /// Interleaved spoken previews and typed runs in chronological order.
    func previewSegments() -> [ResolvedSegment] {
        var result: [ResolvedSegment] = []
        for (index, run) in buffer.runs.enumerated() {
            if let spoken = spokenPreviews[index], !spoken.isEmpty {
                result.append(.spoken(spoken))
            }
            if !run.text.isEmpty {
                result.append(.typed(run.text))
            }
        }
        if let tail = spokenPreviews[buffer.runs.count], !tail.isEmpty {
            result.append(.spoken(tail))
        }
        return result
    }

    /// Context string of everything heard/typed before `segment`, for OpenAI
    /// live chunk prompts.
    func livePromptContext(before segment: Int) -> String {
        var pieces: [String] = []
        for i in 0...segment {
            if let spoken = spokenPreviews[i], !spoken.isEmpty {
                pieces.append(spoken)
            }
            if i < segment, i < buffer.runs.count, !buffer.runs[i].text.isEmpty {
                pieces.append(buffer.runs[i].text)
            }
        }
        return pieces.joined(separator: " ")
    }

    /// Maps a live OpenAI chunker byte `offset` onto the current spoken segment
    /// and any typed-run boundary ahead of it.
    enum LiveSpan {
        /// `offset` sits inside a typed run; jump straight to `nextOffset`.
        case skipTo(Int)
        /// A typed run begins at `endByte`; flush `offset..<endByte` into
        /// `segment`, then jump to `afterRun`.
        case flushBeforeRun(segment: Int, endByte: Int, afterRun: Int)
        /// Past all typed runs; chunk normally into `segment`.
        case open(segment: Int)
    }

    func liveSpan(from offset: Int) -> LiveSpan {
        for (index, run) in buffer.runs.enumerated() {
            if offset < run.startByte {
                return .flushBeforeRun(segment: index, endByte: run.startByte, afterRun: run.endByte)
            }
            if offset < run.endByte {
                return .skipTo(run.endByte)
            }
        }
        return .open(segment: buffer.runs.count)
    }

    /// Processes a swallowed inline keystroke from `PushToTalk`.
    func handleKey(
        _ event: PushToTalk.KeyEvent,
        recorder: PCMRecorder,
        takeInitialClip: () -> OnDeviceClip?,
        onPreview: @escaping @MainActor ([ResolvedSegment]) -> Void
    ) {
        let nowByte = recorder.byteCount & ~1
        let speechSinceLast: Bool
        if let prevEnd = buffer.lastEndByte {
            speechSinceLast = SpeechDetector.containsSpeech(
                in: recorder.recorded(after: prevEnd), sampleRate: sampleRate)
        } else {
            speechSinceLast = false
        }

        switch event {
        case .text(let string):
            let startingNewRun = buffer.isEmpty || speechSinceLast
            if startingNewRun && engine == .onDevice {
                freezeActiveOnDeviceClip(
                    at: nowByte,
                    recorder: recorder,
                    initialClip: buffer.isEmpty ? takeInitialClip() : nil)
            }
            buffer.append(string, atByte: nowByte, speechSinceLast: speechSinceLast)

        case .backspace(let word):
            buffer.backspace(word: word, atByte: nowByte, speechSinceLast: speechSinceLast)
        }

        if engine == .onDevice, !buffer.isEmpty, activeClip == nil {
            watchForResumedSpeech(
                recorder: recorder, format: format, terms: terms, onPreview: onPreview)
        } else if buffer.isEmpty {
            speechWatcher?.cancel()
            speechWatcher = nil
        }

        onPreview(previewSegments())
    }

    func cancel() {
        speechWatcher?.cancel()
        speechWatcher = nil
        for (_, task) in frozenClips { task.cancel() }
        frozenClips.removeAll()
        activeClip?.clip.cancel()
        activeClip = nil
    }

    /// Stops live watchers and hands off an immutable job for `send()`.
    func finishForSend() -> SendJob {
        speechWatcher?.cancel()
        speechWatcher = nil
        let frozen = frozenClips
        frozenClips.removeAll()
        let active = activeClip
        activeClip = nil
        return SendJob(
            buffer: buffer,
            sampleRate: sampleRate,
            silencePeak: silencePeak,
            minimumSeconds: minimumSeconds,
            frozenClips: frozen,
            activeClip: active.map { ($0.startByte, $0.clip) })
    }

    // MARK: - On-device live handoff

    private func freezeActiveOnDeviceClip(
        at endByte: Int,
        recorder: PCMRecorder,
        initialClip: OnDeviceClip?
    ) {
        let clipToFreeze: OnDeviceClip
        let startByte: Int
        if let active = activeClip {
            clipToFreeze = active.clip
            startByte = active.startByte
            activeClip = nil
        } else if let initialClip {
            clipToFreeze = initialClip
            startByte = 0
        } else {
            return
        }

        let range = startByte..<endByte
        let slice = recorder.recorded(in: range)
        let seconds = Double(slice.count) / 2 / sampleRate
        guard seconds >= minimumSeconds, PCMRecorder.peak(of: slice) >= silencePeak else {
            clipToFreeze.cancel()
            return
        }
        let snapshot = recorder.recorded(in: 0..<endByte)
        frozenClips[range] = Task { @MainActor in
            try await clipToFreeze.finish(snapshot, upTo: endByte, padTrailingSilence: true)
        }
    }

    private func watchForResumedSpeech(
        recorder: PCMRecorder,
        format: AVAudioFormat,
        terms: [String],
        onPreview: @escaping @MainActor ([ResolvedSegment]) -> Void
    ) {
        guard speechWatcher == nil else { return }
        speechWatcher = Task { [weak self] in
            while !Task.isCancelled {
                try? await Task.sleep(for: .milliseconds(100))
                guard let self, !Task.isCancelled, self.activeClip == nil else { return }
                guard let startByte = self.buffer.lastEndByte else { return }
                let tail = recorder.recorded(after: startByte)
                guard SpeechDetector.containsSpeech(in: tail, sampleRate: self.sampleRate) else {
                    continue
                }
                let segmentIndex = self.buffer.runs.count
                let clip = OnDeviceClip(
                    recorder: recorder, format: format, terms: terms, startOffset: startByte
                ) { [weak self] text in
                    guard let self else { return }
                    self.setSpokenPreview(text, segment: segmentIndex)
                    onPreview(self.previewSegments())
                }
                self.activeClip = (segmentIndex, startByte, clip)
                self.speechWatcher = nil
                return
            }
        }
    }

    // MARK: - Final segmented transcription

    struct SendJob {
        let buffer: InlineTypingBuffer
        let sampleRate: Double
        let silencePeak: Int16
        let minimumSeconds: Double
        let frozenClips: [Range<Int>: Task<String, any Error>]
        let activeClip: (startByte: Int, clip: OnDeviceClip)?

        @MainActor
        func cancelClips() {
            for (_, task) in frozenClips { task.cancel() }
            activeClip?.clip.cancel()
        }

        @MainActor
        func transcribe(
            samples: Data,
            primary: Config.Engine,
            dictionary: DictationDictionary,
            model: String,
            cleanup: Config.Cleanup,
            onDetail: (String) -> Void
        ) async throws -> (text: String, used: Config.Engine, failure: (any Error)?) {
            let timeline = buffer.timeline(totalBytes: samples.count)

            enum PlanItem {
                case typed(String)
                case audibleSpoken(range: Range<Int>, slice: Data, precedingTyped: String?)
            }

            var plan: [PlanItem] = []
            var lastTyped: String?
            for item in timeline {
                switch item {
                case .typed(let text):
                    plan.append(.typed(text))
                    lastTyped = text
                case .spoken(let range):
                    let slice = samples.subdata(in: range)
                    let seconds = Double(slice.count) / 2 / sampleRate
                    if seconds >= minimumSeconds, PCMRecorder.peak(of: slice) >= silencePeak {
                        plan.append(.audibleSpoken(range: range, slice: slice, precedingTyped: lastTyped))
                    }
                }
            }

            let hasAudibleSpeech = plan.contains {
                if case .audibleSpoken = $0 { return true }
                return false
            }

            // Purely typed during recording: no audio to transcribe or refine.
            guard hasAudibleSpeech else {
                cancelClips()
                let typedOnly: [ResolvedSegment] = plan.compactMap {
                    if case .typed(let text) = $0 { return .typed(text) }
                    return nil
                }
                return (SegmentAssembler.join(typedOnly), primary, nil)
            }

            let runOnDevice: () async throws -> ([ResolvedSegment], Bool) = {
                var resolved: [ResolvedSegment] = []
                var gotSpeech = false
                var usedRanges: Set<Range<Int>> = []
                var usedActive = false
                defer {
                    for (range, task) in frozenClips where !usedRanges.contains(range) {
                        task.cancel()
                    }
                    if !usedActive { activeClip?.clip.cancel() }
                }

                for item in plan {
                    switch item {
                    case .typed(let text):
                        resolved.append(.typed(text))
                    case .audibleSpoken(let range, let slice, _):
                        let raw: String
                        if let frozen = frozenClips[range] {
                            usedRanges.insert(range)
                            raw = try await frozen.value
                        } else if let active = activeClip,
                            active.startByte == range.lowerBound,
                            range.upperBound == samples.count
                        {
                            usedActive = true
                            raw = try await active.clip.finish(samples, upTo: range.upperBound)
                        } else {
                            raw = try await OnDeviceTranscription.transcribe(
                                pcm16: Self.padded(slice, sampleRate: sampleRate, padStart: range.lowerBound > 0),
                                sampleRate: sampleRate,
                                terms: dictionary.terms)
                        }
                        let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
                        if !trimmed.isEmpty {
                            gotSpeech = true
                            resolved.append(.spoken(trimmed))
                        }
                    }
                }
                return (resolved, gotSpeech)
            }

            let runOpenAI: () async throws -> ([ResolvedSegment], Bool) = {
                let apiKey = try Secrets.openAIAPIKey()
                // Transcribe all audible spoken segments concurrently while
                // giving each segment the preceding typed text as prompt context.
                var results: [Int: String] = [:]
                try await withThrowingTaskGroup(of: (Int, String).self) { group in
                    for (index, item) in plan.enumerated() {
                        guard case .audibleSpoken(let range, let slice, let prevTyped) = item else {
                            continue
                        }
                        let prompt = Self.segmentPrompt(dictionary: dictionary, after: prevTyped)
                        let wav = WAV.pcm16(
                            Self.padded(slice, sampleRate: sampleRate, padStart: range.lowerBound > 0),
                            sampleRate: Int(sampleRate))
                        group.addTask {
                            let client = OpenAITranscription(apiKey: apiKey, model: model, prompt: prompt)
                            let text = try await client.transcribe(wav: wav)
                            return (index, text.trimmingCharacters(in: .whitespacesAndNewlines))
                        }
                    }
                    for try await (index, text) in group {
                        results[index] = text
                    }
                }

                var resolved: [ResolvedSegment] = []
                var gotSpeech = false
                for (index, item) in plan.enumerated() {
                    switch item {
                    case .typed(let text):
                        resolved.append(.typed(text))
                    case .audibleSpoken:
                        if let text = results[index], !text.isEmpty {
                            gotSpeech = true
                            resolved.append(.spoken(text))
                        }
                    }
                }
                return (resolved, gotSpeech)
            }

            let engines: [(Config.Engine, () async throws -> ([ResolvedSegment], Bool))] =
                primary == .onDevice
                ? [(.onDevice, runOnDevice), (.openAI, runOpenAI)]
                : [(.openAI, runOpenAI), (.onDevice, runOnDevice)]

            var failure: (any Error)?
            var segments: [ResolvedSegment] = []
            var used = primary
            var gotSpeech = false

            for (engine, run) in engines {
                do {
                    let (result, hasSpoken) = try await run()
                    segments = result
                    used = engine
                    gotSpeech = hasSpoken
                    if hasSpoken { break }
                } catch {
                    if failure == nil { failure = error }
                }
            }

            // If we never ended up using on-device live clips, cancel them.
            if used != .onDevice {
                cancelClips()
            }

            // If both engines returned no speech (e.g. ambient noise) with no
            // error, keep the user's typed text rather than dropping it.
            if !gotSpeech {
                let typedOnly: [ResolvedSegment] = plan.compactMap {
                    if case .typed(let text) = $0 { return .typed(text) }
                    return nil
                }
                if !typedOnly.isEmpty, failure == nil {
                    segments = typedOnly
                } else if let failure {
                    // Even if transcription failed, preserve typed text if
                    // there is any? Only when both engines failed and no speech
                    // came back: surface the error so the user knows speech was lost.
                    throw failure
                }
            }

            if cleanup != .off, gotSpeech {
                onDetail("Cleaning up…")
            }
            let apiKey =
                cleanup == .openAIFast || cleanup == .openAISmart
                ? try? Secrets.openAIAPIKey() : nil
            let finalText = await Refiner.refine(
                segments, dictionary: dictionary, with: cleanup, apiKey: apiKey)
            return (finalText, used, failure)
        }

        private static func padded(_ slice: Data, sampleRate: Double, padStart: Bool) -> Data {
            let lead = padStart ? Data(count: Int(sampleRate * 0.1) * MemoryLayout<Int16>.size) : Data()
            let trail = Data(count: Int(sampleRate * 0.2) * MemoryLayout<Int16>.size)
            var out = Data(capacity: lead.count + slice.count + trail.count)
            out.append(lead)
            out.append(slice)
            out.append(trail)
            return out
        }

        private static func segmentPrompt(
            dictionary: DictationDictionary, after precedingTyped: String?
        ) -> String? {
            guard let precedingTyped, !precedingTyped.isEmpty else { return dictionary.prompt }
            let context = "Continues after: \"\(precedingTyped.suffix(120))\""
            return [dictionary.prompt, context].compactMap { $0 }.joined(separator: " ")
        }
    }
}
