/**
 * Firmware Integrity Module Implementation
 *
 * Uses ESP32 partition API to read firmware and calculate SHA256 hash.
 * The hash is stored in NVS for comparison on subsequent boots.
 */

#include "integrity_module.h"
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include <Preferences.h>
#include <SHA256.h>  // From Crypto library

// ============================================================================
// CONSTANTS
// ============================================================================

#define NVS_NAMESPACE "fw_integrity"
#define KEY_HASH "fw_hash"
#define HASH_CHUNK_SIZE 4096  // Read firmware in 4KB chunks

// ============================================================================
// STATE
// ============================================================================

static Preferences integrityPrefs;
static bool initialized = false;
static uint8_t currentHash[FIRMWARE_HASH_SIZE];
static bool hashCalculated = false;

// ============================================================================
// INITIALIZATION
// ============================================================================

bool integrity_init() {
    if (initialized) {
        return true;
    }

    if (!integrityPrefs.begin(NVS_NAMESPACE, false)) {
        Serial.println("[INTEGRITY] ERROR: Failed to open NVS namespace");
        return false;
    }

    initialized = true;
    Serial.println("[INTEGRITY] Module initialized");
    return true;
}

// ============================================================================
// HASH CALCULATION
// ============================================================================

bool integrity_calculateHash(uint8_t* hash) {
    if (!initialized) {
        return false;
    }

    // Get the currently running partition
    const esp_partition_t* partition = esp_ota_get_running_partition();
    if (partition == NULL) {
        Serial.println("[INTEGRITY] ERROR: Could not get running partition");
        return false;
    }

    Serial.print("[INTEGRITY] Hashing partition: ");
    Serial.print(partition->label);
    Serial.print(" (");
    Serial.print(partition->size);
    Serial.println(" bytes)");

    // Calculate SHA256 of the firmware
    SHA256 sha256;
    sha256.reset();

    uint8_t* buffer = (uint8_t*)malloc(HASH_CHUNK_SIZE);
    if (buffer == NULL) {
        Serial.println("[INTEGRITY] ERROR: Failed to allocate buffer");
        return false;
    }

    size_t offset = 0;
    size_t remaining = partition->size;

    while (remaining > 0) {
        size_t toRead = (remaining > HASH_CHUNK_SIZE) ? HASH_CHUNK_SIZE : remaining;

        esp_err_t err = esp_partition_read(partition, offset, buffer, toRead);
        if (err != ESP_OK) {
            Serial.print("[INTEGRITY] ERROR: Partition read failed at offset ");
            Serial.println(offset);
            free(buffer);
            return false;
        }

        sha256.update(buffer, toRead);
        offset += toRead;
        remaining -= toRead;
    }

    free(buffer);
    sha256.finalize(hash, FIRMWARE_HASH_SIZE);

    // Cache the result
    memcpy(currentHash, hash, FIRMWARE_HASH_SIZE);
    hashCalculated = true;

    Serial.println("[INTEGRITY] Hash calculation complete");
    return true;
}

// ============================================================================
// VERIFICATION
// ============================================================================

IntegrityResult integrity_verify() {
    if (!initialized) {
        if (!integrity_init()) {
            return INTEGRITY_INIT_ERROR;
        }
    }

    // Calculate current firmware hash
    uint8_t calculatedHash[FIRMWARE_HASH_SIZE];
    if (!integrity_calculateHash(calculatedHash)) {
        return INTEGRITY_READ_ERROR;
    }

    // Check if we have a stored hash
    if (!integrityPrefs.isKey(KEY_HASH)) {
        Serial.println("[INTEGRITY] No stored hash - first boot detected");
        Serial.println("[INTEGRITY] Storing current firmware hash...");

        // Store the current hash for future verification
        integrityPrefs.putBytes(KEY_HASH, calculatedHash, FIRMWARE_HASH_SIZE);

        return INTEGRITY_NO_EXPECTED;
    }

    // Load stored hash
    uint8_t storedHash[FIRMWARE_HASH_SIZE];
    size_t readLen = integrityPrefs.getBytes(KEY_HASH, storedHash, FIRMWARE_HASH_SIZE);

    if (readLen != FIRMWARE_HASH_SIZE) {
        Serial.println("[INTEGRITY] ERROR: Stored hash has wrong size");
        return INTEGRITY_READ_ERROR;
    }

    // Compare hashes
    if (memcmp(calculatedHash, storedHash, FIRMWARE_HASH_SIZE) == 0) {
        Serial.println("[INTEGRITY] Firmware integrity VERIFIED");
        return INTEGRITY_OK;
    } else {
        Serial.println("[INTEGRITY] WARNING: Firmware hash MISMATCH!");
        Serial.println("[INTEGRITY] This could indicate firmware tampering or a legitimate update.");
        return INTEGRITY_HASH_MISMATCH;
    }
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

bool integrity_getHashHex(char* hexHash) {
    if (!hashCalculated) {
        if (!integrity_calculateHash(currentHash)) {
            return false;
        }
    }

    // Convert to hex string
    static const char hexChars[] = "0123456789abcdef";
    for (int i = 0; i < FIRMWARE_HASH_SIZE; i++) {
        hexHash[i * 2] = hexChars[(currentHash[i] >> 4) & 0x0F];
        hexHash[i * 2 + 1] = hexChars[currentHash[i] & 0x0F];
    }
    hexHash[FIRMWARE_HASH_SIZE * 2] = '\0';

    return true;
}

bool integrity_updateStoredHash() {
    if (!initialized) {
        if (!integrity_init()) {
            return false;
        }
    }

    uint8_t hash[FIRMWARE_HASH_SIZE];
    if (!integrity_calculateHash(hash)) {
        return false;
    }

    // Store the new hash
    size_t written = integrityPrefs.putBytes(KEY_HASH, hash, FIRMWARE_HASH_SIZE);
    if (written != FIRMWARE_HASH_SIZE) {
        Serial.println("[INTEGRITY] ERROR: Failed to store new hash");
        return false;
    }

    Serial.println("[INTEGRITY] Stored hash updated successfully");
    return true;
}
