/**
 * Storage Module Implementation
 *
 * Uses ESP32 Preferences library for NVS access.
 * Currently stores plaintext - encryption hooks for future PIN integration.
 */

#include "storage_module.h"
#include <Preferences.h>
#include <string.h>

// ============================================================================
// CONSTANTS
// ============================================================================

#define NVS_NAMESPACE "wallet"
#define KEY_SEED "seed"
#define KEY_MNEMONIC "mnemonic"
#define KEY_INITIALIZED "init"

#define SEED_SIZE 32
#define MNEMONIC_MAX_SIZE 256

// ============================================================================
// STATE
// ============================================================================

static Preferences prefs;
static bool initialized = false;

// Encryption hooks (NULL = plaintext)
static EncryptFunc encryptFunc = NULL;
static DecryptFunc decryptFunc = NULL;

// ============================================================================
// INITIALIZATION
// ============================================================================

bool storage_init() {
    if (initialized) {
        return true;
    }

    // Open NVS namespace
    if (!prefs.begin(NVS_NAMESPACE, false)) {  // false = read/write mode
        Serial.println("[STORAGE] ERROR: Failed to open NVS namespace");
        return false;
    }

    initialized = true;

    // Check if wallet exists
    if (storage_hasWallet()) {
        Serial.println("[STORAGE] Existing wallet found in storage");
    } else {
        Serial.println("[STORAGE] No wallet in storage");
    }

    if (!storage_isEncrypted()) {
        Serial.println("[STORAGE] WARNING: Encryption NOT enabled (plaintext storage)");
    }

    return true;
}

bool storage_isInitialized() {
    return initialized;
}

// ============================================================================
// WALLET STORAGE
// ============================================================================

bool storage_hasWallet() {
    if (!initialized) {
        return false;
    }

    return prefs.isKey(KEY_SEED);
}

StorageResult storage_saveSeed(const uint8_t* seed, const char* mnemonic) {
    if (!initialized) {
        return STORAGE_NOT_INITIALIZED;
    }

    if (!seed) {
        return STORAGE_INVALID_DATA;
    }

    // Prepare data to store
    uint8_t dataToStore[SEED_SIZE + 32];  // Extra space for potential encryption overhead
    size_t dataLen = SEED_SIZE;

    if (encryptFunc != NULL) {
        // Encrypt seed before storing
        if (!encryptFunc(seed, SEED_SIZE, dataToStore, &dataLen)) {
            Serial.println("[STORAGE] ERROR: Encryption failed");
            return STORAGE_WRITE_ERROR;
        }
        Serial.println("[STORAGE] Seed encrypted");
    } else {
        // Store plaintext (development mode)
        memcpy(dataToStore, seed, SEED_SIZE);
        dataLen = SEED_SIZE;
        Serial.println("[STORAGE] WARNING: Storing seed as PLAINTEXT!");
    }

    // Write seed to NVS
    size_t written = prefs.putBytes(KEY_SEED, dataToStore, dataLen);
    if (written != dataLen) {
        Serial.println("[STORAGE] ERROR: Failed to write seed");
        return STORAGE_WRITE_ERROR;
    }

    // Optionally store mnemonic (also encrypted if hooks set)
    if (mnemonic != NULL && strlen(mnemonic) > 0) {
        if (encryptFunc != NULL) {
            // Encrypt mnemonic
            uint8_t encMnemonic[MNEMONIC_MAX_SIZE + 32];
            size_t encLen;
            if (!encryptFunc((const uint8_t*)mnemonic, strlen(mnemonic) + 1,
                            encMnemonic, &encLen)) {
                Serial.println("[STORAGE] WARNING: Failed to encrypt mnemonic");
                // Continue anyway - seed is already saved
            } else {
                prefs.putBytes(KEY_MNEMONIC, encMnemonic, encLen);
            }
        } else {
            // Store plaintext mnemonic
            prefs.putString(KEY_MNEMONIC, mnemonic);
            Serial.println("[STORAGE] WARNING: Storing mnemonic as PLAINTEXT!");
        }
    }

    // Mark as initialized
    prefs.putBool(KEY_INITIALIZED, true);

    Serial.println("[STORAGE] Wallet saved successfully");
    return STORAGE_OK;
}

StorageResult storage_loadSeed(uint8_t* seed) {
    if (!initialized) {
        return STORAGE_NOT_INITIALIZED;
    }

    if (!seed) {
        return STORAGE_INVALID_DATA;
    }

    if (!prefs.isKey(KEY_SEED)) {
        return STORAGE_NOT_FOUND;
    }

    // Read from NVS
    uint8_t storedData[SEED_SIZE + 32];  // Extra space for encryption overhead
    size_t readLen = prefs.getBytes(KEY_SEED, storedData, sizeof(storedData));

    if (readLen == 0) {
        Serial.println("[STORAGE] ERROR: Failed to read seed");
        return STORAGE_READ_ERROR;
    }

    if (decryptFunc != NULL) {
        // Decrypt seed
        size_t plainLen;
        if (!decryptFunc(storedData, readLen, seed, &plainLen)) {
            Serial.println("[STORAGE] ERROR: Decryption failed (wrong PIN?)");
            return STORAGE_READ_ERROR;
        }
        if (plainLen != SEED_SIZE) {
            Serial.println("[STORAGE] ERROR: Decrypted seed wrong size");
            return STORAGE_INVALID_DATA;
        }
        Serial.println("[STORAGE] Seed decrypted");
    } else {
        // Read plaintext
        if (readLen != SEED_SIZE) {
            Serial.println("[STORAGE] ERROR: Stored seed wrong size");
            return STORAGE_INVALID_DATA;
        }
        memcpy(seed, storedData, SEED_SIZE);
        Serial.println("[STORAGE] Seed loaded (plaintext)");
    }

    return STORAGE_OK;
}

StorageResult storage_loadMnemonic(char* mnemonic) {
    if (!initialized) {
        return STORAGE_NOT_INITIALIZED;
    }

    if (!mnemonic) {
        return STORAGE_INVALID_DATA;
    }

    if (!prefs.isKey(KEY_MNEMONIC)) {
        return STORAGE_NOT_FOUND;
    }

    if (decryptFunc != NULL) {
        // Read and decrypt
        uint8_t encData[MNEMONIC_MAX_SIZE + 32];
        size_t readLen = prefs.getBytes(KEY_MNEMONIC, encData, sizeof(encData));
        if (readLen == 0) {
            return STORAGE_READ_ERROR;
        }

        size_t plainLen;
        if (!decryptFunc(encData, readLen, (uint8_t*)mnemonic, &plainLen)) {
            return STORAGE_READ_ERROR;
        }
    } else {
        // Read plaintext string
        String stored = prefs.getString(KEY_MNEMONIC, "");
        if (stored.length() == 0) {
            return STORAGE_NOT_FOUND;
        }
        strcpy(mnemonic, stored.c_str());
    }

    return STORAGE_OK;
}

StorageResult storage_wipe() {
    if (!initialized) {
        return STORAGE_NOT_INITIALIZED;
    }

    Serial.println("[STORAGE] WIPING ALL WALLET DATA!");

    // Remove all keys
    prefs.remove(KEY_SEED);
    prefs.remove(KEY_MNEMONIC);
    prefs.remove(KEY_INITIALIZED);

    // Clear entire namespace to be safe
    prefs.clear();

    Serial.println("[STORAGE] Wallet data erased");
    return STORAGE_OK;
}

// ============================================================================
// ENCRYPTION HOOKS
// ============================================================================

void storage_setEncryption(EncryptFunc encrypt, DecryptFunc decrypt) {
    encryptFunc = encrypt;
    decryptFunc = decrypt;

    if (encrypt != NULL && decrypt != NULL) {
        Serial.println("[STORAGE] Encryption hooks enabled");
    } else {
        Serial.println("[STORAGE] Encryption disabled (plaintext mode)");
    }
}

bool storage_isEncrypted() {
    return (encryptFunc != NULL && decryptFunc != NULL);
}
