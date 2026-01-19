/**
 * Demos Hardware Wallet - Mnemonic Module Implementation
 *
 * Uses ESP32 hardware RNG and BIP39 library
 */

#include "mnemonic_module.h"
#include "bip39_wordlist.h"
#include <SHA256.h>
#include <string.h>
#include <esp_random.h>

// PBKDF2 iterations for BIP39 (standard is 2048)
#define PBKDF2_ITERATIONS 2048

/**
 * Simple PBKDF2-HMAC-SHA256 implementation
 * For BIP39, we derive a 64-byte key but only use first 32 bytes as seed
 */
static void pbkdf2_hmac_sha256(const char* password, size_t passwordLen,
                                const uint8_t* salt, size_t saltLen,
                                uint32_t iterations, uint8_t* output, size_t outputLen) {
    SHA256 hmac;
    uint8_t block[32];
    uint8_t u[32];
    uint32_t blockNum = 1;

    size_t offset = 0;
    while (offset < outputLen) {
        // First iteration: U1 = HMAC(password, salt || INT(blockNum))
        hmac.resetHMAC((const uint8_t*)password, passwordLen);
        hmac.update(salt, saltLen);
        uint8_t blockBytes[4] = {
            (uint8_t)(blockNum >> 24),
            (uint8_t)(blockNum >> 16),
            (uint8_t)(blockNum >> 8),
            (uint8_t)(blockNum)
        };
        hmac.update(blockBytes, 4);
        hmac.finalizeHMAC((const uint8_t*)password, passwordLen, u, 32);
        memcpy(block, u, 32);

        // Subsequent iterations: Un = HMAC(password, Un-1)
        for (uint32_t i = 1; i < iterations; i++) {
            hmac.resetHMAC((const uint8_t*)password, passwordLen);
            hmac.update(u, 32);
            hmac.finalizeHMAC((const uint8_t*)password, passwordLen, u, 32);
            // XOR into block
            for (int j = 0; j < 32; j++) {
                block[j] ^= u[j];
            }
        }

        // Copy to output
        size_t toCopy = 32;
        if (offset + toCopy > outputLen) {
            toCopy = outputLen - offset;
        }
        memcpy(output + offset, block, toCopy);
        offset += toCopy;
        blockNum++;
    }

    // Clear sensitive data
    memset(block, 0, sizeof(block));
    memset(u, 0, sizeof(u));
}

bool mnemonic_init() {
    // ESP32 hardware RNG is always available
    return true;
}

bool mnemonic_generate(char* mnemonic) {
    if (!mnemonic) {
        return false;
    }

    // Generate 128 bits of entropy for 12-word mnemonic
    uint8_t entropy[16];
    esp_fill_random(entropy, sizeof(entropy));

    // Calculate checksum (first 4 bits of SHA256(entropy))
    SHA256 sha256;
    uint8_t hash[32];
    sha256.reset();
    sha256.update(entropy, sizeof(entropy));
    sha256.finalize(hash, sizeof(hash));

    // Convert entropy + checksum to word indices
    // 128 bits entropy + 4 bits checksum = 132 bits = 12 words (11 bits each)
    uint16_t indices[12];
    uint8_t entropyWithChecksum[17];
    memcpy(entropyWithChecksum, entropy, 16);
    entropyWithChecksum[16] = hash[0];  // Only need first byte for 4-bit checksum

    // Extract 11-bit indices
    for (int i = 0; i < 12; i++) {
        int bitOffset = i * 11;
        int byteOffset = bitOffset / 8;
        int bitShift = bitOffset % 8;

        // Extract 11 bits spanning up to 2 bytes
        uint16_t index = 0;
        index = (entropyWithChecksum[byteOffset] << 8);
        if (byteOffset + 1 < 17) {
            index |= entropyWithChecksum[byteOffset + 1];
        }
        index = (index >> (16 - 11 - bitShift)) & 0x7FF;
        indices[i] = index;
    }

    // Build mnemonic string
    mnemonic[0] = '\0';
    for (int i = 0; i < 12; i++) {
        if (i > 0) {
            strcat(mnemonic, " ");
        }
        const char* word = mnemonic_getWord(indices[i]);
        if (word) {
            strcat(mnemonic, word);
        } else {
            // Clear and return error
            memset(entropy, 0, sizeof(entropy));
            memset(entropyWithChecksum, 0, sizeof(entropyWithChecksum));
            return false;
        }
    }

    // Clear sensitive data
    memset(entropy, 0, sizeof(entropy));
    memset(entropyWithChecksum, 0, sizeof(entropyWithChecksum));
    memset(indices, 0, sizeof(indices));

    return true;
}

bool mnemonic_toSeed(const char* mnemonic, uint8_t* seed) {
    if (!mnemonic || !seed) {
        return false;
    }

    // BIP39: seed = PBKDF2(mnemonic, "mnemonic" + passphrase, 2048, 64)
    // We use empty passphrase and return full 64 bytes

    const char* salt = "mnemonic";  // No passphrase

    pbkdf2_hmac_sha256(mnemonic, strlen(mnemonic),
                       (const uint8_t*)salt, strlen(salt),
                       PBKDF2_ITERATIONS, seed, BIP39_SEED_SIZE);

    return true;
}

bool mnemonic_validate(const char* mnemonic) {
    if (!mnemonic || strlen(mnemonic) == 0) {
        return false;
    }

    // Copy mnemonic for parsing
    char buffer[MNEMONIC_MAX_LENGTH];
    strncpy(buffer, mnemonic, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';

    // Count and validate words
    int wordCount = 0;
    char* word = strtok(buffer, " ");
    while (word != NULL) {
        if (mnemonic_findWord(word) < 0) {
            return false;
        }
        wordCount++;
        word = strtok(NULL, " ");
    }

    // Must have exactly 12 words
    return wordCount == MNEMONIC_WORD_COUNT;
}

const char* mnemonic_getWord(uint16_t index) {
    if (index >= 2048) {
        return NULL;
    }
    return bip39_wordlist[index];
}

int16_t mnemonic_findWord(const char* word) {
    if (!word) {
        return -1;
    }

    // Binary search through sorted wordlist
    int left = 0;
    int right = 2047;

    while (left <= right) {
        int mid = (left + right) / 2;
        int cmp = strcmp(word, bip39_wordlist[mid]);
        if (cmp == 0) {
            return mid;
        } else if (cmp < 0) {
            right = mid - 1;
        } else {
            left = mid + 1;
        }
    }

    return -1;
}
