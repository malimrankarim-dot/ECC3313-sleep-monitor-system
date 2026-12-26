#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const int SDA_PIN = 6, SCL_PIN = 7, POT_PIN = 2, MIC_PIN = 3;
const int LEDS[5] = {18, 19, 20, 21, 22};   // MPU, BH1750, AHT21, MAX30102, KY-037
const char *NAMES[5] = {"MPU6050", "BH1750", "AHT21", "MAX30102", "KY-037"};
const uint8_t ADDR[4] = {0x68, 0x23, 0x38, 0x57};
const uint8_t MPU = 0x68, BH = 0x23, AHT = 0x38, MAXS = 0x57;
const uint32_t NO_CONTACT = 20000;

Adafruit_SSD1306 oled(128, 64, &Wire, -1, 400000, 400000);
bool oledOk = false;
const int POT_MAX = 3200;   // highest reading your pot reliably reaches
int sel = 0;
char line1[32], line2[32];

// pulse detection
float dc = 0, smooth = 0, bpm = 0;
bool finger = false, above = false;
uint32_t sampleNo = 0, lastBeat = 0;

void cmd(uint8_t dev, const uint8_t *d, size_t n) {
  Wire.beginTransmission(dev);
  Wire.write(d, n);
  Wire.endTransmission();
}

void writeReg(uint8_t dev, uint8_t reg, uint8_t val) {
  uint8_t d[2] = {reg, val};
  cmd(dev, d, 2);
}

bool readRegs(uint8_t dev, uint8_t reg, uint8_t *buf, size_t len) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(dev, len) != len) return false;
  for (size_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

bool present(uint8_t dev) {
  Wire.beginTransmission(dev);
  return Wire.endTransmission() == 0;
}

void initMax() {
  writeReg(MAXS, 0x09, 0x40);   // reset
  delay(100);
  writeReg(MAXS, 0x08, 0x50);
  writeReg(MAXS, 0x0A, 0x27);
  writeReg(MAXS, 0x0C, 0x24);
  writeReg(MAXS, 0x0D, 0x24);
  writeReg(MAXS, 0x04, 0x00);
  writeReg(MAXS, 0x05, 0x00);
  writeReg(MAXS, 0x06, 0x00);
  writeReg(MAXS, 0x09, 0x03);   // red + IR mode
}

// restart the sensor if it has dropped out of red + IR mode
void checkMax() {
  uint8_t mode;
  if (readRegs(MAXS, 0x09, &mode, 1) && mode != 0x03) {
    Serial.println("MAX30102 reset, restarting it");
    finger = false;
    bpm = 0;
    initMax();
  }
}

void initSensors() {
  writeReg(MPU, 0x6B, 0x00);

  uint8_t on = 0x01, mode = 0x10;
  cmd(BH, &on, 1);
  cmd(BH, &mode, 1);

  uint8_t cal[3] = {0xBE, 0x08, 0x00};
  cmd(AHT, cal, 3);

  initMax();
}

void updatePulse() {
  uint8_t wr, rd, b[6];
  if (!readRegs(MAXS, 0x04, &wr, 1) || !readRegs(MAXS, 0x06, &rd, 1)) return;
  int count = (wr - rd) & 0x1F;

  while (count--) {
    if (!readRegs(MAXS, 0x07, b, 6)) return;
    uint32_t ir = (((uint32_t)b[3] << 16) | ((uint32_t)b[4] << 8) | b[5]) & 0x3FFFF;
    sampleNo++;                       // 25 samples per second

    if (ir < NO_CONTACT) {
      finger = false;
      bpm = 0;
      continue;
    }
    if (!finger) {
      dc = ir;
      smooth = 0;
      lastBeat = 0;
      above = false;
      finger = true;
    }
    dc += 0.05 * (ir - dc);
    smooth += 0.4 * ((dc - ir) - smooth);

    if (!above && smooth > 50) {
      above = true;
      uint32_t gap = sampleNo - lastBeat;
      if (gap >= 8) {                 // ignore beats faster than ~190 bpm
        if (lastBeat && gap <= 38) {  // 40 bpm and up
          float now = 1500.0 / gap;
          bpm = bpm ? 0.7 * bpm + 0.3 * now : now;
        }
        lastBeat = sampleNo;
      }
    } else if (above && smooth < 0) {
      above = false;
    }
  }
}

void readSelected() {
  uint8_t b[7];
  line2[0] = '\0';

  if (sel < 4 && !present(ADDR[sel])) {   // KY-037 is analog
    strcpy(line1, "Not found");
    return;
  }

  if (sel == 0) {
    if (!readRegs(MPU, 0x3B, b, 6)) return;
    float a[3];
    for (int i = 0; i < 3; i++)
      a[i] = (int16_t)((b[2 * i] << 8) | b[2 * i + 1]) / 16384.0;
    snprintf(line1, sizeof(line1), "X%.2f Y%.2f", a[0], a[1]);
    snprintf(line2, sizeof(line2), "Z%.2f g", a[2]);
  } else if (sel == 1) {
    if (Wire.requestFrom(BH, (size_t)2) != 2) return;
    uint16_t raw = Wire.read() << 8;
    raw |= Wire.read();
    snprintf(line1, sizeof(line1), "%.1f lux", raw / 1.2);
  } else if (sel == 2) {
    uint8_t trig[3] = {0xAC, 0x33, 0x00};
    cmd(AHT, trig, 3);
    delay(80);
    if (Wire.requestFrom(AHT, (size_t)7) != 7) return;
    for (int i = 0; i < 7; i++) b[i] = Wire.read();
    if (b[0] & 0x80) return;
    uint32_t h = ((uint32_t)b[1] << 12) | ((uint32_t)b[2] << 4) | (b[3] >> 4);
    uint32_t t = ((uint32_t)(b[3] & 0x0F) << 16) | ((uint32_t)b[4] << 8) | b[5];
    snprintf(line1, sizeof(line1), "%.1f C", t * 200.0 / 1048576.0 - 50.0);
    snprintf(line2, sizeof(line2), "%.1f %%RH", h * 100.0 / 1048576.0);
  } else if (sel == 3) {
    if (!finger) strcpy(line1, "No contact");
    else if (bpm == 0) strcpy(line1, "Measuring");
    else snprintf(line1, sizeof(line1), "%.0f BPM", bpm);
  } else {
    // sound level = peak-to-peak swing over 50 ms
    int lo = 4095, hi = 0;
    uint32_t start = millis();
    while (millis() - start < 50) {
      int v = analogRead(MIC_PIN);
      lo = min(lo, v);
      hi = max(hi, v);
    }
    snprintf(line1, sizeof(line1), "Level %d", hi - lo);
  }
}

void report(Print &out) {
  out.printf("[%s] %s %s\n", NAMES[sel], line1, line2);
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial0.begin(115200);
#endif
  delay(2000);

  for (int pin : LEDS) pinMode(pin, OUTPUT);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  oledOk = present(0x3C) &&
           oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  initSensors();
}

void loop() {
  updatePulse();

  // potentiometer: five zones with a margin to stop flickering
  long total = 0;
  for (int i = 0; i < 16; i++) total += analogRead(POT_PIN);
  int pot = min((int)(total / 16), POT_MAX);
  int zone = constrain(pot * 5 / (POT_MAX + 1), 0, 4);
  if (zone != sel && abs(pot - (2 * sel + 1) * POT_MAX / 10) > POT_MAX / 10 + 80) {
    sel = zone;
    strcpy(line1, "Reading");
    line2[0] = '\0';
  }
  for (int i = 0; i < 5; i++) digitalWrite(LEDS[i], i == sel);

  static uint32_t last = 0;
  if (millis() - last < 500) return;
  last = millis();

  checkMax();

  readSelected();
  report(Serial);
#if ARDUINO_USB_CDC_ON_BOOT
  report(Serial0);
#endif

  if (oledOk) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.println(NAMES[sel]);
    oled.setTextSize(strlen(line1) <= 10 ? 2 : 1);
    oled.setCursor(0, 20);
    oled.print(line1);
    oled.setCursor(0, 44);
    oled.print(line2);
    oled.display();
  }
}