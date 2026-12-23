/*
  PocketLab Zero — legal Flipper-style educational multi-tool
  Board: ESP32 DevKit V1 (30-pin), Arduino IDE board = "ESP32 Dev Module"
  Tools > Partition Scheme > "Huge APP (3MB No OTA/1MB SPIFFS)" zaroor select karo,
  warna code flash me fit nahi hoga. ESP32 board package LATEST rakho.

  WIRING (design PDF ke pin map ke hisaab se)
    OLED SSD1306 + BME280/PN532 : SDA=GPIO21, SCL=GPIO22   (I2C)
    RC522 RFID                  : SCK=18 MOSI=23 MISO=19 CS=5, RST=3.3V, VCC=3.3V ONLY
    MicroSD module              : SCK=18 MOSI=23 MISO=19 CS=4
    Buttons Up/Down/Left/Right/OK: GPIO32/33/25/26/27 -> GND (INPUT_PULLUP)
    IR receiver OUT             : GPIO35
    IR LED                      : GPIO16 -> 1k -> BC547 base, LED 5V se transistor through
    Buzzer                      : GPIO17
    DHT22 DATA                  : GPIO14 (Version 2 me BME280 I2C use karo)
    Battery sense               : GPIO36, battery se 100k + 100k divider

  LIBRARIES (Arduino IDE Library Manager se install karo)
    Adafruit SSD1306, Adafruit GFX Library, MFRC522, DHT sensor library,
    IRremoteESP8266
    (WiFi, BLE, SD, SPI, Wire ESP32 core ke saath aate hain)

  LEGAL RULE: Sirf apne card, apna remote, apna network test karo.
  Is code me koi jammer / deauth / card cloning nahi hai.
*/

#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <BLE.h>   // Latest ESP32 board package ka BLE API
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <MFRC522.h>
#include <DHT.h>
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>

// ---------- Pins ----------
#define PIN_SDA        21
#define PIN_SCL        22
#define PIN_RFID_CS    5
#define PIN_SD_CS      4
#define PIN_BTN_UP     32
#define PIN_BTN_DOWN   33
#define PIN_BTN_LEFT   25
#define PIN_BTN_RIGHT  26
#define PIN_BTN_OK     27
#define PIN_IR_RX      35
#define PIN_IR_TX      16
#define PIN_BUZZER     17
#define PIN_DHT        14
#define PIN_BATTERY    36

Adafruit_SSD1306 display(128, 64, &Wire, -1);
MFRC522 rfid(PIN_RFID_CS, 255);          // RST pin 3.3V se juda hai
DHT dht(PIN_DHT, DHT22);
IRrecv irrecv(PIN_IR_RX);
IRsend irsend(PIN_IR_TX);
decode_results irResults;

bool buzzerOn = true;
bool sdReady = false;

// Seekha hua IR code (apne remote ka)
bool irLearned = false;
decode_type_t irType = UNKNOWN;
uint64_t irValue = 0;
uint16_t irBits = 0;
uint16_t irRaw[160];
uint16_t irRawLen = 0;

// ---------- Chhote helpers ----------
void beep(int freq = 2000, int ms = 70) {
  if (buzzerOn) tone(PIN_BUZZER, freq, ms);
}

bool pressed(int pin) { return digitalRead(pin) == LOW; }

// Ek baar press = ek event (debounce ke saath)
bool buttonEvent(int pin) {
  static uint32_t lastChange[40] = {0};
  static bool lastState[40] = {false};
  bool now = pressed(pin);
  if (now != lastState[pin] && millis() - lastChange[pin] > 40) {
    lastChange[pin] = millis();
    lastState[pin] = now;
    if (now) return true;
  }
  if (now == lastState[pin]) lastChange[pin] = millis();
  return false;
}

// OK button lamba dabao = Back
bool okLongPressed() {
  static uint32_t start = 0;
  static bool fired = false;
  if (pressed(PIN_BTN_OK)) {
    if (start == 0) { start = millis(); fired = false; }
    if (!fired && millis() - start > 700) { fired = true; return true; }
  } else {
    start = 0;
  }
  return false;
}

void screenTitle(const char* title) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(title);
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);
  display.setCursor(0, 54);
  display.println("OK long-press = Back");
  display.setCursor(0, 14);
}

float batteryVoltage() {
  int raw = analogRead(PIN_BATTERY);          // 0..4095
  float pinV = raw * 3.3f / 4095.0f;
  return pinV * 2.0f;                          // 100k+100k divider
}

int batteryPercent() {
  float v = batteryVoltage();
  int pct = (int)((v - 3.30f) / (4.20f - 3.30f) * 100.0f);
  return constrain(pct, 0, 100);
}

void logToSD(const String& line) {
  if (!sdReady) return;
  File f = SD.open("/pocketlab_log.txt", FILE_APPEND);
  if (f) { f.println(line); f.close(); }
}

// ---------- Screens ----------
void rfidScreen() {
  screenTitle("RFID Reader");
  display.println("Apna card tap karo...");
  display.display();
  while (true) {
    if (okLongPressed()) return;
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
      String uid = "";
      for (byte i = 0; i < rfid.uid.size; i++) {
        if (rfid.uid.uidByte[i] < 0x10) uid += "0";
        uid += String(rfid.uid.uidByte[i], HEX);
        uid += " ";
      }
      uid.toUpperCase();
      screenTitle("RFID Reader");
      display.println("Card UID:");
      display.setTextSize(2);
      display.println(uid);
      display.setTextSize(1);
      display.println("SD par save ho gaya");
      display.display();
      Serial.println("RFID UID: " + uid);
      logToSD("RFID," + uid);
      beep(2400, 90);
      rfid.PICC_HaltA();
      rfid.PCD_StopCrypto1();
      delay(1200);
      screenTitle("RFID Reader");
      display.println("Apna card tap karo...");
      display.display();
    }
    delay(30);
  }
}

void irScreen() {
  int choice = 0;  // 0 = Learn, 1 = Send
  while (true) {
    screenTitle("IR Remote (apna)");
    display.println(choice == 0 ? "> Learn code" : "  Learn code");
    display.println(choice == 1 ? "> Send code" : "  Send code");
    display.println();
    display.println(irLearned ? "Code saved hai" : "Code saved nahi hai");
    display.display();

    if (okLongPressed()) return;
    if (buttonEvent(PIN_BTN_UP) || buttonEvent(PIN_BTN_DOWN)) {
      choice = 1 - choice; beep(1600, 40);
    }
    if (buttonEvent(PIN_BTN_OK)) {
      if (choice == 0) {
        // Learn: apne remote ka button dabao
        screenTitle("IR Learn");
        display.println("Remote device ki");
        display.println("taraf karke button");
        display.println("dabao...");
        display.display();
        irrecv.enableIRIn();
        uint32_t t0 = millis();
        while (millis() - t0 < 15000) {
          if (okLongPressed()) break;
          if (irrecv.decode(&irResults)) {
            irType = irResults.decode_type;
            irValue = irResults.value;
            irBits = irResults.bits;
            irRawLen = 0;
            for (uint16_t i = 1; i < irResults.rawlen && irRawLen < 160; i++) {
              irRaw[irRawLen++] = irResults.rawbuf[i] * kRawTick;
            }
            irLearned = true;
            screenTitle("IR Learn");
            display.println("Code mil gaya!");
            display.print("Type: ");
            display.println(typeToString(irType));
            display.print("Bits: ");
            display.println(irBits);
            display.display();
            beep(2400, 120);
            irrecv.resume();
            delay(1800);
            break;
          }
          delay(20);
        }
      } else {
        // Send: seekha hua code wapas bhejo
        if (!irLearned) {
          screenTitle("IR Send");
          display.println("Pehle Learn karo");
          display.display();
          beep(700, 150);
          delay(1400);
        } else {
          if (irType != UNKNOWN && irBits > 0) {
            irsend.send(irType, irValue, irBits);
          } else if (irRawLen > 0) {
            irsend.sendRaw(irRaw, irRawLen, 38);
          }
          screenTitle("IR Send");
          display.println("Code bhej diya");
          display.display();
          beep(2200, 80);
          delay(1200);
        }
      }
    }
    delay(30);
  }
}

void bleScreen() {
  screenTitle("BLE Scanner");
  display.println("Scan ho raha hai...");
  display.display();
  BLE.begin("PocketLabZero");
  BLEScan scan = BLE.getScan();
  scan.setActiveScan(true);
  scan.setInterval(100);
  scan.setWindow(99);
  scan.setFilterDuplicates(true);
  BLEScan::Results results = scan.startBlocking(5000);
  int count = (int)results.size();

  int top = 0;
  while (true) {
    screenTitle("BLE Scanner");
    display.print("Devices: ");
    display.println(count);
    for (int i = top; i < count && i < top + 3; i++) {
      BLEAdvertisedDevice dev = results.getDevice(i);
      String name = dev.haveName() ? String(dev.getName().c_str()) : "(no name)";
      if (name.length() > 14) name = name.substring(0, 14);
      display.print(name);
      display.print(" ");
      display.println(dev.getRSSI());
    }
    display.println("U/D scroll, OK rescan");
    display.display();

    if (okLongPressed()) { scan.clearResults(); return; }
    if (buttonEvent(PIN_BTN_DOWN) && top + 3 < count) top++;
    if (buttonEvent(PIN_BTN_UP) && top > 0) top--;
    if (buttonEvent(PIN_BTN_OK)) { scan.clearResults(); bleScreen(); return; }
    delay(30);
  }
}

void wifiScreen() {
  screenTitle("WiFi Scanner");
  display.println("Scan ho raha hai...");
  display.display();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  int count = WiFi.scanNetworks();

  int top = 0;
  while (true) {
    screenTitle("WiFi Scanner");
    display.print("Networks: ");
    display.println(count);
    for (int i = top; i < count && i < top + 3; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() > 14) ssid = ssid.substring(0, 14);
      display.print(ssid);
      display.print(" ");
      display.println(WiFi.RSSI(i));
    }
    display.println("U/D scroll, OK rescan");
    display.display();

    if (okLongPressed()) { WiFi.scanDelete(); return; }
    if (buttonEvent(PIN_BTN_DOWN) && top + 3 < count) top++;
    if (buttonEvent(PIN_BTN_UP) && top > 0) top--;
    if (buttonEvent(PIN_BTN_OK)) { WiFi.scanDelete(); wifiScreen(); return; }
    delay(30);
  }
}

void sensorsScreen() {
  while (true) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    screenTitle("Sensors");
    if (isnan(t) || isnan(h)) {
      display.println("DHT22 nahi mila");
      display.println("Wiring check karo");
    } else {
      display.setTextSize(2);
      display.print(t, 1); display.println(" C");
      display.print(h, 0); display.println(" %RH");
      display.setTextSize(1);
    }
    display.print("Battery: ");
    display.print(batteryPercent());
    display.print("%  ");
    display.print(batteryVoltage(), 2);
    display.println("V");
    display.display();
    logToSD("SENSOR," + String(t, 1) + "," + String(h, 0));

    uint32_t t0 = millis();
    while (millis() - t0 < 2000) {
      if (okLongPressed()) return;
      delay(30);
    }
  }
}

void gpioScreen() {
  bool led = false;
  pinMode(2, OUTPUT);  // onboard LED
  while (true) {
    screenTitle("GPIO Lab");
    display.print("Up:");    display.print(pressed(PIN_BTN_UP) ? "1 " : "0 ");
    display.print("Down:");  display.println(pressed(PIN_BTN_DOWN) ? "1" : "0");
    display.print("Left:");  display.print(pressed(PIN_BTN_LEFT) ? "1 " : "0 ");
    display.print("Right:"); display.println(pressed(PIN_BTN_RIGHT) ? "1" : "0");
    display.println();
    display.println("OK dabao = LED + beep");
    display.display();

    if (okLongPressed()) { digitalWrite(2, LOW); return; }
    if (buttonEvent(PIN_BTN_OK)) {
      led = !led;
      digitalWrite(2, led ? HIGH : LOW);
      beep(led ? 2400 : 1400, 80);
    }
    delay(40);
  }
}

void settingsScreen() {
  while (true) {
    screenTitle("Settings");
    display.print("Buzzer: ");
    display.println(buzzerOn ? "ON" : "OFF");
    display.println("OK dabao = badlo");
    display.println();
    display.println("PocketLab Zero v1");
    display.println("Legal learning tool");
    display.display();

    if (okLongPressed()) return;
    if (buttonEvent(PIN_BTN_OK)) {
      buzzerOn = !buzzerOn;
      beep(2000, 70);
    }
    delay(40);
  }
}

// ---------- Main menu ----------
const char* MENU[] = {"RFID Reader", "IR Remote", "BLE Scanner", "WiFi Scanner",
                      "Sensors", "GPIO Lab", "Settings"};
const int MENU_COUNT = 7;
int menuIndex = 0;

void drawMenu() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print("PocketLab Zero");
  display.setCursor(92, 0);
  display.print(batteryPercent());
  display.println("%");
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);
  int top = menuIndex >= 5 ? menuIndex - 4 : 0;
  for (int i = top; i < MENU_COUNT && i < top + 5; i++) {
    display.setCursor(0, 14 + (i - top) * 10);
    display.print(i == menuIndex ? "> " : "  ");
    display.println(MENU[i]);
  }
  display.display();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);
  SPI.begin(18, 19, 23, PIN_RFID_CS);

  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_BTN_OK, INPUT_PULLUP);
  pinMode(PIN_RFID_CS, OUTPUT); digitalWrite(PIN_RFID_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT);   digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_BUZZER, OUTPUT);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED nahi mila! Address/wiring check karo (0x3C)");
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(8, 18);
  display.println("PocketLab");
  display.setCursor(38, 38);
  display.println("Zero");
  display.display();
  delay(1200);

  rfid.PCD_Init();
  dht.begin();
  irsend.begin();
  sdReady = SD.begin(PIN_SD_CS);
  Serial.println(sdReady ? "SD card ready" : "SD card nahi mila (bina SD bhi chalega)");
  beep(2000, 80); delay(120); beep(2600, 80);
  drawMenu();
}

void loop() {
  if (buttonEvent(PIN_BTN_DOWN)) {
    menuIndex = (menuIndex + 1) % MENU_COUNT;
    beep(1600, 35); drawMenu();
  }
  if (buttonEvent(PIN_BTN_UP)) {
    menuIndex = (menuIndex - 1 + MENU_COUNT) % MENU_COUNT;
    beep(1600, 35); drawMenu();
  }
  if (buttonEvent(PIN_BTN_OK)) {
    beep(2200, 60);
    switch (menuIndex) {
      case 0: rfidScreen(); break;
      case 1: irScreen(); break;
      case 2: bleScreen(); break;
      case 3: wifiScreen(); break;
      case 4: sensorsScreen(); break;
      case 5: gpioScreen(); break;
      case 6: settingsScreen(); break;
    }
    drawMenu();
  }
  delay(25);
}
