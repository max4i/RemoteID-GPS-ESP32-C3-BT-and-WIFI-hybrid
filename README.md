DroneID_MX V2.00 - Complete Remote ID Transmitter System
📋 Table of Contents
Overview

EU Regulatory Compliance

Key Features

Hardware Requirements

Wiring Diagram

Installation & Setup

Admin Panel Configuration

Flight Mode Operation

Log File Format

Serial Debug Output

Advanced Features

Security & Privacy

Technical Specifications

Applications

Limitations & Considerations

Troubleshooting

License & Disclaimer

Repository Structure

Quick Start Summary

Overview
DroneID_MX V2.00 is a standalone, fully autonomous Remote ID transmitter module compliant with ASTM F3411 standard, designed for amateur UAV constructions and professional applications. The system combines two independent data transmission channels: BLE (Bluetooth Low Energy) and WiFi Beacon, significantly increasing range and reliability of position broadcasting.

🎯 Key Innovations
Innovation	Description
Dual-Channel	Simultaneous BLE + WiFi Beacon broadcasting
Custom Implementation	No third-party Remote ID libraries - fully built from scratch
Auto-Logging	Automatic flight route logging to CSV files
GPS Sync	RTC time synchronization with GPS
Web Admin	Full configuration via built-in web interface
EU Regulatory Compliance
Since January 2024, the European Union has mandated Remote ID requirements for unmanned aircraft systems. Under EU Delegated Regulation (EU) 2019/945 and Implementing Regulation (EU) 2019/947, all drones exceeding 250g or equipped with a camera (regardless of weight) must broadcast identification information during flight.

📜 Applicable Standards
Standard	Description
ASTM F3411	Standard Specification for Remote ID
EU 2019/945	Drone design and manufacturing requirements
EU 2019/947	Drone operational rules and Remote ID
OpenDroneID	Message structure specification
DroneID_MX is built upon the ASTM F3411 standard, recognized by EASA (European Union Aviation Safety Agency) as the technical specification for European Remote ID systems. Data encoding follows the OpenDroneID specification, defining message structures for:

✅ Basic Identification

✅ Location Data

✅ Operator Identification

✅ System Information

✅ Authentication Data

✅ Self Identification

Key Features
✅ Dual-Channel Transmission
Channel	Description
BLE	Primary channel compliant with ASTM F3411. Broadcasts all required message types: Basic ID, Location, Self ID, Operator ID, System, and Auth. Compatible with standard Remote ID mobile applications (e.g., Drone Scanner, OpenDroneID).
WiFi Beacon	Secondary channel broadcasting the same position and identification data in CSV text format. Enables reception by devices without BLE Remote ID support, significantly increasing compatibility and range.
✅ Built-in GPS Module
Chipset: HT1818Z3G5L / AT6558R

Baud Rate: 115200 bps

Provides precise latitude, longitude, altitude, speed, and heading data

Automatic RTC synchronization with GPS time

✅ Automatic Flight Logging
The system automatically records every flight to CSV files stored on the internal LittleFS flash memory:

Field	Description
Timestamp	Time in milliseconds (synchronized with GPS)
Latitude	GPS latitude in decimal degrees
Longitude	GPS longitude in decimal degrees
Altitude	Height above sea level (meters)
Speed	Ground speed (km/h)
Heading	Course over ground (degrees)
Satellites	Number of GPS satellites in use
Valid	1 = valid GPS fix, 0 = invalid
Filename format: YYYYMMDD_HHMMSS_flight.csv

✅ Web-Based Administration
After startup, the module creates its own WiFi access point:

Parameter	Value
SSID	DroneID_MX
Default Password	12345678
Admin IP	192.168.4.1
Default Admin Password	1234567890
✅ Full Custom Implementation
No third-party Remote ID libraries used. All ASTM F3411 frames are constructed from scratch, providing:

🔧 Complete control over message format

⚡ Optimized performance

📖 Full transparency and easy modification

🔗 Independence from external dependencies

Hardware Requirements
📦 Components
Component	Specification	Quantity
Microcontroller	ESP32-C3 Super Mini (RISC-V)	1
GPS Module	HT1818Z3G5L / AT6558R	1
Power Supply	5V USB or external (2A recommended)	1
Connecting Wires	Female-to-female jumper wires	4
📌 Pin Connections
GPIO Pin	Connection	Description
GPIO 4	GPS RX	Receives data from GPS
GPIO 3	GPS TX	Sends data to GPS
GPIO 8	LED (optional)	Status indicator
5V	GPS VCC	Power supply
GND	GPS GND	Ground connection
Wiring Diagram
text
ESP32-C3 Super Mini          GPS Module (HT1818Z3G5L)
┌─────────────────┐          ┌─────────────────────────┐
│                 │          │                         │
│   GPIO 4 (RX)   ├──────────┤   TX (Pin 2)           │
│                 │          │                         │
│   GPIO 3 (TX)   ├──────────┤   RX (Pin 3)           │
│                 │          │                         │
│   5V            ├──────────┤   VCC (Pin 1)          │
│                 │          │                         │
│   GND           ├──────────┤   GND (Pin 4)          │
│                 │          │                         │
│   GPIO 8 (LED)  ├───────┬──┤   (Optional)           │
│                 │       │  │                         │
└─────────────────┘       │  └─────────────────────────┘
                          │
                          └─> LED (optional status indicator)
⚠️ Important Notes
GPS Antenna: Place the GPS module with a clear view of the sky. Ceramic patch antennas provide better reception.

Power Supply: Use a stable 5V supply (USB power bank recommended for field use).

LED Connection: Optional - GPIO 8 has built-in LED on ESP32-C3 Super Mini.

First Fix: GPS may take 30-60 seconds to get first fix (cold start).

Installation & Setup
1️⃣ Flashing the Firmware
Using Arduino IDE
bash
1. Install ESP32 board package (version 2.0.6+ recommended)
2. Select: ESP32C3 Dev Module
3. Select the correct COM port
4. Upload the sketch
Using esptool.py
bash
esptool.py --chip esp32c3 --port /dev/ttyUSB0 write_flash 0x0 firmware.bin
2️⃣ First Boot
After flashing, the module starts in Configuration Mode:

text
🔴 LED flashing slowly (1 Hz) → Configuration mode active
✅ WiFi AP: DroneID_MX
🔑 Default password: 12345678
3️⃣ Web Interface Access
Connect to WiFi: DroneID_MX (password: 12345678)

Open browser: http://192.168.4.1

Enter admin password: 1234567890

Configure your settings

Admin Panel Configuration
🧑‍✈️ Identification Settings
Field	Description	Example
Rank	Pilot's military/civilian rank	CPT, MAJ, COL, Mr, Ms
Pilot Name	Pilot's full name	John Doe
Operator ID	Operator registration number	OPS-12345
Serial Number	Drone serial number	SN-001
UAS Type	Aircraft type	Multi-rotor, Aeroplane
Self ID	Drone name/callsign	My RID Drone
📡 Transmission Settings
Setting	Options	Description
BLE TX Power	-9 to +9 dBm (5 levels)	Bluetooth transmission power
WiFi TX Power	2 to 20 dBm (5 levels)	WiFi transmission power
WiFi Beacon	ON / OFF	Enable/disable secondary beacon
🔐 Security Settings
Setting	Description
Admin Password	Change web interface password
WiFi AP Password	Change WiFi access password
📥 Log Management
Action	Description
Browse	View all recorded flight logs
Download	Save individual CSV files
Delete	❌ NOT AVAILABLE (prevents accidental data loss)
Flight Mode Operation
After configuration, the module transitions to Flight Mode:

text
📡 BLE Remote ID broadcasts start immediately
📶 WiFi Beacon (if enabled) broadcasts every 2 seconds
🛰️ GPS data logging begins after first valid fix (≥4 satellites)
💡 LED flashes every 5 seconds to indicate operation
⏱️ Automatic Timeout
If no client connects to the configuration AP within 60 seconds, the module automatically switches to Flight Mode, preventing indefinite configuration mode.

📊 State Transitions
text
┌─────────────────┐
│   POWER ON      │
└────────┬────────┘
         ▼
┌─────────────────┐
│ CONFIG MODE     │◄──┐
│  60s timeout    │   │
└────────┬────────┘   │
         │            │
         │ No client  │ Reset timer when
         │ after 60s  │ client connects
         ▼            │
┌─────────────────┐   │
│  FLIGHT MODE    │───┘
│  BLE + WiFi     │ (Reset to config)
│  Broadcasting   │ (press reset button)
└─────────────────┘
Log File Format
📄 CSV Structure
csv
Timestamp,Latitude,Longitude,Altitude,Speed,Heading,Satellites,Valid
123456,52.123456,21.123456,120.5,45.2,180.0,8,1
123457,52.123457,21.123457,121.0,44.8,179.5,8,1
123458,52.123458,21.123458,120.8,45.0,180.0,8,1
📋 File Header Example
text
# ==========================================
# DroneID_MX V2.00 Flight Log
# ==========================================
# Start Time: 2025-06-29 14:23:15
# Pilot Rank: CPT
# Pilot Name: John Doe
# Operator ID: OPS-12345
# Serial Number: SN-001
# Drone Name: My RID Drone
# UAS Type: Multi-rotor
# BLE TX Power: +9 dBm (max)
# WiFi TX Power: 20 dBm / 100mW (max)
# WiFi Beacon: ON
# Session ID: 3F2A1B4C
# ==========================================
# Data Format: Timestamp(ms),Latitude,Longitude,Altitude(m),Speed(km/h),Heading(deg),Satellites,Valid
# ==========================================

Timestamp,Latitude,Longitude,Altitude,Speed,Heading,Satellites,Valid
123456,52.123456,21.123456,120.5,45.2,180.0,8,1
📊 Field Descriptions
Field	Type	Description
Timestamp	Unsigned long	Time in milliseconds (synced with GPS)
Latitude	Double	Decimal degrees (WGS84)
Longitude	Double	Decimal degrees (WGS84)
Altitude	Float	Meters above sea level
Speed	Float	Kilometers per hour
Heading	Float	Degrees (0=North, 90=East)
Satellites	Integer	Number of GPS satellites used
Valid	Boolean	1=Valid fix, 0=No fix
Serial Debug Output
When connected via USB (115200 baud), the module outputs JSON-formatted data every second:

📤 Sample Output
json
{
  "time": 123456,
  "lat": 52.123456,
  "lng": 21.123456,
  "alt": 120.5,
  "speed": 45.2,
  "heading": 180.0,
  "satellites": 8,
  "valid": true,
  "mode": "FLIGHT",
  "blePower": "+9 dBm (max)",
  "wifiPower": "20 dBm / 100mW (max)",
  "wifiBeacon": true
}
🔍 Field Reference
Field	Description
time	Milliseconds since boot
lat/lng	GPS coordinates
alt	Altitude (meters)
speed	Ground speed (km/h)
heading	Course over ground (degrees)
satellites	Number of satellites
valid	GPS fix status
mode	FLIGHT or CONFIG
blePower	Current BLE TX power
wifiPower	Current WiFi TX power
wifiBeacon	WiFi Beacon ON/OFF
Advanced Features
🕐 RTC Synchronization
The system automatically synchronizes its internal Real-Time Clock (RTC) with GPS time:

cpp
// Synchronization schedule
- Initial sync: Upon first valid GPS fix (≥4 satellites)
- Periodic sync: Every 60 seconds during flight
- Fallback: If GPS time invalid, uses last known time
⚡ Power Optimization
Feature	Implementation
WiFi OFF	Disabled in Flight Mode (except Beacon)
BLE Power	Adjustable from -9 to +9 dBm
LED	Minimal - flashes every 5 seconds
Sleep	Light sleep between transmissions
💾 Data Integrity
Feature	Description
Buffer	10-entry ring buffer prevents data loss
Write Interval	Every 10 seconds to flash memory
Error Recovery	Automatic log rotation on low disk space
Validation	Checks GPS validity before logging
Security & Privacy
🔒 Security Features
Feature	Description
Password Protection	Admin access requires password
Local Storage	Data stored only on device flash
No External Servers	Zero data transmission to internet
No Tracking	No GPS tracking functionality
No Deletion	Logs cannot be deleted via web interface
📊 Data Flow Diagram
text
┌──────────────┐     ┌──────────────┐     ┌──────────────┐
│   GPS Data   │────▶│   ESP32-C3   │────▶│   Log File   │
│  (Location)  │     │  Processing  │     │   (CSV)      │
└──────────────┘     └──────┬───────┘     └──────────────┘
                            │
                            ▼
                    ┌──────────────┐
                    │  Broadcast   │
                    │  BLE + WiFi  │
                    └──────────────┘
Technical Specifications
📊 Hardware Specifications
Parameter	Value
Processor	ESP32-C3 Super Mini (RISC-V)
Clock Speed	160 MHz
Flash Memory	4 MB
RAM	400 KB SRAM
GPS Module	HT1818Z3G5L / AT6558R
GPS Frequency	115200 bps
BLE Standard	Bluetooth 5.0
BLE Power Range	-9 dBm to +9 dBm
WiFi Standard	802.11 b/g/n
WiFi Power Range	2 dBm to 20 dBm (100mW)
📡 Transmission Specifications
Parameter	Value
BLE Interval	1000 ms (1 second)
WiFi Beacon Interval	2000 ms (2 seconds)
BLE Message Types	Basic ID, Location, Self ID, Operator ID, System, Auth
WiFi Format	CSV text
Range (BLE)	Up to 100m (depends on power)
Range (WiFi)	Up to 200m (depends on power)
💾 Storage Specifications
Parameter	Value
File System	LittleFS
Log Format	CSV
Log Rotation	Automatic on low space
Max Logs	~10-20 flights (depends on duration)
Buffer Size	10 entries
🔋 Power Specifications
Parameter	Value
Voltage	5V DC
Current (Config)	~80-100 mA
Current (Flight)	~100-150 mA
Power Source	USB or external 5V
Applications
🛩️ Use Cases
Application	Description
Amateur UAV	Remote ID compliance for DIY drones
Professional Operations	Commercial drone operations
Research & Development	Testing and experimentation
Training	Situational awareness exercises
Military	WOT (Polish Territorial Defense)
Education	Remote ID technology learning
📋 Compliance Checklist
ASTM F3411 compliant

EU 2019/945 compliant

EU 2019/947 compliant

OpenDroneID compatible

EASA recognized standard

No external dependencies

Limitations & Considerations
⚠️ Known Limitations
Issue	Description	Workaround
GPS Fix Time	Cold start: 30-60 seconds	Ensure clear sky view
Storage	Limited flash storage	Regular log downloads
No Deletion	Cannot delete logs via web	Format LittleFS (advanced)
No OTA	No over-the-air updates	USB reflash required
WiFi Beacon	Not part of ASTM standard	Optional, disable if needed
Range	Limited by BLE/WiFi power	Use max power settings
🚧 Future Enhancements
Feature	Status	Priority
OTA Firmware Updates	Planned	High
SD Card Support	Planned	Medium
MQTT/LoRa Support	Research	Medium
Live Map Display	Planned	Low
Battery Monitoring	Planned	Low
Multiple UAS Types	Implemented	Complete
Troubleshooting
🛰️ GPS Issues
Symptom	Cause	Solution
"Searching..."	No GPS fix	Move to open sky, wait 30-60s
Satellites: 0	No signal	Check connections, antenna
Invalid position	<4 satellites	Wait for more satellites
No GPS data	Wrong baud rate	Set GPS_BAUD to 115200
Old timestamp	No RTC sync	Wait for GPS fix
📶 WiFi Issues
Symptom	Cause	Solution
WiFi AP not visible	Flight Mode active	Press reset button
Wrong password	Incorrect entry	Default: 12345678
Cannot access IP	Wrong IP	Try: 192.168.4.1
Page not loading	Device in flight mode	Restart device
Connection drops	Interference	Move closer to device
📥 Log Download Issues
Symptom	Cause	Solution
"Invalid password"	Wrong admin password	Default: 1234567890
No logs listed	No flights recorded	Fly the drone first
File not found	Wrong filename	Refresh log list
Download fails	File corrupted	Reboot and retry
Empty log file	No GPS data	Check GPS fix
⚡ Power Issues
Symptom	Cause	Solution
Device won't boot	Low power	Use 5V 2A adapter
Random resets	Voltage drops	Use quality USB cable
GPS not working	Insufficient power	Check power supply
LED not blinking	No power	Check connections
License & Disclaimer
📄 License
DroneID_MX is provided as open-source hardware/software under the MIT License for educational and research purposes.

text
MIT License

Copyright (c) 2025 DroneID_MX

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
⚠️ Disclaimer
IMPORTANT: Users are responsible for ensuring compliance with all applicable aviation regulations in their jurisdiction. This device is NOT CERTIFIED by EASA or any aviation authority. It is the user's responsibility to verify that the system meets all legal requirements for their specific use case
