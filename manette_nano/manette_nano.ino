/* =============================================================================
   MANETTE DEPORTEE - Arduino Nano (sans LED adressable, uniquement LCD et joysticks)
   ============================================================================= */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <string.h>

// ---------- LIAISON SERIE ----------
const long LIAISON_BAUD = 9600;

// ---------- JOYSTICKS ----------
const uint8_t JOY_PIN[6] = {A0, A1, A2, A3, A6, A7};

// ---------- BOUTONS ----------
const uint8_t NB_BOUTONS = 10;
const uint8_t BOUTON_PIN[NB_BOUTONS] = {4, 5, 6, 7, 8, 9, 10, 11, 12, 2};

// ---------- ECRAN LCD ----------
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------- ENVOI PERIODIQUE ----------
unsigned long dernierEnvoi = 0;
const unsigned long ENVOI_INTERVALLE_MS = 30;

// ---------- RECEPTION ----------
char tamponLCD[40];
uint8_t tamponLCDLen = 0;

// ---------- LED TEMOIN (clignotement) ----------
unsigned long dernierClignote = 0;
bool etatLED = false;
const unsigned long CLIGNOTE_INTERVALLE_MS = 300;

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(LIAISON_BAUD);
  for (uint8_t i = 0; i < NB_BOUTONS; i++) pinMode(BOUTON_PIN[i], INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  lcd.init(); lcd.backlight();
  lcd.setCursor(0,0); lcd.print("Manette prete");
}

// ============================================================================
// LOOP
// ============================================================================
void loop() {
  envoyerEtatManette();
  recevoirCommandesLCD();
  gererLedTemoin();
}

// ============================================================================
// ENVOI VERS LA MEGA (avec inversion des joysticks 1 et 2)
// ============================================================================
void envoyerEtatManette() {
  if (millis() - dernierEnvoi < ENVOI_INTERVALLE_MS) return;
  dernierEnvoi = millis();

  uint16_t boutons = 0;
  for (uint8_t i = 0; i < NB_BOUTONS; i++) {
    if (digitalRead(BOUTON_PIN[i]) == HIGH) boutons |= (1 << i);
  }

  int raw[6];
  for (uint8_t i = 0; i < 6; i++) {
    raw[i] = analogRead(JOY_PIN[i]);
  }

  // Inversion des joysticks 1 et 2
  int envoyes[6];
  envoyes[0] = raw[2]; // J2X -> axe 1
  envoyes[1] = raw[3]; // J2Y -> axe 2
  envoyes[2] = raw[0]; // J1X -> axe 3
  envoyes[3] = raw[1]; // J1Y -> axe 4
  envoyes[4] = raw[4]; // J3X -> axe 5
  envoyes[5] = raw[5]; // J3Y -> axe 6

  Serial.print("J");
  for (uint8_t i = 0; i < 6; i++) {
    Serial.print(",");
    Serial.print(envoyes[i]);
  }
  Serial.print(",");
  Serial.println(boutons);
}

// ============================================================================
// RECEPTION DES COMMANDES LCD DEPUIS LA MEGA
// ============================================================================
void recevoirCommandesLCD() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      tamponLCD[tamponLCDLen] = '\0';
      traiterCommandeLCD(tamponLCD);
      tamponLCDLen = 0;
    } else if (c != '\r' && tamponLCDLen < sizeof(tamponLCD)-1) {
      tamponLCD[tamponLCDLen++] = c;
    }
  }
}

void traiterCommandeLCD(const char* ligne) {
  if (ligne[0] != 'L' || ligne[1] != ',') return;
  const char* apresVirgule = ligne + 2;
  const char* separateur = strchr(apresVirgule, '|');
  if (!separateur) return;
  char l1[17], l2[17];
  size_t lenL1 = separateur - apresVirgule;
  if (lenL1 > 16) lenL1 = 16;
  strncpy(l1, apresVirgule, lenL1); l1[lenL1] = '\0';
  strncpy(l2, separateur + 1, 16); l2[16] = '\0';
  lcd.setCursor(0,0); lcd.print(l1); for (int i=strlen(l1); i<16; i++) lcd.print(' ');
  lcd.setCursor(0,1); lcd.print(l2); for (int i=strlen(l2); i<16; i++) lcd.print(' ');
}

// ============================================================================
// LED TEMOIN (clignotement lent)
// ============================================================================
void gererLedTemoin() {
  if (millis() - dernierClignote < CLIGNOTE_INTERVALLE_MS) return;
  dernierClignote = millis();
  etatLED = !etatLED;
  digitalWrite(LED_BUILTIN, etatLED);
}