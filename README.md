# E1.31 RGBW Pixel Decoder

A high-performance sACN (E1.31) receiver for controlling RGBW LED pixels using an ESP32-ETH01 V1.4 board.

## Features

- **Ethernet Connectivity** - Reliable, low-latency via ESP32-ETH01's built-in Ethernet
- **E1.31/sACN Protocol** - ESTA E1.31 standard compliant
- **Dual RGBW Outputs** - Up to 170 pixels per output (340 total)
- **Web Configuration** - Easy setup via browser
- **Smart LED Updates** - Only updates when data changes (power efficient)
- **mDNS Support** - Access via hostname.local
- **Serial Debug** - Built-in test commands

## Hardware

### ESP32-ETH01 V1.4
- ESP32-WROOM-32E with LAN8720A Ethernet PHY
- GPIO2: LED Output 1
- GPIO4: LED Output 2

### Wiring
```
ESP32-ETH01          RGBW LED Strip
GPIO2        ------> Output 1 Data In
GPIO4        ------> Output 2 Data In
GND          ------> GND
             ------> 5V (External Power)
```

## Quick Start

### 1. Build & Upload
```bash
pio run --target upload
```

### 2. Monitor Serial
```bash
pio device monitor
```

### 3. Configure
- Connect Ethernet cable
- Find IP from serial output (or use hostname.local)
- Open web browser to device IP

## Device Discovery (UDP)

On networks where `mDNS`/broadcast doesn’t work across VLANs, this firmware supports a simple UDP discovery protocol.
It lets you query devices directly and returns each device’s current IP address (DHCP or static).

### Protocol
- Firmware listens for discovery on UDP port `5569`
- Client request (ASCII): `E131DISC1|reqId=<hex>`
- Device response (ASCII): `E131DISC1|reqId=<hex>|mac=<...>|ip=<a.b.c.d>|hostname=<name>|dhcp=<0|1>`

This uses unicast UDP requests, so it works when the network allows routed IP connectivity (even if broadcast/multicast is blocked).

### PowerShell tool

Use `tools\discover-e131.ps1`

Scan a known range/CIDR:
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "tools\discover-e131.ps1" `
  -Targets @("192.168.1.50-192.168.1.200")
```

Useful options:
- `-ListenMs`: how long to wait for replies
- `-MaxHosts`: clamps how many targets get generated from CIDRs/ranges
- `-DryRun`: prints expanded targets without sending packets

The output includes `mac`, `ip`, `hostname`, `dhcp`, and `receivedFrom`.

## Web Interface

Access at `http://<device-ip>` or `http://<hostname>.local`

### Settings
| Setting | Description | Range |
|---------|-------------|-------|
| Hostname | mDNS name | letters, numbers, hyphens |
| DHCP | Auto IP assignment | on/off |
| Universe | E1.31 universe | 1-63999 |
| Output 1 Pixels | Pixels on GPIO2 | 0-170 |
| Output 2 Pixels | Pixels on GPIO4 | 0-170 |
| Brightness | Global brightness | 1-255 |
| Color Order | LED color mapping | RGB, GRB, etc. |

### Color Order Guide
| Setting | Use For |
|---------|---------|
| **GRB** | WS2812B (most common) |
| **RGB** | Generic RGB strips |
| **BGR** | Some specialty strips |

## Serial Commands

Connect at 115200 baud:

| Command | Description |
|---------|-------------|
| `status` | Show device info & statistics |
| `debug` | Toggle debug mode |
| `ledtest` | Run LED hardware test |
| `help` | Show all commands |

## E1.31 Channel Mapping

4 channels per RGBW pixel:
```
Pixel 1: Ch 1=R, 2=G, 3=B, 4=W
Pixel 2: Ch 5=R, 6=G, 7=B, 8=W
...
```

Pixels are distributed sequentially:
- First N pixels → Output 1 (GPIO2)
- Next M pixels → Output 2 (GPIO4)

## Compatible Controllers

- **Software:** QLC+, xLights, Vixen, Jinx!
- **Hardware:** Falcon, SanDevices, WLED
- **Professional:** ETC, MA Lighting, Chamsys

## Troubleshooting

### No Ethernet Connection
1. Check cable and power (5V, 1A minimum)
2. Try different Ethernet cable
3. Verify DHCP is enabled on router

### No E1.31 Data
1. Verify universe number matches
2. Check controller is sending to correct IP
3. Check firewall settings

### Wrong Colors
1. Try different color order (GRB is most common)
2. Use "Test Pixels" button in web interface

### Can't Access Web Interface
1. Check IP from serial monitor (`status` command)
2. Try enabling DHCP

## Specs

- **Max Refresh:** ~60 Hz
- **Latency:** < 5ms
- **RAM Usage:** ~14%
- **Flash Usage:** ~69%

## Project Structure

```
├── include/
│   ├── config.h           # Hardware constants
│   ├── config_manager.h   # EEPROM operations
│   ├── e131_handler.h     # E1.31 protocol
│   ├── led_control.h      # NeoPixelBus control
│   ├── network.h          # Ethernet/mDNS
│   ├── serial_commands.h  # Debug commands
│   └── webserver.h        # Web interface
├── src/
│   ├── main.cpp
│   ├── config_manager.cpp
│   ├── e131_handler.cpp
│   ├── led_control.cpp
│   ├── network.cpp
│   ├── serial_commands.cpp
│   └── webserver.cpp
└── platformio.ini
```

## License

Open source - see LICENSE file.
