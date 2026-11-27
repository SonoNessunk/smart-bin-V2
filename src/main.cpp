#include <Arduino.h>
#include <LiquidCrystal.h>
#include <Servo.h>

// LCD: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(12, 11, 10, 9, 8, 7);
Servo servo;

// Costanti PIN
const int pinServo = 6;
const int pinLedRed = A0;
const int pinLedGreen = A1;
const int pinLedBlue = A2;
const int pinBuzzer = 13;
const int pinTrig = 3;
const int pinEcho = 2;

// Angoli Servo
const int PosOpen = 150;
const int PosClose = 0;

// Sensore ultrasuoni
const int minDistance = 10;            // cm
const unsigned long closeDelay = 3000; // ms dopo che la mano si allontana
const unsigned long pulseTimeoutUs = 30000;
const unsigned long heartbeatIntervalMs = 1000;

bool isOpen = false;
unsigned int aperture = 0;
unsigned long lastSeenTime = 0;
unsigned long lastHeartbeatTime = 0;
unsigned long loopCounter = 0;

float readDistanceCm(long &rawDurationOut)
{
  digitalWrite(pinTrig, LOW);
  delayMicroseconds(2);
  digitalWrite(pinTrig, HIGH);
  delayMicroseconds(10);
  digitalWrite(pinTrig, LOW);

  rawDurationOut = pulseIn(pinEcho, HIGH, pulseTimeoutUs);
  if (rawDurationOut == 0)
  {
    return -1.0f;
  }
  return rawDurationOut / 58.31f;
}

void showClosedScreen()
{
  lcd.setCursor(0, 0);
  lcd.print("Indifferenziato ");
  lcd.setCursor(0, 1);
  lcd.print("Chiuso | Ap:");
  lcd.print(aperture);
  lcd.print("   ");
}

void showOpenScreen()
{
  lcd.setCursor(0, 0);
  lcd.print("Indifferenziato ");
  lcd.setCursor(0, 1);
  lcd.print("Aperto (");
  lcd.print(aperture);
  lcd.print(")     ");
}

void setup()
{
  Serial.begin(115200);
  delay(200);

  Serial.println(F("\n[BOOT] Avvio Cestino Smart - ELEGOO UNO R3"));
  Serial.print(F("[BOOT] Stato iniziale pin ECHO (D2): "));
  Serial.println(digitalRead(pinEcho));

  servo.attach(pinServo, 500, 2500);
  servo.write(PosClose);
  Serial.println(F("[INIT] Servo collegato su D6 e portato a PosClose"));

  pinMode(pinLedRed, OUTPUT);
  pinMode(pinLedGreen, OUTPUT);
  pinMode(pinLedBlue, OUTPUT);
  pinMode(pinTrig, OUTPUT);
  pinMode(pinEcho, INPUT);

  digitalWrite(pinLedRed, HIGH);
  digitalWrite(pinLedGreen, LOW);
  digitalWrite(pinLedBlue, LOW);
  Serial.println(F("[INIT] LED e pin ultrasuoni configurati"));

  lcd.begin(16, 2);
  showClosedScreen();
  Serial.println(F("[INIT] LCD inizializzato. Loop avviato."));
}

void loop()
{
  loopCounter++;
  unsigned long now = millis();

  long rawDuration = 0;
  float distance = readDistanceCm(rawDuration);
  bool objectNear = (distance > 0.0f && distance < minDistance);

  // Heartbeat periodico ogni 1 secondo per verificare che il loop giri
  if (now - lastHeartbeatTime >= heartbeatIntervalMs)
  {
    lastHeartbeatTime = now;
    Serial.print(F("[HB t="));
    Serial.print(now);
    Serial.print(F("ms | loop="));
    Serial.print(loopCounter);
    Serial.print(F("] echo_us="));
    Serial.print(rawDuration);
    Serial.print(F(" | dist_cm="));
    if (distance < 0.0f)
    {
      Serial.print(F("TIMEOUT"));
    }
    else
    {
      Serial.print(distance, 1);
    }
    Serial.print(F(" | state="));
    Serial.print(isOpen ? F("OPEN") : F("CLOSED"));
    Serial.print(F(" | aperture="));
    Serial.println(aperture);
  }

  if (objectNear)
  {
    lastSeenTime = now;

    if (!isOpen)
    {
      isOpen = true;
      aperture++;
      Serial.print(F("[EVENT t="));
      Serial.print(now);
      Serial.print(F("ms] Oggetto rilevato ("));
      Serial.print(distance, 1);
      Serial.print(F(" cm) -> APERTURA #"));
      Serial.println(aperture);

      servo.write(PosOpen);
      digitalWrite(pinLedRed, LOW);
      digitalWrite(pinLedGreen, HIGH);
      tone(pinBuzzer, 800, 200);
      showOpenScreen();
      Serial.println(F("[ACT] Apertura completata"));
    }
  }
  else if (isOpen && (now - lastSeenTime >= closeDelay))
  {
    isOpen = false;
    Serial.print(F("[EVENT t="));
    Serial.print(now);
    Serial.print(F("ms] Tempo scaduto ("));
    Serial.print(closeDelay);
    Serial.println(F(" ms) -> CHIUSURA"));

    servo.write(PosClose);
    digitalWrite(pinLedRed, HIGH);
    digitalWrite(pinLedGreen, LOW);
    tone(pinBuzzer, 400, 200);
    showClosedScreen();
    Serial.println(F("[ACT] Chiusura completata"));
  }

  delay(100);
}