/**
 * Storage Module for Demos Hardware Wallet
 *
 * Handles persistent storage of wallet data in NVS (Non-Volatile Storage).
 *
 * CURRENT: Plaintext storage (development only!)
 * FUTURE: Hook in encryption via PIN-derived key
 *
 * Storage Layout:
 *   NVS Namespace: "wallet"
 *   Keys:
 *     - "seed"     : 32 bytes - Ed25519 seed
 *     - "mnemonic" : string   - 12-word mnemonic (optional backup)
 *     - "initialized" : bool  - Whether wallet has been set up
 *
 * @author Demos Network Team
 * @version 0.1.0
 */

#ifndef STORAGE_MODULE_H
#define STORAGE_MODULE_H

#include <Arduino.h>
#include <stdint.h>

// ============================================================================
// STORAGE RESULTS
// ============================================================================

enum StorageResult {
    STORAGE_OK = 0,
    STORAGE_NOT_INITIALIZED,
    STORAGE_NOT_FOUND,
    STORAGE_WRITE_ERROR,
    STORAGE_READ_ERROR,
    STORAGE_INVALID_DATA,
};

// ============================================================================
// INITIALIZATION
// ============================================================================

/**
 * Initialize the storage module
 *
 * Opens NVS namespace and checks for existing wallet.
 *
 * @return true on success
 */
bool storage_init();

/**
 * Check if storage is initialized
 *
 * @return true if init() was called successfully
 */
bool storage_isInitialized();

// ============================================================================
// WALLET STORAGE
// ============================================================================

/**
 * Check if a wallet exists in storage
 *
 * @return true if seed is stored
 */
bool storage_hasWallet();

/**
 * Store wallet seed (and optionally mnemonic)
 *
 * CURRENT: Stores plaintext (INSECURE!)
 * FUTURE: Will encrypt with PIN-derived key
 *
 * @param seed Ed25519 seed (32 bytes)
 * @param mnemonic Optional mnemonic string (can be NULL)
 * @return StorageResult
 */
StorageResult storage_saveSeed(const uint8_t* seed, const char* mnemonic);

/**
 * Load wallet seed from storage
 *
 * CURRENT: Loads plaintext (INSECURE!)
 * FUTURE: Will decrypt with PIN-derived key
 *
 * @param seed Output buffer for seed (32 bytes)
 * @return StorageResult
 */
StorageResult storage_loadSeed(uint8_t* seed);

/**
 * Load mnemonic from storage (if saved)
 *
 * @param mnemonic Output buffer (at least 256 bytes)
 * @return StorageResult (STORAGE_NOT_FOUND if mnemonic wasn't saved)
 */
StorageResult storage_loadMnemonic(char* mnemonic);

/**
 * Erase all wallet data from storage
 *
 * @return StorageResult
 */
StorageResult storage_wipe();

// ============================================================================
// ENCRYPTION HOOKS (for future PIN integration)
// ============================================================================

/**
 * Encryption function pointer type
 *
 * When PIN module is ready, set this to encrypt data before storage.
 *
 * @param plaintext Input data
 * @param len Data length
 * @param ciphertext Output buffer (may be larger than plaintext)
 * @param ciphertext_len Output: actual ciphertext length
 * @return true on success
 */
typedef bool (*EncryptFunc)(const uint8_t* plaintext, size_t len,
                            uint8_t* ciphertext, size_t* ciphertext_len);

/**
 * Decryption function pointer type
 *
 * @param ciphertext Input data
 * @param len Data length
 * @param plaintext Output buffer
 * @param plaintext_len Output: actual plaintext length
 * @return true on success
 */
typedef bool (*DecryptFunc)(const uint8_t* ciphertext, size_t len,
                            uint8_t* plaintext, size_t* plaintext_len);

/**
 * Set encryption/decryption hooks
 *
 * Call this to enable encrypted storage. Pass NULL to disable.
 *
 * @param encrypt Encryption function (or NULL for plaintext)
 * @param decrypt Decryption function (or NULL for plaintext)
 */
void storage_setEncryption(EncryptFunc encrypt, DecryptFunc decrypt);

/**
 * Check if encryption is enabled
 *
 * @return true if encryption hooks are set
 */
bool storage_isEncrypted();

#endif // STORAGE_MODULE_H
