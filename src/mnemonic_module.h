/**
 * Demos Hardware Wallet - Mnemonic Module
 *
 * Implements:
 * - BIP39 mnemonic generation
 * - Mnemonic to seed conversion
 */

#ifndef MNEMONIC_MODULE_H
#define MNEMONIC_MODULE_H

#include <Arduino.h>
#include <stdint.h>

// BIP39 constants
#define MNEMONIC_WORD_COUNT 12
#define MNEMONIC_MAX_LENGTH 256  // Max chars for 12 words
#define BIP39_SEED_SIZE 64       // BIP39 produces 64-byte seed via PBKDF2

/**
 * Initialize the mnemonic module (sets up RNG)
 * @return true on success
 */
bool mnemonic_init();

/**
 * Generate a new 12-word BIP39 mnemonic
 * @param mnemonic Output buffer for mnemonic (at least MNEMONIC_MAX_LENGTH bytes)
 * @return true on success
 */
bool mnemonic_generate(char* mnemonic);

/**
 * Convert mnemonic to BIP39 seed using PBKDF2
 * @param mnemonic Input mnemonic (space-separated words)
 * @param seed Output seed buffer (BIP39_SEED_SIZE = 64 bytes)
 * @return true on success
 */
bool mnemonic_toSeed(const char* mnemonic, uint8_t* seed);

/**
 * Validate a mnemonic phrase
 * @param mnemonic Input mnemonic to validate
 * @return true if valid BIP39 mnemonic
 */
bool mnemonic_validate(const char* mnemonic);

/**
 * Get word at index from BIP39 wordlist
 * @param index Word index (0-2047)
 * @return Pointer to word or NULL if invalid index
 */
const char* mnemonic_getWord(uint16_t index);

/**
 * Find word index in BIP39 wordlist
 * @param word Word to find
 * @return Word index (0-2047) or -1 if not found
 */
int16_t mnemonic_findWord(const char* word);

#endif // MNEMONIC_MODULE_H
