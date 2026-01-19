/**
 * Basic Hardware Wallet Usage Example
 *
 * Demonstrates connecting to the hardware wallet and using basic commands.
 *
 * Run with: npm run example
 */

import { DemosHardwareWallet, WalletSerial } from "../src/index.js";

async function main() {
  console.log("=".repeat(60));
  console.log("Demos Hardware Wallet - Basic Usage Example");
  console.log("=".repeat(60));
  console.log();

  // Step 1: List available ports
  console.log("Step 1: Scanning for serial ports...");
  const ports = await WalletSerial.listPorts();
  console.log("Available ports:");
  for (const port of ports) {
    console.log(`  - ${port.path} (${port.manufacturer ?? "unknown"})`);
  }
  console.log();

  // Step 2: Find wallet port
  console.log("Step 2: Looking for hardware wallet...");
  const walletPort = await WalletSerial.findWalletPort();
  if (!walletPort) {
    console.error("ERROR: No hardware wallet found!");
    console.log("Make sure the ESP32-S3 is connected via USB.");
    process.exit(1);
  }
  console.log(`Found wallet at: ${walletPort}`);
  console.log();

  // Step 3: Connect to wallet
  console.log("Step 3: Connecting to hardware wallet...");
  const wallet = await DemosHardwareWallet.connect({ path: walletPort });
  console.log("Connected!");
  console.log();

  try {
    // Step 4: Check wallet status
    console.log("Step 4: Checking wallet status...");
    const status = await wallet.getStatus();
    console.log(`  Wallet loaded: ${status.loaded}`);
    if (status.address) {
      console.log(`  Address: ${status.address}`);
    }
    console.log();

    // Step 5: Recover test wallet (using standard test mnemonic)
    console.log("Step 5: Recovering test wallet...");
    const testMnemonic =
      "abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon abandon about";
    const address = await wallet.recover(testMnemonic);
    console.log(`  Recovered address: ${address}`);
    console.log();

    // Verify expected address
    const expectedAddress =
      "0x263af3be8487729727d99b35dcfdc61bf920a9164249ad117b292e6d3c7194f8";
    if (address === expectedAddress) {
      console.log("  ✓ Address matches expected value!");
    } else {
      console.error("  ✗ Address mismatch!");
      console.error(`    Expected: ${expectedAddress}`);
    }
    console.log();

    // Step 6: Get wallet info
    console.log("Step 6: Getting wallet info...");
    const info = await wallet.getInfo();
    console.log(`  Address: ${info.address}`);
    console.log(`  Public Key: ${info.publicKey}`);
    console.log();

    // Step 7: Sign a message
    console.log("Step 7: Signing a test message...");
    const message = "Hello, Demos Hardware Wallet!";
    const signature = await wallet.signMessage(message);
    console.log(`  Message: "${message}"`);
    console.log(`  Signature: ${signature}`);
    console.log();

    // Verify expected signature
    const expectedSignature =
      "8ab34f7d52a08c78ea2b62a5cb6c973169c00ae5302f7a47ae45d8f3f2260244c933528d5c2aa3cbacf41e37b14d3729f06efc5ae1b9a84e368a0cb5b79adf01";
    if (signature === expectedSignature) {
      console.log("  ✓ Signature matches expected value!");
    } else {
      console.error("  ✗ Signature mismatch!");
      console.error(`    Expected: ${expectedSignature}`);
    }
    console.log();

    // Step 8: Sign a transaction hash (SDK-compatible)
    console.log("Step 8: Signing a transaction hash (SDK compatible)...");
    const txHash =
      "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08";
    const txSignature = await wallet.signTransaction(txHash);
    console.log(`  Transaction Hash: ${txHash}`);
    console.log(`  Signature: ${txSignature}`);
    console.log();

    // Step 9: Run self-test
    console.log("Step 9: Running hardware wallet self-test...");
    const testPassed = await wallet.runTest();
    console.log(`  Self-test: ${testPassed ? "PASSED ✓" : "FAILED ✗"}`);
    console.log();

    console.log("=".repeat(60));
    console.log("All examples completed successfully!");
    console.log("=".repeat(60));
  } finally {
    // Always disconnect
    await wallet.disconnect();
    console.log("\nDisconnected from hardware wallet.");
  }
}

main().catch((err) => {
  console.error("Error:", err.message);
  process.exit(1);
});
