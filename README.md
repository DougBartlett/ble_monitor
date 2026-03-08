# BLE Monitor

A Linux C++ program that scans for a specific Bluetooth Low Energy device and monitors notifications from a characteristic.

## Target Configuration

- **Service UUID**: `de8a5aac-a99b-c315-0c80-60d4cbb51224`
- **Characteristic UUID**: `61a885a4-41c3-60d0-9a53-6d652a70d29c`

## Prerequisites (Debian/Ubuntu)

Install the required dependencies:

```bash
sudo apt-get update
sudo apt-get install build-essential libglib2.0-dev bluez
```

## Building

```bash
make
```

## Running

### 1. Ensure Bluetooth service is running

```bash
# Start the Bluetooth service
sudo systemctl start bluetooth

# Enable it to start on boot (optional)
sudo systemctl enable bluetooth

# Check status
sudo systemctl status bluetooth
```

### 2. Ensure Bluetooth is unblocked

```bash
# Check if Bluetooth is blocked
rfkill list

# Unblock if needed
sudo rfkill unblock bluetooth
```

### 3. Run the program

```bash
sudo ./ble_monitor
```

**Note**: Root/sudo access is required for BLE scanning and connections on Debian.

## What It Does

1. Powers on the Bluetooth adapter if needed
2. Scans for BLE devices advertising the target service UUID
3. Connects to the device when found
4. Locates the target characteristic within the service
5. Enables notifications on the characteristic
6. Prints the characteristic value to stdout whenever it changes (as hex bytes)
7. Continues monitoring until Ctrl+C is pressed

## Output Format

When the characteristic value changes, you'll see output like:

```
Characteristic value changed: 48 65 6c 6c 6f 
```

Each pair of hex digits represents one byte of the characteristic value.

## Troubleshooting

### "Resource Not Ready" Error

This usually means the Bluetooth adapter needs to be powered on:

```bash
# Check adapter status
hciconfig

# Power on with bluetoothctl
bluetoothctl
[bluetooth]# power on
[bluetooth]# exit

# Or unblock with rfkill
sudo rfkill unblock bluetooth
```

### "BlueZ service not available"

The Bluetooth daemon isn't running:

```bash
sudo systemctl start bluetooth
sudo systemctl status bluetooth
```

### "Device not found"

Make sure your BLE device is:
- Powered on and advertising
- Within range (typically 10-30 meters)
- Broadcasting the correct service UUID
- Not already connected to another device

### "Failed to connect"

Try these steps:
```bash
# Remove any previous pairing
bluetoothctl
[bluetooth]# devices
[bluetooth]# remove <device-address>
[bluetooth]# exit

# Run the program again
sudo ./ble_monitor
```

### Permission errors

Either run with `sudo` or add your user to the bluetooth group:

```bash
sudo usermod -a -G bluetooth $USER
# Log out and back in for group changes to take effect
```

## Testing

You can verify Bluetooth is working with these commands:

```bash
# Check adapter status
hciconfig

# Scan for BLE devices manually
sudo hcitool lescan

# Or use bluetoothctl
bluetoothctl
[bluetooth]# scan on
```

## Stopping

Press `Ctrl+C` to gracefully shut down the program.

