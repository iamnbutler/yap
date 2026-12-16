@preconcurrency import AVFoundation
import Speech
import Foundation


private final class Stream: @unchecked Sendable {
    let input: AsyncStream<[Float]>.Continuation
    let task: Task<Void,Never>
    init(_ t:UInt64,_ i:Int32,_ hz:Double,_ fast:Bool) {
        let (samples, send)=AsyncStream.makeStream(of:[Float].self)
        input=send
        task=Task.detached(priority:.userInitiated) {
            do {
                guard let loc=await SpeechTranscriber.supportedLocale(equivalentTo:.current), SpeechTranscriber.isAvailable else { throw Fault.unsupported }
                let model=SpeechTranscriber(locale:loc,transcriptionOptions:[],reportingOptions:fast ? [.volatileResults,.fastResults] : [],attributeOptions:[])
                if await AssetInventory.status(forModules:[model]) != .installed { _ = try await AssetInventory.reserve(locale:loc) }
                guard await AssetInventory.status(forModules:[model]) == .installed else {throw Fault.install}
                guard let src=AVAudioFormat(standardFormatWithSampleRate:hz,channels:1),
                      let dst=await SpeechAnalyzer.bestAvailableAudioFormat(compatibleWith:[model],considering:src),
                      let convert=AVAudioConverter(from:src,to:dst) else {throw Fault.audio}
                let analyzer=SpeechAnalyzer(modules:[model])
                try await analyzer.prepareToAnalyze(in:dst)
                let (audio, sink)=AsyncStream.makeStream(of:AnalyzerInput.self)
                try await analyzer.start(inputSequence:audio)
                let reader=Task { () throws -> String in
                    var stable="",tail=""
                    for try await r in model.results {
                        let s=String(r.text.characters).trimmingCharacters(in:.whitespacesAndNewlines)
                        if r.isFinal {
                            if !s.isEmpty { stable += (stable.isEmpty ? "" : " ")+s }
                            tail=""
                        } else {tail=s}
                        if fast && !Task.isCancelled {yap_result(t,i,stable,tail,0)}
                    }
                    return stable
                }
                do {
                    for await chunk in samples {
                        try Task.checkCancellation()
                        let n=chunk.count
                        guard let b=AVAudioPCMBuffer(pcmFormat:src,frameCapacity:AVAudioFrameCount(n)),
                              let o=AVAudioPCMBuffer(pcmFormat:dst,frameCapacity:AVAudioFrameCount(ceil(Double(n)*dst.sampleRate/hz))+64) else {throw Fault.audio}
                        b.frameLength=b.frameCapacity
                        chunk.withUnsafeBufferPointer { b.floatChannelData![0].update(from:$0.baseAddress!,count:n) }
                        nonisolated(unsafe) var sent=false
                        var error:NSError?
                        convert.convert(to:o,error:&error){ _, flag in
                            if sent {flag.pointee = .noDataNow;return nil}
                            sent=true;flag.pointee = .haveData;return b
                        }
                        if let error {throw error}
                        if o.frameLength>0 {sink.yield(AnalyzerInput(buffer:o))}
                    }
                    try Task.checkCancellation()
                    sink.finish()
                    try await analyzer.finalizeAndFinishThroughEndOfInput()
                    let text=try await reader.value
                    if !Task.isCancelled {yap_result(t,i,text,"",fast ? 1 : 5)}
                } catch {
                    sink.finish()
                    reader.cancel()
                    await analyzer.cancelAndFinishNow()
                    throw error
                }
            } catch {
                if !Task.isCancelled {yap_result(t,i,"","",(fast ? 0 : 4) + (error as? Fault == .install ? 3 : 2))}
            }
        }
    }
    enum Fault: Error {case unsupported,install,audio}
}
@_cdecl("speech_begin")
public func begin(_ token:UInt64,_ slot:Int32,_ rate:Double,_ fast:Bool)->UnsafeMutableRawPointer {
    Unmanaged.passRetained(Stream(token,slot,rate,fast)).toOpaque()
}
@_cdecl("speech_push")
public func push(_ ptr:UnsafeMutableRawPointer,_ buf:UnsafePointer<Float>,_ n:Int32) {
    Unmanaged<Stream>.fromOpaque(ptr).takeUnretainedValue().input.yield(Array(UnsafeBufferPointer(start:buf,count:Int(n))))
}
@_cdecl("speech_end")
public func end(_ ptr:UnsafeMutableRawPointer,_ cancel:Bool) {
    let clip=Unmanaged<Stream>.fromOpaque(ptr).takeUnretainedValue()
    if cancel {clip.task.cancel()}
    clip.input.finish()
}
@_cdecl("speech_drop")
public func drop(_ ptr:UnsafeMutableRawPointer) {
    Unmanaged<Stream>.fromOpaque(ptr).release()
}

@_cdecl("speech_install")
public func install() {
    Task {
        do {
            guard let loc=await SpeechTranscriber.supportedLocale(equivalentTo:.current) else { throw Stream.Fault.unsupported }
            let module=SpeechTranscriber(locale:loc,transcriptionOptions:[],reportingOptions:[.volatileResults],attributeOptions:[])
            if await AssetInventory.status(forModules:[module]) != .installed {
                _ = try await AssetInventory.reserve(locale:loc)
                if let req=try await AssetInventory.assetInstallationRequest(supporting:[module]) {try await req.downloadAndInstall()}
            }
            yap_installed(await AssetInventory.status(forModules:[module]) == .installed)
        } catch {yap_installed(false)}
    }
}
