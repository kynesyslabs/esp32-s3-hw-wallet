/**
 * SDK Integration - Hardware Wallet Signer
 *
 * Provides a signer interface that integrates with the Demos SDK,
 * allowing transactions to be signed using the hardware wallet.
 */

import { DemosHardwareWallet } from "./wallet.js";
import { sha256 } from "@noble/hashes/sha256";

/**
 * Convert bytes to hex string (no 0x prefix)
 */
function bytesToHex(bytes: Uint8Array): string {
  return Array.from(bytes)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

/**
 * Hardware Wallet Signer for Demos SDK
 *
 * This class provides SDK-compatible signing using the hardware wallet.
 * It can be used as a drop-in replacement for software signing in the SDK.
 *
 * @example
 * ```typescript
 * import { HardwareWalletSigner } from '@demos-network/hw-wallet';
 * import Demos from '@kynesyslabs/demosdk';
 *
 * // Connect to hardware wallet
 * const signer = await HardwareWalletSigner.connect();
 *
 * // Get wallet info
 * const address = await signer.getAddress();
 * const publicKey = await signer.getPublicKey();
 *
 * // Create and sign transaction with SDK
 * const demos = new Demos({ endpoint: '...' });
 * const tx = demos.createTransaction({ ... });
 *
 * // Sign using hardware wallet
 * const signature = await signer.signTransaction(tx);
 * tx.signature = signature;
 *
 * // Or use the helper method
 * const signedTx = await signer.signAndAttach(tx);
 * ```
 */
export class HardwareWalletSigner {
  private wallet: DemosHardwareWallet;

  private constructor(wallet: DemosHardwareWallet) {
    this.wallet = wallet;
  }

  /**
   * Connect to hardware wallet and create signer
   */
  static async connect(
    config?: { path?: string; baudRate?: number; timeout?: number }
  ): Promise<HardwareWalletSigner> {
    const wallet = await DemosHardwareWallet.connect(config);
    return new HardwareWalletSigner(wallet);
  }

  /**
   * Create signer from existing wallet connection
   */
  static fromWallet(wallet: DemosHardwareWallet): HardwareWalletSigner {
    return new HardwareWalletSigner(wallet);
  }

  /**
   * Get the underlying wallet instance
   */
  getWallet(): DemosHardwareWallet {
    return this.wallet;
  }

  /**
   * Check if connected
   */
  get connected(): boolean {
    return this.wallet.connected;
  }

  /**
   * Disconnect from hardware wallet
   */
  async disconnect(): Promise<void> {
    await this.wallet.disconnect();
  }

  /**
   * Get wallet address
   */
  async getAddress(): Promise<string> {
    return this.wallet.getAddress();
  }

  /**
   * Get public key
   */
  async getPublicKey(): Promise<string> {
    return this.wallet.getPublicKey();
  }

  /**
   * Compute transaction hash (matching SDK behavior)
   *
   * The SDK computes: SHA256(JSON.stringify(tx.content))
   * Returns the hash as a hex string.
   */
  computeTransactionHash(transactionContent: Record<string, unknown>): string {
    const jsonString = JSON.stringify(transactionContent);
    const encoder = new TextEncoder();
    const jsonBytes = encoder.encode(jsonString);
    const hashBytes = sha256(jsonBytes);
    return bytesToHex(hashBytes);
  }

  /**
   * Sign a transaction using the hardware wallet
   *
   * This method:
   * 1. Extracts transaction content
   * 2. Computes SHA256(JSON.stringify(content))
   * 3. Sends hash to hardware wallet for signing
   * 4. Returns the signature
   *
   * @param transaction - SDK transaction object with .content property
   * @returns 128-character hex signature
   */
  async signTransaction(transaction: { content: Record<string, unknown> }): Promise<string> {
    if (!transaction.content) {
      throw new Error("Transaction must have a content property");
    }

    const hash = this.computeTransactionHash(transaction.content);
    return this.wallet.signTransaction(hash);
  }

  /**
   * Sign a pre-computed hash
   *
   * Use this when you've already computed SHA256(JSON.stringify(tx.content))
   *
   * @param hashHex - 64-character hex hash
   * @returns 128-character hex signature
   */
  async signHash(hashHex: string): Promise<string> {
    return this.wallet.signTransaction(hashHex);
  }

  /**
   * Sign transaction and attach signature
   *
   * This is a convenience method that signs the transaction and
   * mutates it by adding the signature property.
   *
   * @param transaction - SDK transaction object
   * @returns The same transaction object with signature attached
   */
  async signAndAttach<T extends { content: Record<string, unknown>; signature?: string }>(
    transaction: T
  ): Promise<T> {
    const signature = await this.signTransaction(transaction);
    transaction.signature = signature;
    return transaction;
  }

  /**
   * Sign arbitrary data (raw bytes)
   *
   * Note: This signs the raw bytes, not using the SDK transaction format.
   * For SDK transactions, use signTransaction() instead.
   *
   * @param message - Message to sign
   * @returns 128-character hex signature
   */
  async signMessage(message: string): Promise<string> {
    return this.wallet.signMessage(message);
  }

  /**
   * Recover wallet on hardware device
   *
   * @param mnemonic - 12-word BIP39 mnemonic
   * @returns Wallet address
   */
  async recover(mnemonic: string): Promise<string> {
    return this.wallet.recover(mnemonic);
  }
}

/**
 * Helper: Create a transaction signer function compatible with SDK patterns
 *
 * @example
 * ```typescript
 * const sign = await createHardwareWalletSignerFunction();
 *
 * // Use with SDK
 * const tx = demos.createTransaction({ ... });
 * tx.signature = await sign(tx);
 * ```
 */
export async function createHardwareWalletSignerFunction(
  config?: { path?: string; baudRate?: number; timeout?: number }
): Promise<(transaction: { content: Record<string, unknown> }) => Promise<string>> {
  const signer = await HardwareWalletSigner.connect(config);
  return (transaction) => signer.signTransaction(transaction);
}
