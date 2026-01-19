/**
 * SDK Integration Example
 *
 * Demonstrates how to use the hardware wallet with the Demos SDK
 * to create and sign transactions.
 *
 * Run with: npm run example:sdk
 *
 * Note: This example requires the Demos SDK to be available.
 * If the SDK is not installed, it will demonstrate the signing flow
 * using a mock transaction.
 */

import { HardwareWalletSigner } from "../src/index.js";
import { sha256 } from "@noble/hashes/sha256";

// Helper to convert bytes to hex
function bytesToHex(bytes: Uint8Array): string {
  return Array.from(bytes)
    .map((b) => b.toString(16).padStart(2, "0"))
    .join("");
}

// Mock transaction structure (matches SDK format)
interface MockTransaction {
  content: {
    from: string;
    to: string;
    value: string;
    nonce: number;
    timestamp: number;
    data?: string;
  };
  signature?: string;
}

async function main() {
  console.log("=".repeat(60));
  console.log("Demos Hardware Wallet - SDK Integration Example");
  console.log("=".repeat(60));
  console.log();

  // Connect to hardware wallet
  console.log("Connecting to hardware wallet...");
  let signer: HardwareWalletSigner;

  try {
    signer = await HardwareWalletSigner.connect();
    console.log("Connected!\n");
  } catch (err) {
    console.error("Failed to connect:", (err as Error).message);
    console.log("\nMake sure the hardware wallet is connected via USB.");
    process.exit(1);
  }

  try {
    // Recover test wallet
    console.log("Recovering test wallet...");
    const testMnemonic =
      "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about";
    const address = await signer.recover(testMnemonic);
    console.log(`Wallet address: ${address}\n`);

    // Get public key
    const publicKey = await signer.getPublicKey();
    console.log(`Public key: ${publicKey}\n`);

    // Create a mock transaction
    console.log("Creating mock transaction...");
    const transaction: MockTransaction = {
      content: {
        from: address,
        to: "0x1234567890abcdef1234567890abcdef1234567890abcdef1234567890abcdef",
        value: "1000000000", // 1 DEMOS in smallest unit
        nonce: 1,
        timestamp: Date.now(),
        data: "Hello from hardware wallet!",
      },
    };

    console.log("Transaction content:");
    console.log(JSON.stringify(transaction.content, null, 2));
    console.log();

    // Compute hash manually to show the process
    console.log("Computing transaction hash...");
    const jsonString = JSON.stringify(transaction.content);
    console.log(`JSON string: ${jsonString.slice(0, 80)}...`);

    const jsonBytes = new TextEncoder().encode(jsonString);
    const hashBytes = sha256(jsonBytes);
    const hashHex = bytesToHex(hashBytes);
    console.log(`SHA256 hash: ${hashHex}`);
    console.log();

    // Sign using hardware wallet
    console.log("Signing transaction with hardware wallet...");
    console.log("(This matches the SDK signing flow exactly)");
    console.log();

    // Method 1: Sign the full transaction (computes hash internally)
    const signature1 = await signer.signTransaction(transaction);
    console.log(`Method 1 - signTransaction(tx):`);
    console.log(`  Signature: ${signature1}`);
    console.log();

    // Method 2: Sign a pre-computed hash
    const signature2 = await signer.signHash(hashHex);
    console.log(`Method 2 - signHash(hashHex):`);
    console.log(`  Signature: ${signature2}`);
    console.log();

    // Verify both methods produce the same result
    if (signature1 === signature2) {
      console.log("✓ Both methods produce identical signatures!");
    } else {
      console.error("✗ Signature mismatch between methods!");
    }
    console.log();

    // Method 3: Sign and attach in one step
    console.log("Method 3 - signAndAttach(tx):");
    const signedTx = await signer.signAndAttach(transaction);
    console.log(`  Transaction now has signature: ${signedTx.signature?.slice(0, 32)}...`);
    console.log();

    // Show complete signed transaction
    console.log("=".repeat(60));
    console.log("Complete Signed Transaction:");
    console.log("=".repeat(60));
    console.log(JSON.stringify(signedTx, null, 2));
    console.log();

    // Demonstrate verification flow
    console.log("=".repeat(60));
    console.log("Verification (would be done by network validators):");
    console.log("=".repeat(60));
    console.log(`1. Extract content from transaction`);
    console.log(`2. Compute SHA256(JSON.stringify(content))`);
    console.log(`3. Convert hash to UTF-8 bytes (TextEncoder.encode)`);
    console.log(`4. Verify Ed25519 signature against public key`);
    console.log(`5. Public key matches address (0x + pubkey)`);
    console.log();

    // Summary
    console.log("=".repeat(60));
    console.log("SDK Integration Summary");
    console.log("=".repeat(60));
    console.log(`
In a real dApp, the workflow would be:

1. App creates transaction using Demos SDK:
   const demos = new Demos({ endpoint: 'https://...' });
   const tx = demos.createTransaction({ to, value, ... });

2. App computes transaction hash:
   const hash = sha256(JSON.stringify(tx.content));

3. App sends hash to hardware wallet for signing:
   const signature = await hwWallet.signTransaction(hash);

4. App attaches signature to transaction:
   tx.signature = signature;

5. App broadcasts transaction:
   await demos.broadcastTransaction(tx);

The hardware wallet never sees the full transaction content,
only the hash - keeping sensitive data secure.
`);

    console.log("Example completed successfully!");
  } finally {
    await signer.disconnect();
    console.log("\nDisconnected from hardware wallet.");
  }
}

main().catch((err) => {
  console.error("Error:", err.message);
  process.exit(1);
});
