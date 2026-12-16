#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// -------------------- LCD (I2C) --------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// -------------------- Servos & Pins --------------------
const int servoDelay = 250;
const int readDelay  = 5;
const int increment  = 10;

const int ServoXPin = 7;   // Pan
const int ServoYPin = 8;   // Tilt
const int solarPin  = A7;

Servo ServoX;
Servo ServoY;

// -------------------- Structures --------------------
struct SolarData {
  float voltage;
  int x;
  int y;
};

// -------------------- Voltage Reading --------------------
float getSolarVoltage() {
  float total = 0.0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(solarPin);
    delay(readDelay);
  }

  float average = total / 10.0;
  float voltage = average * (5.0 / 1023.0);   // ADC → volts
  return voltage * 2.0;                       // reverse voltage divider
}

// -------------------- Full Scan (Startup) --------------------
SolarData performFullScan() {
  SolarData bestReading;
  bestReading.voltage = 0.0;   // important initialisation
  bestReading.x = 0;
  bestReading.y = 0;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("STARTUP Scan...");

  Serial.println("=== STARTUP SCAN BEGIN ===");

  for (int x = 0; x <= 180; x += increment) {
    ServoX.write(x);
    delay(servoDelay);

    for (int y = 0; y <= 180; y += increment) {
      ServoY.write(y);
      delay(servoDelay);

      float voltage = getSolarVoltage();

      if (voltage > bestReading.voltage) {
        bestReading.voltage = voltage;
        bestReading.x = x;
        bestReading.y = y;
      }

      // LCD update (matches sequence diagram style)
      lcd.setCursor(0, 0);
      lcd.print("X:");
      lcd.print(x);
      lcd.print(" Y:");
      lcd.print(y);
      lcd.print("   ");

      lcd.setCursor(0, 1);
      lcd.print("STARTUP V:");
      lcd.print(voltage, 2);

      // Serial log
      Serial.print("Position X:");
      Serial.print(x);
      Serial.print(", Y:");
      Serial.print(y);
      Serial.print(", STARTUP V=");
      Serial.println(voltage, 2);
    }
  }

  Serial.println("=== STARTUP SCAN COMPLETE ===");
  return bestReading;
}

// -------------------- Local Scan around current position --------------------
SolarData performLocalScan(int currentX, int currentY) {
  SolarData bestReading;
  bestReading.voltage = 0.0;
  bestReading.x = currentX;
  bestReading.y = currentY;

  int xStart = constrain(currentX - increment, 0, 180);
  int xEnd   = constrain(currentX + increment, 0, 180);
  int yStart = constrain(currentY - increment, 0, 180);
  int yEnd   = constrain(currentY + increment, 0, 180);

  Serial.println("--- Local scan ---");

  for (int x = xStart; x <= xEnd; x += increment) {
    ServoX.write(x);
    delay(servoDelay);

    for (int y = yStart; y <= yEnd; y += increment) {
      ServoY.write(y);
      delay(servoDelay);

      float voltage = getSolarVoltage();

      if (voltage > bestReading.voltage) {
        bestReading.voltage = voltage;
        bestReading.x = x;
        bestReading.y = y;
      }

      Serial.print("Local X:");
      Serial.print(x);
      Serial.print(", Y:");
      Serial.print(y);
      Serial.print(", V=");
      Serial.println(voltage, 2);
    }
  }

  return bestReading;
}

// -------------------- Move & Display Best --------------------
void moveToBest(SolarData best, bool isStartup) {
  ServoX.write(best.x);
  ServoY.write(best.y);
  delay(servoDelay * 2);   // extra settle time

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("X:");
  lcd.print(best.x);
  lcd.print(" Y:");
  lcd.print(best.y);

  lcd.setCursor(0, 1);
  if (isStartup) {
    lcd.print("Best V:");
  } else {
    lcd.print("Track V:");
  }
  lcd.print(best.voltage, 2);

  if (isStartup) {
    Serial.print("Peak found - holding. Best V=");
    Serial.print(best.voltage, 2);
    Serial.print(" Pan=");
    Serial.print(best.x);
    Serial.print(" Tilt=");
    Serial.println(best.y);
    Serial.println("STARTUP CONCLUDED");
  } else {
    Serial.print("Tracking update: V=");
    Serial.print(best.voltage, 2);
    Serial.print(" X=");
    Serial.print(best.x);
    Serial.print(" Y=");
    Serial.println(best.y);
  }
}

// -------------------- Setup --------------------
void setup() {
  Serial.begin(9600);          // diagrams show 8600 (typo)
  Wire.begin();

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Solar Tracker");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  ServoX.attach(ServoXPin);
  ServoY.attach(ServoYPin);

  // Safe start position
  ServoX.write(0);
  ServoY.write(0);
  delay(1500);

  Serial.println("System initialised. Beginning startup scan.");
}

// -------------------- Main Loop --------------------
void loop() {
  // 1. Full startup scan
  SolarData best = performFullScan();
  moveToBest(best, true);

  // 2. Continuous tracking (local scans)
  while (true) {
    delay(900);   // as shown in sequence diagram (adjust as needed)

    SolarData localBest = performLocalScan(best.x, best.y);

    // Only move if we found something better
    if (localBest.voltage > best.voltage) {
      best = localBest;
      moveToBest(best, false);
    } else {
      Serial.println("No better position found. Holding.");
    }
  }
}
