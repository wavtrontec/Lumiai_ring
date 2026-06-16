# 🌀 LUMI — AI Focus Ring

> An emotionally intelligent LED ring powered by ESP32-S3 and Google Gemini AI. Tell it how you feel — it listens, picks a color, and glows accordingly.

<img width="330" height="290" alt="circuitdiagram" src="https://github.com/user-attachments/assets/838151b2-5c09-45b9-9745-bbbcf5a6aff3" />

---

## What is LUMI?

LUMI is a 16-LED NeoPixel ring that reacts to your mood and tasks using Google's Gemini AI. Instead of hardcoded colors and timers, you type anything in plain language — *"I'm stressed"*, *"deadline in 2 hours"*, *"I'm sick"* — and LUMI's AI brain decides the color, animation style, and session duration on its own.

No buttons. No apps. Just talk to it.

**Built with:**
- ESP32-S3-DevKitC-1
- WS2812B NeoPixel Ring (16 LEDs)
- Google Gemini 2.5 Flash API
- Arduino IDE

---

## Table of Contents

- [Hardware Required](#hardware-required)
- [Wiring](#wiring)
- [Step 1 — Setting up Arduino IDE for ESP32-S3](#step-1--setting-up-arduino-ide-for-esp32-s3)
- [Step 2 — Installing Libraries](#step-2--installing-libraries)
- [Step 3 — Getting your Gemini API Key](#step-3--getting-your-gemini-api-key)
- [Step 4 — Configuring the Code](#step-4--configuring-the-code)
- [Step 5 — Board Settings in Arduino IDE](#step-5--board-settings-in-arduino-ide)
- [Step 6 — Uploading and Using LUMI](#step-6--uploading-and-using-lumi)
- [Commands and Moods](#commands-and-moods)
- [How the AI Logic Works](#how-the-ai-logic-works)
- [Animations](#animations)
- [Troubleshooting](#troubleshooting)
- [Credits](#credits)

---

## Hardware Required

| Component | Details |
|---|---|
| ESP32-S3-DevKitC-1 | Any variant (N8R2, N16R8, etc.) |
| WS2812B NeoPixel Ring | 16 LEDs |
| USB-C Cable | For flashing and power |
| Jumper Wires | 3 wires needed |
| Optional: 74AHCT125 | Logic level shifter (recommended for stability) |

---

## Wiring

The NeoPixel ring has three connections:

| NeoPixel Pad | Connect To |
|---|---|
| **VCC** / **5V** | **5V0 pin** (bottom of ESP32-S3 board) |
| **GND** | Any **GND** pin |
| **DIN** / **Data In** | **GPIO48** |

> **Why 5V0 and not 3.3V?** The NeoPixel ring is rated for 5V. The 5V0 pin on the ESP32-S3-DevKitC-1 passes through USB 5V directly. Using 3.3V will cause dim, unreliable, or flickering LEDs.

> **Data line note:** GPIO48 outputs 3.3V logic into a 5V-powered ring. This is slightly under spec but works reliably for 16 LEDs at moderate brightness. For maximum reliability, add a **74AHCT125** level shifter between GPIO48 and the ring's DIN pad.

```
ESP32-S3 DevKitC-1
┌─────────────────┐
│  5V0 ───────────┼──── NeoPixel VCC
│  GND ───────────┼──── NeoPixel GND
│  GPIO48 ────────┼──── NeoPixel DIN
└─────────────────┘
```

---

## Step 1 — Setting up Arduino IDE for ESP32-S3

If you have never used an ESP32 with Arduino IDE before, follow these steps exactly.

**1.1 — Download Arduino IDE**

Download and install Arduino IDE 2.x from [arduino.cc/en/software](https://www.arduino.cc/en/software).

**1.2 — Add ESP32 Board Support**

1. Open Arduino IDE
2. Go to **File → Preferences**
3. Find the field labelled **"Additional boards manager URLs"**
4. Paste this URL into that field:

```
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
```

5. Click **OK**

**1.3 — Install ESP32 Boards**

1. Go to **Tools → Board → Boards Manager**
2. Search for `esp32`
3. Find **"esp32 by Espressif Systems"**
4. Click **Install** — this takes a few minutes

Once installed, you will see the ESP32 family of boards available under **Tools → Board**.

---

## Step 2 — Installing Libraries

LUMI uses three libraries. Install all of them before uploading.

Go to **Sketch → Include Library → Manage Libraries** and search for each:

| Library | Author | Purpose |
|---|---|---|
| **Adafruit NeoPixel** | Adafruit | Controls the LED ring |
| **ArduinoJson** | Benoit Blanchon | Parses Gemini API responses |
| **HTTPClient** | Built-in | Comes with ESP32 package, no install needed |

> Make sure you install **ArduinoJson version 6.x**, not version 5.

---

## Step 3 — Getting your Gemini API Key

LUMI uses Google's Gemini AI. The free tier gives you **1,500 requests per day** — more than enough for a focus ring. No credit card required.

1. Go to [aistudio.google.com](https://aistudio.google.com)
2. Sign in with your Google account
3. Click **"Get API Key"** in the left sidebar
4. Click **"Create API key"**
5. Copy the key — it looks like a long string starting with `AIza...`

> **Keep this key secret.** Do not paste it into public chats, commit it to a public GitHub repo, or share it in screenshots. If exposed, go back to AI Studio, delete the key, and create a new one immediately.

---

## Step 4 — Configuring the Code

Open `lumi.ino` and find the config section at the top. Fill in your details:

```cpp
#define NEOPIXEL_PIN     48           // GPIO pin connected to NeoPixel DIN
#define NUM_LEDS         16           // Number of LEDs on your ring
#define WIFI_SSID        "YourWiFiName"
#define WIFI_PASS        "YourWiFiPassword"
#define GEMINI_API_KEY   "YOUR_API_KEY_HERE"
#define GEMINI_MODEL     "gemini-2.5-flash"
```

That is all you need to change. Everything else is handled by the code.

---

## Step 5 — Board Settings in Arduino IDE

This is the most important step. The ESP32-S3 uses USB CDC for Serial communication, which requires specific settings or your Serial Monitor will show nothing.

Go to **Tools** in Arduino IDE and set these exactly:

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| USB Mode | Hardware CDC and JTAG |
| **USB CDC On Boot** | **Enabled** ← most important |
| Upload Mode | UART0 / Hardware CDC |
| USB Firmware MSC On Boot | Disabled |
| USB DFU On Boot | Disabled |
| Flash Size | 8MB (or match your board variant) |
| Partition Scheme | Default |

> **Why "USB CDC On Boot: Enabled"?** Without this, the Serial Monitor receives nothing after upload. This setting tells the ESP32-S3 to start USB serial communication immediately on boot.

Select your port under **Tools → Port** — it usually appears as `/dev/ttyACM0` on Linux/Mac or `COM3` (or similar) on Windows.

---

## Step 6 — Uploading and Using LUMI

**Upload the code:**

1. Connect your ESP32-S3 to your computer via USB-C
2. Make sure the port is selected under **Tools → Port**
3. Click the **Upload** button (→ arrow) in Arduino IDE
4. If upload fails, hold the **BOOT** button on the board while clicking Upload, then release after upload starts

**Open Serial Monitor:**

1. Go to **Tools → Serial Monitor** (or press `Ctrl+Shift+M`)
2. Set baud rate to **115200** (bottom right dropdown)
3. Set line ending to **Both NL & CR** (bottom right dropdown)

**You should see:**

```
=== LUMI — AI Focus Ring ===
Connecting to WiFi: YourWiFiName
..........
WiFi Connected! 192.168.x.x

LUMI is awake. Tell me anything.
```

**Start using LUMI:**

Type anything into the Serial Monitor input box and press Enter. LUMI will call the Gemini API and the ring will react within 3-5 seconds.

---

## Commands and Moods

LUMI understands plain natural language — there are no fixed commands. Just describe how you feel or what you want to do.

**Examples that work:**

| What you type | What LUMI does |
|---|---|
| `im sick` | Warm white healing glow, 45 mins, dim and soft |
| `pomodoro` | Focused blue pulse, 25 minutes |
| `break` | Mint green wave, 5 minutes |
| `im stressed` | Soft lavender breathe, calming message |
| `deadline in 1 hour` | Muted orange pulse, urgent but not alarming |
| `creative work` | Amber-pink wave, open duration |
| `meditate` | Deep indigo very slow breathe |
| `good morning` | Sunrise orange glow |
| `im happy` | Warm gold wave |
| `just vibe` | Ultra dim warm ambient glow, 90 mins |
| `stop` | Ring fades off |
| `status` | LUMI tells you time remaining in her message |

LUMI also remembers context within a session — she tracks how many pomodoros you have done today and will proactively suggest breaks.

---

## How the AI Logic Works

LUMI's entire decision engine lives inside a prompt sent to Gemini on every input. There is no hardcoded color logic in the Arduino code — the AI decides everything.

The prompt gives LUMI a personality called **LUMI** — warm, slightly witty, emotionally intelligent — and instructs it to return a structured JSON object:

```json
{
  "duration_mins": 25,
  "r": 30,
  "g": 80,
  "b": 200,
  "animation": "glow",
  "mood": "focused",
  "message": "Gentle focus. You have got this."
}
```

The ESP32-S3 parses this JSON and drives the ring accordingly. The AI call happens once at the start of each session — after that the ring runs completely offline until the session ends.

A hardware safety clamp in the code prevents harsh red regardless of what the AI returns, since saturated red triggers stress responses and defeats the purpose of a wellness device.

---

## Animations

| Animation | Description | Best for |
|---|---|---|
| `breathe` | Slow 6-second inhale/exhale cycle | Calm, anxiety relief, focus |
| `glow` | Ultra slow barely-moving pulse (~14s cycle) | Healing, ambient, very tired |
| `wave` | Gentle rolling light around the ring | Creativity, happiness, breaks |
| `pulse` | Soft slow throb (~3s cycle) | Gentle urgency, pomodoro sessions |

All animations are intentionally slow and soft. LUMI is a wellness device — nothing flashes or strobes.

---

## Troubleshooting

**Serial Monitor shows nothing after upload**

- Confirm **USB CDC On Boot** is set to **Enabled** in Tools menu
- Unplug and replug the USB cable after uploading
- Make sure Serial Monitor baud rate is **115200**
- Make sure line ending is **Both NL & CR**

**Ring stays dark or shows wrong colors**

- Check that VCC is connected to the **5V0 pin**, not the 3.3V pin
- Confirm DIN is connected to **GPIO48**
- Check GND is connected

**WiFi does not connect**

- The ring will show solid dim red after 15 seconds if WiFi fails
- Double check your SSID and password in the code (case sensitive)
- Make sure your network is 2.4GHz — ESP32 does not support 5GHz WiFi

**HTTP 404 error in Serial Monitor**

- The model name is wrong. Make sure it is exactly: `gemini-2.5-flash`
- Do not add date suffixes like `-preview-05-20`

**HTTP 400 or 403 error**

- Your API key is invalid or has been deleted
- Go to [aistudio.google.com](https://aistudio.google.com) and generate a new key

**JSON parse failed**

- Gemini occasionally wraps its response in markdown backticks despite being instructed not to
- The code handles this automatically — if it still fails, try rephrasing your input


```

---

## Credits

Built by **Wavtron Intern Engineer** as part of an AI + hardware content series.

- Hardware: ESP32-S3-DevKitC-1 by Espressif
- LEDs: WS2812B NeoPixel ring
- AI: Google Gemini 2.5 Flash via Generative Language API
- LED Library: Adafruit NeoPixel
- JSON: ArduinoJson by Benoit Blanchon

---

## License

MIT License — free to use, modify, and build on. If you make something cool with LUMI, tag us.
