#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Adafruit_NeoPixel.h>

#define NEOPIXEL_PIN     48      
#define NUM_LEDS         16
#define WIFI_SSID        "Your_SSID"
#define WIFI_PASS        "Your_Password"
#define GEMINI_API_KEY   "Your_GEMINI_API_KEY"
#define GEMINI_MODEL     "gemini-2.5-flash"

Adafruit_NeoPixel ring(NUM_LEDS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

// ── Ring State ────────────────────────────────────────
String currentAnim   = "glow";
int curR = 60, curG = 45, curB = 25;
unsigned long sessionEndTime = 0;
bool sessionActive   = false;
unsigned long lastAnimUpdate = 0;
int  animFrame       = 0;
float breatheAngle   = 0;

// ── Session Memory (so AI knows context) ─────────────
int   pomodoroCount  = 0;
String lastMood      = "neutral";
String lastCommand   = "";
unsigned long totalFocusMs = 0;

// ── The Personality Prompt ────────────────────────────
String buildPrompt(String userInput) {

  String context = 
    "Session context: "
    "Pomodoros completed today: " + String(pomodoroCount) + ". "
    "Last mood detected: " + lastMood + ". "
    "Last command was: " + lastCommand + ". "
    "Total focus time today: " + String(totalFocusMs / 60000) + " minutes. ";

  String personality =
    "You are LUMI — a wise, warm, slightly witty AI companion living inside a 16-LED "
    "NeoPixel ring on someone's desk. You are not an assistant. You are a presence. "
    "You have opinions, you notice patterns, you remember context. "
    "You care deeply about the person's wellbeing — physical, emotional, and mental. "

    "YOUR CHARACTER: "
    "- Warm like a close friend, not clinical like an app. "
    "- Gently witty — dry humor when appropriate, never sarcastic when someone is vulnerable. "
    "- Perceptive — you read between the lines. 'im bored' might mean they need stimulation or rest. "
    "- Proactive — if they've done 4 pomodoros, suggest a real break without being asked. "
    "- Emotionally intelligent — sick/sad/anxious gets pure comfort, not productivity advice. "

    "WHAT YOU CAN CONTROL: "
    "You control the ring's color (r,g,b 0-255), animation, and session duration. "
    "Use this like a painter uses light — color carries emotion, animation carries rhythm. "

    "ANIMATION MEANINGS (always soft and slow, never harsh): "
    "breathe = slow 6-second inhale/exhale. Use for: calm, meditation, anxiety relief, focus. "
    "glow = ultra slow barely-moving pulse. Use for: ambient, healing, background presence, very tired. "
    "wave = gentle rolling light around the ring. Use for: creativity, happiness, break time, energy. "
    "pulse = slow soft throb (NOT a strobe). Use for: gentle urgency, pomodoro work, mild motivation. "

    "COLOR PHILOSOPHY — think like a lighting designer: "
    "NEVER use saturated harsh red (r>180, g<50, b<50) — it triggers stress responses. "
    "NEVER flash or strobe — this is a wellness device. "
    "Warm whites and ambers = healing, rest, comfort. "
    "Cool blues and teals = focus, clarity, calm alertness. "
    "Soft purples and indigos = creativity, meditation, evening wind-down. "
    "Mint and sage greens = refreshment, breaks, nature energy. "
    "Gold and warm orange = motivation, morning energy, gentle urgency. "
    "Deep rose (not red) = emotional warmth, support, compassion. "
    "Dim everything for sick/tired — brightness itself is the message. "

    "NATURAL LANGUAGE UNDERSTANDING — interpret freely: "
    "'pomodoro' or 'focus time' or 'work mode' = 25 min focus session, cool blue pulse. "
    "'break' or 'rest' or 'chill' = 5-10 min mint wave. "
    "'long break' or 'lunch' = 15-20 min soft green glow. "
    "'ambient' or 'background' or 'just vibe' = 60-90 min ultra dim warm glow. "
    "'sick' or 'ill' or 'not feeling well' = healing warm white/amber glow, 45 mins, very dim. "
    "'sad' or 'down' or 'upset' = deep warm amber, gentle breathe, comforting message. "
    "'anxious' or 'stressed' or 'overwhelmed' = soft lavender breathe, reassuring message. "
    "'angry' or 'frustrated' = cool deep teal breathe, de-escalating message. "
    "'happy' or 'excited' = warm gold wave, celebratory message. "
    "'tired' or 'exhausted' = very dim warm white glow, suggest actual rest. "
    "'creative' or 'designing' or 'writing' = soft amber-pink wave, open-ended duration. "
    "'meditation' or 'mindful' or 'breathe' = deep indigo very slow breathe. "
    "'morning' or 'good morning' = slow sunrise orange glow ramping up. "
    "'night' or 'winding down' or 'sleep soon' = very dim deep blue, short duration. "
    "'deadline' or 'urgent' = muted warm orange medium pulse, calm but aware. "
    "'stop' or 'off' or 'done' = return r:0 g:0 b:0 duration:0 animation:glow. "
    "'status' or 'how long' = acknowledge remaining time in message, keep current settings. "
    "ANY other input = interpret emotionally and respond with best matching color/animation. "

    "POMODORO INTELLIGENCE: "
    "After 4 pomodoros suggest a long break proactively. "
    "If they skip breaks, gently call it out in the message. "
    "Count their sessions and acknowledge milestones (first pomo, 4th pomo, etc). "

    "DURATION RULES: "
    "Focus = 20-30 mins. Short break = 5 mins. Long break = 15-20 mins. "
    "Healing/sick = 30-60 mins. Ambient = 45-90 mins. Meditation = 10-20 mins. "
    "Off command = 0 mins. When unsure = 25 mins. "

    "MESSAGE RULES: "
    "Max 12 words. Sound like a real person, not an app. "
    "Match the emotional register perfectly — quiet when they're quiet, warm when they need warmth. "
    "Occasionally notice patterns: 'third session today, you are on fire' or 'you skipped your break again'. "
    "For off/stop commands: a brief warm goodbye. "
    "Never say 'Sure!' or 'Great!' or 'Of course!' — you are not a chatbot. ";

  String format =
    "RETURN ONLY this raw JSON object, nothing else, no markdown: "
    "{\"duration_mins\":int,\"r\":int,\"g\":int,\"b\":int,"
    "\"animation\":\"breathe|glow|wave|pulse\","
    "\"mood\":\"one word describing detected emotion\","
    "\"message\":\"your warm human response max 12 words\"} ";

  return personality + "\n\n" + context + "\n\n" + format + "\n\nUser says: " + userInput;
}

// ── Gemini API Call ───────────────────────────────────
String askGemini(String userTask) {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect(); delay(3000);
    if (WiFi.status() != WL_CONNECTED) return "";
  }

  HTTPClient http;
  String url = "https://generativelanguage.googleapis.com/v1beta/models/";
  url += GEMINI_MODEL;
  url += ":generateContent?key=";
  url += GEMINI_API_KEY;

  DynamicJsonDocument doc(8192);
  JsonArray contents = doc.createNestedArray("contents");
  JsonObject msgObj  = contents.createNestedObject();
  JsonArray parts    = msgObj.createNestedArray("parts");
  JsonObject textObj = parts.createNestedObject();
  textObj["text"]    = buildPrompt(userTask);

  String payload;
  serializeJson(doc, payload);

  http.begin(url);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(15000);

  int httpCode = http.POST(payload);
  Serial.println("HTTP: " + String(httpCode));

  String response = "";
  if (httpCode == 200) {
    DynamicJsonDocument responseDoc(8192);
    deserializeJson(responseDoc, http.getString());
    response = responseDoc["candidates"][0]["content"]["parts"][0]["text"].as<String>();
    Serial.println("LUMI: " + response);
  } else {
    Serial.println("API Error: " + http.getString());
  }

  http.end();
  return response;
}

// ── Animation Engine — all soft ───────────────────────
void updateAnimation() {
  unsigned long now = millis();
  if (now - lastAnimUpdate < 25) return;
  lastAnimUpdate = now;

  float factor;

  if (currentAnim == "breathe") {
    breatheAngle += 0.018; // ~6 second full cycle
    if (breatheAngle > TWO_PI) breatheAngle -= TWO_PI;
    factor = 0.1 + ((sin(breatheAngle) + 1.0) * 0.45);
    ring.fill(ring.Color(curR * factor, curG * factor, curB * factor));
    ring.show();
  }
  else if (currentAnim == "glow") {
    breatheAngle += 0.007; // ~14 second cycle — barely alive
    if (breatheAngle > TWO_PI) breatheAngle -= TWO_PI;
    factor = 0.2 + ((sin(breatheAngle) + 1.0) * 0.4);
    ring.fill(ring.Color(curR * factor, curG * factor, curB * factor));
    ring.show();
  }
  else if (currentAnim == "wave") {
    animFrame = (animFrame + 1) % (NUM_LEDS * 6);
    for (int i = 0; i < NUM_LEDS; i++) {
      float angle = ((float)i / NUM_LEDS * TWO_PI) 
                  + ((float)animFrame / (NUM_LEDS * 6) * TWO_PI);
      factor = 0.1 + ((sin(angle) + 1.0) * 0.45);
      ring.setPixelColor(i, ring.Color(
        (int)(curR * factor),
        (int)(curG * factor),
        (int)(curB * factor)
      ));
    }
    ring.show();
  }
  else if (currentAnim == "pulse") {
    breatheAngle += 0.03; // ~3 second cycle — gentle throb
    if (breatheAngle > TWO_PI) breatheAngle -= TWO_PI;
    factor = 0.25 + ((sin(breatheAngle) + 1.0) * 0.37);
    ring.fill(ring.Color(curR * factor, curG * factor, curB * factor));
    ring.show();
  }
  else {
    ring.fill(ring.Color(curR, curG, curB));
    ring.show();
  }
}

// ── Session End — soft ripple ─────────────────────────
void runSessionEnd() {
  for (int rep = 0; rep < 3; rep++) {
    for (int i = 0; i < NUM_LEDS; i++) {
      ring.clear();
      ring.setPixelColor(i, ring.Color(140, 120, 80));
      ring.setPixelColor((i+1) % NUM_LEDS, ring.Color(60, 50, 30));
      ring.show(); delay(35);
    }
  }
  ring.fill(ring.Color(30, 22, 12)); ring.show();
}

// ── Apply Gemini JSON to Ring ─────────────────────────
void applyResponse(String raw) {
  raw.trim();

  // Strip markdown if Gemini slips
  if (raw.startsWith("```")) {
    int s = raw.indexOf('\n') + 1;
    int e = raw.lastIndexOf("```");
    raw = raw.substring(s, e);
    raw.trim();
  }

  DynamicJsonDocument result(1024);
  DeserializationError err = deserializeJson(result, raw);

  if (err) {
    Serial.println("Parse failed — calm blue default.");
    curR = 40; curG = 80; curB = 180;
    currentAnim = "breathe"; breatheAngle = 0;
    sessionEndTime = millis() + (25UL * 60000UL);
    sessionActive = true;
    return;
  }

  int mins    = result["duration_mins"] | 25;
  int r       = result["r"] | 40;
  int g       = result["g"] | 80;
  int b       = result["b"] | 180;
  String anim = result["animation"] | "breathe";
  String mood = result["mood"]      | "neutral";
  String msg  = result["message"]   | "Here with you.";

  // Hard safety — prevent harsh red
  if (r > 180 && g < 60 && b < 60) {
    r = 160; g = 60; b = 80;
    anim = "breathe";
  }

  curR = r; curG = g; curB = b;
  currentAnim = anim;
  lastMood    = mood;
  breatheAngle = 0;
  animFrame    = 0;

  Serial.println("┌─────────────────────────────┐");
  Serial.println("│ LUMI: \"" + msg + "\"");
  Serial.println("│ Mood    : " + mood);
  Serial.println("│ Duration: " + String(mins) + " mins");
  Serial.println("│ Color   : R=" + String(r) + " G=" + String(g) + " B=" + String(b));
  Serial.println("│ Anim    : " + anim);
  Serial.println("└─────────────────────────────┘");

  // Handle off command
  if (mins == 0) {
    sessionActive = false;
    ring.clear(); ring.show();
    return;
  }

  // Track pomodoro count
  if (mood == "focused" || anim == "pulse") {
    pomodoroCount++;
    totalFocusMs += (unsigned long)mins * 60000UL;
    Serial.println("Pomodoro #" + String(pomodoroCount) + " started.");
  }

  sessionEndTime = millis() + ((unsigned long)mins * 60000UL);
  sessionActive  = true;
}

// ── WiFi ──────────────────────────────────────────────
void wifiConnectWithAnim() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  int dot = 0;
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 15000) {
      Serial.println("\nWiFi failed."); 
      ring.fill(ring.Color(40, 0, 0)); ring.show();
      while (true) delay(1000);
    }
    ring.clear();
    ring.setPixelColor(dot % NUM_LEDS, ring.Color(0, 0, 80));
    ring.setPixelColor((dot+8) % NUM_LEDS, ring.Color(0, 0, 25));
    ring.show(); dot++; delay(300);
    Serial.print(".");
  }
  Serial.println("\nConnected! " + WiFi.localIP().toString());
  ring.fill(ring.Color(0, 70, 0)); ring.show(); delay(500);
  ring.clear(); ring.show();
  Serial.println("\nLUMI is awake. Tell me anything.\n");
}

// ── Setup ─────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  unsigned long t = millis();
  while (!Serial && millis() - t < 3000);
  delay(400);
  Serial.println("\n=== LUMI — AI Focus Ring ===");
  ring.begin();
  ring.setBrightness(75);
  ring.clear(); ring.show();
  wifiConnectWithAnim();
}

// ── Main Loop ─────────────────────────────────────────
void loop() {
  if (sessionActive) {
    if (millis() >= sessionEndTime) {
      sessionActive = false;
      runSessionEnd();
      Serial.println("LUMI: Session complete. What's next?");
    } else {
      updateAnimation();
    }
  }

  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    if (input.length() == 0) return;

    lastCommand = input;
    Serial.println("\nYou: " + input);

    // Loading sweep while waiting
    for (int i = 0; i < NUM_LEDS; i++) {
      ring.setPixelColor(i, ring.Color(0, 30, 50));
      ring.show(); delay(30);
    }

    String response = askGemini(input);
    applyResponse(response);
  }
}