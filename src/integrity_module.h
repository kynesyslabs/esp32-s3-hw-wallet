/**
 * Demos Hardware Wallet - Firmware Integrity Module
 *
 * Implements firmware self-verification using SHA256 hash
 * of the running application partition.
 *
 * This provides basic tamper detection - if the firmware is
 * modified, the hash check will fail.
 */

#ifndef INTEGRITY_MODULE_H
#define INTEGRITY_MODULE_H

#include <Arduino.h>
#include <stdint.h>

// SHA256 hash size
#define FIRMWARE_HASH_SIZE 32

/**
 * Result codes for integrity check
 */
typedef enum {
    INTEGRITY_OK = 0,              // Firmware integrity verified
    INTEGRITY_HASH_MISMATCH = 1,   // Hash does not match expected
    INTEGRITY_READ_ERROR = 2,      // Failed to read partition
    INTEGRITY_NO_EXPECTED = 3,     // No expected hash stored (first boot)
    INTEGRITY_INIT_ERROR = 4       // Initialization error
} IntegrityResult;

/**
 * Initialize the integrity module
 * @return true on success
 */
bool integrity_init();

/**
 * Calculate SHA256 hash of the running firmware
 * @param hash Output buffer for hash (32 bytes)
 * @return true on success
 */
bool integrity_calculateHash(uint8_t* hash);

/**
 * Verify firmware integrity against stored hash
 *
 * On first boot (no stored hash), this stores the current hash
 * and returns INTEGRITY_NO_EXPECTED.
 *
 * @return IntegrityResult code
 */
IntegrityResult integrity_verify();

/**
 * Get the current firmware hash as hex string
 * @param hexHash Output buffer (at least 65 bytes)
 * @return true on success
 */
bool integrity_getHashHex(char* hexHash);

/**
 * Force recalculate and store the firmware hash
 * Use after authorized firmware update
 * @return true on success
 */
bool integrity_updateStoredHash();

#endif // INTEGRITY_MODULE_H
