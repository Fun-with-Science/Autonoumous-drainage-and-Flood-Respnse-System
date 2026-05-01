/************ BLYNK CONFIG ************/
#define BLYNK_TEMPLATE_ID "TMPL3mkx0GgvU"
#define BLYNK_TEMPLATE_NAME "Smart Drain System"
#define BLYNK_AUTH_TOKEN "MpYUWpjc5OdL2_v9kT1FjMHTNI5Di1Sv"

/************ LIBRARIES ************/
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <BlynkSimpleEsp32.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

/************ WIFI ************/
char ssid[] = "Technykz";
char pass[] = "Oneandonly";

/************ TELEGRAM ************/
#define BOT_TOKEN "8340813680:AAH4zZwOTRIqCusYBjFbNura2QN6DUBsXHI"
#define CHAT_ID  "8225195196"

WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

/************ LCD ************/
LiquidCrystal_I2C lcd(0x3F, 16, 2);

/************ PINS ************/
#define RAIN_PIN   13
#define TRIG_PIN   12
#define ECHO_PIN   14
#define RELAY_PIN  27
#define SERVO_PIN  26
#define BUZZER_PIN 25

#define LED_R 33
#define LED_G 32
#define LED_B 15

Servo gateServo;

/************ FLAGS ************/
bool rainSent = false;
bool pumpSent = false;
bool criticalSent = false;

bool lastRainState = HIGH;
unsigned long rainTimer = 0;

unsigned long pumpMsgTime = 0;
bool showPumpMsg = false;

/************ FUNCTIONS ************/

// Stable ultrasonic reading
float getDistance() {
  float sum = 0;
  for (int i = 0; i < 5; i++) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    long duration = pulseIn(ECHO_PIN, HIGH, 30000);
    float d = (duration == 0) ? 999 : duration * 0.034 / 2.0;

    sum += d;
    delay(5);
  }
  return sum / 5.0;
}

// Convert to percentage
int getPercent(float d) {
  float maxDist = 10.0;
  float minDist = 2.0;

  int p = (maxDist - d) * 100 / (maxDist - minDist);
  return constrain(p, 0, 100);
}

// LED (common anode)
void setLED(int r, int g, int b) {
  digitalWrite(LED_R, !r);
  digitalWrite(LED_G, !g);
  digitalWrite(LED_B, !b);
}

// Buzzer
void beep() {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(200);
  digitalWrite(BUZZER_PIN, LOW);
}

// LCD
void updateLCD(String l1, String l2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
}

/************ SETUP ************/
void setup() {
  Serial.begin(115200);

  pinMode(RAIN_PIN, INPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(LED_R, OUTPUT);
  pinMode(LED_G, OUTPUT);
  pinMode(LED_B, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH); // Pump OFF

  gateServo.attach(SERVO_PIN);
  gateServo.write(0);

  lcd.init();
  lcd.backlight();

  updateLCD("Connecting...", "WiFi");

  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  client.setInsecure();
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  updateLCD("System Ready", "Running");
}

/************ LOOP ************/
void loop() {
  Blynk.run();

  float distance = getDistance();
  int percent = getPercent(distance);
  int rain = digitalRead(RAIN_PIN);

  Serial.print("Distance: ");
  Serial.print(distance);
  Serial.print(" | Percent: ");
  Serial.println(percent);

  Blynk.virtualWrite(V0, percent);

  // 🌧 Rain detection (NO SPAM)
  if (rain == LOW && lastRainState == HIGH) {
    rainTimer = millis();
  }

  if (rain == LOW && (millis() - rainTimer > 2000) && !rainSent) {
    bot.sendMessage(CHAT_ID, "Rain Started", "");
    rainSent = true;
  }

  if (rain == HIGH) {
    rainSent = false;
  }

  lastRainState = rain;

  String level = "";

  // 🔴 CRITICAL
  if (percent >= 80) {
    digitalWrite(RELAY_PIN, LOW);
    gateServo.write(180);
    setLED(1, 0, 0);

    level = "CRITICAL";

    if (!criticalSent) {
      bot.sendMessage(CHAT_ID, "Critical Level Reached", "");
      criticalSent = true;
    }

    beep();
  }

  // 🟡 HIGH
  else if (distance <= 5) {
    digitalWrite(RELAY_PIN, LOW);
    gateServo.write(180);
    setLED(1, 1, 0);

    level = "HIGH";

    if (!pumpSent) {
      bot.sendMessage(CHAT_ID, "Pump Started", "");
      pumpSent = true;

      showPumpMsg = true;
      pumpMsgTime = millis();
    }
  }

  // 🔵 MEDIUM
  else if (distance <= 8) {
    digitalWrite(RELAY_PIN, HIGH);
    gateServo.write(0);
    setLED(0, 1, 1);

    level = "MEDIUM";
  }

  // 🟢 LOW
  else {
    digitalWrite(RELAY_PIN, HIGH);
    gateServo.write(0);
    setLED(0, 1, 0);

    level = "LOW";

    pumpSent = false;
    criticalSent = false;
  }

  // LCD display
  if (showPumpMsg) {
    updateLCD("Pump ON", "Draining...");
    if (millis() - pumpMsgTime > 1000) {
      showPumpMsg = false;
    }
  } else {
    updateLCD(level, "Level: " + String(percent) + "%");
  }

  delay(200);
}