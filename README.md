# ESP32-CAM Smart Doorbell with Telegram & Remote Door Lock

An IoT smart doorbell prototype built around the **AI Thinker ESP32-CAM (OV2640)**. A physical push button sends a Telegram visitor alert. The user can request a camera image and remotely lock or unlock a 12 V solenoid door lock using Telegram commands.

**Author:** Nitish Yadav  
**Academic context:** B.Tech Computer Science and Engineering, PDEU  
**Project guide:** Dr. Amit Singh

> **Tested functions:** Wi-Fi connection, Telegram `/start`, visitor notification, `/photo` image delivery, `/unlock`, `/lock`, relay operation and physical solenoid operation.

---

## Project Documentation

- [Independent GitHub Project Report (PDF)](docs/github-project-report.pdf)
- [Editable Report (DOCX)](docs/github-project-report.docx)

## Contents

- [Project Overview](#project-overview)
- [Features](#features)
- [Project Demonstration](#project-demonstration)
- [System Workflow](#system-workflow)
- [Hardware Components](#hardware-components)
- [Pin Configuration](#pin-configuration)
- [Point-to-Point Wiring](#point-to-point-wiring)
- [Create and Configure the Telegram Bot](#create-and-configure-the-telegram-bot)
- [Wi-Fi / Hotspot Configuration](#wi-fi--hotspot-configuration)
- [Software Setup](#software-setup)
- [Upload and Test](#upload-and-test)
- [Security and Electrical Safety](#security-and-electrical-safety)
- [Repository Structure](#repository-structure)
- [Known Limitations](#known-limitations)
- [Future Improvements](#future-improvements)
- [License](#license)

## Project Overview

A conventional doorbell only provides a local alert. This prototype lets a homeowner receive a visitor notification remotely, request a still image from the camera, and operate an electronic door lock through Telegram.

The AI Thinker ESP32-CAM monitors a push button on **GPIO 13**. A stable button press sends the text message `Someone is at the door!`. The camera image is **not automatically sent on every button press**; the user requests it manually with `/photo`.

For remote access, **GPIO 14** controls a BC547 NPN transistor stage. The transistor drives the input of a 5 V relay module. The relay contacts switch the 12 V solenoid supply.

## Features

- Physical doorbell button with software debounce.
- One Telegram notification per stable button press.
- On-demand visitor image capture with `/photo`.
- Remote unlocking with `/unlock`.
- Remote locking with `/lock`.
- Camera, Wi-Fi and Telegram integration on one ESP32-CAM.
- BC547 transistor driver between GPIO14 and the relay input.
- LM2596 buck converter provides regulated 5 V for the ESP32-CAM and relay module.

## Project Demonstration

### Complete working prototype

![Working ESP32-CAM smart doorbell prototype](images/project-overview.jpg)

Additional setup view:

![Project hardware setup](images/project-setup-detail.jpg)

### Telegram interaction

![Telegram bot demonstration](images/telegram-demo.jpg)

The Telegram screenshot shows the visitor alert, `/start` command menu, `/photo` image response, and successful `/unlock` and `/lock` responses.

### Wiring diagram

![ESP32-CAM smart doorbell wiring diagram](images/wiring-diagram.png)

## System Workflow

```text
Visitor presses the physical button
                 |
                 v
       ESP32-CAM reads GPIO13
                 |
                 v
      Telegram visitor notification
                 |
        User chooses an action
          /       |       \
         v        v        v
      /photo   /unlock   /lock
         |        |        |
         v        v        v
   Capture image GPIO14 HIGH GPIO14 LOW
   and send it       |        |
                     v        v
                  BC547     BC547
                    ON       OFF
                     |        |
                     v        v
                  Relay ON  Relay OFF
                     |        |
                     v        v
                 Solenoid   Solenoid
                 unlocks     locks
```

## Hardware Components

| Component | Purpose |
|---|---|
| AI Thinker ESP32-CAM with OV2640 | Main controller, Wi-Fi and camera |
| Momentary push button | Doorbell input |
| 12 V DC SMPS / adapter | Shared input supply for LM2596 and solenoid branch |
| LM2596 buck converter | Regulated 12 V-to-5 V conversion |
| BC547 NPN transistor | Relay input driver |
| 1 kΩ resistor | Limits BC547 base current |
| 10 kΩ resistor | Base-to-emitter pull-down |
| 5 V single-channel relay module | Switches 12 V to the solenoid |
| 12 V solenoid door lock | Physical lock mechanism |
| Suitable flyback diode, if not built in | Suppresses inductive voltage spike |

## Pin Configuration

| ESP32-CAM pin | Connection |
|---|---|
| 5V | LM2596 OUT+ (regulated 5 V) |
| GND | LM2596 OUT− / common low-voltage ground |
| GPIO 13 | Push button; other button terminal to GND |
| GPIO 14 | Through 1 kΩ resistor to BC547 base |

The button is configured as `INPUT_PULLUP`: released = HIGH, pressed = LOW. The firmware uses a 50 ms debounce interval.

## Point-to-Point Wiring

The following list is the wiring reference. Treat each row as an individual wire connection. Where a supply terminal feeds more than one destination, make a separate branch wire to each destination.

### 1. 12 V adapter / SMPS

| Adapter terminal | Individual wire goes to |
|---|---|
| +12 V | LM2596 IN+ |
| +12 V | Relay COM |
| Negative (−) | LM2596 IN− |
| Negative (−) | Solenoid negative (−) |

**Important:** Relay COM connects to the adapter's **+12 V**, not to LM2596 OUT+ (5 V).

### 2. LM2596 buck converter

| LM2596 terminal | Individual wire goes to |
|---|---|
| IN+ | Adapter +12 V |
| IN− | Adapter negative (−) |
| OUT+ (set to 5.0 V) | ESP32-CAM 5V |
| OUT+ (set to 5.0 V) | Relay VCC |
| OUT− | ESP32-CAM GND |
| OUT− | Relay GND |
| OUT− | BC547 emitter / common GND |

The LM2596 is non-isolated: input negative and output negative are electrically common. Measure and set OUT+ to **5.0 V before connecting the ESP32-CAM**.

### 3. ESP32-CAM

| ESP32-CAM pin | Individual wire goes to |
|---|---|
| 5V | LM2596 OUT+ (5 V) |
| GND | LM2596 OUT− |
| GPIO 13 | One terminal of the push button |
| GPIO 14 | One end of the 1 kΩ resistor |

### 4. Push button

| Button terminal | Individual wire goes to |
|---|---|
| Terminal 1 | ESP32-CAM GPIO 13 |
| Terminal 2 | Common GND / LM2596 OUT− |

### 5. BC547 transistor

| BC547 lead | Individual wire goes to |
|---|---|
| Base (B) | Output side of 1 kΩ resistor |
| Base (B) | One end of 10 kΩ pull-down resistor |
| Collector (C) | Relay module IN |
| Emitter (E) | Common GND / LM2596 OUT− |

**Check the datasheet for the exact BC547 part before wiring.** Identify B, C and E from the manufacturer's pinout; do not assume the lead order from a generic drawing.

### 6. Resistors

| Resistor | First end | Second end |
|---|---|---|
| 1 kΩ | ESP32-CAM GPIO 14 | BC547 Base (B) |
| 10 kΩ | BC547 Base (B) | BC547 Emitter (E) / common GND |

The 10 kΩ resistor is connected from the same base node to the emitter/GND. It is a pull-down resistor.

### 7. 5 V relay module

**Control terminals**

| Relay pin | Individual wire goes to |
|---|---|
| VCC | LM2596 OUT+ (5 V) |
| GND | LM2596 OUT− (common GND) |
| IN | BC547 Collector (C) |

**Load terminals**

| Relay contact | Individual wire goes to |
|---|---|
| COM | Adapter +12 V |
| NO | Solenoid positive (+) |
| NC | Not connected |

### 8. 12 V solenoid lock

| Solenoid terminal | Individual wire goes to |
|---|---|
| Positive (+) | Relay NO |
| Negative (−) | Adapter negative (−) |

When the relay is energized, COM connects to NO and the solenoid receives 12 V.

## Relay Driver Logic

This project uses an NPN transistor to pull the relay input LOW:

| ESP32 GPIO14 | BC547 | Relay input | Relay contact state | Intended action |
|---|---|---|---|---|
| HIGH | ON | LOW | COM connected to NO | Unlock |
| LOW | OFF | Not pulled LOW by transistor | COM disconnected from NO | Lock |

**Relay modules differ.** This wiring assumes the actual relay module activates when IN is pulled LOW. Confirm the trigger behaviour with the relay module before connecting the solenoid.

## Create and Configure the Telegram Bot

### Step 1 — Create a bot with BotFather

1. Open Telegram and search for **@BotFather** (the official Telegram bot-management account).
2. Open the verified BotFather chat and send `/start`.
3. Send `/newbot`.
4. Enter a display name, for example `ESP32 CAM Smart Door Lock`.
5. Choose a unique username. Telegram bot usernames must end in `bot`, for example `YourDoorLockBot`.
6. BotFather returns a **bot token**. Copy it and keep it private.

If you already created the project bot, you do not need to create another one. Use its current token. If a token has been exposed publicly, revoke it and generate a replacement through BotFather.

### Step 2 — Find your Telegram user/chat ID

1. In Telegram, search for a trusted ID helper such as **@userinfobot** and request your numeric user ID, or retrieve the `chat.id` from a private bot update using a secure method.
2. Start a private conversation with your ESP32-CAM bot and send `/start`.
3. Put your own numeric private chat ID in the local `secrets.h` file.
4. The sketch compares incoming chat IDs against this configured value and rejects other senders.

Do not publish your bot token, private chat ID, or screenshots that expose them.

### Step 3 — Configure the project secrets

Copy `examples/secrets.example.h` to `src/secrets.h`. Edit the copied file on your computer:

```cpp
#pragma once

#define WIFI_SSID "RCB"
#define WIFI_PASSWORD "YOUR_HOTSPOT_PASSWORD"

#define TELEGRAM_BOT_TOKEN "YOUR_NEW_BOT_TOKEN"
#define TELEGRAM_CHAT_ID "YOUR_NUMERIC_CHAT_ID"
```

The example file intentionally contains placeholders. The real `src/secrets.h` is ignored by Git and must remain private.

## Wi-Fi / Hotspot Configuration

The working sketch uses the Wi-Fi network name (SSID) **`RCB`**. To preserve the same setup:

1. Enable the phone hotspot or Wi-Fi access point.
2. Set its network name to exactly `RCB` (capital letters matter).
3. Enter the current hotspot password in `src/secrets.h`.
4. Use a **2.4 GHz** hotspot/network for ESP32-CAM compatibility.
5. Keep the ESP32-CAM within reliable Wi-Fi range.

The hotspot password is deliberately not included in this public repository. If you use a different network, change `WIFI_SSID` in your private `secrets.h`.

## Software Setup

### Required software

- Arduino IDE.
- ESP32 board support package for Arduino IDE.
- `UniversalTelegramBot` library.
- `ArduinoJson` library.
- ESP32 camera driver supplied with the ESP32 Arduino platform.
- A USB-to-serial ESP32-CAM programmer or compatible upload adapter.

The sketch includes:

```cpp
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include "secrets.h"
```

Install the libraries through Arduino IDE Library Manager where applicable. The ESP32 camera driver is provided through the ESP32 board package.

## Upload and Test

1. Install Arduino IDE and the ESP32 board package.
2. Install `UniversalTelegramBot` and `ArduinoJson`.
3. Copy `examples/secrets.example.h` to `src/secrets.h` and enter your own credentials.
4. Open `src/Smart_Doorbell_Telegram.ino`.
5. Select the **AI Thinker ESP32-CAM** board and the correct serial port/upload settings.
6. Connect the ESP32-CAM programmer and upload the sketch. Follow the programmer's boot-mode instructions.
7. Open Serial Monitor at **115200 baud**.
8. Confirm Wi-Fi connects and the camera initializes.
9. Open your Telegram bot and send `/start`.
10. Test `/photo`, `/unlock` and `/lock`.
11. Press the physical button and confirm the visitor notification arrives.
12. Test the relay and solenoid only after verifying the supply voltage, relay trigger logic and wiring.

## Telegram Commands

| Command / event | Behaviour |
|---|---|
| `/start` | Sends the welcome message and command list |
| Physical button press | Sends `Someone is at the door!` |
| `/photo` | Captures an image and sends it to Telegram |
| `/unlock` | Activates relay and unlocks the solenoid |
| `/lock` | Deactivates relay and locks the solenoid |

The camera flash LED on GPIO 4 is briefly enabled during a `/photo` request.

## Security and Electrical Safety

- **Credential exposure:** The original uploaded sketch contained a Wi-Fi password, Telegram bot token and chat ID. They have been removed from the published sketch and moved to a private, ignored `src/secrets.h`. Because the original token was shared in the source supplied for this project, revoke/regenerate it in BotFather before using the public repository.
- **TLS certificate validation:** The current working sketch calls `clientTCP.setInsecure()`, which disables server-certificate verification. This may be convenient for a prototype but is not recommended for a production security system. Use proper certificate validation for a hardened deployment.
- Set LM2596 OUT+ to exactly **5.0 V** with a multimeter before connecting the ESP32-CAM or relay.
- Never connect 12 V directly to the ESP32-CAM 5V pin or relay VCC.
- Confirm the 12 V adapter's current rating against the solenoid's rated current and the ESP32-CAM/relay load. Do not assume a rating is sufficient without checking the component labels/datasheets.
- Keep LM2596 OUT−, ESP32-CAM GND, relay GND and BC547 emitter on the common low-voltage ground.
- Relay COM goes to adapter +12 V. It must **not** be connected to LM2596 OUT+ (5 V).
- Verify the BC547 Base, Collector and Emitter pinout from the exact manufacturer's datasheet.
- Confirm the relay is active-LOW with the BC547 driver before attaching the solenoid.
- Add a suitably rated flyback diode across the DC solenoid if it does not have built-in suppression: cathode/striped end to positive, anode to negative. Follow the lock manufacturer's specifications.
- Avoid powering the ESP32-CAM from USB and the buck converter simultaneously unless the power paths are designed to prevent back-feeding.
- This is an academic prototype, not a certified security product. Do not use it as the sole protection for a real building without additional fail-safe design and professional electrical review.

## Repository Structure

```text
smart-doorbell-esp32-cam/
├── README.md
├── LICENSE
├── .gitignore
├── src/
│   └── Smart_Doorbell_Telegram.ino
├── docs/
│   ├── images/
│   │   ├── project-overview.jpg
│   │   ├── project-setup-detail.jpg
│   │   ├── telegram-demo.jpg
│   │   └── wiring-diagram.png
│   ├── github-project-report.pdf
│   └── github-project-report.docx
└── examples/
    └── secrets.example.h
```

## Known Limitations

- Telegram commands and notifications require internet access through Wi-Fi.
- The current sketch authorizes one configured Telegram chat ID.
- `/photo` is user-triggered; the button event sends a text alert only.
- No SD card or local image archive is used.
- The current prototype has no door-position sensor to independently confirm the physical door state.
- The sketch uses `setInsecure()` for HTTPS; certificate verification should be added before production use.
- A brief relay transient was observed during early power-up testing; the startup behaviour should be reviewed before any real-world deployment.

## Future Improvements

- Door-position sensor to confirm open/closed state.
- Safer relay startup hardware and firmware.
- TLS certificate validation.
- Multiple authorized users and access logging.
- Weather-resistant enclosure and power backup.
- Live video or motion-based visitor detection.
- Optional local/cloud image storage.

## License

This project is released under the **MIT License**. See [LICENSE](LICENSE).

## Author

**Nitish Yadav**  
B.Tech Computer Science and Engineering, Pandit Deendayal Energy University

- GitHub: [NitishYadavv](https://github.com/NitishYadavv)
- LinkedIn: [Nitish Yadav](https://www.linkedin.com/in/nitish-yadavvv/)

---

If you build on this project, please verify the wiring and component ratings for your own hardware revision before applying power.
