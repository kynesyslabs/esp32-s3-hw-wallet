/**
 * Display Module for Demos Hardware Wallet
 *
 * Recommended display: SSD1306 0.96" OLED (128x64, I2C)
 *   - Cheap (~$3-5)
 *   - Small form factor (0.96 inches diagonal)
 *   - I2C interface (works with STEMMA QT connector on QT Py ESP32-S3)
 *   - Low power consumption
 *   - Good visibility
 *
 * Alternative options:
 *   - SSD1306 0.91" OLED (128x32) - even smaller, fewer lines
 *   - SH1106 1.3" OLED (128x64) - slightly larger, same interface
 *
 * Connection via STEMMA QT / Qwiic:
 *   - SDA: GPIO 41 (SDA1 on QT Py ESP32-S3)
 *   - SCL: GPIO 40 (SCL1 on QT Py ESP32-S3)
 *   - VCC: 3.3V
 *   - GND: GND
 *
 * Required library: Adafruit_SSD1306 (add to platformio.ini lib_deps)
 *
 * @author Demos Network Team
 * @version 0.1.0 (stub)
 */

#ifndef DISPLAY_MODULE_H
#define DISPLAY_MODULE_H

#include <Arduino.h>

// Display configuration
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
#define DISPLAY_I2C_ADDRESS 0x3C  // Common SSD1306 address (some use 0x3D)

// Display states
enum DisplayScreen {
    SCREEN_SPLASH,           // Startup logo/animation
    SCREEN_STATUS,           // Main status (wallet loaded/not loaded)
    SCREEN_ADDRESS,          // Show wallet address (scrolling if needed)
    SCREEN_CONFIRM_SIGN,     // "Confirm signing?" prompt
    SCREEN_CONFIRM_GENERATE, // "Generate new wallet?" prompt
    SCREEN_CONFIRM_RECOVER,  // "Recover wallet?" prompt
    SCREEN_SUCCESS,          // Operation succeeded
    SCREEN_ERROR,            // Operation failed
    SCREEN_MNEMONIC,         // Display mnemonic words (paginated)
    SCREEN_PIN_ENTRY,        // PIN entry screen (future)
};

/**
 * Initialize the display module
 *
 * @return true if display initialized successfully, false otherwise
 */
bool display_init();

/**
 * Check if display is available/connected
 *
 * @return true if display is present
 */
bool display_isPresent();

/**
 * Clear the display
 */
void display_clear();

/**
 * Show splash screen on startup
 */
void display_showSplash();

/**
 * Show wallet status screen
 *
 * @param loaded Whether a wallet is loaded
 * @param address The wallet address (if loaded), can be NULL
 */
void display_showStatus(bool loaded, const char* address);

/**
 * Show the wallet address (with scrolling for long addresses)
 *
 * @param address The full address string
 */
void display_showAddress(const char* address);

/**
 * Show a confirmation prompt
 *
 * @param screen The confirmation screen type
 * @param detail Optional detail text (e.g., message being signed)
 * @return This is non-blocking; actual confirmation via button
 */
void display_showConfirm(DisplayScreen screen, const char* detail);

/**
 * Show success screen
 *
 * @param message Success message to display
 */
void display_showSuccess(const char* message);

/**
 * Show error screen
 *
 * @param message Error message to display
 */
void display_showError(const char* message);

/**
 * Show mnemonic words (paginated, 4 words per page)
 *
 * @param mnemonic Full mnemonic string (space-separated)
 * @param page Page number (0-2 for 12-word mnemonic)
 */
void display_showMnemonic(const char* mnemonic, int page);

/**
 * Update display (call in loop for animations/scrolling)
 */
void display_update();

/**
 * Turn display off (power saving)
 */
void display_off();

/**
 * Turn display on
 */
void display_on();

/**
 * Set display brightness
 *
 * @param brightness 0-255
 */
void display_setBrightness(uint8_t brightness);

#endif // DISPLAY_MODULE_H
