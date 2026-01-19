/**
 * Demos Hardware Wallet - Crypto Module
 *
 * Implements:
 * - Ed25519 signing/verification
 * - HKDF key derivation
 * - Address derivation (matching Demos SDK)
 */

#ifndef CRYPTO_MODULE_H
#define CRYPTO_MODULE_H

#include <Arduino.h>
#include <stdint.h>

// Key sizes
#define ED25519_SEED_SIZE 32
#define ED25519_PRIVATE_KEY_SIZE 64
#define ED25519_PUBLIC_KEY_SIZE 32
#define ED25519_SIGNATURE_SIZE 64

// HKDF constants
#define HKDF_HASH_SIZE 32  // SHA256

/**
 * Initialize the crypto module
 * @return true on success
 */
bool crypto_init();

/**
 * Full SDK-compatible key derivation from mnemonic
 *
 * MATCHES DEMOS SDK EXACTLY:
 * 1. SHA3-512(mnemonic) → 64-byte hash
 * 2. Hash to hex string (128 chars, no 0x prefix)
 * 3. ASCII encode hex string → 128-byte masterSeed
 * 4. HKDF(sha256, masterSeed, "master seed", "ed25519", 32) → derivedSeed
 * 5. derivedSeed.toString() → comma-separated decimals
 * 6. SHA256(decimal_string) → ed25519Seed (32 bytes)
 *
 * @param mnemonic Input mnemonic string (12 words)
 * @param ed25519Seed Output ed25519 seed (32 bytes)
 * @param sha3Hash_out Optional: Output SHA3-512 hash (64 bytes)
 * @param hexString_out Optional: Output hex string (129 bytes including null)
 * @param derivedSeed_out Optional: Output HKDF derived seed (32 bytes)
 * @return true on success
 */
bool crypto_deriveFromMnemonic(const char* mnemonic, uint8_t* ed25519Seed,
                                uint8_t* sha3Hash_out, char* hexString_out,
                                uint8_t* derivedSeed_out);

/**
 * Legacy: Derive Ed25519 seed from BIP39 seed
 *
 * NOTE: This is NOT the correct SDK derivation - use crypto_deriveFromMnemonic instead.
 * Kept for backward compatibility.
 *
 * @param bip39Seed Input BIP39 seed (typically 64 bytes)
 * @param bip39SeedLen Length of BIP39 seed
 * @param ed25519Seed Output ed25519 seed (32 bytes)
 * @return true on success
 */
bool crypto_deriveEd25519Seed(const uint8_t* bip39Seed, size_t bip39SeedLen, uint8_t* ed25519Seed);

/**
 * Generate Ed25519 keypair from seed
 * @param seed Input seed (32 bytes)
 * @param privateKey Output private key (64 bytes)
 * @param publicKey Output public key (32 bytes)
 * @return true on success
 */
bool crypto_generateKeypair(const uint8_t* seed, uint8_t* privateKey, uint8_t* publicKey);

/**
 * Sign a message with Ed25519
 * @param message Message to sign
 * @param messageLen Length of message
 * @param privateKey Private key (64 bytes)
 * @param publicKey Public key (32 bytes)
 * @param signature Output signature (64 bytes)
 * @return true on success
 */
bool crypto_sign(const uint8_t* message, size_t messageLen,
                 const uint8_t* privateKey, const uint8_t* publicKey,
                 uint8_t* signature);

/**
 * Verify an Ed25519 signature
 * @param message Original message
 * @param messageLen Length of message
 * @param signature Signature to verify (64 bytes)
 * @param publicKey Public key (32 bytes)
 * @return true if signature is valid
 */
bool crypto_verify(const uint8_t* message, size_t messageLen,
                   const uint8_t* signature, const uint8_t* publicKey);

/**
 * Derive Demos address from public key
 * The address is "0x" + hex(publicKey) - NOT hashed!
 * @param publicKey Input public key (32 bytes)
 * @param address Output address string (67 bytes: "0x" + 64 hex + null)
 */
void crypto_deriveAddress(const uint8_t* publicKey, char* address);

/**
 * Convert bytes to hex string
 * @param bytes Input bytes
 * @param len Length of input
 * @param hex Output hex string (must be at least len*2 + 1 bytes)
 */
void crypto_bytesToHex(const uint8_t* bytes, size_t len, char* hex);

/**
 * Convert hex string to bytes
 * @param hex Input hex string
 * @param bytes Output bytes
 * @param maxLen Maximum bytes to write
 * @return Number of bytes written
 */
size_t crypto_hexToBytes(const char* hex, uint8_t* bytes, size_t maxLen);

#endif // CRYPTO_MODULE_H
