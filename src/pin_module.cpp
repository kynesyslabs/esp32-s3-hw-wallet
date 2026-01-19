/**
 * PIN Module Implementation (STUB)
 *
 * This is a STUB that compiles but does nothing.
 * Real implementation requires:
 * - Physical buttons connected
 * - NVS storage configured
 * - Crypto libraries for PBKDF2 and AES
 *
 * ============================================================================
 * HOW TO IMPLEMENT (when buttons are ready):
 * ============================================================================
 *
 * 1. Connect 3 buttons to GPIO pins with pull-up resistors
 *    - Update BUTTON_1_PIN, BUTTON_2_PIN, BUTTON_3_PIN in header
 *    - Buttons should be active LOW (pressed = LOW)
 *
 * 2. Add required libraries to platformio.ini:
 *    lib_deps =
 *      rweather/Crypto@^0.4.0  ; Already have this for Ed25519
 *
 * 3. Add NVS support:
 *    #include <Preferences.h>  ; Arduino ESP32 NVS wrapper
 *
 * 4. Implement key derivation:
 *    - PBKDF2-SHA256 with 100,000 iterations
 *    - Salt: 16 random bytes (stored in NVS)
 *    - Output: 32-byte AES key
 *
 * 5. Implement seed encryption:
 *    - AES-256-GCM (authenticated encryption)
 *    - IV: 16 random bytes per encryption
 *    - Store: salt || iv || ciphertext || tag
 *
 * ============================================================================
 * SECURITY IMPLEMENTATION NOTES:
 * ============================================================================
 *
 * PIN → KEY DERIVATION:
 *   PIN "113321" + salt → PBKDF2(100000 iterations) → 32-byte AES key
 *
 *   Why PBKDF2?
 *   - Slows down brute force attacks
 *   - 100K iterations = ~0.5 sec per attempt on ESP32
 *   - 3^6 = 729 possible PINs × 0.5 sec = 6 minutes worst case
 *   - But with 5 attempt limit, attacker gets 5 guesses only
 *
 * STORAGE FORMAT:
 *   NVS Key "wallet_pin":
 *     salt[16] || iv[16] || encrypted_verification[16] || tag[16]
 *
 *   NVS Key "wallet_seed":
 *     iv[16] || encrypted_seed[32] || tag[16]
 *
 *   NVS Key "wallet_fails":
 *     uint8_t fail_count
 *
 * ANTI-BRUTE-FORCE:
 *   - 5 wrong attempts → device wipes all data
 *   - 30 second lockout between attempts (in-memory only)
 *   - Fail counter stored in NVS (survives reboot)
 *
 * ============================================================================
 */

#include "pin_module.h"
#include <string.h>

// ============================================================================
// STUB STATE
// ============================================================================

static bool initialized = false;
static PinState currentState = PIN_STATE_NO_PIN;
static uint8_t failCount = 0;
static uint32_t lockoutUntil = 0;

// Simulated storage for stub testing
static bool pinConfigured = false;
static bool seedStored = false;
static PinSequence storedPin;  // STUB ONLY - real impl never stores PIN!
static uint8_t storedSeed[32]; // STUB ONLY - real impl encrypts!

// ============================================================================
// INITIALIZATION
// ============================================================================

bool pin_init() {
    // STUB: Just mark as initialized
    // Real implementation would:
    // 1. Configure button GPIOs with pull-ups
    // 2. Load fail count from NVS
    // 3. Check if PIN is configured
    // 4. Set initial state

    Serial.println("[PIN] WARNING: Running STUB implementation");
    Serial.println("[PIN] No real encryption or button support");

    initialized = true;

    // In stub, check our simulated storage
    if (pinConfigured) {
        currentState = PIN_STATE_LOCKED;
    } else {
        currentState = PIN_STATE_NO_PIN;
    }

    return true;
}

PinState pin_getState() {
    return currentState;
}

bool pin_isConfigured() {
    return pinConfigured;
}

// ============================================================================
// PIN ENTRY (BUTTON-BASED) - STUB
// ============================================================================

PinResult pin_captureFromButtons(PinSequence* sequence, uint32_t timeout_ms) {
    // STUB: Cannot capture from buttons without hardware
    // Real implementation would:
    // 1. Wait for button presses with debounce
    // 2. Provide LED feedback on each press
    // 3. Fill sequence->presses array
    // 4. Return after 6 presses or timeout

    (void)sequence;
    (void)timeout_ms;

    Serial.println("[PIN] STUB: Button capture not available");
    Serial.println("[PIN] Use serial commands for testing");

    return PIN_CANCELLED;
}

void pin_sequenceToString(const PinSequence* sequence, char* str) {
    for (int i = 0; i < PIN_LENGTH; i++) {
        str[i] = '0' + sequence->presses[i];  // 1,2,3 → '1','2','3'
    }
    str[PIN_LENGTH] = '\0';
}

// ============================================================================
// PIN SETUP AND VERIFICATION - STUB
// ============================================================================

PinResult pin_setup(const PinSequence* pin) {
    if (!initialized) {
        return PIN_STORAGE_ERROR;
    }

    // STUB: Just store the PIN directly (INSECURE!)
    // Real implementation would:
    // 1. Generate random 16-byte salt
    // 2. Derive key: PBKDF2(pin_string, salt, 100000)
    // 3. Encrypt verification marker with derived key
    // 4. Store salt + encrypted marker in NVS
    // 5. Reset fail counter

    Serial.println("[PIN] STUB: Storing PIN (INSECURE - stub only!)");

    memcpy(&storedPin, pin, sizeof(PinSequence));
    pinConfigured = true;
    failCount = 0;
    currentState = PIN_STATE_LOCKED;

    char pinStr[7];
    pin_sequenceToString(pin, pinStr);
    Serial.print("[PIN] STUB: PIN set to: ");
    Serial.println(pinStr);

    return PIN_OK;
}

PinResult pin_verify(const PinSequence* pin) {
    if (!initialized) {
        return PIN_STORAGE_ERROR;
    }

    if (!pinConfigured) {
        return PIN_NOT_SET;
    }

    // Check lockout
    if (currentState == PIN_STATE_LOCKOUT) {
        uint32_t remaining = pin_getLockoutRemaining();
        if (remaining > 0) {
            Serial.print("[PIN] Locked out for ");
            Serial.print(remaining / 1000);
            Serial.println(" more seconds");
            return PIN_LOCKED_OUT;
        }
        currentState = PIN_STATE_LOCKED;
    }

    // STUB: Direct comparison (INSECURE!)
    // Real implementation would:
    // 1. Derive key from PIN using stored salt
    // 2. Try to decrypt verification marker
    // 3. If decryption succeeds, PIN is correct

    bool match = true;
    for (int i = 0; i < PIN_LENGTH; i++) {
        if (pin->presses[i] != storedPin.presses[i]) {
            match = false;
            break;
        }
    }

    if (match) {
        Serial.println("[PIN] STUB: PIN correct");
        failCount = 0;
        currentState = PIN_STATE_UNLOCKED;
        return PIN_OK;
    } else {
        failCount++;
        Serial.print("[PIN] STUB: Wrong PIN. Attempts remaining: ");
        Serial.println(PIN_MAX_ATTEMPTS - failCount);

        if (failCount >= PIN_MAX_ATTEMPTS) {
            Serial.println("[PIN] MAX ATTEMPTS EXCEEDED - WIPING!");
            pin_wipeAll();
            return PIN_WIPED;
        }

        // Start lockout
        lockoutUntil = millis() + PIN_LOCKOUT_MS;
        currentState = PIN_STATE_LOCKOUT;
        return PIN_WRONG;
    }
}

PinResult pin_change(const PinSequence* old_pin, const PinSequence* new_pin) {
    PinResult result = pin_verify(old_pin);
    if (result != PIN_OK) {
        return result;
    }

    return pin_setup(new_pin);
}

// ============================================================================
// ENCRYPTED SEED STORAGE - STUB
// ============================================================================

PinResult pin_storeSeed(const uint8_t* seed, const PinSequence* pin) {
    if (!initialized) {
        return PIN_STORAGE_ERROR;
    }

    // Verify PIN first
    PinResult result = pin_verify(pin);
    if (result != PIN_OK) {
        return result;
    }

    // STUB: Store seed directly (INSECURE!)
    // Real implementation would:
    // 1. Derive AES key from PIN
    // 2. Generate random IV
    // 3. Encrypt seed with AES-256-GCM
    // 4. Store IV + ciphertext + tag in NVS

    Serial.println("[PIN] STUB: Storing seed (UNENCRYPTED - stub only!)");

    memcpy(storedSeed, seed, 32);
    seedStored = true;

    return PIN_OK;
}

PinResult pin_loadSeed(uint8_t* seed, const PinSequence* pin) {
    if (!initialized) {
        return PIN_STORAGE_ERROR;
    }

    if (!seedStored) {
        return PIN_NOT_SET;
    }

    // Verify PIN first
    PinResult result = pin_verify(pin);
    if (result != PIN_OK) {
        return result;
    }

    // STUB: Load seed directly (INSECURE!)
    // Real implementation would:
    // 1. Derive AES key from PIN
    // 2. Load IV + ciphertext + tag from NVS
    // 3. Decrypt and verify with AES-256-GCM
    // 4. Return decrypted seed

    Serial.println("[PIN] STUB: Loading seed (UNENCRYPTED - stub only!)");

    memcpy(seed, storedSeed, 32);
    return PIN_OK;
}

bool pin_hasSeed() {
    return seedStored;
}

// ============================================================================
// SECURITY OPERATIONS
// ============================================================================

uint8_t pin_getRemainingAttempts() {
    if (failCount >= PIN_MAX_ATTEMPTS) {
        return 0;
    }
    return PIN_MAX_ATTEMPTS - failCount;
}

uint32_t pin_getLockoutRemaining() {
    if (currentState != PIN_STATE_LOCKOUT) {
        return 0;
    }

    uint32_t now = millis();
    if (now >= lockoutUntil) {
        return 0;
    }

    return lockoutUntil - now;
}

bool pin_wipeAll() {
    Serial.println("[PIN] WIPING ALL DATA!");

    // Clear all stored data
    memset(&storedPin, 0, sizeof(storedPin));
    memset(storedSeed, 0, sizeof(storedSeed));
    pinConfigured = false;
    seedStored = false;
    failCount = 0;
    currentState = PIN_STATE_NO_PIN;

    // Real implementation would:
    // 1. Erase NVS namespace
    // 2. Overwrite with random data first
    // 3. Reset all state

    Serial.println("[PIN] All data wiped. Device reset to factory state.");
    return true;
}

void pin_lock() {
    if (currentState == PIN_STATE_UNLOCKED) {
        currentState = PIN_STATE_LOCKED;
        Serial.println("[PIN] Wallet locked");
    }
}

// ============================================================================
// BUTTON HARDWARE - STUB
// ============================================================================

bool pin_isButtonPressed(uint8_t button) {
    // STUB: No buttons connected
    // Real implementation would read GPIO state

    (void)button;
    return false;
}

uint8_t pin_waitForButton(uint32_t timeout_ms) {
    // STUB: No buttons connected
    // Real implementation would:
    // 1. Wait for any button LOW state
    // 2. Debounce (wait ~50ms, verify still pressed)
    // 3. Wait for release
    // 4. Return button number

    (void)timeout_ms;
    return 0;  // Timeout / no button
}

// ============================================================================
// REAL IMPLEMENTATION TEMPLATE
// ============================================================================

/*
#include <Preferences.h>
#include <HKDF.h>
#include <SHA256.h>
#include <AES.h>
#include <GCM.h>

static Preferences prefs;

// PBKDF2-SHA256 implementation
static void pbkdf2_sha256(const char* password, const uint8_t* salt, size_t saltLen,
                          uint32_t iterations, uint8_t* output, size_t outputLen) {
    // Implementation using SHA256 and HMAC
    // See RFC 8018 for PBKDF2 specification
    ...
}

PinResult pin_storeSeed_real(const uint8_t* seed, const PinSequence* pin) {
    // Load salt from NVS
    uint8_t salt[16];
    prefs.getBytes("salt", salt, 16);

    // Derive key from PIN
    char pinStr[7];
    pin_sequenceToString(pin, pinStr);

    uint8_t aesKey[32];
    pbkdf2_sha256(pinStr, salt, 16, 100000, aesKey, 32);

    // Generate random IV
    uint8_t iv[16];
    esp_fill_random(iv, 16);

    // Encrypt with AES-256-GCM
    GCM<AES256> gcm;
    gcm.setKey(aesKey, 32);
    gcm.setIV(iv, 16);

    uint8_t ciphertext[32];
    uint8_t tag[16];
    gcm.encrypt(ciphertext, seed, 32);
    gcm.computeTag(tag, 16);

    // Clear key from RAM
    memset(aesKey, 0, 32);
    memset(pinStr, 0, 7);

    // Store in NVS: iv || ciphertext || tag
    uint8_t blob[64];
    memcpy(blob, iv, 16);
    memcpy(blob + 16, ciphertext, 32);
    memcpy(blob + 48, tag, 16);

    prefs.putBytes("seed", blob, 64);

    return PIN_OK;
}
*/
