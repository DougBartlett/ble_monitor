# BLE Monitor

A Linux C++ program that scans for a specific Bluetooth Low Energy device and monitors notifications from a characteristic.

## Target Configuration

- **Service UUID**: `de8a5aac-a99b-c315-0c80-60d4cbb51224`
- **Characteristic UUID**: `61a885a4-41c3-60d0-9a53-6d652a70d29c`

## Prerequisites

Install the required dependencies:

```bash
# Ubuntu/Debian
sudo apt-get install build-essential libglib2.0-dev bluez

# Fedora/RHEL
sudo dnf install gcc-c++ glib2-devel bluez

# Arch Linux
sudo pacman -S base-devel glib2 bluez
```

## Building

```bash
make
```

## Running

Make sure Bluetooth is enabled and your adapter is powered on:

```bash
# Check Bluetooth status
sudo systemctl status bluetooth

# Power on the adapter if needed
bluetoothctl power on
```

Run the program:

```bash
sudo ./ble_monitor
```

**Note**: Root/sudo access is typically required for BLE scanning and connections.

## What It Does

1. Scans for BLE devices advertising the target service UUID
2. Connects to the device when found
3. Locates the target characteristic within the service
4. Enables notifications on the characteristic
5. Prints the characteristic value to stdout whenever it changes (as hex bytes)
6. Continues monitoring until Ctrl+C is pressed

## Output Format

When the characteristic value changes, you'll see output like:

```
Characteristic value changed: 48 65 6c 6c 6f 
```

Each pair of hex digits represents one byte of the characteristic value.

## Troubleshooting

- **"Device not found"**: Make sure your BLE device is powered on and advertising
- **"Failed to connect to D-Bus"**: Ensure the BlueZ Bluetooth daemon is running
- **Permission errors**: Run with `sudo` or add your user to the `bluetooth` group
- **Connection timeout**: The device might be out of range or not accepting connections

## Stopping

Press `Ctrl+C` to gracefully shut down the program.
