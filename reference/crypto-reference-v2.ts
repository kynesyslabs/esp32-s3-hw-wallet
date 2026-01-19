/**
 * Demos SDK Reference Implementation V2
 *
 * This script demonstrates the ACTUAL cryptographic operations that the
 * ESP32-S3 hardware wallet must replicate, based on analysis of the SDK source code.
 *
 * The correct derivation chain is:
 * 1. Mnemonic (12 words string)
 * 2. SHA3-512(mnemonic) → 64-byte hash → hex string (128 chars, no 0x prefix)
 * 3. TextEncoder.encode(hexString) → 128-byte Uint8Array (this is the "masterSeed")
 * 4. HKDF(sha256, masterSeed, "master seed", "ed25519", 32) → 32-byte derived seed
 * 5. derivedSeed.toString() → comma-separated decimals string
 * 6. SHA256(decimalString) → 32-byte Ed25519 seed
 * 7. Ed25519 keypair generation from that seed
 *
 * Run with: bun run reference/crypto-reference-v2.ts
 */

import { sha3_512 } from "@noble/hashes/sha3";
import { hkdf } from "@noble/hashes/hkdf";
import { sha256 as sha256Noble } from "@noble/hashes/sha256";
import forge from "node-forge";

// ============================================
// Configuration
// ============================================

// Test mnemonic (DO NOT USE IN PRODUCTION)
// This is the standard BIP39 test vector
const TEST_MNEMONIC = "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about";

// Test message for signing
const TEST_MESSAGE = "Hello, Demos Hardware Wallet!";

// ============================================
// Utility Functions
// ============================================

function toHex(buffer: Uint8Array | Buffer | ArrayLike<number>): string {
  return Array.from(buffer)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

function uint8ArrayToHex(arr: Uint8Array): string {
  return "0x" + toHex(arr);
}

function fromHex(hex: string): Uint8Array {
  if (hex.startsWith("0x")) hex = hex.slice(2);
  const bytes = new Uint8Array(hex.length / 2);
  for (let i = 0; i < hex.length; i += 2) {
    bytes[i / 2] = parseInt(hex.slice(i, i + 2), 16);
  }
  return bytes;
}

// ============================================
// SDK-Compatible Derivation Functions
// ============================================

/**
 * Replicates Hashing.sha3_512() from the SDK
 */
function sdkSha3_512(message: Uint8Array | string): Uint8Array {
  if (typeof message === "string") {
    return sha3_512(new TextEncoder().encode(message));
  }
  return sha3_512(message);
}

/**
 * Replicates Hashing.sha256() from the SDK
 * Uses node-forge like the SDK does
 */
function sdkSha256(message: string): string {
  const md = forge.sha256.create();
  md.update(message);
  return md.digest().toHex();
}

/**
 * Replicates the HKDF derivation from unifiedCrypto.ts
 * hkdf(sha256, this.masterSeed, "master seed", "ed25519", 32)
 */
function sdkHkdfDerive(masterSeed: Uint8Array): Uint8Array {
  return hkdf(sha256Noble, masterSeed, "master seed", "ed25519", 32);
}

/**
 * Replicates Cryptography.newFromSeed() from the SDK
 * This is the final step that creates the Ed25519 keypair
 */
function sdkNewFromSeed(seed: Uint8Array): { publicKey: Uint8Array; privateKey: Uint8Array } {
  // SDK does: const stringSeed = seed.toString()
  // For Uint8Array, toString() returns comma-separated decimal values
  const stringSeed = seed.toString();

  // SDK does: const hashedSeed = Hashing.sha256(stringSeed)
  const hashedSeed = sdkSha256(stringSeed);

  // SDK does: const bufferSeed = Buffer.from(hashedSeed, "hex")
  const bufferSeed = Buffer.from(hashedSeed, "hex");

  // SDK does: return forge.pki.ed25519.generateKeyPair({ seed: bufferSeed })
  const keypair = forge.pki.ed25519.generateKeyPair({ seed: bufferSeed });

  return {
    publicKey: new Uint8Array(keypair.publicKey),
    privateKey: new Uint8Array(keypair.privateKey)
  };
}

/**
 * Full SDK-compatible wallet derivation from mnemonic
 * This replicates what Demos.connectWallet(mnemonic) does
 */
function deriveKeypairFromMnemonic(mnemonic: string): {
  masterSeed: Uint8Array;
  derivedSeed: Uint8Array;
  ed25519Seed: string;
  publicKey: Uint8Array;
  privateKey: Uint8Array;
} {
  // Step 1: Mnemonic is the hashable input (for valid BIP39 mnemonics)
  const hashable = mnemonic.trim();

  // Step 2: SHA3-512 of the mnemonic
  // From demosclass.ts line 182: const seedHash = Hashing.sha3_512(hashable)
  const seedHash = sdkSha3_512(hashable);

  // Step 3: Convert to hex string (without 0x prefix)
  // From demosclass.ts line 184: const seedHashHex = uint8ArrayToHex(seedHash).slice(2)
  const seedHashHex = uint8ArrayToHex(seedHash).slice(2); // Remove "0x" prefix

  // Step 4: TextEncoder.encode the hex string to create masterSeed
  // From demosclass.ts line 185: seed = new TextEncoder().encode(seedHashHex)
  const masterSeed = new TextEncoder().encode(seedHashHex);

  // Step 5: HKDF derivation
  // From unifiedCrypto.ts line 215: return hkdf(sha256, this.masterSeed, "master seed", "ed25519", 32)
  const derivedSeed = sdkHkdfDerive(masterSeed);

  // Step 6-7: Create keypair using Cryptography.newFromSeed()
  // This does: seed.toString() → SHA256 → Ed25519 keypair
  const keypair = sdkNewFromSeed(derivedSeed);

  // Also capture the ed25519 seed (SHA256 of the decimal string) for debugging
  const ed25519Seed = sdkSha256(derivedSeed.toString());

  return {
    masterSeed,
    derivedSeed,
    ed25519Seed,
    publicKey: keypair.publicKey,
    privateKey: keypair.privateKey
  };
}

/**
 * Derive address from public key (SHA256 of pubkey, prefixed with 0x)
 */
function deriveAddress(publicKey: Uint8Array): string {
  const md = forge.sha256.create();
  md.update(forge.util.binary.raw.encode(publicKey as any));
  return "0x" + md.digest().toHex();
}

/**
 * Sign a message with Ed25519
 */
function sign(message: string, privateKey: Uint8Array, publicKey: Uint8Array): Uint8Array {
  const signature = forge.pki.ed25519.sign({
    message: new TextEncoder().encode(message),
    privateKey: Buffer.from(privateKey)
  });
  return new Uint8Array(signature);
}

/**
 * Verify an Ed25519 signature
 */
function verify(message: string, signature: Uint8Array, publicKey: Uint8Array): boolean {
  return forge.pki.ed25519.verify({
    message: new TextEncoder().encode(message),
    signature: Buffer.from(signature),
    publicKey: Buffer.from(publicKey)
  });
}

// ============================================
// Main Reference Implementation
// ============================================

async function main() {
  console.log("=".repeat(70));
  console.log("Demos SDK Crypto Reference Implementation V2 (Correct Derivation)");
  console.log("=".repeat(70));
  console.log();

  console.log("DERIVATION CHAIN:");
  console.log("  1. Mnemonic (12 words)");
  console.log("  2. SHA3-512(mnemonic) → hex string (128 chars)");
  console.log("  3. TextEncoder.encode(hexString) → masterSeed (128 bytes)");
  console.log("  4. HKDF(sha256, masterSeed, 'master seed', 'ed25519', 32) → derivedSeed");
  console.log("  5. derivedSeed.toString() → comma-separated decimals");
  console.log("  6. SHA256(decimalString) → ed25519Seed (32 bytes)");
  console.log("  7. Ed25519 keypair generation");
  console.log();

  // ----------------------------------------
  // Full derivation with debug output
  // ----------------------------------------
  console.log("INPUT:");
  console.log("-".repeat(70));
  console.log("Mnemonic:", TEST_MNEMONIC);
  console.log();

  console.log("STEP-BY-STEP DERIVATION:");
  console.log("-".repeat(70));

  // Step 1: Input
  const mnemonic = TEST_MNEMONIC.trim();
  console.log("Step 1: Mnemonic string");
  console.log("  Length:", mnemonic.length, "chars");
  console.log();

  // Step 2: SHA3-512
  const sha3Hash = sdkSha3_512(mnemonic);
  console.log("Step 2: SHA3-512(mnemonic)");
  console.log("  Hash (64 bytes):", toHex(sha3Hash));
  console.log("  Length:", sha3Hash.length, "bytes");
  console.log();

  // Step 3: Hex string (without 0x prefix)
  const sha3HexString = toHex(sha3Hash);
  console.log("Step 3: Hex string (for TextEncoder)");
  console.log("  Hex string:", sha3HexString);
  console.log("  Length:", sha3HexString.length, "chars");
  console.log();

  // Step 4: TextEncoder → masterSeed
  const masterSeed = new TextEncoder().encode(sha3HexString);
  console.log("Step 4: TextEncoder.encode(hexString) → masterSeed");
  console.log("  masterSeed length:", masterSeed.length, "bytes");
  console.log("  First 10 bytes:", Array.from(masterSeed.slice(0, 10)).join(","));
  console.log("  (These are ASCII codes of hex chars)");
  console.log();

  // Step 5: HKDF derivation
  const derivedSeed = sdkHkdfDerive(masterSeed);
  console.log("Step 5: HKDF(sha256, masterSeed, 'master seed', 'ed25519', 32)");
  console.log("  Derived seed (32 bytes):", toHex(derivedSeed));
  console.log("  As decimal string:", derivedSeed.toString());
  console.log();

  // Step 6: SHA256 of decimal string
  const decimalString = derivedSeed.toString();
  const ed25519SeedHex = sdkSha256(decimalString);
  console.log("Step 6: SHA256(decimal_string) → ed25519 seed");
  console.log("  Input string (first 50 chars):", decimalString.substring(0, 50) + "...");
  console.log("  Ed25519 seed (32 bytes):", ed25519SeedHex);
  console.log();

  // Step 7: Ed25519 keypair
  const keypair = sdkNewFromSeed(derivedSeed);
  console.log("Step 7: Ed25519 keypair generation");
  console.log("  Public key:", toHex(keypair.publicKey));
  console.log("  Private key (first 16 bytes):", toHex(keypair.privateKey.slice(0, 16)) + "...");
  console.log();

  // Address derivation
  const address = deriveAddress(keypair.publicKey);
  console.log("ADDRESS DERIVATION:");
  console.log("-".repeat(70));
  console.log("  SHA256(publicKey) = address");
  console.log("  Address:", address);
  console.log();

  // Signing
  console.log("MESSAGE SIGNING:");
  console.log("-".repeat(70));
  console.log("  Message:", TEST_MESSAGE);
  const signature = sign(TEST_MESSAGE, keypair.privateKey, keypair.publicKey);
  console.log("  Signature:", toHex(signature));
  console.log();

  // Verification
  const verified = verify(TEST_MESSAGE, signature, keypair.publicKey);
  console.log("SIGNATURE VERIFICATION:");
  console.log("-".repeat(70));
  console.log("  Result:", verified ? "PASSED" : "FAILED");
  console.log();

  // ----------------------------------------
  // Reference values for hardware wallet
  // ----------------------------------------
  console.log("=".repeat(70));
  console.log("REFERENCE VALUES FOR HARDWARE WALLET TESTING");
  console.log("=".repeat(70));
  console.log();
  console.log("These are the values the ESP32-S3 firmware must produce:");
  console.log();
  console.log("const TEST_MNEMONIC = \"" + TEST_MNEMONIC + "\";");
  console.log("const TEST_MESSAGE = \"" + TEST_MESSAGE + "\";");
  console.log();
  console.log("// Intermediate values for debugging:");
  console.log("const SHA3_512_HASH = \"" + toHex(sha3Hash) + "\";");
  console.log("const MASTER_SEED_LENGTH = " + masterSeed.length + "; // bytes");
  console.log("const DERIVED_SEED = \"" + toHex(derivedSeed) + "\";");
  console.log("const ED25519_SEED = \"" + ed25519SeedHex + "\";");
  console.log();
  console.log("// Final expected values:");
  console.log("const EXPECTED_PUBKEY = \"" + toHex(keypair.publicKey) + "\";");
  console.log("const EXPECTED_ADDRESS = \"" + address + "\";");
  console.log("const EXPECTED_SIGNATURE = \"" + toHex(signature) + "\";");
  console.log();
  console.log("=".repeat(70));
}

// Run main function
main().catch(console.error);
