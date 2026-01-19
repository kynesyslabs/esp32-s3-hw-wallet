#!/usr/bin/env python3
"""
Demos Hardware Wallet CLI

Semi-interactive command-line utility for communicating with
the Demos Hardware Wallet over serial/USB.

Usage:
    python wallet_cli.py [--port /dev/ttyACM0] [--baud 115200]

Requirements:
    pip install pyserial

Author: Demos Network Team
"""

import argparse
import json
import sys
import time
import urllib.request
import urllib.error
import serial
import serial.tools.list_ports
from typing import Optional, Tuple, List, Dict, Any

# Default Demos RPC endpoint
DEFAULT_RPC_URL = "https://node2.demos.sh"


class WalletCLI:
    """Interactive CLI for Demos Hardware Wallet"""

    def __init__(self, port: str, baud: int = 115200, timeout: float = 2.0):
        self.port = port
        self.baud = baud
        self.timeout = timeout
        self.serial: Optional[serial.Serial] = None
        self.connected = False

    def connect(self) -> bool:
        """Connect to the hardware wallet"""
        try:
            self.serial = serial.Serial(
                port=self.port,
                baudrate=self.baud,
                timeout=self.timeout,
                write_timeout=self.timeout
            )
            # Wait for device to be ready
            time.sleep(0.5)
            # Flush any startup messages
            self.serial.reset_input_buffer()
            self.connected = True
            return True
        except serial.SerialException as e:
            print(f"[ERROR] Failed to connect: {e}")
            return False

    def disconnect(self):
        """Disconnect from the hardware wallet"""
        if self.serial and self.serial.is_open:
            self.serial.close()
        self.connected = False

    def send_command(self, command: str) -> Tuple[bool, List[str]]:
        """
        Send a command and collect all response lines until READY.

        Returns:
            Tuple of (success, list of response lines)
        """
        if not self.serial or not self.connected:
            return False, ["Not connected"]

        try:
            # Clear input buffer
            self.serial.reset_input_buffer()

            # Send command
            self.serial.write(f"{command}\n".encode('utf-8'))
            self.serial.flush()

            # Collect response lines
            lines = []
            start_time = time.time()

            while True:
                if time.time() - start_time > self.timeout:
                    lines.append("[TIMEOUT]")
                    break

                if self.serial.in_waiting:
                    line = self.serial.readline().decode('utf-8', errors='replace').strip()
                    if line:
                        if line == "READY":
                            break
                        lines.append(line)
                else:
                    time.sleep(0.01)

            return True, lines

        except serial.SerialException as e:
            return False, [f"Serial error: {e}"]

    def parse_response(self, lines: List[str]) -> dict:
        """Parse key:value response lines into a dictionary"""
        result = {}
        for line in lines:
            if ':' in line:
                key, value = line.split(':', 1)
                result[key] = value
            else:
                # Non-key:value lines go into 'output' list
                if 'output' not in result:
                    result['output'] = []
                result['output'].append(line)
        return result

    # =========================================================================
    # Wallet Commands
    # =========================================================================

    def get_status(self) -> dict:
        """Get wallet status"""
        success, lines = self.send_command("status")
        return self.parse_response(lines) if success else {'error': lines}

    def generate_wallet(self) -> dict:
        """Generate a new wallet"""
        success, lines = self.send_command("generate")
        return self.parse_response(lines) if success else {'error': lines}

    def recover_wallet(self, mnemonic: str) -> dict:
        """Recover wallet from mnemonic"""
        success, lines = self.send_command(f"recover {mnemonic}")
        return self.parse_response(lines) if success else {'error': lines}

    def get_address(self) -> Optional[str]:
        """Get wallet address"""
        success, lines = self.send_command("address")
        if success and lines:
            return lines[0]
        return None

    def get_pubkey(self) -> Optional[str]:
        """Get public key"""
        success, lines = self.send_command("pubkey")
        if success and lines:
            return lines[0]
        return None

    def sign_message(self, message: str) -> Optional[str]:
        """Sign a message"""
        success, lines = self.send_command(f"sign {message}")
        if success and lines:
            # Look for signature (64 byte hex = 128 chars)
            for line in lines:
                if len(line) == 128 and all(c in '0123456789abcdef' for c in line.lower()):
                    return line
        return None

    def sign_transaction(self, tx_hash: str) -> Optional[str]:
        """Sign a transaction hash (SDK compatible)"""
        success, lines = self.send_command(f"signtx {tx_hash}")
        if success and lines:
            for line in lines:
                if len(line) == 128 and all(c in '0123456789abcdef' for c in line.lower()):
                    return line
        return None

    def save_wallet(self) -> bool:
        """Save wallet to flash storage"""
        success, lines = self.send_command("save")
        result = self.parse_response(lines)
        return result.get('SAVED') == 'true'

    def wipe_wallet(self) -> bool:
        """Wipe wallet from storage"""
        success, lines = self.send_command("wipe")
        result = self.parse_response(lines)
        return result.get('WIPED') == 'true'

    def run_tests(self) -> dict:
        """Run built-in tests"""
        success, lines = self.send_command("test")
        return self.parse_response(lines) if success else {'error': lines}

    def verify_message(self, message: str, signature: str, pubkey: str) -> Optional[bool]:
        """
        Verify a message signature.

        Args:
            message: The original message
            signature: Hex-encoded signature (128 chars)
            pubkey: Hex-encoded public key (64 chars)

        Returns:
            True if valid, False if invalid, None on error
        """
        success, lines = self.send_command(f"verify {message} {signature} {pubkey}")
        if success:
            result = self.parse_response(lines)
            valid_str = result.get('VALID', '')
            if valid_str == 'true':
                return True
            elif valid_str == 'false':
                return False
        return None

    def verify_transaction(self, tx_hash: str, signature: str, pubkey: str) -> Optional[bool]:
        """
        Verify a transaction signature (SDK compatible).

        Args:
            tx_hash: Transaction hash (64 hex chars)
            signature: Hex-encoded signature (128 chars)
            pubkey: Hex-encoded public key (64 chars)

        Returns:
            True if valid, False if invalid, None on error
        """
        success, lines = self.send_command(f"verifytx {tx_hash} {signature} {pubkey}")
        if success:
            result = self.parse_response(lines)
            valid_str = result.get('VALID', '')
            if valid_str == 'true':
                return True
            elif valid_str == 'false':
                return False
        return None

    def get_integrity(self) -> dict:
        """Get firmware integrity status"""
        success, lines = self.send_command("integrity")
        return self.parse_response(lines) if success else {'error': lines}


def get_address_info(address: str, rpc_url: str = DEFAULT_RPC_URL) -> Optional[Dict[str, Any]]:
    """
    Query Demos network for address info (balance, nonce, etc.)

    Args:
        address: The wallet address to query
        rpc_url: RPC endpoint URL

    Returns:
        Dictionary with address info or None on error
    """
    request_data = {
        "method": "nodeCall",
        "params": [{
            "type": "nodeCall",
            "message": "getAddressInfo",
            "data": {"address": address}
        }]
    }

    try:
        req = urllib.request.Request(
            rpc_url,
            data=json.dumps(request_data).encode('utf-8'),
            headers={'Content-Type': 'application/json'}
        )

        with urllib.request.urlopen(req, timeout=10) as response:
            result = json.loads(response.read().decode('utf-8'))

            # The response structure is: {result: ..., response: {...}}
            if isinstance(result, dict):
                # Check if it's an error response
                if result.get('result') == 400:
                    print(f"[ERROR] RPC error: {result.get('response', 'Unknown error')}")
                    return None

                # Return the response data
                return result.get('response', result)
            return result

    except urllib.error.URLError as e:
        print(f"[ERROR] Network error: {e}")
        return None
    except json.JSONDecodeError as e:
        print(f"[ERROR] Invalid JSON response: {e}")
        return None
    except Exception as e:
        print(f"[ERROR] Failed to get address info: {e}")
        return None


def format_balance(balance: int) -> str:
    """Format balance from smallest unit to human-readable DEMOS"""
    # Demos uses 18 decimals like Ethereum
    demos = balance / (10 ** 18)
    if demos >= 1:
        return f"{demos:,.6f} DEMOS"
    elif demos > 0:
        return f"{demos:.18f} DEMOS"
    else:
        return "0 DEMOS"


def list_serial_ports() -> List[str]:
    """List available serial ports"""
    ports = serial.tools.list_ports.comports()
    return [p.device for p in ports]


def find_wallet_port() -> Optional[str]:
    """Try to auto-detect the wallet port"""
    ports = serial.tools.list_ports.comports()
    for port in ports:
        # Look for common ESP32 identifiers
        desc_lower = (port.description or '').lower()
        if any(x in desc_lower for x in ['esp32', 'cp210', 'ch340', 'usb serial', 'acm']):
            return port.device
    return None


def print_banner():
    """Print the CLI banner"""
    print()
    print("=" * 50)
    print("   DEMOS Hardware Wallet CLI")
    print("=" * 50)
    print()


def print_menu():
    """Print the interactive menu"""
    print()
    print("Commands:")
    print("  [1] Status        - Show wallet status")
    print("  [2] Generate      - Generate new wallet")
    print("  [3] Recover       - Recover from mnemonic")
    print("  [4] Address       - Show wallet address")
    print("  [5] Sign Message  - Sign arbitrary message")
    print("  [6] Sign TX       - Sign transaction hash")
    print("  [7] Save          - Save wallet to flash")
    print("  [8] Wipe          - Erase wallet (DANGER!)")
    print("  [9] Test          - Run built-in tests")
    print("  [B] Balance       - Check on-chain balance")
    print("  [I] Info          - Full address info (balance, nonce, etc.)")
    print("  [V] Verify        - Verify a signature")
    print("  [T] Verify TX     - Verify transaction signature")
    print("  [F] Firmware      - Check firmware integrity")
    print("  [0] Exit          - Quit CLI")
    print()


def interactive_mode(wallet: WalletCLI):
    """Run interactive CLI mode"""
    print_banner()
    print(f"Connected to: {wallet.port}")

    # Show initial status
    status = wallet.get_status()
    print(f"Wallet loaded: {status.get('LOADED', 'unknown')}")
    print(f"Storage ready: {status.get('STORAGE', 'unknown')}")
    print(f"Persisted: {status.get('PERSISTED', 'unknown')}")

    if status.get('LOADED') == 'true':
        print(f"Address: {status.get('ADDRESS', 'unknown')}")

    while True:
        print_menu()
        choice = input("Enter choice: ").strip()

        if choice == '1':
            # Status
            print("\n--- Wallet Status ---")
            status = wallet.get_status()
            for key, value in status.items():
                if key != 'output':
                    print(f"  {key}: {value}")
            if 'output' in status:
                for line in status['output']:
                    print(f"  {line}")

        elif choice == '2':
            # Generate
            confirm = input("Generate new wallet? This will overwrite any existing wallet. [y/N]: ")
            if confirm.lower() == 'y':
                print("\nGenerating wallet...")
                result = wallet.generate_wallet()
                if 'MNEMONIC' in result:
                    print("\n" + "!" * 50)
                    print("!!! WRITE DOWN YOUR MNEMONIC - NEVER SHARE IT !!!")
                    print("!" * 50)
                    print(f"\nMnemonic: {result['MNEMONIC']}")
                    print(f"Address:  {result.get('ADDRESS', 'unknown')}")
                    print(f"Saved:    {result.get('SAVED', 'unknown')}")
                    print()
                else:
                    print(f"Error: {result}")

        elif choice == '3':
            # Recover
            print("\nEnter your 12-word mnemonic (space-separated):")
            mnemonic = input("> ").strip()
            if mnemonic:
                words = mnemonic.split()
                if len(words) != 12:
                    print(f"Error: Expected 12 words, got {len(words)}")
                else:
                    print("\nRecovering wallet...")
                    result = wallet.recover_wallet(mnemonic)
                    if 'ADDRESS' in result:
                        print(f"Address: {result['ADDRESS']}")
                        print(f"Saved:   {result.get('SAVED', 'unknown')}")
                    else:
                        print(f"Error: {result}")

        elif choice == '4':
            # Address
            address = wallet.get_address()
            if address:
                print(f"\nAddress: {address}")
            else:
                print("\nNo wallet loaded or error occurred")

        elif choice == '5':
            # Sign message
            message = input("\nEnter message to sign: ").strip()
            if message:
                print("Signing...")
                signature = wallet.sign_message(message)
                if signature:
                    print(f"\nSignature: {signature}")
                else:
                    print("\nSigning failed - is wallet loaded?")

        elif choice == '6':
            # Sign transaction
            print("\nEnter transaction hash (64 hex characters):")
            tx_hash = input("> ").strip()
            if tx_hash:
                # Remove 0x prefix if present
                if tx_hash.startswith('0x'):
                    tx_hash = tx_hash[2:]
                if len(tx_hash) != 64:
                    print(f"Error: Expected 64 hex chars, got {len(tx_hash)}")
                else:
                    print("Signing transaction...")
                    signature = wallet.sign_transaction(tx_hash)
                    if signature:
                        print(f"\nSignature: {signature}")
                    else:
                        print("\nSigning failed - is wallet loaded?")

        elif choice == '7':
            # Save
            print("\nSaving wallet to flash...")
            if wallet.save_wallet():
                print("Wallet saved successfully")
            else:
                print("Failed to save wallet")

        elif choice == '8':
            # Wipe
            print("\n" + "!" * 50)
            print("!!! WARNING: THIS WILL ERASE ALL WALLET DATA !!!")
            print("!" * 50)
            confirm = input("Type 'WIPE' to confirm: ").strip()
            if confirm == 'WIPE':
                print("\nWiping wallet...")
                if wallet.wipe_wallet():
                    print("Wallet wiped successfully")
                else:
                    print("Failed to wipe wallet")
            else:
                print("Wipe cancelled")

        elif choice == '9':
            # Test
            print("\nRunning built-in tests...")
            result = wallet.run_tests()
            for key, value in result.items():
                if key.startswith('TEST_'):
                    status_icon = "✓" if value == "PASS" else "✗"
                    print(f"  {status_icon} {key}: {value}")

        elif choice.lower() == 'b':
            # Balance check
            print("\n--- Balance Check ---")
            address = wallet.get_address()
            if not address:
                print("No wallet loaded - generate or recover a wallet first")
            else:
                print(f"Address: {address}")
                print("Querying network...")
                info = get_address_info(address)
                if info:
                    balance = info.get('balance', 0)
                    # Handle both string and int balance
                    if isinstance(balance, str):
                        balance = int(balance) if balance else 0
                    nonce = info.get('nonce', 0)
                    print(f"Balance: {format_balance(balance)}")
                    print(f"Nonce:   {nonce}")
                else:
                    print("Failed to query balance (check network connection)")

        elif choice.lower() == 'i':
            # Full address info
            print("\n--- Full Address Info ---")
            address = wallet.get_address()
            if not address:
                print("No wallet loaded - generate or recover a wallet first")
            else:
                pubkey = wallet.get_pubkey()
                print(f"Address:    {address}")
                print(f"Public Key: {pubkey}")
                print("Querying network...")
                info = get_address_info(address)
                if info:
                    print()
                    print("On-chain data:")
                    for key, value in info.items():
                        if key == 'balance':
                            # Handle both string and int balance
                            bal = int(value) if isinstance(value, str) and value else (value or 0)
                            print(f"  {key}: {value} ({format_balance(bal)})")
                        else:
                            print(f"  {key}: {value}")
                else:
                    print("Failed to query address info (check network connection)")

        elif choice.lower() == 'v':
            # Verify signature
            print("\n--- Verify Signature ---")
            message = input("Enter original message: ").strip()
            if not message:
                print("Message cannot be empty")
            else:
                signature = input("Enter signature (128 hex chars): ").strip()
                pubkey = input("Enter public key (64 hex chars): ").strip()

                if len(signature) != 128:
                    print(f"Error: Signature must be 128 hex chars, got {len(signature)}")
                elif len(pubkey) != 64:
                    print(f"Error: Public key must be 64 hex chars, got {len(pubkey)}")
                else:
                    print("Verifying...")
                    result = wallet.verify_message(message, signature, pubkey)
                    if result is True:
                        print("✓ Signature is VALID")
                    elif result is False:
                        print("✗ Signature is INVALID")
                    else:
                        print("Error: Verification failed")

        elif choice.lower() == 't':
            # Verify TX signature
            print("\n--- Verify Transaction Signature ---")
            tx_hash = input("Enter transaction hash (64 hex chars): ").strip()
            if tx_hash.startswith('0x'):
                tx_hash = tx_hash[2:]

            if len(tx_hash) != 64:
                print(f"Error: Hash must be 64 hex chars, got {len(tx_hash)}")
            else:
                signature = input("Enter signature (128 hex chars): ").strip()
                pubkey = input("Enter public key (64 hex chars): ").strip()

                if len(signature) != 128:
                    print(f"Error: Signature must be 128 hex chars, got {len(signature)}")
                elif len(pubkey) != 64:
                    print(f"Error: Public key must be 64 hex chars, got {len(pubkey)}")
                else:
                    print("Verifying...")
                    result = wallet.verify_transaction(tx_hash, signature, pubkey)
                    if result is True:
                        print("✓ Transaction signature is VALID")
                    elif result is False:
                        print("✗ Transaction signature is INVALID")
                    else:
                        print("Error: Verification failed")

        elif choice.lower() == 'f':
            # Firmware integrity
            print("\n--- Firmware Integrity ---")
            result = wallet.get_integrity()
            if 'FIRMWARE_HASH' in result:
                print(f"Firmware Hash: {result['FIRMWARE_HASH']}")
            if 'STATUS' in result:
                status = result['STATUS']
                if status == 'VERIFIED':
                    print("Status: ✓ VERIFIED - Firmware integrity OK")
                elif status == 'FIRST_BOOT':
                    print("Status: ✓ FIRST_BOOT - Hash has been stored")
                elif status == 'MISMATCH':
                    print("Status: ✗ MISMATCH - Firmware may have changed!")
                else:
                    print(f"Status: {status}")
            if 'output' in result:
                for line in result['output']:
                    print(f"  {line}")

        elif choice == '0':
            print("\nGoodbye!")
            break

        else:
            print("\nInvalid choice")


def main():
    parser = argparse.ArgumentParser(
        description='Demos Hardware Wallet CLI',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
    # Auto-detect port and run interactive mode
    python wallet_cli.py

    # Specify port explicitly
    python wallet_cli.py --port /dev/ttyACM0

    # List available ports
    python wallet_cli.py --list-ports

    # Single command mode
    python wallet_cli.py --cmd status
    python wallet_cli.py --cmd "recover word1 word2 ... word12"
    python wallet_cli.py --cmd "signtx abc123..."

    # Check balance (requires wallet loaded on device)
    python wallet_cli.py --balance
    python wallet_cli.py --balance --rpc https://node2.demos.sh
"""
    )

    parser.add_argument('--port', '-p', help='Serial port (auto-detect if not specified)')
    parser.add_argument('--baud', '-b', type=int, default=115200, help='Baud rate (default: 115200)')
    parser.add_argument('--timeout', '-t', type=float, default=3.0, help='Command timeout in seconds')
    parser.add_argument('--list-ports', '-l', action='store_true', help='List available serial ports')
    parser.add_argument('--cmd', '-c', help='Execute single command and exit')
    parser.add_argument('--rpc', default=DEFAULT_RPC_URL, help=f'RPC endpoint URL (default: {DEFAULT_RPC_URL})')
    parser.add_argument('--balance', action='store_true', help='Check wallet balance and exit')

    args = parser.parse_args()

    # List ports mode
    if args.list_ports:
        print("Available serial ports:")
        ports = serial.tools.list_ports.comports()
        if not ports:
            print("  (none found)")
        for port in ports:
            print(f"  {port.device}: {port.description}")
        return 0

    # Determine port
    port = args.port
    if not port:
        port = find_wallet_port()
        if not port:
            print("[ERROR] Could not auto-detect wallet port.")
            print("Available ports:")
            for p in list_serial_ports():
                print(f"  {p}")
            print("\nUse --port to specify manually, or --list-ports for details.")
            return 1
        print(f"[INFO] Auto-detected port: {port}")

    # Create wallet CLI
    wallet = WalletCLI(port, args.baud, args.timeout)

    if not wallet.connect():
        return 1

    try:
        if args.balance:
            # Balance check mode
            address = wallet.get_address()
            if not address:
                print("[ERROR] No wallet loaded on device")
                return 1
            print(f"Address: {address}")
            print(f"Querying {args.rpc}...")
            info = get_address_info(address, args.rpc)
            if info:
                balance = info.get('balance', 0)
                if isinstance(balance, str):
                    balance = int(balance) if balance else 0
                nonce = info.get('nonce', 0)
                print(f"Balance: {format_balance(balance)}")
                print(f"Nonce:   {nonce}")
                return 0
            else:
                print("[ERROR] Failed to query balance")
                return 1
        elif args.cmd:
            # Single command mode
            success, lines = wallet.send_command(args.cmd)
            for line in lines:
                print(line)
            return 0 if success else 1
        else:
            # Interactive mode
            interactive_mode(wallet)
            return 0
    finally:
        wallet.disconnect()


if __name__ == '__main__':
    sys.exit(main())
