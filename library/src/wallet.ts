/**
 * Demos Hardware Wallet Client
 *
 * High-level interface for interacting with the Demos Hardware Wallet.
 * Provides methods for wallet management, signing, and verification.
 */

import { WalletSerial, SerialConfig, CommandResult } from "./serial.js";
import { EventEmitter } from "events";

export interface WalletStatus {
  loaded: boolean;
  address?: string;
}

export interface WalletInfo {
  address: string;
  publicKey: string;
}

export interface GenerateResult {
  mnemonic: string;
  address: string;
}

export interface SignatureResult {
  signature: string;
}

export interface VerifyResult {
  valid: boolean;
}

/**
 * Demos Hardware Wallet Client
 *
 * @example
 * ```typescript
 * import { DemosHardwareWallet } from '@demos-network/hw-wallet';
 *
 * // Auto-detect wallet
 * const wallet = await DemosHardwareWallet.connect();
 *
 * // Or specify port
 * const wallet = await DemosHardwareWallet.connect({ path: '/dev/ttyUSB0' });
 *
 * // Check status
 * const status = await wallet.getStatus();
 *
 * // Generate or recover wallet
 * await wallet.recover('abandon abandon abandon ...');
 *
 * // Sign a message
 * const sig = await wallet.signMessage('Hello, world!');
 *
 * // Sign an SDK transaction hash
 * const txSig = await wallet.signTransaction(txHashHex);
 * ```
 */
export class DemosHardwareWallet extends EventEmitter {
  private serial: WalletSerial;
  private _connected = false;

  private constructor(serial: WalletSerial) {
    super();
    this.serial = serial;

    // Forward events
    this.serial.on("connected", () => this.emit("connected"));
    this.serial.on("disconnected", () => {
      this._connected = false;
      this.emit("disconnected");
    });
    this.serial.on("error", (err) => this.emit("error", err));
    this.serial.on("data", (data) => this.emit("data", data));
  }

  /**
   * Connect to a Demos Hardware Wallet
   *
   * @param config - Serial configuration or auto-detect if omitted
   * @returns Connected wallet instance
   */
  static async connect(config?: Partial<SerialConfig>): Promise<DemosHardwareWallet> {
    let path = config?.path;

    // Auto-detect port if not specified
    if (!path) {
      const detectedPort = await WalletSerial.findWalletPort();
      if (!detectedPort) {
        throw new Error(
          "No hardware wallet found. Please specify the serial port path."
        );
      }
      path = detectedPort;
    }

    const serial = new WalletSerial({
      path,
      baudRate: config?.baudRate,
      timeout: config?.timeout,
    });

    const wallet = new DemosHardwareWallet(serial);
    await serial.connect();
    wallet._connected = true;

    return wallet;
  }

  /**
   * List available serial ports
   */
  static async listPorts(): Promise<Array<{ path: string; manufacturer?: string }>> {
    return WalletSerial.listPorts();
  }

  /**
   * Find wallet port automatically
   */
  static async findPort(): Promise<string | undefined> {
    const port = await WalletSerial.findWalletPort();
    return port ?? undefined;
  }


  /**
   * Check if connected
   */
  get connected(): boolean {
    return this._connected && this.serial.isConnected();
  }

  /**
   * Disconnect from the wallet
   */
  async disconnect(): Promise<void> {
    await this.serial.disconnect();
    this._connected = false;
  }

  /**
   * Get wallet status
   *
   * Firmware response format:
   * LOADED:true/false
   * ADDRESS:0x... (if loaded)
   */
  async getStatus(): Promise<WalletStatus> {
    const result = await this.serial.sendCommand("status", { multiline: true });

    if (!result.success) {
      throw new Error(result.error ?? "Failed to get status");
    }

    // Parse KEY:value format
    const loaded = result.response.includes("LOADED:true");
    let address: string | undefined;

    const addressMatch = result.response.match(/ADDRESS:(0x[0-9a-f]{64})/i);
    if (addressMatch) {
      address = addressMatch[1];
    }

    return { loaded, address };
  }

  /**
   * Generate a new wallet
   *
   * WARNING: This generates a new mnemonic. Make sure to save it securely!
   *
   * Firmware response format:
   * MNEMONIC:word1 word2 ...
   * ADDRESS:0x...
   *
   * @returns The generated mnemonic and address
   */
  async generate(): Promise<GenerateResult> {
    const result = await this.serial.sendCommand("generate", {
      multiline: true,
      timeout: 10000,
    });

    if (!result.success) {
      throw new Error(result.error ?? "Failed to generate wallet");
    }

    // Parse KEY:value format
    const mnemonicMatch = result.response.match(/MNEMONIC:(.+)/);
    const addressMatch = result.response.match(/ADDRESS:(0x[0-9a-f]{64})/i);

    if (!mnemonicMatch || !addressMatch) {
      throw new Error("Failed to parse generate response");
    }

    return {
      mnemonic: mnemonicMatch[1].trim(),
      address: addressMatch[1],
    };
  }

  /**
   * Recover wallet from mnemonic
   *
   * Firmware response format:
   * ADDRESS:0x...
   *
   * @param mnemonic - 12-word BIP39 mnemonic
   * @returns The recovered wallet address
   */
  async recover(mnemonic: string): Promise<string> {
    const result = await this.serial.sendCommand(`recover ${mnemonic}`, {
      multiline: true,
      timeout: 10000,
    });

    if (!result.success) {
      throw new Error(result.error ?? "Failed to recover wallet");
    }

    // Parse KEY:value format
    const addressMatch = result.response.match(/ADDRESS:(0x[0-9a-f]{64})/i);
    if (!addressMatch) {
      throw new Error("Failed to parse recover response");
    }

    return addressMatch[1];
  }

  /**
   * Get wallet address
   *
   * @returns The wallet address (0x + 64 hex chars)
   */
  async getAddress(): Promise<string> {
    const result = await this.serial.sendCommand("address");

    if (!result.success) {
      throw new Error(result.error ?? "Failed to get address");
    }

    const address = result.response.trim();
    if (!/^0x[0-9a-f]{64}$/i.test(address)) {
      throw new Error(`Invalid address format: ${address}`);
    }

    return address;
  }

  /**
   * Get public key
   *
   * @returns The public key as 64-character hex string
   */
  async getPublicKey(): Promise<string> {
    const result = await this.serial.sendCommand("pubkey");

    if (!result.success) {
      throw new Error(result.error ?? "Failed to get public key");
    }

    const pubkey = result.response.trim();
    if (!/^[0-9a-f]{64}$/i.test(pubkey)) {
      throw new Error(`Invalid public key format: ${pubkey}`);
    }

    return pubkey;
  }

  /**
   * Get wallet info (address and public key)
   */
  async getInfo(): Promise<WalletInfo> {
    // Must be sequential - serial port can only handle one command at a time
    const address = await this.getAddress();
    const publicKey = await this.getPublicKey();

    return { address, publicKey };
  }

  /**
   * Sign a raw message
   *
   * This signs the raw bytes of the message directly.
   * For SDK transaction signing, use signTransaction() instead.
   *
   * @param message - The message to sign
   * @returns 128-character hex signature
   */
  async signMessage(message: string): Promise<string> {
    const result = await this.serial.sendCommand(`sign ${message}`);

    if (!result.success) {
      throw new Error(result.error ?? "Failed to sign message");
    }

    const signature = result.response.trim();
    if (!/^[0-9a-f]{128}$/i.test(signature)) {
      throw new Error(`Invalid signature format: ${signature}`);
    }

    return signature;
  }

  /**
   * Sign a transaction hash (SDK compatible)
   *
   * This is the SDK-compatible signing method. The SDK:
   * 1. Computes SHA256(JSON.stringify(tx.content))
   * 2. Converts hash to hex string
   * 3. Signs TextEncoder.encode(hexHash) - the ASCII bytes of the hex string
   *
   * This method expects the hex hash from step 2 and performs step 3.
   *
   * @param txHashHex - SHA256 hash of transaction content as 64-char hex string
   * @returns 128-character hex signature
   *
   * @example
   * ```typescript
   * // SDK side:
   * const txContent = JSON.stringify(transaction.content);
   * const hash = sha256(txContent); // Returns hex string
   *
   * // Send to hardware wallet:
   * const signature = await wallet.signTransaction(hash);
   *
   * // Attach to transaction:
   * transaction.signature = signature;
   * ```
   */
  async signTransaction(txHashHex: string): Promise<string> {
    // Strip 0x prefix if present
    const hash = txHashHex.startsWith("0x") ? txHashHex.slice(2) : txHashHex;

    // Validate
    if (!/^[0-9a-f]{64}$/i.test(hash)) {
      throw new Error(
        `Invalid transaction hash: expected 64 hex characters, got ${hash.length}`
      );
    }

    const result = await this.serial.sendCommand(`signtx ${hash}`);

    if (!result.success) {
      throw new Error(result.error ?? "Failed to sign transaction");
    }

    const signature = result.response.trim();
    if (!/^[0-9a-f]{128}$/i.test(signature)) {
      throw new Error(`Invalid signature format: ${signature}`);
    }

    return signature;
  }

  /**
   * Verify a signature
   *
   * @param message - The original message
   * @param signature - The signature to verify (128 hex chars)
   * @param publicKey - The public key to verify against (64 hex chars)
   * @returns true if signature is valid
   */
  async verify(
    message: string,
    signature: string,
    publicKey: string
  ): Promise<boolean> {
    const result = await this.serial.sendCommand(
      `verify ${message} ${signature} ${publicKey}`,
      { multiline: true }
    );

    // Note: verify command is not yet implemented in firmware
    // This will need to be updated once implemented
    if (result.response.includes("not yet implemented")) {
      throw new Error("Verify command not yet implemented in firmware");
    }

    return result.response.includes("PASSED") || result.response.includes("valid");
  }

  /**
   * Run self-test on the hardware wallet
   *
   * @returns true if all tests pass
   */
  async runTest(): Promise<boolean> {
    const result = await this.serial.sendCommand("test", {
      multiline: true,
      timeout: 15000,
    });

    // Check for all PASS results
    const lines = result.response.split("\n");
    const testResults = lines.filter(
      (l) => l.includes("PASS") || l.includes("FAIL")
    );

    return testResults.every((l) => l.includes("PASS"));
  }
}
