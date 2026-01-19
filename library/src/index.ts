/**
 * Demos Hardware Wallet Library
 *
 * TypeScript library for interacting with the Demos Hardware Wallet.
 * Provides serial communication, wallet management, and SDK integration.
 *
 * @example
 * ```typescript
 * // Basic usage
 * import { DemosHardwareWallet } from '@demos-network/hw-wallet';
 *
 * const wallet = await DemosHardwareWallet.connect();
 * const address = await wallet.getAddress();
 * const signature = await wallet.signMessage('Hello!');
 *
 * // SDK integration
 * import { HardwareWalletSigner } from '@demos-network/hw-wallet';
 *
 * const signer = await HardwareWalletSigner.connect();
 * const signedTx = await signer.signAndAttach(transaction);
 * ```
 *
 * @packageDocumentation
 */

// Core wallet interface
export { DemosHardwareWallet } from "./wallet.js";
export type {
  WalletStatus,
  WalletInfo,
  GenerateResult,
  SignatureResult,
  VerifyResult,
} from "./wallet.js";

// Serial communication (for advanced usage)
export { WalletSerial } from "./serial.js";
export type { SerialConfig, CommandResult } from "./serial.js";

// SDK integration
export {
  HardwareWalletSigner,
  createHardwareWalletSignerFunction,
} from "./sdk-signer.js";
