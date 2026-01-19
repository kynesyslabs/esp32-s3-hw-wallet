/**
 * Display Module Implementation (STUB)
 *
 * This is a stub implementation that compiles but does nothing.
 * Real implementation will be added when display hardware is available.
 *
 * To enable display support:
 * 1. Add to platformio.ini lib_deps:
 *      adafruit/Adafruit SSD1306@^2.5.7
 *      adafruit/Adafruit GFX Library@^1.11.5
 *
 * 2. Uncomment the actual implementation code below
 *
 * 3. Connect SSD1306 display via STEMMA QT / I2C:
 *      - SDA: GPIO 41
 *      - SCL: GPIO 40
 *      - VCC: 3.3V
 *      - GND: GND
 */

#include "display_module.h"

// ============================================================================
// STUB IMPLEMENTATION (no-op)
// ============================================================================

// Flag to track if display is present (always false in stub)
static bool displayPresent = false;

bool display_init() {
    // STUB: Display not connected
    // When display is available, this will:
    // 1. Initialize I2C on Wire1 (STEMMA QT pins)
    // 2. Initialize SSD1306 driver
    // 3. Show splash screen
    displayPresent = false;
    return false;
}

bool display_isPresent() {
    return displayPresent;
}

void display_clear() {
    if (!displayPresent) return;
    // STUB: Would clear the OLED display
}

void display_showSplash() {
    if (!displayPresent) return;
    // STUB: Would show:
    // ┌────────────────────┐
    // │                    │
    // │   DEMOS WALLET     │
    // │     v0.1.0         │
    // │                    │
    // └────────────────────┘
}

void display_showStatus(bool loaded, const char* address) {
    if (!displayPresent) return;
    // STUB: Would show:
    // ┌────────────────────┐
    // │ Status: READY      │
    // │ Wallet: [LOADED]   │
    // │ 0x263a...94f8      │
    // │                    │
    // └────────────────────┘
    (void)loaded;
    (void)address;
}

void display_showAddress(const char* address) {
    if (!displayPresent) return;
    // STUB: Would show full address with scrolling
    // ┌────────────────────┐
    // │ Your Address:      │
    // │                    │
    // │ 0x263af3be848772   │
    // │ 9727d99b35dcfdc6   │ <- scrolling animation
    // └────────────────────┘
    (void)address;
}

void display_showConfirm(DisplayScreen screen, const char* detail) {
    if (!displayPresent) return;
    // STUB: Would show confirmation prompt
    // ┌────────────────────┐
    // │ CONFIRM SIGN?      │
    // │                    │
    // │ "Hello, world!"    │
    // │ [YES]       [NO]   │
    // └────────────────────┘
    (void)screen;
    (void)detail;
}

void display_showSuccess(const char* message) {
    if (!displayPresent) return;
    // STUB: Would show success with checkmark
    // ┌────────────────────┐
    // │        ✓           │
    // │                    │
    // │   Signed OK!       │
    // │                    │
    // └────────────────────┘
    (void)message;
}

void display_showError(const char* message) {
    if (!displayPresent) return;
    // STUB: Would show error with X
    // ┌────────────────────┐
    // │        ✗           │
    // │                    │
    // │   No wallet!       │
    // │                    │
    // └────────────────────┘
    (void)message;
}

void display_showMnemonic(const char* mnemonic, int page) {
    if (!displayPresent) return;
    // STUB: Would show 4 words per page
    // ┌────────────────────┐
    // │ Mnemonic (1/3)     │
    // │ 1. abandon         │
    // │ 2. abandon         │
    // │ 3. abandon         │
    // │ 4. abandon         │
    // └────────────────────┘
    (void)mnemonic;
    (void)page;
}

void display_update() {
    if (!displayPresent) return;
    // STUB: Would handle scrolling animations, screen timeouts, etc.
}

void display_off() {
    if (!displayPresent) return;
    // STUB: Would turn off OLED (ssd1306_command(SSD1306_DISPLAYOFF))
}

void display_on() {
    if (!displayPresent) return;
    // STUB: Would turn on OLED (ssd1306_command(SSD1306_DISPLAYON))
}

void display_setBrightness(uint8_t brightness) {
    if (!displayPresent) return;
    // STUB: Would set contrast/brightness
    (void)brightness;
}

// ============================================================================
// REAL IMPLEMENTATION (uncomment when display is available)
// ============================================================================

/*
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Use Wire1 for STEMMA QT connector on QT Py ESP32-S3
#define STEMMA_SDA 41
#define STEMMA_SCL 40

static Adafruit_SSD1306 display(DISPLAY_WIDTH, DISPLAY_HEIGHT, &Wire1, -1);

bool display_init() {
    // Initialize I2C on STEMMA QT pins
    Wire1.begin(STEMMA_SDA, STEMMA_SCL);

    // Try to initialize display
    if (!display.begin(SSD1306_SWITCHCAPVCC, DISPLAY_I2C_ADDRESS)) {
        displayPresent = false;
        return false;
    }

    displayPresent = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.display();

    display_showSplash();
    return true;
}

// ... implement other functions using Adafruit_SSD1306 API ...
*/
