# Demos Hardware Wallet

ESP32-S3 prototype hardware wallet for the Demos Network.

## Overview

This firmware implements a hardware wallet that is fully compatible with the Demos SDK key derivation process. It supports:

- Wallet generation from entropy (12-word BIP39 mnemonic)
- Wallet recovery from existing mnemonic
- Ed25519 transaction and message signing
- Signature verification (message and SDK-compatible TX)
- Persistent encrypted storage (NVS)
- Firmware integrity self-verification
- LED status indicators
- Serial CLI interface over USB-C
- Python CLI tool with network balance queries

## Hardware Requirements

- **Adafruit QT Py ESP32-S3** (recommended) or ESP32-S3 DevKitC-1
- USB-C cable for programming and communication

### LED Configuration

The firmware supports RGB NeoPixel LED for status indication:
- **Adafruit QT Py ESP32-S3**: NeoPixel on GPIO39, power on GPIO38

## Building & Flashing

### Prerequisites

- [PlatformIO](https://platformio.org/) CLI or IDE extension
- USB drivers for your ESP32-S3 board

### Quick Start

```bash
# Clone the repository
git clone <repository-url>
cd demos-hw-wallet

# Build the firmware
pio run

# Upload to device (connect via USB-C first)
pio run -t upload

# Open serial monitor
pio device monitor
```

### Flashing Script

A convenience script is provided:

```bash
# Make executable (first time only)
chmod +x flash

# Build and upload
./flash
```

### Manual Flashing Steps

1. **Connect the device** via USB-C
2. **Put into bootloader mode** (if needed):
   - Hold BOOT button
   - Press and release RESET button
   - Release BOOT button
3. **Upload firmware**:
   ```bash
   pio run -t upload
   ```
4. **Press RESET** or reconnect USB to start the firmware

### Verifying the Flash

After flashing, the device will:
1. Show **solid green LED** for 1 second if boot succeeds
2. Print `DEMOS_HW_WALLET v0.1.0` and `READY` on serial

If you see **red blinking**, count the blinks to identify the error:
| Blinks | Error |
|--------|-------|
| 1 | Storage initialization failed |
| 2 | Crypto module initialization failed |
| 3 | Mnemonic module initialization failed |
| 4 | Wallet load failed |
| 5 | Firmware integrity check failed |

## Serial Commands

Connect via serial terminal at **115200 baud**. Type `help` for available commands.

### Command Reference

| Command | Description |
|---------|-------------|
| `help` | Show available commands |
| `status` | Show wallet status |
| `generate` | Generate a new wallet (auto-saves) |
| `recover <mnemonic>` | Recover wallet from 12-word mnemonic (auto-saves) |
| `address` | Display wallet address |
| `pubkey` | Display public key (hex) |
| `sign <message>` | Sign a message (raw bytes) |
| `signtx <hash>` | Sign transaction hash (SDK compatible) |
| `verify <msg> <sig> <pubkey>` | Verify a message signature |
| `verifytx <hash> <sig> <pubkey>` | Verify TX signature (SDK compatible) |
| `save` | Manually save wallet to flash |
| `wipe` | Erase all wallet data (DANGER!) |
| `integrity` | Check firmware integrity status |
| `test` | Run test with standard BIP39 test vector |
| `test_derivation` | Debug derivation steps |
| `ledprobe` | Test RGB LED with color cycle |

### Wallet Operations

#### Generate New Wallet

```
> generate
MNEMONIC:word1 word2 word3 word4 word5 word6 word7 word8 word9 word10 word11 word12
ADDRESS:0x...
SAVED:true
```

**Important**: Write down your mnemonic phrase immediately. It is the only way to recover your wallet.

#### Recover Existing Wallet

```
> recover abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about
ADDRESS:0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8
SAVED:true
```

#### Check Status

```
> status
LOADED:true
STORAGE:ready
PERSISTED:true
ENCRYPTED:false
ADDRESS:0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8
```

### Signing Operations

#### Sign a Message

```
> sign Hello, Demos Hardware Wallet!
8ab34f7d52a08c78ea2b62a5cb6c973169c00ae5302f7a47ae45d8f3f2260244c933528d5c2aa3cbacf41e37b14d3729f06efc5ae1b9a84e368a0cb5b79adf01
```

#### Sign SDK Transaction

The `signtx` command provides SDK-compatible transaction signing:

```
Transaction.content → JSON.stringify → SHA-256 → hexHash → TextEncoder.encode → Ed25519.sign
```

**Workflow:**

1. **SDK side**: Create transaction and compute hash
   ```typescript
   const tx = demos.createTransaction(...);
   const jsonContent = JSON.stringify(tx.content);
   const hash = sha256(jsonContent);  // Returns 64-char hex string
   ```

2. **Hardware wallet**: Sign the hash
   ```
   > signtx 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08
   <128-char signature hex>
   ```

3. **SDK side**: Attach signature
   ```typescript
   tx.signature = signatureFromHardwareWallet;
   ```

### Verification Operations

#### Verify Message Signature

```
> verify Hello message_signature_128hex pubkey_64hex
VALID:true
```

#### Verify Transaction Signature

```
> verifytx hash_64hex signature_128hex pubkey_64hex
VALID:true
```

### Firmware Integrity

Check if firmware has been tampered with:

```
> integrity

=== Firmware Integrity ===
FIRMWARE_HASH:a1b2c3d4...
STATUS:VERIFIED
Firmware integrity matches stored hash.
```

On first boot, the hash is stored. On subsequent boots, it's compared.

## Python CLI Tool

A Python CLI provides an interactive interface with network queries.

### Installation

```bash
cd tools
pip install pyserial
```

### Usage

```bash
# Auto-detect port and run interactive mode
python wallet_cli.py

# Specify port explicitly
python wallet_cli.py --port /dev/ttyACM0

# List available ports
python wallet_cli.py --list-ports

# Single command mode
python wallet_cli.py --cmd status
python wallet_cli.py --cmd "recover word1 word2 ... word12"

# Check balance
python wallet_cli.py --balance
```

### Interactive Menu

```
Commands:
  [1] Status        - Show wallet status
  [2] Generate      - Generate new wallet
  [3] Recover       - Recover from mnemonic
  [4] Address       - Show wallet address
  [5] Sign Message  - Sign arbitrary message
  [6] Sign TX       - Sign transaction hash
  [7] Save          - Save wallet to flash
  [8] Wipe          - Erase wallet (DANGER!)
  [9] Test          - Run built-in tests
  [B] Balance       - Check on-chain balance
  [I] Info          - Full address info (balance, nonce, etc.)
  [V] Verify        - Verify a signature
  [T] Verify TX     - Verify transaction signature
  [F] Firmware      - Check firmware integrity
  [0] Exit          - Quit CLI
```

### Balance Query Example

```
> b
--- Balance Check ---
Address: 0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8
Querying network...
Balance: 100.000000 DEMOS
Nonce:   5
```

## LED Status Indicators

| Color | Pattern | Meaning |
|-------|---------|---------|
| Green | Solid 1s | Boot success |
| Green | Brief flash | Operation success |
| Red | N blinks x3 | Error code (count blinks) |
| Red | Rapid 5 blinks | Operation error |
| Blue | Fast 4 blinks | Signing/verifying |
| Yellow | Slow 2 blinks | Generate/recover |

## Key Derivation

This wallet implements the exact key derivation process used by the Demos SDK:

```
┌─────────────────┐
│   Mnemonic      │  12 BIP39 words
│   (12 words)    │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│   SHA3-512      │  Hash the mnemonic string
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│   Hex Encode    │  64 bytes → 128-char hex string (no 0x prefix)
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│  ASCII Encode   │  128-char string → 128-byte array (ASCII codes)
│  (TextEncoder)  │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│     HKDF        │  Derive 32-byte key using:
│  (SHA-256)      │  - Salt: "master seed"
│                 │  - Info: "ed25519"
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│  Decimal String │  Convert bytes to comma-separated decimals
│  Conversion     │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│    SHA-256      │  Hash the decimal string
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│   Ed25519       │  Generate keypair from 32-byte seed
│   Keypair Gen   │
└─────────────────┘
```

## Test Vectors

### Standard BIP39 Test Mnemonic

```
abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about
```

### Expected Values

| Value | Result |
|-------|--------|
| SHA3-512 Hash | `77c9f69156488defa99b21d8704b62b060804c1125fa088bf9495f358fe2242514f31bc4d960e74758b88eb2fd7eff4a84fc7c14df9819b55ec7663d654b48af` |
| HKDF Derived Seed | `0715507ffd6a856581ab612104aed8736ccaa8c4a287321bcef1e99fda35003d` |
| Ed25519 Seed | `9c059a934eed1a4244dc564888d780e60a3b55bc20b67603ddf8633d9ac72959` |
| Public Key | `263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8` |
| Address | `0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8` |

### Signature Test

```
Message: "Hello, Demos Hardware Wallet!"
Signature: 8ab34f7d52a08c78ea2b62a5cb6c973169c00ae5302f7a47ae45d8f3f2260244c933528d5c2aa3cbacf41e37b14d3729f06efc5ae1b9a84e368a0cb5b79adf01
```

## Reference Implementation

A TypeScript reference implementation is available:

```bash
bun run reference/crypto-reference-v2.ts
```

## Project Structure

```
demos-hw-wallet/
├── src/
│   ├── main.cpp              # Main firmware + CLI
│   ├── crypto_module.cpp/h   # Ed25519, SHA, HKDF
│   ├── mnemonic_module.cpp/h # BIP39 mnemonic handling
│   ├── storage_module.cpp/h  # NVS persistent storage
│   └── integrity_module.cpp/h # Firmware integrity check
├── tools/
│   └── wallet_cli.py         # Python CLI tool
├── reference/
│   └── crypto-reference-v2.ts # TypeScript reference
├── platformio.ini            # Build configuration
└── README.md
```

## Security Considerations

**This is a development prototype.** For production use:

1. **PIN Protection**: Add PIN-based encryption for stored seeds
2. **Secure Element**: Consider adding ATECC608 for key storage
3. **Side-Channel Protection**: Implement timing attack countermeasures
4. **Display Verification**: Add display for transaction confirmation
5. **Physical Security**: Design tamper-resistant enclosure
6. **Firmware Signing**: Implement secure boot with signed firmware

## Troubleshooting

### Device Not Detected

1. Try a different USB cable (some are charge-only)
2. Check USB drivers are installed
3. Try putting device in bootloader mode manually

### Upload Fails

```bash
# Reset the device and try again
pio run -t upload --upload-port /dev/ttyACM0
```

### Serial Monitor Shows Garbage

- Verify baud rate is **115200**
- Check USB CDC is enabled in build flags

### Wallet Not Persisting

- Check `status` command shows `STORAGE:ready`
- Try `save` command after generate/recover

## Dependencies

- [Arduino Crypto Library](https://github.com/rweather/arduinolibs) - Ed25519, SHA256, SHA3-512, HKDF
- [PlatformIO](https://platformio.org/) - Build system
- [pyserial](https://pypi.org/project/pyserial/) - Python CLI (optional)

## License

Copyright (c) 2026 Demos Network Team
