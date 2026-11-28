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
const int pinBuzzer = 4;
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

// Easter Egg: numero di aperture che fa partire la canzoncina
const unsigned int easterEggTarget = 10;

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
  lcd.print("Chiuso | AP:");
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

void playStartupBuzz()
{
  Serial.println(F("[INIT] Buzz di avvio completato"));
  digitalWrite(pinLedBlue, HIGH);
  tone(pinBuzzer, 660, 90);
  delay(120);
  digitalWrite(pinLedBlue, LOW);
  tone(pinBuzzer, 880, 120);
  delay(140);
  noTone(pinBuzzer);
}

void playEasterEggSong()
{
  Serial.println(F("[EASTER EGG] Marcia Imperiale estesa sbloccata!"));

  lcd.setCursor(0, 0);
  lcd.print("LATO OSCURO BIN ");
  lcd.setCursor(0, 1);
  lcd.print("Apertura #");
  lcd.print(aperture);
  lcd.print("    ");

  // Spegni rosso e blu all'inizio così resta solo il verde a ritmo di musica
  digitalWrite(pinLedRed, LOW);
  digitalWrite(pinLedBlue, LOW);

  // Frequenze note (Hz) - 0 = pausa
  const int melody[] = {
      // Tema principale (1)
      392, 0, 392, 0, 392, 0, 311, 466,
      392, 0, 311, 466, 392, 0,

      // Tema principale (2)
      587, 0, 587, 0, 587, 0, 622, 466,
      370, 0, 311, 466, 392, 0,

      // Sezione estesa (ottava alta e discesa cromatica)
      784, 0, 392, 0, 392, 0, 784, 0, 740, 698,
      659, 622, 659, 0, 415, 554, 0, 523, 494,
      466, 440, 466, 0, 311, 370, 0, 311, 466, 392, 0};

  // Durate (ms)
  const int durations[] = {
      // Tema principale (1)
      360, 80, 360, 80, 360, 80, 260, 120,
      360, 80, 260, 120, 420, 180,

      // Tema principale (2)
      360, 80, 360, 80, 360, 80, 260, 120,
      360, 80, 260, 120, 460, 200,

      // Sezione estesa
      360, 80, 260, 120, 360, 80, 360, 80, 260, 120,
      140, 120, 360, 140, 140, 340, 120, 260, 120,
      140, 120, 360, 140, 140, 340, 120, 260, 120, 460, 200};

  const int notesCount = sizeof(melody) / sizeof(melody[0]);

  for (int i = 0; i < notesCount; i++)
  {
    if (melody[i] > 0)
    {
      // Lampeggia il verde a ritmo di note
      digitalWrite(pinLedGreen, (i % 2 == 0) ? HIGH : LOW);
      tone(pinBuzzer, melody[i], durations[i]);
    }
    else
    {
      digitalWrite(pinLedGreen, LOW);
    }

    delay(durations[i] + 30);
    noTone(pinBuzzer);
  }

  // Ripristino finale per stato APERTO: Blu acceso, rosso e verde spenti
  digitalWrite(pinLedRed, LOW);
  digitalWrite(pinLedGreen, LOW);
  digitalWrite(pinLedBlue, HIGH);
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
  pinMode(pinBuzzer, OUTPUT);
  pinMode(pinTrig, OUTPUT);
  pinMode(pinEcho, INPUT);

  digitalWrite(pinLedRed, HIGH);
  digitalWrite(pinLedGreen, LOW);
  digitalWrite(pinLedBlue, LOW);
  Serial.println(F("[INIT] LED, buzzer e pin ultrasuoni configurati"));

  lcd.begin(16, 2);
  showClosedScreen();
  playStartupBuzz();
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

      if (aperture == easterEggTarget)
      {
        playEasterEggSong();
        showOpenScreen();
      }
      else
      {
        tone(pinBuzzer, 800, 200);
        showOpenScreen();
      }

      // Aggiorna lastSeenTime dopo la melodia così non si richiude subito
      lastSeenTime = millis();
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