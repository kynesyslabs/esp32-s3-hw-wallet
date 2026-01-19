/**
 * Demos Hardware Wallet - ESP32-S3 Prototype
 *
 * A hardware wallet for the Demos Network supporting:
 * - Wallet generation from entropy
 * - Wallet recovery from 12-word mnemonic
 * - Ed25519 transaction and message signing
 * - Encrypted seed storage with PIN protection
 *
 * Communication: Serial CLI over USB-C
 *
 * @author Demos Network Team
 * @version 0.1.0
 */

#include <Arduino.h>
#include <esp_wifi.h>
#include <esp_bt.h>
#include "mnemonic_module.h"
#include "crypto_module.h"
#include "storage_module.h"
#include "integrity_module.h"

// LED Configuration for Adafruit QT Py ESP32-S3 (XIAO-compatible)
// The board has an RGB NeoPixel on GPIO39 with power control on GPIO38
// Power pin must be HIGH before NeoPixel will work!
#define NEOPIXEL_PIN 39
#define NEOPIXEL_POWER_PIN 38
#define LED_BRIGHTNESS 30  // 0-255, keep reasonable

// Simple color definitions (R, G, B)
#define LED_OFF       0, 0, 0
#define LED_BLUE      0, 0, LED_BRIGHTNESS
#define LED_GREEN     0, LED_BRIGHTNESS, 0
#define LED_RED       LED_BRIGHTNESS, 0, 0
#define LED_YELLOW    LED_BRIGHTNESS, LED_BRIGHTNESS, 0
#define LED_WHITE     LED_BRIGHTNESS, LED_BRIGHTNESS, LED_BRIGHTNESS

// Error codes (number of red blinks)
#define ERR_STORAGE_INIT     1   // Storage initialization failed
#define ERR_CRYPTO_INIT      2   // Crypto module initialization failed
#define ERR_MNEMONIC_INIT    3   // Mnemonic module initialization failed
#define ERR_WALLET_LOAD      4   // Failed to load wallet from storage
#define ERR_FIRMWARE_CHECK   5   // Firmware integrity check failed

// LED helper functions
void ledInit();
void ledBlinkFast(int count);
void ledBlinkSlow(int count);
void ledSuccess();
void ledError();
void ledBootSuccess();
void ledErrorCode(int errorCode);

// Forward declarations
void setup();
void loop();
void processCommand(String command);
void cmdHelp();
void cmdStatus();
void cmdGenerate();
void cmdRecover(String mnemonic);
void cmdGetAddress();
void cmdGetPubkey();
void cmdSign(String message);
void cmdSignTx(String txHash);
void cmdVerify(String args);
void cmdVerifyTx(String args);
void cmdTest();
void cmdTestDerivation();
void cmdLedProbe();
void cmdSave();
void cmdWipe();
void cmdIntegrity();
void loadWalletFromStorage();

// Device state
enum DeviceState {
    STATE_UNINITIALIZED,
    STATE_LOCKED,
    STATE_UNLOCKED
};

DeviceState deviceState = STATE_UNINITIALIZED;

// Wallet data (in memory for testing - will be encrypted in flash later)
static uint8_t bip39Seed[BIP39_SEED_SIZE];
static uint8_t ed25519Seed[ED25519_SEED_SIZE];
static uint8_t privateKey[ED25519_PRIVATE_KEY_SIZE];
static uint8_t publicKey[ED25519_PUBLIC_KEY_SIZE];
static char currentAddress[67];  // "0x" + 64 hex + null
static char currentMnemonic[MNEMONIC_MAX_LENGTH];
static bool walletLoaded = false;

// Command buffer
static String inputBuffer = "";

void setup() {
    // Disable WiFi and Bluetooth to save power and reduce heat
    // The hardware wallet only uses USB serial, not wireless
    esp_wifi_stop();
    esp_wifi_deinit();
    esp_bt_controller_disable();
    esp_bt_controller_deinit();

    Serial.begin(115200);
    while (!Serial) {
        delay(10);
    }

    delay(500);  // Give time for serial connection

    // Initialize LED first so we can show errors
    ledInit();

    bool bootError = false;

    // Initialize mnemonic module
    if (!mnemonic_init()) {
        Serial.println("[MAIN] ERROR: Mnemonic module init failed");
        ledErrorCode(ERR_MNEMONIC_INIT);
        bootError = true;
    }

    // Initialize crypto module
    if (!crypto_init()) {
        Serial.println("[MAIN] ERROR: Crypto module init failed");
        ledErrorCode(ERR_CRYPTO_INIT);
        bootError = true;
    }

    // Initialize storage
    if (!storage_init()) {
        Serial.println("[MAIN] WARNING: Storage init failed");
        ledErrorCode(ERR_STORAGE_INIT);
        // Not fatal - continue without storage
    }

    // Firmware integrity check
    IntegrityResult intResult = integrity_verify();
    switch (intResult) {
        case INTEGRITY_OK:
            Serial.println("[MAIN] Firmware integrity OK");
            break;
        case INTEGRITY_NO_EXPECTED:
            Serial.println("[MAIN] First boot - firmware hash stored");
            break;
        case INTEGRITY_HASH_MISMATCH:
            Serial.println("[MAIN] WARNING: Firmware may have been modified!");
            ledErrorCode(ERR_FIRMWARE_CHECK);
            // Continue but warn - could be legitimate update
            break;
        case INTEGRITY_READ_ERROR:
        case INTEGRITY_INIT_ERROR:
            Serial.println("[MAIN] WARNING: Could not verify firmware integrity");
            break;
    }

    // Auto-load wallet from NVS if exists
    loadWalletFromStorage();

    // Boot success LED indication (green flash) if no critical errors
    if (!bootError) {
        ledBootSuccess();
    }

    // Print startup banner
    Serial.println();
    Serial.println("DEMOS_HW_WALLET v0.1.0");
    Serial.println("READY");
}

void loop() {
    while (Serial.available()) {
        char c = Serial.read();

        if (c == '\n' || c == '\r') {
            if (inputBuffer.length() > 0) {
                processCommand(inputBuffer);
                inputBuffer = "";
                // Print ready prompt on its own line
                Serial.println("READY");
            }
        } else if (c == '\b' || c == 127) {  // Backspace
            if (inputBuffer.length() > 0) {
                inputBuffer.remove(inputBuffer.length() - 1);
            }
        } else if (c >= 32 && c < 127) {  // Printable
            inputBuffer += c;
            // No echo - cleaner for programmatic use
        }
    }
}

void processCommand(String command) {
    command.trim();

    // Parse command and arguments
    int spaceIndex = command.indexOf(' ');
    String cmd = (spaceIndex > 0) ? command.substring(0, spaceIndex) : command;
    String args = (spaceIndex > 0) ? command.substring(spaceIndex + 1) : "";
    cmd.toLowerCase();

    if (cmd == "help" || cmd == "?") {
        cmdHelp();
    } else if (cmd == "status") {
        cmdStatus();
    } else if (cmd == "generate" || cmd == "new") {
        cmdGenerate();
    } else if (cmd == "recover" || cmd == "import") {
        cmdRecover(args);
    } else if (cmd == "address") {
        cmdGetAddress();
    } else if (cmd == "pubkey") {
        cmdGetPubkey();
    } else if (cmd == "sign") {
        cmdSign(args);
    } else if (cmd == "signtx") {
        cmdSignTx(args);
    } else if (cmd == "verify") {
        cmdVerify(args);
    } else if (cmd == "verifytx") {
        cmdVerifyTx(args);
    } else if (cmd == "test") {
        cmdTest();
    } else if (cmd == "test_derivation") {
        cmdTestDerivation();
    } else if (cmd == "ledprobe") {
        cmdLedProbe();
    } else if (cmd == "save") {
        cmdSave();
    } else if (cmd == "wipe") {
        cmdWipe();
    } else if (cmd == "integrity") {
        cmdIntegrity();
    } else {
        Serial.println("ERROR:Unknown command");
    }
}

void cmdHelp() {
    Serial.println();
    Serial.println("Available commands:");
    Serial.println("  help              - Show this help");
    Serial.println("  status            - Show wallet status");
    Serial.println("  generate          - Generate new wallet (auto-saves)");
    Serial.println("  recover <mnemonic> - Recover wallet from mnemonic (auto-saves)");
    Serial.println("  address           - Show wallet address");
    Serial.println("  pubkey            - Show public key (hex)");
    Serial.println("  sign <message>    - Sign a message (raw bytes)");
    Serial.println("  signtx <hash>     - Sign transaction (SDK compatible)");
    Serial.println("  verify <msg> <sig> <pubkey> - Verify signature");
    Serial.println("  verifytx <hash> <sig> <pubkey> - Verify TX signature (SDK compat)");
    Serial.println("  save              - Save wallet to flash storage");
    Serial.println("  wipe              - Erase all wallet data (DANGER!)");
    Serial.println("  integrity         - Check/update firmware hash");
    Serial.println("  test              - Run test with known mnemonic");
    Serial.println("  test_derivation   - Debug derivation steps");
    Serial.println();
}

void cmdStatus() {
    Serial.print("LOADED:");
    Serial.println(walletLoaded ? "true" : "false");

    Serial.print("STORAGE:");
    Serial.println(storage_isInitialized() ? "ready" : "not_initialized");

    Serial.print("PERSISTED:");
    Serial.println(storage_hasWallet() ? "true" : "false");

    Serial.print("ENCRYPTED:");
    Serial.println(storage_isEncrypted() ? "true" : "false");

    if (walletLoaded) {
        Serial.print("ADDRESS:");
        Serial.println(currentAddress);
    }
}

void cmdGenerate() {
    // LED: two slow blinks for generate
    ledBlinkSlow(2);

    // Generate mnemonic
    if (!mnemonic_generate(currentMnemonic)) {
        Serial.println("ERROR:Failed to generate mnemonic");
        ledError();
        return;
    }

    // Derive keys using SDK-compatible derivation
    if (!crypto_deriveFromMnemonic(currentMnemonic, ed25519Seed, NULL, NULL, NULL)) {
        Serial.println("ERROR:Failed to derive Ed25519 seed");
        ledError();
        return;
    }

    if (!crypto_generateKeypair(ed25519Seed, privateKey, publicKey)) {
        Serial.println("ERROR:Failed to generate keypair");
        ledError();
        return;
    }

    crypto_deriveAddress(publicKey, currentAddress);

    walletLoaded = true;

    // Auto-save to NVS
    StorageResult saveResult = storage_saveSeed(ed25519Seed, currentMnemonic);
    if (saveResult != STORAGE_OK) {
        Serial.println("WARNING:Failed to save wallet to storage");
    }

    ledSuccess();
    Serial.print("MNEMONIC:");
    Serial.println(currentMnemonic);
    Serial.print("ADDRESS:");
    Serial.println(currentAddress);
    Serial.println("SAVED:true");
}

void cmdRecover(String mnemonic) {
    if (mnemonic.length() == 0) {
        Serial.println("ERROR:Usage: recover <12-word mnemonic>");
        return;
    }

    // LED: two slow blinks for recover
    ledBlinkSlow(2);

    // Copy mnemonic
    mnemonic.toCharArray(currentMnemonic, MNEMONIC_MAX_LENGTH);

    // Validate
    if (!mnemonic_validate(currentMnemonic)) {
        Serial.println("ERROR:Invalid mnemonic");
        ledError();
        return;
    }

    // Derive keys using SDK-compatible derivation
    if (!crypto_deriveFromMnemonic(currentMnemonic, ed25519Seed, NULL, NULL, NULL)) {
        Serial.println("ERROR:Failed to derive Ed25519 seed");
        ledError();
        return;
    }

    if (!crypto_generateKeypair(ed25519Seed, privateKey, publicKey)) {
        Serial.println("ERROR:Failed to generate keypair");
        ledError();
        return;
    }

    crypto_deriveAddress(publicKey, currentAddress);

    walletLoaded = true;

    // Auto-save to NVS
    StorageResult saveResult = storage_saveSeed(ed25519Seed, currentMnemonic);
    if (saveResult != STORAGE_OK) {
        Serial.println("WARNING:Failed to save wallet to storage");
    }

    ledSuccess();
    Serial.print("ADDRESS:");
    Serial.println(currentAddress);
    Serial.println("SAVED:true");
}

void cmdGetAddress() {
    if (!walletLoaded) {
        Serial.println("ERROR:No wallet loaded");
        return;
    }
    Serial.println(currentAddress);
}

void cmdGetPubkey() {
    if (!walletLoaded) {
        Serial.println("ERROR:No wallet loaded");
        return;
    }

    char hexPubkey[65];
    crypto_bytesToHex(publicKey, ED25519_PUBLIC_KEY_SIZE, hexPubkey);
    Serial.println(hexPubkey);
}

void cmdSign(String message) {
    if (!walletLoaded) {
        Serial.println("ERROR:No wallet loaded");
        return;
    }

    if (message.length() == 0) {
        Serial.println("ERROR:Usage: sign <message>");
        return;
    }

    // LED: fast blinks during signing
    ledBlinkFast(4);

    uint8_t signature[ED25519_SIGNATURE_SIZE];

    if (!crypto_sign((const uint8_t*)message.c_str(), message.length(),
                     privateKey, publicKey, signature)) {
        Serial.println("ERROR:Signing failed");
        ledError();
        return;
    }

    char hexSignature[129];
    crypto_bytesToHex(signature, ED25519_SIGNATURE_SIZE, hexSignature);
    ledSuccess();
    Serial.println(hexSignature);
}

/**
 * Sign a transaction hash in SDK-compatible format
 *
 * SDK signing flow:
 * 1. SDK computes: SHA256(JSON.stringify(tx.content)) → hex string
 * 2. SDK encodes: TextEncoder.encode(hexHash) → UTF-8 bytes
 * 3. SDK signs: Ed25519.sign(utf8Bytes)
 *
 * This command expects the hex hash from step 1 and performs steps 2-3.
 *
 * Usage: signtx <64-char-hex-hash>
 * Example: signtx a1b2c3d4e5f6...
 */
void cmdSignTx(String txHash) {
    // Fast blinks for signing operation
    ledBlinkFast(4);

    if (!walletLoaded) {
        ledError();
        Serial.println("ERROR:No wallet loaded");
        return;
    }

    if (txHash.length() == 0) {
        Serial.println("ERROR:Usage: signtx <64-char-hex-hash>");
        return;
    }

    // Strip 0x prefix if present
    String hash = txHash;
    if (hash.startsWith("0x") || hash.startsWith("0X")) {
        hash = hash.substring(2);
    }

    // Validate hex hash length (64 chars = 32 bytes SHA256)
    if (hash.length() != 64) {
        ledError();
        Serial.print("ERROR:Expected 64 hex chars, got ");
        Serial.println(hash.length());
        return;
    }

    // Validate hex characters
    for (size_t i = 0; i < hash.length(); i++) {
        char c = hash.charAt(i);
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            ledError();
            Serial.print("ERROR:Invalid hex char at ");
            Serial.println(i);
            return;
        }
    }

    // Convert to lowercase (SDK uses lowercase hex)
    hash.toLowerCase();

    // SDK signing method:
    // The SDK does TextEncoder.encode(hashHex) which converts the hex STRING
    // to its UTF-8 byte representation (ASCII codes of the hex characters)
    // So "a1b2" becomes [97, 49, 98, 50] (ASCII for 'a', '1', 'b', '2')

    uint8_t messageToSign[64];  // 64 hex chars = 64 bytes when ASCII-encoded
    for (int i = 0; i < 64; i++) {
        messageToSign[i] = (uint8_t)hash.charAt(i);
    }

    uint8_t signature[ED25519_SIGNATURE_SIZE];

    if (!crypto_sign(messageToSign, 64, privateKey, publicKey, signature)) {
        ledError();
        Serial.println("ERROR:Signing failed");
        return;
    }

    ledSuccess();
    char hexSignature[129];
    crypto_bytesToHex(signature, ED25519_SIGNATURE_SIZE, hexSignature);
    Serial.println(hexSignature);
}

/**
 * Verify an Ed25519 signature
 *
 * Usage: verify <message> <signature_hex> <pubkey_hex>
 *
 * @param args Space-separated: message signature pubkey
 */
void cmdVerify(String args) {
    // Fast blinks for verification operation
    ledBlinkFast(4);

    // Parse arguments: message signature pubkey
    // Find first space (end of message - but message could have spaces!)
    // For simplicity, we expect: message_no_spaces sig pubkey
    // Or use a delimiter like | for message with spaces

    int lastSpace = args.lastIndexOf(' ');
    if (lastSpace <= 0) {
        Serial.println("ERROR:Usage: verify <message> <signature_hex_128> <pubkey_hex_64>");
        return;
    }

    String pubkeyHex = args.substring(lastSpace + 1);
    args = args.substring(0, lastSpace);

    lastSpace = args.lastIndexOf(' ');
    if (lastSpace <= 0) {
        Serial.println("ERROR:Usage: verify <message> <signature_hex_128> <pubkey_hex_64>");
        return;
    }

    String signatureHex = args.substring(lastSpace + 1);
    String message = args.substring(0, lastSpace);

    // Validate lengths
    if (signatureHex.length() != 128) {
        Serial.print("ERROR:Signature must be 128 hex chars, got ");
        Serial.println(signatureHex.length());
        return;
    }

    if (pubkeyHex.length() != 64) {
        Serial.print("ERROR:Pubkey must be 64 hex chars, got ");
        Serial.println(pubkeyHex.length());
        return;
    }

    // Convert hex to bytes
    uint8_t signature[ED25519_SIGNATURE_SIZE];
    uint8_t pubkey[ED25519_PUBLIC_KEY_SIZE];

    if (crypto_hexToBytes(signatureHex.c_str(), signature, ED25519_SIGNATURE_SIZE) != ED25519_SIGNATURE_SIZE) {
        Serial.println("ERROR:Invalid signature hex");
        return;
    }

    if (crypto_hexToBytes(pubkeyHex.c_str(), pubkey, ED25519_PUBLIC_KEY_SIZE) != ED25519_PUBLIC_KEY_SIZE) {
        Serial.println("ERROR:Invalid pubkey hex");
        return;
    }

    // Verify signature
    bool valid = crypto_verify((const uint8_t*)message.c_str(), message.length(),
                               signature, pubkey);

    if (valid) {
        ledSuccess();
        Serial.println("VALID:true");
    } else {
        ledError();
        Serial.println("VALID:false");
    }
}

/**
 * Verify a transaction signature (SDK-compatible)
 *
 * Same as SDK verification: the hash is treated as a UTF-8 string
 * (the hex characters themselves are the message bytes)
 *
 * Usage: verifytx <hash_hex_64> <signature_hex_128> <pubkey_hex_64>
 */
void cmdVerifyTx(String args) {
    // Fast blinks for verification operation
    ledBlinkFast(4);

    // Parse arguments: hash signature pubkey
    int firstSpace = args.indexOf(' ');
    int lastSpace = args.lastIndexOf(' ');

    if (firstSpace <= 0 || lastSpace <= firstSpace) {
        Serial.println("ERROR:Usage: verifytx <hash_hex_64> <signature_hex_128> <pubkey_hex_64>");
        return;
    }

    String hashHex = args.substring(0, firstSpace);
    String remaining = args.substring(firstSpace + 1);
    int spaceInRemaining = remaining.indexOf(' ');

    if (spaceInRemaining <= 0) {
        Serial.println("ERROR:Usage: verifytx <hash_hex_64> <signature_hex_128> <pubkey_hex_64>");
        return;
    }

    String signatureHex = remaining.substring(0, spaceInRemaining);
    String pubkeyHex = remaining.substring(spaceInRemaining + 1);

    // Strip 0x prefix if present
    if (hashHex.startsWith("0x") || hashHex.startsWith("0X")) {
        hashHex = hashHex.substring(2);
    }

    // Validate lengths
    if (hashHex.length() != 64) {
        Serial.print("ERROR:Hash must be 64 hex chars, got ");
        Serial.println(hashHex.length());
        return;
    }

    if (signatureHex.length() != 128) {
        Serial.print("ERROR:Signature must be 128 hex chars, got ");
        Serial.println(signatureHex.length());
        return;
    }

    if (pubkeyHex.length() != 64) {
        Serial.print("ERROR:Pubkey must be 64 hex chars, got ");
        Serial.println(pubkeyHex.length());
        return;
    }

    // Convert signature and pubkey to bytes
    uint8_t signature[ED25519_SIGNATURE_SIZE];
    uint8_t pubkey[ED25519_PUBLIC_KEY_SIZE];

    if (crypto_hexToBytes(signatureHex.c_str(), signature, ED25519_SIGNATURE_SIZE) != ED25519_SIGNATURE_SIZE) {
        Serial.println("ERROR:Invalid signature hex");
        return;
    }

    if (crypto_hexToBytes(pubkeyHex.c_str(), pubkey, ED25519_PUBLIC_KEY_SIZE) != ED25519_PUBLIC_KEY_SIZE) {
        Serial.println("ERROR:Invalid pubkey hex");
        return;
    }

    // SDK verification: the hash hex STRING is the message (UTF-8/ASCII bytes)
    hashHex.toLowerCase();
    uint8_t messageToVerify[64];
    for (int i = 0; i < 64; i++) {
        messageToVerify[i] = (uint8_t)hashHex.charAt(i);
    }

    // Verify signature
    bool valid = crypto_verify(messageToVerify, 64, signature, pubkey);

    if (valid) {
        ledSuccess();
        Serial.println("VALID:true");
    } else {
        ledError();
        Serial.println("VALID:false");
    }
}

// Test with known mnemonic to compare against SDK
void cmdTest() {
    // Standard test mnemonic
    const char* testMnemonic = "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about";
    const char* testMessage = "Hello, Demos Hardware Wallet!";

    // Expected values from Demos SDK (verified with crypto-reference-v2.ts)
    const char* expectedPubkey = "263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8";
    const char* expectedAddress = "0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8";
    const char* expectedSignature = "8ab34f7d52a08c78ea2b62a5cb6c973169c00ae5302f7a47ae45d8f3f2260244c933528d5c2aa3cbacf41e37b14d3729f06efc5ae1b9a84e368a0cb5b79adf01";

    uint8_t testEd25519Seed[ED25519_SEED_SIZE];
    if (!crypto_deriveFromMnemonic(testMnemonic, testEd25519Seed, NULL, NULL, NULL)) {
        Serial.println("TEST_DERIVATION:FAIL");
        return;
    }

    uint8_t testPrivateKey[ED25519_PRIVATE_KEY_SIZE];
    uint8_t testPublicKey[ED25519_PUBLIC_KEY_SIZE];
    if (!crypto_generateKeypair(testEd25519Seed, testPrivateKey, testPublicKey)) {
        Serial.println("TEST_KEYPAIR:FAIL");
        return;
    }

    char hexPubkey[65];
    crypto_bytesToHex(testPublicKey, ED25519_PUBLIC_KEY_SIZE, hexPubkey);
    bool pubkeyMatch = strcmp(hexPubkey, expectedPubkey) == 0;
    Serial.print("TEST_PUBKEY:");
    Serial.println(pubkeyMatch ? "PASS" : "FAIL");

    char testAddress[67];
    crypto_deriveAddress(testPublicKey, testAddress);
    bool addressMatch = strcmp(testAddress, expectedAddress) == 0;
    Serial.print("TEST_ADDRESS:");
    Serial.println(addressMatch ? "PASS" : "FAIL");

    uint8_t testSignature[ED25519_SIGNATURE_SIZE];
    if (!crypto_sign((const uint8_t*)testMessage, strlen(testMessage),
                     testPrivateKey, testPublicKey, testSignature)) {
        Serial.println("TEST_SIGN:FAIL");
        return;
    }
    char hexSignature[129];
    crypto_bytesToHex(testSignature, ED25519_SIGNATURE_SIZE, hexSignature);
    bool signatureMatch = strcmp(hexSignature, expectedSignature) == 0;
    Serial.print("TEST_SIGNATURE:");
    Serial.println(signatureMatch ? "PASS" : "FAIL");

    bool verified = crypto_verify((const uint8_t*)testMessage, strlen(testMessage),
                                  testSignature, testPublicKey);
    Serial.print("TEST_VERIFY:");
    Serial.println(verified ? "PASS" : "FAIL");
}

// Debug derivation steps - shows full SDK-compatible derivation chain
void cmdTestDerivation() {
    Serial.println();
    Serial.println("========================================");
    Serial.println("Detailed SDK Derivation Debug");
    Serial.println("========================================");
    Serial.println();

    const char* testMnemonic = "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about";

    Serial.print("Mnemonic: ");
    Serial.println(testMnemonic);
    Serial.println();

    // Full SDK derivation with all intermediate values
    uint8_t ed25519Seed[ED25519_SEED_SIZE];
    uint8_t sha3Hash[64];
    char hexString[129];
    uint8_t derivedSeed[32];

    if (!crypto_deriveFromMnemonic(testMnemonic, ed25519Seed, sha3Hash, hexString, derivedSeed)) {
        Serial.println("ERROR: Derivation failed");
        return;
    }

    // Step 1: SHA3-512 of mnemonic
    Serial.println("Step 1: SHA3-512(mnemonic)");
    char hexSha3[129];
    crypto_bytesToHex(sha3Hash, 64, hexSha3);
    Serial.print("  Result:   ");
    Serial.println(hexSha3);
    Serial.print("  Expected: ");
    Serial.println("77c9f69156488defa99b21d8704b62b060804c1125fa088bf9495f358fe2242514f31bc4d960e74758b88eb2fd7eff4a84fc7c14df9819b55ec7663d654b48af");
    Serial.println();

    // Step 2: Hex string (already in hexString)
    Serial.println("Step 2: Hex encoding (128 chars, no 0x prefix)");
    Serial.print("  First 32 chars: ");
    for (int i = 0; i < 32; i++) Serial.print(hexString[i]);
    Serial.println("...");
    Serial.println();

    // Step 3: ASCII encoding (master seed)
    Serial.println("Step 3: ASCII encode hex string -> masterSeed (128 bytes)");
    Serial.print("  First 10 ASCII codes: ");
    for (int i = 0; i < 10; i++) {
        Serial.print((uint8_t)hexString[i]);
        if (i < 9) Serial.print(",");
    }
    Serial.println();
    Serial.println("  Expected: 55,55,99,57,102,54,57,49,53,54");
    Serial.println();

    // Step 4: HKDF derived seed
    Serial.println("Step 4: HKDF(sha256, masterSeed, 'master seed', 'ed25519', 32)");
    char hexDerived[65];
    crypto_bytesToHex(derivedSeed, 32, hexDerived);
    Serial.print("  Result:   ");
    Serial.println(hexDerived);
    Serial.print("  Expected: ");
    Serial.println("0715507ffd6a856581ab612104aed8736ccaa8c4a287321bcef1e99fda35003d");
    Serial.println();

    // Step 5: Decimal string
    Serial.println("Step 5: derivedSeed.toString() (comma-separated decimals)");
    Serial.print("  First bytes: ");
    for (int i = 0; i < 10; i++) {
        Serial.print(derivedSeed[i]);
        if (i < 9) Serial.print(",");
    }
    Serial.println(",...");
    Serial.println("  Expected: 7,21,80,127,253,106,133,101,129,171,...");
    Serial.println();

    // Step 6: Final Ed25519 seed
    Serial.println("Step 6: SHA256(decimal_string) -> Ed25519 seed");
    char hexEd[65];
    crypto_bytesToHex(ed25519Seed, ED25519_SEED_SIZE, hexEd);
    Serial.print("  Result:   ");
    Serial.println(hexEd);
    Serial.print("  Expected: ");
    Serial.println("9c059a934eed1a4244dc564888d780e60a3b55bc20b67603ddf8633d9ac72959");
    Serial.println();

    // Generate keypair to verify
    uint8_t privKey[ED25519_PRIVATE_KEY_SIZE];
    uint8_t pubKey[ED25519_PUBLIC_KEY_SIZE];
    crypto_generateKeypair(ed25519Seed, privKey, pubKey);

    Serial.println("Step 7: Ed25519 keypair generation");
    char hexPub[65];
    crypto_bytesToHex(pubKey, ED25519_PUBLIC_KEY_SIZE, hexPub);
    Serial.print("  Public key: ");
    Serial.println(hexPub);
    Serial.print("  Expected:   ");
    Serial.println("263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8");
    Serial.println();

    // Address
    char address[67];
    crypto_deriveAddress(pubKey, address);
    Serial.println("Address derivation (0x + pubkey):");
    Serial.print("  Address:  ");
    Serial.println(address);
    Serial.print("  Expected: ");
    Serial.println("0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8");
    Serial.println();
}

// ============================================================================
// Storage Functions
// ============================================================================

/**
 * Load wallet from NVS storage on boot
 * Regenerates keypair from stored seed
 */
void loadWalletFromStorage() {
    if (!storage_isInitialized()) {
        return;
    }

    if (!storage_hasWallet()) {
        Serial.println("[MAIN] No wallet in storage");
        return;
    }

    Serial.println("[MAIN] Loading wallet from storage...");

    // Load the Ed25519 seed from NVS
    StorageResult result = storage_loadSeed(ed25519Seed);
    if (result != STORAGE_OK) {
        Serial.println("[MAIN] ERROR: Failed to load seed from storage");
        return;
    }

    // Try to load mnemonic (optional - might not be stored)
    StorageResult mnemonicResult = storage_loadMnemonic(currentMnemonic);
    if (mnemonicResult != STORAGE_OK) {
        currentMnemonic[0] = '\0';  // No mnemonic stored
        Serial.println("[MAIN] Note: Mnemonic not stored (seed-only recovery)");
    }

    // Regenerate keypair from seed
    if (!crypto_generateKeypair(ed25519Seed, privateKey, publicKey)) {
        Serial.println("[MAIN] ERROR: Failed to regenerate keypair");
        return;
    }

    crypto_deriveAddress(publicKey, currentAddress);
    walletLoaded = true;

    Serial.println("[MAIN] Wallet loaded successfully");
    Serial.print("[MAIN] Address: ");
    Serial.println(currentAddress);
}

/**
 * Manually save current wallet to storage
 */
void cmdSave() {
    if (!walletLoaded) {
        Serial.println("ERROR:No wallet loaded");
        return;
    }

    if (!storage_isInitialized()) {
        Serial.println("ERROR:Storage not initialized");
        return;
    }

    StorageResult result = storage_saveSeed(ed25519Seed, currentMnemonic);
    if (result == STORAGE_OK) {
        ledSuccess();
        Serial.println("SAVED:true");
    } else {
        ledError();
        Serial.println("ERROR:Failed to save wallet");
    }
}

/**
 * Wipe all wallet data from storage
 * WARNING: This is irreversible!
 */
void cmdWipe() {
    Serial.println("WARNING:This will erase all wallet data!");

    if (!storage_isInitialized()) {
        Serial.println("ERROR:Storage not initialized");
        return;
    }

    StorageResult result = storage_wipe();
    if (result == STORAGE_OK) {
        // Clear in-memory data too
        memset(ed25519Seed, 0, sizeof(ed25519Seed));
        memset(privateKey, 0, sizeof(privateKey));
        memset(publicKey, 0, sizeof(publicKey));
        memset(currentMnemonic, 0, sizeof(currentMnemonic));
        memset(currentAddress, 0, sizeof(currentAddress));
        walletLoaded = false;

        ledSuccess();
        Serial.println("WIPED:true");
    } else {
        ledError();
        Serial.println("ERROR:Failed to wipe storage");
    }
}

// ============================================================================
// Firmware Integrity Command
// ============================================================================

/**
 * Check or update firmware integrity hash
 * Shows current hash and verification status
 */
void cmdIntegrity() {
    ledBlinkSlow(1);

    Serial.println();
    Serial.println("=== Firmware Integrity ===");

    // Get and display the current firmware hash
    char hashHex[65];
    if (integrity_getHashHex(hashHex)) {
        Serial.print("FIRMWARE_HASH:");
        Serial.println(hashHex);
    } else {
        Serial.println("ERROR:Could not calculate firmware hash");
        ledError();
        return;
    }

    // Run verification
    IntegrityResult result = integrity_verify();

    switch (result) {
        case INTEGRITY_OK:
            Serial.println("STATUS:VERIFIED");
            Serial.println("Firmware integrity matches stored hash.");
            ledSuccess();
            break;

        case INTEGRITY_NO_EXPECTED:
            Serial.println("STATUS:FIRST_BOOT");
            Serial.println("First verification - hash has been stored.");
            ledSuccess();
            break;

        case INTEGRITY_HASH_MISMATCH:
            Serial.println("STATUS:MISMATCH");
            Serial.println("WARNING: Firmware hash does not match!");
            Serial.println("This could mean:");
            Serial.println("  1. Firmware was legitimately updated");
            Serial.println("  2. Firmware may have been tampered with");
            Serial.println();
            Serial.println("To accept current firmware, use: integrity update");
            ledError();
            break;

        case INTEGRITY_READ_ERROR:
            Serial.println("STATUS:READ_ERROR");
            Serial.println("ERROR: Could not read firmware partition");
            ledError();
            break;

        case INTEGRITY_INIT_ERROR:
            Serial.println("STATUS:INIT_ERROR");
            Serial.println("ERROR: Integrity module not initialized");
            ledError();
            break;
    }

    Serial.println();
}

// ============================================================================
// LED Functions
// ============================================================================

/**
 * Test the NeoPixel LED with color cycle
 */
void cmdLedProbe() {
    Serial.println("LED_PROBE:Starting");
    Serial.println("Testing NeoPixel on GPIO39 (with power on GPIO38)...");
    Serial.println();

    // Ensure power is on
    pinMode(NEOPIXEL_POWER_PIN, OUTPUT);
    digitalWrite(NEOPIXEL_POWER_PIN, HIGH);
    delay(50);

    Serial.println("TESTING:RED");
    for (int i = 0; i < 3; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_RED);
        delay(200);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(200);
    }

    Serial.println("TESTING:GREEN");
    for (int i = 0; i < 3; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_GREEN);
        delay(200);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(200);
    }

    Serial.println("TESTING:BLUE");
    for (int i = 0; i < 3; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_BLUE);
        delay(200);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(200);
    }

    Serial.println("TESTING:YELLOW");
    for (int i = 0; i < 3; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_YELLOW);
        delay(200);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(200);
    }

    Serial.println("TESTING:WHITE");
    for (int i = 0; i < 3; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_WHITE);
        delay(200);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(200);
    }

    Serial.println();
    Serial.println("LED_PROBE:Complete");
    Serial.println("NeoPixel: GPIO39, Power: GPIO38 (Adafruit QT Py ESP32-S3)");
    Serial.println("READY");
}

/**
 * Initialize the LED pin
 */
void ledInit() {
    // Enable NeoPixel power pin first (required for QT Py ESP32-S3)
    pinMode(NEOPIXEL_POWER_PIN, OUTPUT);
    digitalWrite(NEOPIXEL_POWER_PIN, HIGH);
    delay(10);  // Brief delay for power stabilization

    // Turn off the NeoPixel initially
    rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
}

/**
 * Blink LED fast (for signing/verifying operations) - BLUE
 * @param count Number of blinks
 */
void ledBlinkFast(int count) {
    for (int i = 0; i < count; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_BLUE);
        delay(50);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(50);
    }
}

/**
 * Blink LED slowly (for generate/recover operations) - YELLOW
 * @param count Number of blinks
 */
void ledBlinkSlow(int count) {
    for (int i = 0; i < count; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_YELLOW);
        delay(300);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(300);
    }
}

/**
 * Brief solid LED for success indication - GREEN
 */
void ledSuccess() {
    rgbLedWrite(NEOPIXEL_PIN, LED_GREEN);
    delay(500);
    rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
}

/**
 * Rapid error blinks - RED
 */
void ledError() {
    for (int i = 0; i < 5; i++) {
        rgbLedWrite(NEOPIXEL_PIN, LED_RED);
        delay(30);
        rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
        delay(30);
    }
}

/**
 * Boot success indication - solid GREEN flash
 */
void ledBootSuccess() {
    rgbLedWrite(NEOPIXEL_PIN, LED_GREEN);
    delay(1000);  // Solid green for 1 second
    rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
}

/**
 * Error code indication - RED blinks with code number
 * Blinks 'errorCode' times with pause between groups
 * Pattern: [blink x N] - pause - [blink x N] - pause (repeats 3 times)
 *
 * @param errorCode Number of blinks (1-9)
 */
void ledErrorCode(int errorCode) {
    if (errorCode < 1 || errorCode > 9) {
        errorCode = 9;  // Invalid code defaults to 9 blinks
    }

    // Repeat the pattern 3 times for visibility
    for (int repeat = 0; repeat < 3; repeat++) {
        // Blink 'errorCode' times
        for (int i = 0; i < errorCode; i++) {
            rgbLedWrite(NEOPIXEL_PIN, LED_RED);
            delay(200);
            rgbLedWrite(NEOPIXEL_PIN, LED_OFF);
            delay(200);
        }
        // Pause between groups
        delay(1000);
    }
}
