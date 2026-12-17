#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// -------------------- lcd -----------------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ------------------- pins ------------------
const int servoDelay = 250;
const int readDelay  = 5;
const int increment  = 10;

const int ServoXPin = 7;   // pan
const int ServoYPin = 8;   // tilt
const int solarPin  = A7;
const int ssrPin    = 2;   // SSR controlling LCD power. Added to manage limited power more effectively.

Servo ServoX;
Servo ServoY;

// ------------------ structs -----------------
struct SolarData {
  float voltage;
  int x;
  int y;
};

// -------------------- LCD power control --------------------
void setLCDPower(bool on) {
  if (on) {
    digitalWrite(ssrPin, HIGH);   // SSR on -> LCD powered
    delay(500);                    // backpack needs time after being unpowered
    Wire.begin();
    delay(50);
    lcd.init();
    delay(50);
    lcd.init();                    // second init after a power cycle is more reliable
    lcd.display();
    lcd.backlight();
    lcd.clear();
    delay(50);
  } else {
    digitalWrite(ssrPin, LOW);    // SSR off -> LCD disconnected
    delay(50);
  }
}

// -------------------- Voltage Reading --------------------
float getSolarVoltage() {
  float total = 0.0;
  for (int i = 0; i < 10; i++) {
    total += analogRead(solarPin);
    delay(readDelay);
  }
  float average = total / 10.0;
  float voltage = average * (5.0 / 1023.0);
  return voltage * 2.0;
}

// -------------------- Full Scan (Startup) --------------------
SolarData performFullScan() {
  SolarData bestReading;
  bestReading.voltage = 0.0;
  bestReading.x = 0;
  bestReading.y = 0;

  setLCDPower(false);               // LCD off while servos move
  Serial.println("=== STARTUP SCAN BEGIN ===");

  for (int x = 0; x <= 180; x += increment) {
    ServoX.write(x);
    delay(servoDelay);

    for (int y = 0; y <= 90; y += increment) { // Prevents mechanical collisions between the 2 servos
      ServoY.write(y);
      delay(servoDelay);

      float voltage = getSolarVoltage();

      if (voltage > bestReading.voltage) {
        bestReading.voltage = voltage;
        bestReading.x = x;
        bestReading.y = y;
      }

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

// -------------------- local scan --------------------
SolarData performLocalScan(int currentX, int currentY) {
  SolarData bestReading;
  bestReading.voltage = 0.0;
  bestReading.x = currentX;
  bestReading.y = currentY;

  int xStart = constrain(currentX - increment, 0, 180);
  int xEnd   = constrain(currentX + increment, 0, 180);
  int yStart = constrain(currentY - increment, 0, 180);
  int yEnd   = constrain(currentY + increment, 0, 90); // Prevents mechanical collisions between the 2 servos

  setLCDPower(false);               // LCD off while servos move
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

// -------------------- move & display best --------------------
void moveToBest(SolarData best, bool isStartup) {
  ServoX.write(best.x);
  ServoY.write(best.y);
  delay(servoDelay * 2);            // servos still moving / settling

  // Servos are now stopped -> turn LCD on and show update
  setLCDPower(true);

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

// -------------------- Initialization --------------------
void setup() {
  Serial.begin(9600);
  Wire.begin();

  pinMode(ssrPin, OUTPUT);
  setLCDPower(true);                // LCD on for startup messages

  lcd.setCursor(0, 0);
  lcd.print("Solar Tracker");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  ServoX.attach(ServoXPin);
  ServoY.attach(ServoYPin);

  ServoX.write(0);
  ServoY.write(0);
  delay(1500);

  Serial.println("System initialised. Beginning startup scan.");
  // LCD will be turned off as soon as the first scan starts
}

// -------------------- main loop --------------------
void loop() {
  SolarData best = performFullScan();
  moveToBest(best, true);

  while (true) {
    delay(300000);                  // 5 min hold - LCD stays on

    SolarData localBest = performLocalScan(best.x, best.y);

    if (localBest.voltage > best.voltage) {
      best = localBest;
      moveToBest(best, false);      // turns LCD back on after move
    } else {
      // No movement needed - make sure LCD is on and show status
      setLCDPower(true);
      lcd.setCursor(0, 0);
      lcd.print("X:");
      lcd.print(best.x);
      lcd.print(" Y:");
      lcd.print(best.y);
      lcd.setCursor(0, 1);
      lcd.print("Hold V:");
      lcd.print(best.voltage, 2);
      Serial.println("No better position found. Holding.");
    }
  }
}
