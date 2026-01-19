# Demos Hardware Wallet Library

TypeScript library for interacting with the Demos Hardware Wallet via serial communication.

## Installation

```bash
bun install
```

## Quick Start

```typescript
import { DemosHardwareWallet } from './src/index.js';

// Connect to hardware wallet (auto-detect)
const wallet = await DemosHardwareWallet.connect();

// Or specify port
const wallet = await DemosHardwareWallet.connect({ path: '/dev/ttyUSB0' });

// Check status
const status = await wallet.getStatus();
console.log('Wallet loaded:', status.loaded);

// Recover existing wallet
await wallet.recover('abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about');

// Sign a message
const signature = await wallet.signMessage('Hello, world!');

// Disconnect
await wallet.disconnect();
```

## SDK Integration

The library provides SDK-compatible transaction signing:

```typescript
import { HardwareWalletSigner } from './src/index.js';

// Connect
const signer = await HardwareWalletSigner.connect();

// Create a transaction (from SDK)
const transaction = {
  content: {
    from: '0x...',
    to: '0x...',
    value: '1000000000',
    nonce: 1,
    timestamp: Date.now(),
  }
};

// Sign the transaction (computes hash and signs)
const signature = await signer.signTransaction(transaction);

// Or sign and attach in one step
const signedTx = await signer.signAndAttach(transaction);

await signer.disconnect();
```

## API Reference

### DemosHardwareWallet

Low-level wallet interface.

#### Static Methods

- `connect(config?)` - Connect to hardware wallet
- `listPorts()` - List available serial ports
- `findPort()` - Auto-detect wallet port

#### Instance Methods

- `getStatus()` - Get wallet status (loaded, address)
- `generate()` - Generate new wallet (returns mnemonic + address)
- `recover(mnemonic)` - Recover wallet from mnemonic
- `getAddress()` - Get wallet address
- `getPublicKey()` - Get public key
- `getInfo()` - Get address and public key
- `signMessage(message)` - Sign raw message
- `signTransaction(txHashHex)` - Sign transaction hash (SDK-compatible)
- `verify(message, signature, publicKey)` - Verify signature
- `runTest()` - Run self-test
- `disconnect()` - Disconnect from wallet

### HardwareWalletSigner

High-level SDK integration layer.

#### Static Methods

- `connect(config?)` - Connect to hardware wallet

#### Instance Methods

- `signTransaction(tx)` - Sign transaction object (computes hash internally)
- `signHash(hashHex)` - Sign pre-computed hash
- `signAndAttach(tx)` - Sign and attach signature to transaction
- `getAddress()` - Get wallet address
- `getPublicKey()` - Get public key
- `recover(mnemonic)` - Recover wallet
- `disconnect()` - Disconnect

#### Helper Functions

- `createHardwareWalletSignerFunction()` - Create a signer function for SDK

## Examples

### Basic Usage

```bash
npm run example
# or
bun run example
```

### SDK Integration

```bash
npm run example:sdk
# or
bun run example:sdk
```

**Note:** The library uses `serialport` which requires Node.js. While `bun run` works for invoking npm scripts, the examples themselves run with Node.js.

## Transaction Signing Flow

The SDK and hardware wallet use this signing flow:

1. **SDK**: Serializes transaction content to JSON
2. **SDK**: Computes `SHA256(JSON.stringify(tx.content))`
3. **SDK**: Sends hex hash to hardware wallet
4. **HW Wallet**: Converts hex to ASCII bytes (`TextEncoder.encode`)
5. **HW Wallet**: Signs with Ed25519
6. **SDK**: Attaches signature to transaction

```
tx.content → JSON.stringify → SHA256 → hex → TextEncoder.encode → Ed25519.sign
```

## LED Indicators

The firmware provides visual feedback:

| Color | Pattern | Meaning |
|-------|---------|---------|
| Green | Solid 1s | Boot success |
| Green | Brief flash | Operation success |
| Red | N blinks x3 | Error code (count blinks) |
| Red | Rapid 5 blinks | Operation error |
| Blue | Fast 4 blinks | Signing/verifying |
| Yellow | Slow 2 blinks | Generate/recover |

### Boot Error Codes (Red Blinks)

| Blinks | Error |
|--------|-------|
| 1 | Storage initialization failed |
| 2 | Crypto module initialization failed |
| 3 | Mnemonic module initialization failed |
| 4 | Wallet load failed |
| 5 | Firmware integrity check failed |

## Serial Protocol

Commands are sent as text over serial at 115200 baud:

| Command | Description |
|---------|-------------|
| `help` | Show available commands |
| `status` | Get wallet status |
| `generate` | Generate new wallet (auto-saves) |
| `recover <mnemonic>` | Recover from mnemonic (auto-saves) |
| `address` | Get wallet address |
| `pubkey` | Get public key |
| `sign <message>` | Sign raw message |
| `signtx <hash>` | Sign transaction hash (SDK compatible) |
| `verify <msg> <sig> <pk>` | Verify message signature |
| `verifytx <hash> <sig> <pk>` | Verify TX signature (SDK compatible) |
| `save` | Manually save wallet to flash |
| `wipe` | Erase all wallet data (DANGER!) |
| `integrity` | Check firmware integrity status |
| `test` | Run self-test |
| `test_derivation` | Debug derivation steps |
| `ledprobe` | Test RGB LED with color cycle |

## Dependencies

- `serialport` - Serial communication
- `@noble/hashes` - SHA256 for transaction hashing
