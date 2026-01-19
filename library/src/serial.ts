/**
 * Serial communication module for Demos Hardware Wallet
 *
 * Handles low-level serial port communication with the ESP32-S3 device.
 *
 * Protocol: Commands are sent as text, responses end with "READY" line.
 */

import { SerialPort } from "serialport";
import { ReadlineParser } from "@serialport/parser-readline";
import { EventEmitter } from "events";

export interface SerialConfig {
  path: string;
  baudRate?: number;
  timeout?: number;
}

export interface CommandResult {
  success: boolean;
  response: string;
  error?: string;
}

/**
 * Serial connection manager for hardware wallet communication
 */
export class WalletSerial extends EventEmitter {
  private port: SerialPort | null = null;
  private parser: ReadlineParser | null = null;
  private responseBuffer: string[] = [];
  private waitingForResponse = false;
  private responseResolver: ((value: string[]) => void) | null = null;
  private responseTimeout: ReturnType<typeof setTimeout> | null = null;

  readonly config: Required<SerialConfig>;

  constructor(config: SerialConfig) {
    super();
    this.config = {
      path: config.path,
      baudRate: config.baudRate ?? 115200,
      timeout: config.timeout ?? 5000,
    };
  }

  /**
   * List available serial ports
   */
  static async listPorts(): Promise<
    Array<{ path: string; manufacturer?: string }>
  > {
    const ports = await SerialPort.list();
    return ports.map((p) => ({
      path: p.path,
      manufacturer: p.manufacturer,
    }));
  }

  /**
   * Find Demos Hardware Wallet port automatically
   * Looks for ESP32-S3 USB serial devices
   */
  static async findWalletPort(): Promise<string | null> {
    const ports = await SerialPort.list();

    // Look for common ESP32-S3 identifiers
    const esp32Identifiers = [
      "CP210",
      "CH340",
      "CH910",
      "FTDI",
      "Silicon Labs",
      "Espressif",
      "USB-SERIAL",
      "usbserial",
      "cu.usbserial",
      "ttyUSB",
      "ttyACM",
    ];

    for (const port of ports) {
      const matchesManufacturer = esp32Identifiers.some(
        (id) =>
          port.manufacturer?.toLowerCase().includes(id.toLowerCase()) ||
          port.path.toLowerCase().includes(id.toLowerCase())
      );

      if (matchesManufacturer) {
        return port.path;
      }
    }

    // Fallback: return first USB serial port on macOS/Linux
    const usbPort = ports.find(
      (p) =>
        p.path.includes("usbserial") ||
        p.path.includes("ttyUSB") ||
        p.path.includes("ttyACM")
    );

    return usbPort?.path ?? null;
  }

  /**
   * Connect to the hardware wallet
   */
  async connect(): Promise<void> {
    if (this.port?.isOpen) {
      return;
    }

    return new Promise((resolve, reject) => {
      this.port = new SerialPort(
        {
          path: this.config.path,
          baudRate: this.config.baudRate,
        },
        (err) => {
          if (err) {
            reject(new Error(`Failed to open serial port: ${err.message}`));
            return;
          }

          this.setupParser();
          this.emit("connected");

          // Wait a moment for the device to be ready
          setTimeout(resolve, 500);
        }
      );

      this.port.on("error", (err) => {
        this.emit("error", err);
      });

      this.port.on("close", () => {
        this.emit("disconnected");
      });
    });
  }

  /**
   * Disconnect from the hardware wallet
   */
  async disconnect(): Promise<void> {
    if (!this.port?.isOpen) {
      return;
    }

    return new Promise((resolve) => {
      this.port!.close(() => {
        this.port = null;
        this.parser = null;
        resolve();
      });
    });
  }

  /**
   * Check if connected
   */
  isConnected(): boolean {
    return this.port?.isOpen ?? false;
  }

  /**
   * Send a command and wait for response
   *
   * Firmware protocol:
   * - Commands are sent as text followed by newline
   * - Response is one or more lines of KEY:value or plain text
   * - Response ends with "READY" line
   */
  async sendCommand(
    command: string,
    options?: { timeout?: number; multiline?: boolean }
  ): Promise<CommandResult> {
    if (!this.port?.isOpen) {
      return {
        success: false,
        response: "",
        error: "Not connected to hardware wallet",
      };
    }

    const timeout = options?.timeout ?? this.config.timeout;

    // Clear buffer
    this.responseBuffer = [];
    this.waitingForResponse = true;

    // Send command
    return new Promise((resolve) => {
      // Set up timeout
      this.responseTimeout = setTimeout(() => {
        this.waitingForResponse = false;
        this.responseResolver = null;
        resolve({
          success: false,
          response: this.responseBuffer.join("\n"),
          error: "Command timeout",
        });
      }, timeout);

      // Set up response handler
      this.responseResolver = (lines: string[]) => {
        if (this.responseTimeout) {
          clearTimeout(this.responseTimeout);
          this.responseTimeout = null;
        }

        const response = lines.join("\n").trim();

        // Check for error responses (format: ERROR:message)
        const hasError = lines.some((l) => l.startsWith("ERROR:"));

        resolve({
          success: !hasError,
          response,
          error: hasError
            ? lines.find((l) => l.startsWith("ERROR:"))
            : undefined,
        });
      };

      // Write command
      this.port!.write(`${command}\n`, (err) => {
        if (err) {
          if (this.responseTimeout) {
            clearTimeout(this.responseTimeout);
            this.responseTimeout = null;
          }
          this.waitingForResponse = false;
          resolve({
            success: false,
            response: "",
            error: `Write error: ${err.message}`,
          });
        }
      });
    });
  }

  /**
   * Set up the line parser and response handling
   *
   * The firmware sends responses line by line, ending with "READY".
   * We use a ReadlineParser to get complete lines.
   */
  private setupParser(): void {
    if (!this.port) return;

    // Use readline parser for clean line-by-line handling
    this.parser = new ReadlineParser({ delimiter: "\r\n" });
    this.port.pipe(this.parser);

    this.parser.on("data", (line: string) => {
      const trimmed = line.trim();

      // Emit raw data for debugging
      this.emit("data", trimmed);

      if (!this.waitingForResponse) {
        return;
      }

      // "READY" marks end of response
      if (trimmed === "READY") {
        this.completeResponse();
        return;
      }

      // Skip empty lines
      if (trimmed === "") {
        return;
      }

      // Collect response line
      this.responseBuffer.push(trimmed);
    });
  }

  /**
   * Complete the current response
   */
  private completeResponse(): void {
    if (!this.responseResolver) {
      return;
    }

    this.waitingForResponse = false;
    const resolver = this.responseResolver;
    this.responseResolver = null;

    if (this.responseTimeout) {
      clearTimeout(this.responseTimeout);
      this.responseTimeout = null;
    }

    resolver(this.responseBuffer);
  }
}
