/**
 * PIN Module for Demos Hardware Wallet
 *
 * Implements PIN-based protection using 3 physical buttons.
 * PIN is a 6-press sequence using buttons 1, 2, 3.
 *
 * Example PIN: 1-1-3-3-2-1
 *
 * HARDWARE SETUP (Future):
 *   - Button 1: GPIO XX (TBD)
 *   - Button 2: GPIO XX (TBD)
 *   - Button 3: GPIO XX (TBD)
 *   - All buttons: Active LOW with internal pull-up
 *
 * SECURITY NOTES:
 *   - PIN is NOT stored directly
 *   - PIN is used to derive encryption key: PBKDF2(PIN, salt, iterations)
 *   - Seed is encrypted with derived key and stored in NVS
 *   - Wrong PIN = decryption fails = no access to seed
 *   - After N wrong attempts, device wipes itself
 *
 * STORAGE ARCHITECTURE:
 *   ┌─────────────────────────────────────────────────────┐
 *   │                    NVS Flash                        │
 *   │  ┌─────────────────────────────────────────────┐   │
 *   │  │ salt (16 bytes random)                      │   │
 *   │  │ iv (16 bytes random)                        │   │
 *   │  │ encrypted_seed (32 bytes AES-256)           │   │
 *   │  │ auth_tag (16 bytes HMAC)                    │   │
 *   │  │ fail_count (uint8_t)                        │   │
 *   │  └─────────────────────────────────────────────┘   │
 *   └─────────────────────────────────────────────────────┘
 *
 *   Key derivation: PBKDF2-SHA256(PIN_string, salt, 100000) → AES key
 *
 * @author Demos Network Team
 * @version 0.1.0 (stub)
 */

#ifndef PIN_MODULE_H
#define PIN_MODULE_H

#include <Arduino.h>
#include <stdint.h>

// ============================================================================
// CONFIGURATION
// ============================================================================

#define PIN_LENGTH 6              // Fixed 6-press sequence
#define PIN_BUTTONS 3             // 3 physical buttons (1, 2, 3)
#define PIN_MAX_ATTEMPTS 5        // Wipe after this many failures
#define PIN_LOCKOUT_MS 30000      // 30 second lockout between attempts

// Button GPIO pins (TBD - update when hardware is connected)
#define BUTTON_1_PIN 0            // Placeholder - update with real GPIO
#define BUTTON_2_PIN 1            // Placeholder - update with real GPIO
#define BUTTON_3_PIN 2            // Placeholder - update with real GPIO

// ============================================================================
// TYPES
// ============================================================================

/**
 * PIN entry result
 */
enum PinResult {
    PIN_OK = 0,
    PIN_WRONG,
    PIN_LOCKED_OUT,
    PIN_WIPED,
    PIN_NOT_SET,
    PIN_STORAGE_ERROR,
    PIN_CANCELLED,
};

/**
 * PIN state
 */
enum PinState {
    PIN_STATE_NO_PIN,           // No PIN configured (first use)
    PIN_STATE_LOCKED,           // PIN set, wallet locked
    PIN_STATE_UNLOCKED,         // PIN verified, wallet accessible
    PIN_STATE_LOCKOUT,          // Too many failures, temporary lockout
};

/**
 * PIN sequence (6 button presses, values 1-3)
 */
typedef struct {
    uint8_t presses[PIN_LENGTH];  // Each value is 1, 2, or 3
} PinSequence;

// ============================================================================
// INITIALIZATION
// ============================================================================

/**
 * Initialize the PIN module
 *
 * Sets up button GPIOs and loads state from NVS.
 *
 * @return true on success
 */
bool pin_init();

/**
 * Get current PIN state
 *
 * @return Current PinState
 */
PinState pin_getState();

/**
 * Check if a PIN is configured
 *
 * @return true if PIN has been set up
 */
bool pin_isConfigured();

// ============================================================================
// PIN ENTRY (BUTTON-BASED)
// ============================================================================

/**
 * Wait for user to enter PIN via buttons
 *
 * Blocks until 6 button presses are received or timeout.
 * LED feedback during entry (e.g., blink on each press).
 *
 * @param sequence Output: the entered sequence
 * @param timeout_ms Timeout in milliseconds (0 = no timeout)
 * @return PIN_OK if sequence captured, PIN_CANCELLED on timeout
 */
PinResult pin_captureFromButtons(PinSequence* sequence, uint32_t timeout_ms);

/**
 * Convert PIN sequence to string for key derivation
 *
 * Example: {1,1,3,3,2,1} → "113321"
 *
 * @param sequence Input sequence
 * @param str Output string buffer (at least 7 bytes)
 */
void pin_sequenceToString(const PinSequence* sequence, char* str);

// ============================================================================
// PIN SETUP AND VERIFICATION
// ============================================================================

/**
 * Set up a new PIN (first time or after wipe)
 *
 * Requires entering PIN twice for confirmation.
 * Generates random salt and stores encrypted marker in NVS.
 *
 * @param pin The PIN sequence to set
 * @return PIN_OK on success
 */
PinResult pin_setup(const PinSequence* pin);

/**
 * Verify entered PIN
 *
 * Derives key from PIN and attempts to decrypt verification data.
 * Increments fail counter on wrong PIN.
 *
 * @param pin The PIN sequence to verify
 * @return PIN_OK if correct, PIN_WRONG if incorrect, PIN_WIPED if max attempts exceeded
 */
PinResult pin_verify(const PinSequence* pin);

/**
 * Change PIN (requires current PIN verification first)
 *
 * @param old_pin Current PIN
 * @param new_pin New PIN to set
 * @return PIN_OK on success, PIN_WRONG if old PIN incorrect
 */
PinResult pin_change(const PinSequence* old_pin, const PinSequence* new_pin);

// ============================================================================
// ENCRYPTED SEED STORAGE
// ============================================================================

/**
 * Store seed encrypted with PIN-derived key
 *
 * Must be unlocked (PIN verified) first.
 *
 * @param seed Ed25519 seed (32 bytes)
 * @param pin PIN used to derive encryption key
 * @return PIN_OK on success
 */
PinResult pin_storeSeed(const uint8_t* seed, const PinSequence* pin);

/**
 * Load and decrypt seed
 *
 * @param seed Output buffer for decrypted seed (32 bytes)
 * @param pin PIN used to derive decryption key
 * @return PIN_OK on success, PIN_WRONG if decryption fails
 */
PinResult pin_loadSeed(uint8_t* seed, const PinSequence* pin);

/**
 * Check if encrypted seed exists in storage
 *
 * @return true if seed is stored
 */
bool pin_hasSeed();

// ============================================================================
// SECURITY OPERATIONS
// ============================================================================

/**
 * Get remaining PIN attempts before wipe
 *
 * @return Number of attempts remaining (0 = next wrong PIN wipes device)
 */
uint8_t pin_getRemainingAttempts();

/**
 * Get lockout time remaining (if in lockout state)
 *
 * @return Milliseconds until lockout expires (0 if not locked out)
 */
uint32_t pin_getLockoutRemaining();

/**
 * Wipe all stored data (seed, PIN, everything)
 *
 * Called automatically after too many wrong attempts.
 * Can also be called manually for factory reset.
 *
 * @return true on success
 */
bool pin_wipeAll();

/**
 * Lock the wallet (require PIN again)
 *
 * Call this on timeout or user request.
 */
void pin_lock();

// ============================================================================
// BUTTON HARDWARE (LOW-LEVEL)
// ============================================================================

/**
 * Check if a specific button is currently pressed
 *
 * @param button Button number (1, 2, or 3)
 * @return true if pressed
 */
bool pin_isButtonPressed(uint8_t button);

/**
 * Wait for any button press with debounce
 *
 * @param timeout_ms Timeout (0 = wait forever)
 * @return Button number (1-3) or 0 on timeout
 */
uint8_t pin_waitForButton(uint32_t timeout_ms);

#endif // PIN_MODULE_H
