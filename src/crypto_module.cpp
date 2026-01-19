/**
 * Demos Hardware Wallet - Crypto Module Implementation
 *
 * Uses Arduino Crypto library for Ed25519, SHA256, SHA3-512, and HKDF
 *
 * KEY DERIVATION MATCHES DEMOS SDK EXACTLY:
 * 1. mnemonic string (12 words)
 * 2. SHA3-512(mnemonic) → 64-byte hash
 * 3. Convert hash to hex string (128 chars, no 0x prefix)
 * 4. TextEncoder-style encode: each hex char → its ASCII code (128 bytes = masterSeed)
 * 5. HKDF(sha256, masterSeed, "master seed", "ed25519", 32) → derivedSeed
 * 6. derivedSeed.toString() → comma-separated decimals
 * 7. SHA256(decimal_string) → 32-byte ed25519Seed
 * 8. Ed25519 keypair from ed25519Seed
 *
 * Address = "0x" + hex(publicKey) (NOT hashed!)
 */

#include "crypto_module.h"
#include <Ed25519.h>
#include <SHA256.h>
#include <SHA3.h>
#include <HKDF.h>
#include <string.h>
#include <stdio.h>

// Buffer sizes
#define HEX_STRING_SIZE 129        // 128 chars + null for SHA3-512 hex
#define MASTER_SEED_SIZE 128       // ASCII-encoded hex string
#define DERIVED_SEED_SIZE 32       // HKDF output
#define DECIMAL_STRING_SIZE 200    // Max size for 32 bytes as decimal string

bool crypto_init() {
    // Nothing specific to initialize for software crypto
    return true;
}

/**
 * Convert bytes to lowercase hex string (no 0x prefix)
 */
void crypto_bytesToHex(const uint8_t* bytes, size_t len, char* hex) {
    static const char hexChars[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        hex[i * 2] = hexChars[(bytes[i] >> 4) & 0x0F];
        hex[i * 2 + 1] = hexChars[bytes[i] & 0x0F];
    }
    hex[len * 2] = '\0';
}

/**
 * Convert hex string to bytes
 */
size_t crypto_hexToBytes(const char* hex, uint8_t* bytes, size_t maxLen) {
    size_t hexLen = strlen(hex);
    // Skip "0x" prefix if present
    if (hexLen >= 2 && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) {
        hex += 2;
        hexLen -= 2;
    }

    size_t byteLen = hexLen / 2;
    if (byteLen > maxLen) {
        byteLen = maxLen;
    }

    for (size_t i = 0; i < byteLen; i++) {
        uint8_t hi = 0, lo = 0;

        char c = hex[i * 2];
        if (c >= '0' && c <= '9') hi = c - '0';
        else if (c >= 'a' && c <= 'f') hi = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') hi = c - 'A' + 10;

        c = hex[i * 2 + 1];
        if (c >= '0' && c <= '9') lo = c - '0';
        else if (c >= 'a' && c <= 'f') lo = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') lo = c - 'A' + 10;

        bytes[i] = (hi << 4) | lo;
    }

    return byteLen;
}

/**
 * Convert bytes to comma-separated decimal string
 * Matches JavaScript's Uint8Array.toString() behavior
 *
 * Example: [7, 21, 80] → "7,21,80"
 */
static size_t bytesToDecimalString(const uint8_t* bytes, size_t len, char* output, size_t outputSize) {
    size_t pos = 0;

    for (size_t i = 0; i < len; i++) {
        int written = snprintf(output + pos, outputSize - pos, "%u", bytes[i]);
        if (written < 0 || (size_t)written >= outputSize - pos) {
            return 0; // Buffer overflow
        }
        pos += written;

        // Add comma separator (except for last element)
        if (i < len - 1) {
            if (pos >= outputSize - 1) {
                return 0; // Buffer overflow
            }
            output[pos++] = ',';
        }
    }

    output[pos] = '\0';
    return pos;
}

/**
 * Full SDK-compatible key derivation from mnemonic
 *
 * Steps:
 * 1. SHA3-512(mnemonic) → 64-byte hash
 * 2. Hash to hex string (128 chars)
 * 3. Each hex char → ASCII byte (128 bytes = masterSeed)
 * 4. HKDF(sha256, masterSeed, "master seed", "ed25519", 32) → derivedSeed
 * 5. derivedSeed to comma-separated decimals
 * 6. SHA256(decimal_string) → ed25519Seed
 */
bool crypto_deriveFromMnemonic(const char* mnemonic, uint8_t* ed25519Seed,
                                uint8_t* sha3Hash_out, char* hexString_out,
                                uint8_t* derivedSeed_out) {
    if (!mnemonic || !ed25519Seed) {
        return false;
    }

    // Step 1: SHA3-512 of the mnemonic string
    uint8_t sha3Hash[64];
    SHA3_512 sha3;
    sha3.reset();
    sha3.update(mnemonic, strlen(mnemonic));
    sha3.finalize(sha3Hash, 64);

    if (sha3Hash_out) {
        memcpy(sha3Hash_out, sha3Hash, 64);
    }

    // Step 2: Convert to lowercase hex string (no 0x prefix)
    char hexString[HEX_STRING_SIZE];
    crypto_bytesToHex(sha3Hash, 64, hexString);

    if (hexString_out) {
        memcpy(hexString_out, hexString, HEX_STRING_SIZE);
    }

    // Step 3: ASCII-encode the hex string (each char becomes its ASCII byte value)
    // This matches JavaScript's new TextEncoder().encode(hexString)
    uint8_t masterSeed[MASTER_SEED_SIZE];
    for (int i = 0; i < 128; i++) {
        masterSeed[i] = (uint8_t)hexString[i];
    }

    // Step 4: HKDF derivation
    // hkdf(sha256, masterSeed, "master seed", "ed25519", 32)
    uint8_t derivedSeed[DERIVED_SEED_SIZE];
    hkdf<SHA256>(
        derivedSeed, 32,           // output
        masterSeed, 128,           // key (IKM)
        "master seed", 11,         // salt
        "ed25519", 7               // info
    );

    if (derivedSeed_out) {
        memcpy(derivedSeed_out, derivedSeed, 32);
    }

    // Step 5: Convert derivedSeed to comma-separated decimal string
    char decimalString[DECIMAL_STRING_SIZE];
    size_t decLen = bytesToDecimalString(derivedSeed, 32, decimalString, sizeof(decimalString));
    if (decLen == 0) {
        return false;
    }

    // Step 6: SHA256 of the decimal string
    SHA256 sha256;
    sha256.reset();
    sha256.update(decimalString, decLen);
    sha256.finalize(ed25519Seed, 32);

    // Clear sensitive data
    memset(sha3Hash, 0, sizeof(sha3Hash));
    memset(hexString, 0, sizeof(hexString));
    memset(masterSeed, 0, sizeof(masterSeed));
    memset(derivedSeed, 0, sizeof(derivedSeed));
    memset(decimalString, 0, sizeof(decimalString));

    return true;
}

/**
 * Legacy function for backward compatibility
 * This is NOT the correct SDK derivation - use crypto_deriveFromMnemonic instead
 */
bool crypto_deriveEd25519Seed(const uint8_t* bip39Seed, size_t bip39SeedLen, uint8_t* ed25519Seed) {
    if (!bip39Seed || !ed25519Seed || bip39SeedLen == 0) {
        return false;
    }

    // Convert seed bytes to comma-separated decimal string
    char seedString[320];  // Max 64 bytes * 4 chars each
    size_t stringLen = bytesToDecimalString(bip39Seed, bip39SeedLen, seedString, sizeof(seedString));
    if (stringLen == 0) {
        return false;
    }

    // SHA256 hash the string
    SHA256 sha256;
    sha256.reset();
    sha256.update(seedString, stringLen);
    sha256.finalize(ed25519Seed, 32);

    memset(seedString, 0, sizeof(seedString));
    return true;
}

/**
 * Generate Ed25519 keypair from seed
 */
bool crypto_generateKeypair(const uint8_t* seed, uint8_t* privateKey, uint8_t* publicKey) {
    if (!seed || !privateKey || !publicKey) {
        return false;
    }

    // Ed25519::derivePublicKey generates the public key from the seed
    Ed25519::derivePublicKey(publicKey, seed);

    // Store the seed as the private key (first 32 bytes)
    // and the public key in the second 32 bytes (expanded format)
    memcpy(privateKey, seed, ED25519_SEED_SIZE);
    memcpy(privateKey + ED25519_SEED_SIZE, publicKey, ED25519_PUBLIC_KEY_SIZE);

    return true;
}

/**
 * Sign a message with Ed25519
 */
bool crypto_sign(const uint8_t* message, size_t messageLen,
                 const uint8_t* privateKey, const uint8_t* publicKey,
                 uint8_t* signature) {
    if (!message || !privateKey || !publicKey || !signature) {
        return false;
    }

    Ed25519::sign(signature, privateKey, publicKey, message, messageLen);
    return true;
}

/**
 * Verify an Ed25519 signature
 */
bool crypto_verify(const uint8_t* message, size_t messageLen,
                   const uint8_t* signature, const uint8_t* publicKey) {
    if (!message || !signature || !publicKey) {
        return false;
    }

    return Ed25519::verify(signature, publicKey, message, messageLen);
}

/**
 * Derive Demos address from public key
 *
 * IMPORTANT: In Demos SDK, address = "0x" + hex(publicKey)
 * The address is NOT a hash of the public key!
 */
void crypto_deriveAddress(const uint8_t* publicKey, char* address) {
    if (!publicKey || !address) {
        return;
    }

    // Demos address = "0x" + publicKey in hex
    address[0] = '0';
    address[1] = 'x';
    crypto_bytesToHex(publicKey, ED25519_PUBLIC_KEY_SIZE, address + 2);
    address[66] = '\0';
}
