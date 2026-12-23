PocketLab Zero — Code (Version 1)
==================================
Legal Flipper-style educational multi-tool, ESP32 par based.
Design PDF: PocketLab_Zero_Legal_Design.pdf

BOARD SETTING
-------------
Arduino IDE me board select karo: "ESP32 Dev Module"
ESP32 board package ka LATEST version install/update karo
(BLE code naye BLE.h API par hai — purane package me compile error aayega)

IMPORTANT: Tools > Partition Scheme > "Huge APP (3MB No OTA/1MB SPIFFS)"
select karo. Default partition me code fit nahi hoga (Bluetooth + WiFi
library badi hai). Ye setting karke code compile-test pass hai.

LIBRARIES INSTALL KARO (Library Manager se)
-------------------------------------------
1. Adafruit SSD1306
2. Adafruit GFX Library
3. MFRC522
4. DHT sensor library (Adafruit)
5. IRremoteESP8266
WiFi, Bluetooth (BLE), SD, SPI, Wire ESP32 core ke saath aate hain.

WIRING
------
OLED SSD1306        : SDA=GPIO21, SCL=GPIO22, VCC=3.3V, GND=GND
RC522 RFID          : SCK=18, MOSI=23, MISO=19, SDA(CS)=5, RST=3.3V,
                      VCC=3.3V ONLY (5V diya to module jal jayega), GND=GND
MicroSD module      : SCK=18, MOSI=23, MISO=19, CS=4
Buttons (5)         : Up=32, Down=33, Left=25, Right=26, OK=27
                      Har button ka dusra sir GND se jodo
IR receiver OUT     : GPIO35, VCC=3.3V/5V (module dekho), GND=GND
IR LED              : GPIO16 -> 1k resistor -> BC547 base
                      BC547 collector -> IR LED cathode, LED anode -> 5V
                      (resistor ke saath), emitter -> GND
Buzzer              : GPIO17, dusra sir GND
DHT22               : DATA=GPIO14, VCC=3.3V, GND=GND
Battery sense       : Battery + se 100k, phir GPIO36, phir 100k se GND

CHALANA KAISE HAI
-----------------
Up/Down = menu ghumao, OK = andar jao, OK lamba dabao = wapas.
Menu: RFID Reader, IR Remote, BLE Scanner, WiFi Scanner,
      Sensors, GPIO Lab, Settings.

PEHLE BREADBOARD PAR TEST KARO
------------------------------
1. Sirf ESP32 + OLED + buttons jodo, menu chalao.
2. Phir ek-ek karke RC522, IR, DHT22, SD jodo.
3. Battery/boost converter sabse aakhir me, pehle multimeter se
   boost output 5.0V set karke confirm karo.

LEGAL RULE
----------
Sirf apne card, apna remote aur apna network test karo.
Is code me koi jammer, deauth ya card cloning nahi hai.
