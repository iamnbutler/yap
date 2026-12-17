import CryptoKit
import Foundation

func fail(_ why: String) -> Never {
    FileHandle.standardError.write(Data((why + "\n").utf8))
    exit(1)
}

let args = CommandLine.arguments
guard args.count == 7, let raw = Data(base64Encoded: args[1]),
      let key = try? Curve25519.Signing.PublicKey(rawRepresentation: raw),
      let count = Int(args[3]), count > 0 else { fail("Invalid signature arguments") }
let feed = try Data(contentsOf: URL(fileURLWithPath: args[2]), options: .mappedIfSafe)
guard count < feed.count, let sig = Data(base64Encoded: args[4]),
      sig.count == 64, key.isValidSignature(sig, for: feed.prefix(count)) else { fail("Invalid feed signature") }
let dmg = try Data(contentsOf: URL(fileURLWithPath: args[5]), options: .mappedIfSafe)
guard let archive = Data(base64Encoded: args[6]), archive.count == 64,
      key.isValidSignature(archive, for: dmg) else { fail("Invalid disk image signature") }
print("Validated the signed appcast and disk image against the embedded Ed25519 public key.")
