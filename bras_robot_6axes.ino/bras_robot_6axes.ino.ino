/* =============================================================================
   BRAS ROBOTIQUE 6 AXES - PROGRAMME PRINCIPAL (Arduino MEGA 2560)
   Version avec animation de démarrage (ROUGE→VERT→BLEU→BLANC) sur la LED
   ============================================================================= */

#include <AccelStepper.h>
#include <Servo.h>
#include <EEPROM.h>
#include <string.h>
#include <stdio.h>
#include <Adafruit_NeoPixel.h>

// ============================================================================
// CONFIGURATION GÉNÉRALE
// ============================================================================
#define NB_AXES     6
#define NB_SEQ_MAX  20

// ---------- BROCHES MOTEURS ----------
const uint8_t STEP_PIN[NB_AXES]   = {22, 24, 26, 28, 30, 32};
const uint8_t DIR_PIN[NB_AXES]    = {23, 25, 27, 29, 31, 33};
const uint8_t ENABLE_PIN[NB_AXES] = {44, 45, 46, 47, 48, 49};
const bool ENABLE_ACTIF_BAS = true;

// ---------- PINCE ----------
const uint8_t SERVO_PIN = 9;
const int PINCE_OUVERTE_ANGLE = 180;
const int PINCE_FERMEE_ANGLE  = 60;

// ---------- JOYSTICKS ----------
const int JOY_CENTRE     = 512;
const int JOY_ZONE_MORTE = 40;

// ---------- VITESSE ----------
const float VITESSE_CROISIERE = 3000.0;

// ---------- ULTRASON ----------
const uint8_t TRIG_PIN = 42;
const uint8_t ECHO_PIN = 43;

// ---------- SÉCURITÉ ----------
const bool SECURITE_ANTICOLLISION = false;
const unsigned int DISTANCE_RALENTISSEMENT_CM = 20;
const unsigned int DISTANCE_VITESSE_MIN_CM = 5;
const float FACTEUR_VITESSE_MIN = 0.15;

// ---------- VITESSES ----------
const float VITESSE_MIN = 400.0;
const float ACCEL_AUTO  = 2000.0;

// ---------- SÉQUENCE ----------
const unsigned long SEQUENCE_PAUSE_MS = 1500;

// ---------- BUTEES ----------
const float PAS_PAR_TOUR[NB_AXES] = {30720, 30720, 30720, 30720, 30720, 30720};
const float LIMITE_AXE_DEG[NB_AXES] = {360, 180, 290, 360, 360, 360};

// ---------- AFFICHAGE ----------
const unsigned int DISTANCE_AFFICHAGE_SEUIL_CM = 40;

// ============================================================================
// BUZZER - CONFIGURATION (ACTIF)
// ============================================================================
const uint8_t BUZZER_PIN = 40;
const bool SON_ACTIF = true;
const bool SON_RADAR_ACTIF = false;
const bool BUZZER_PASSIF = false;
const uint8_t BUZZER_VOLUME = 50;

const unsigned int FREQ_BOUTON_HZ   = 2000;
const unsigned int DUREE_BOUTON_MS  = 40;
const unsigned int FREQ_BUTEE_HZ    = 600;
const unsigned int DUREE_BUTEE_MS   = 80;
const unsigned int FREQ_STOP_SERIE_HZ    = 1500;
const unsigned int DUREE_STOP_SERIE_MS   = 30;
const unsigned int INTERVALLE_STOP_DEBUT_MS = 400;
const unsigned int INTERVALLE_STOP_FIN_MS   = 120;
const unsigned int FREQ_STOP_CONFIRME_HZ   = 900;
const unsigned int DUREE_STOP_CONFIRME_MS  = 300;
const unsigned int FREQ_PHOTO_SERIE_HZ     = 2200;
const unsigned int DUREE_PHOTO_SERIE_MS    = 30;
const unsigned int INTERVALLE_PHOTO_MS     = 300;
const unsigned int FREQ_PHOTO_CONFIRME_HZ  = 1800;
const unsigned int DUREE_PHOTO_CONFIRME_MS = 250;
const unsigned int FREQ_RADAR_HZ = 1200;
const unsigned int DUREE_RADAR_MS = 20;
const unsigned int INTERVALLE_RADAR_LOIN_MS = 500;
const unsigned int INTERVALLE_RADAR_PRES_MS = 100;

// ============================================================================
// EEPROM
// ============================================================================
const int EEPROM_ADR_MAGIC     = 0;
const int EEPROM_ADR_NBPOS     = 1;
const int EEPROM_ADR_POSITION0 = 2;
const int EEPROM_ADR_SEQUENCE  = 26;
const int EEPROM_ADR_PINCE     = 506;
const byte EEPROM_MAGIC        = 0xA5;

// ============================================================================
// LIAISONS
// ============================================================================
const long LIAISON_ESP32_BAUD = 9600;
const unsigned long PHOTO_TIMEOUT_MS = 4000;
const long LIAISON_MANETTE_BAUD = 9600;
const unsigned long MANETTE_TIMEOUT_MS = 500;
const uint8_t LED_ALERTE_LIEN = 51;

// ============================================================================
// SUIVI HUMAIN
// ============================================================================
const uint8_t AXE_SUIVI_HORIZONTAL = 0;
const uint8_t AXE_SUIVI_VERTICAL   = 3;
const int SUIVI_ZONE_MORTE_HORIZONTAL = 14;
const float VITESSE_SUIVI_MIN_HORIZONTAL = 400.0;
const float VITESSE_SUIVI_MAX_HORIZONTAL = 2000.0;
const int SUIVI_ZONE_MORTE_VERTICAL = 18;
const float VITESSE_SUIVI_MIN_VERTICAL = 200.0;
const float VITESSE_SUIVI_MAX_VERTICAL = 1500.0;
const unsigned long SUIVI_TIMEOUT_MS = 600;
const int SUIVI_SENS_HORIZONTAL = -1;
const int SUIVI_SENS_VERTICAL   = 1;

// ============================================================================
// SENS DES AXES (1 = normal, -1 = inversé)
// ============================================================================
const int AXE_SENS[NB_AXES] = {-1, 1, 1, -1, 1, 1};

// ============================================================================
// LED ADRESSABLE (pilotée directement par le Mega sur broche A6)
// ============================================================================
#define LED_PIN     A6
#define LED_COUNT   1
const uint8_t LED_BRIGHTNESS = 60;
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// ============================================================================
// GESTION DES CLIGNOTEMENTS
// ============================================================================
bool blancClignotantActif = false;
bool etatBlanc = false;
unsigned long dernierChangementBlanc = 0;
const unsigned long PERIODE_BLANC_MS = 500;

bool vertClignotantActif = false;
bool etatVert = false;
unsigned long prochainChangementVert = 0;
const unsigned long PERIODE_VERT_MS = 300;

bool appuiLongEnCours = false;

// ============================================================================
// OBJETS GLOBAUX
// ============================================================================
AccelStepper stepper[NB_AXES] = {
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[0], DIR_PIN[0]),
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[1], DIR_PIN[1]),
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[2], DIR_PIN[2]),
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[3], DIR_PIN[3]),
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[4], DIR_PIN[4]),
  AccelStepper(AccelStepper::DRIVER, STEP_PIN[5], DIR_PIN[5]),
};

Servo pince;

long sequence[NB_SEQ_MAX][NB_AXES];
int sequencePinceAngle[NB_SEQ_MAX];
int nbPositionsEnregistrees = 0;
long position0[NB_AXES] = {0, 0, 0, 0, 0, 0};

bool demandeArret = false;
bool buteeEtaitDeclenchee = false;
bool cibleEtaitHorsPortee = false;

// ---------- LCD ----------
unsigned long lcdMessageJusqua = 0;
unsigned long dernierRafraichissementIdle = 0;
bool messageFixeActif = false;

// ---------- BOUTONS ----------
struct Bouton {
  bool etatStable;
  bool dernierEtatLu;
  unsigned long dernierChangement;
};
enum { I_SAUVER = 0, I_LIRE, I_STOP, I_MAJHOME, I_GOHOME, I_OUVRIR, I_FERMER, I_SUIVI, I_PHOTO, I_FLASH };
#define NB_BOUTONS 10
Bouton boutons[NB_BOUTONS] = {
  {HIGH, HIGH, 0}, {HIGH, HIGH, 0}, {HIGH, HIGH, 0},
  {HIGH, HIGH, 0}, {HIGH, HIGH, 0}, {HIGH, HIGH, 0},
  {HIGH, HIGH, 0}, {HIGH, HIGH, 0}, {HIGH, HIGH, 0},
  {HIGH, HIGH, 0}
};
const unsigned long DEBOUNCE_MS = 60;

// ---------- APPUI LONG STOP ----------
const unsigned long STOP_APPUI_LONG_MS = 3000;
unsigned long stopAppuiDebut = 0;
unsigned long dernierBipStopLong = 0;
bool stopLongDeclenche = false;
bool stopAvertissementAffiche = false;
bool stopWasPressed = false;

// ---------- PINCE ----------
int pinceAngleActuel = PINCE_OUVERTE_ANGLE;
int pinceAngleCible   = PINCE_OUVERTE_ANGLE;
unsigned long dernierPasPince = 0;
const unsigned long PINCE_PAS_MS = 15;
int pinceDirectionPrecedente = 0;

// ---------- ULTRASON ----------
unsigned long dernierMesureUS = 0;
const unsigned long US_INTERVALLE_MS = 150;
long distanceCM = -1;

// ---------- SUIVI ----------
bool suiviHumainActif = false;
bool cibleDetectee = false;
int suiviOffsetX = 0;
int suiviOffsetY = 0;
unsigned long dernierPaquetSuivi = 0;
char tamponSuivi[24];
uint8_t tamponSuiviLen = 0;

// ---------- FLASH ----------
bool flashActif = false;

// ---------- MANETTE ----------
int derniereLectureJoystick[NB_AXES] = {512, 512, 512, 512, 512, 512};
uint16_t boutonsBrut = 0x3FF;
unsigned long dernierPaquetManette = 0;
char tamponManette[40];
uint8_t tamponManetteLen = 0;

// ---------- PROTECTION CONTRE LES FRONTS INTEMPESTIFS ----------
unsigned long dernierFrontAutorise = 0;
const unsigned long INTERVALLE_FRONT_MIN_MS = 200;

// ============================================================================
// PROTOTYPE
// ============================================================================
bool executerMouvementJusquaFin(const char* msgArretL1, const char* msgArretL2, bool gererPinceEnParallele = true);

// ============================================================================
// FONCTIONS LED
// ============================================================================
void setLED(uint8_t r, uint8_t g, uint8_t b) {
  r = (uint8_t)((uint32_t)r * LED_BRIGHTNESS / 255);
  g = (uint8_t)((uint32_t)g * LED_BRIGHTNESS / 255);
  b = (uint8_t)((uint32_t)b * LED_BRIGHTNESS / 255);
  strip.setPixelColor(0, strip.Color(r, g, b));
  strip.show();
}

void activerBlancClignotant() {
  if (appuiLongEnCours) return;
  blancClignotantActif = true;
  etatBlanc = false;
  dernierChangementBlanc = millis() - PERIODE_BLANC_MS;
  vertClignotantActif = false;
  setLED(0, 0, 0);
}

void desactiverBlancClignotant() {
  blancClignotantActif = false;
  if (!appuiLongEnCours) setLED(0, 0, 0);
}

void gererClignotementBlanc() {
  if (!blancClignotantActif || appuiLongEnCours) return;
  if (millis() - dernierChangementBlanc >= PERIODE_BLANC_MS) {
    dernierChangementBlanc = millis();
    etatBlanc = !etatBlanc;
    if (etatBlanc) setLED(255, 255, 255);
    else setLED(0, 0, 0);
  }
}

void activerVertClignotant() {
  if (appuiLongEnCours) return;
  vertClignotantActif = true;
  etatVert = false;
  prochainChangementVert = millis();
  blancClignotantActif = false;
  setLED(0, 0, 0);
}

void desactiverVertClignotant() {
  vertClignotantActif = false;
  if (!appuiLongEnCours) setLED(0, 0, 0);
}

void gererClignotementVert() {
  if (!vertClignotantActif || appuiLongEnCours) return;
  if (millis() - prochainChangementVert >= PERIODE_VERT_MS) {
    prochainChangementVert = millis();
    etatVert = !etatVert;
    if (etatVert) setLED(0, 255, 0);
    else setLED(0, 0, 0);
  }
}

void activerRougeFlash(unsigned long dureeMs = 500) {
  if (appuiLongEnCours) return;
  blancClignotantActif = false;
  vertClignotantActif = false;
  setLED(255, 0, 0);
  delay(dureeMs);
  setLED(0, 0, 0);
}

void activerVertFlash(unsigned long dureeMs = 500) {
  if (appuiLongEnCours) return;
  blancClignotantActif = false;
  vertClignotantActif = false;
  setLED(0, 255, 0);
  delay(dureeMs);
  setLED(0, 0, 0);
}

void activerBleuFixe() {
  if (appuiLongEnCours) return;
  blancClignotantActif = false;
  vertClignotantActif = false;
  setLED(0, 0, 255);
}

void activerAppuiLongLED() {
  appuiLongEnCours = true;
  blancClignotantActif = false;
  vertClignotantActif = false;
}

void desactiverAppuiLongLED() {
  appuiLongEnCours = false;
  setLED(0, 0, 0);
}

// ============================================================================
// ANIMATION DE DÉMARRAGE
// ============================================================================
void animerDemarrage(unsigned long dureeMs) {
  unsigned long debut = millis();
  unsigned long fin = debut + dureeMs;
  // Messages alternés toutes les 1,2s
  unsigned long dernierChangementMessage = 0;
  const unsigned long INTERVALLE_MESSAGE = 1200;
  bool afficherAxe = true;
  // Premier message
  ecrireLCD("Axes a la pos.0", "avant de bouger");
  dernierChangementMessage = millis();

  while (millis() < fin) {
    // Changement de message
    if (millis() - dernierChangementMessage > INTERVALLE_MESSAGE) {
      dernierChangementMessage = millis();
      afficherAxe = !afficherAxe;
      if (afficherAxe) {
        ecrireLCD("Axes a la pos.0", "avant de bouger");
      } else {
        ecrireLCD("Bras robotique", "Demarrage...");
      }
    }

    // Calcul de la couleur progressive
    unsigned long ecoule = millis() - debut;
    float p = (float)ecoule / dureeMs; // 0..1
    uint8_t r, g, b;
    if (p < 0.33) {
      // ROUGE -> VERT
      float t = p / 0.33;
      r = (uint8_t)(255 * (1 - t));
      g = (uint8_t)(255 * t);
      b = 0;
    } else if (p < 0.66) {
      // VERT -> BLEU
      float t = (p - 0.33) / 0.33;
      r = 0;
      g = (uint8_t)(255 * (1 - t));
      b = (uint8_t)(255 * t);
    } else {
      // BLEU -> BLANC
      float t = (p - 0.66) / 0.34;
      r = (uint8_t)(255 * t);
      g = (uint8_t)(255 * t);
      b = 255;
    }
    setLED(r, g, b);
    delay(20);
  }

  // Fin de l'animation, on éteint
  setLED(0, 0, 0);
}

// ============================================================================
// BUZZER
// ============================================================================
void jouerBip(unsigned int frequenceHz, unsigned int dureeMs) {
  if (!SON_ACTIF || frequenceHz == 0 || dureeMs == 0) return;
  if (!BUZZER_PASSIF) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(dureeMs);
    digitalWrite(BUZZER_PIN, LOW);
    return;
  }
  unsigned long periodeUs = 1000000UL / frequenceHz;
  unsigned int volumeEffectif = constrain(BUZZER_VOLUME, 10, 90);
  unsigned long tempsHautUs = periodeUs * volumeEffectif / 100;
  unsigned long tempsBasUs = periodeUs - tempsHautUs;
  if (tempsHautUs < 1) tempsHautUs = 1;
  if (tempsBasUs < 1) tempsBasUs = 1;
  unsigned long finBip = millis() + dureeMs;
  while (millis() < finBip) {
    digitalWrite(BUZZER_PIN, HIGH);
    delayMicroseconds(tempsHautUs);
    digitalWrite(BUZZER_PIN, LOW);
    delayMicroseconds(tempsBasUs);
  }
}

unsigned long dernierBipRadar = 0;
void gererBipRadar() {
  if (!SON_ACTIF || !SON_RADAR_ACTIF) return;
  if (distanceCM < 0 || distanceCM >= (long)DISTANCE_RALENTISSEMENT_CM) return;
  long d = constrain(distanceCM, (long)DISTANCE_VITESSE_MIN_CM, (long)DISTANCE_RALENTISSEMENT_CM);
  unsigned long intervalle = map(d, DISTANCE_VITESSE_MIN_CM, DISTANCE_RALENTISSEMENT_CM,
                                  INTERVALLE_RADAR_PRES_MS, INTERVALLE_RADAR_LOIN_MS);
  if (millis() - dernierBipRadar >= intervalle) {
    dernierBipRadar = millis();
    jouerBip(FREQ_RADAR_HZ, DUREE_RADAR_MS);
  }
}

// ============================================================================
// MOTEURS
// ============================================================================
void activerMoteurs(bool actif) {
  for (uint8_t i = 0; i < NB_AXES; i++) {
    if (ENABLE_ACTIF_BAS) {
      digitalWrite(ENABLE_PIN[i], actif ? LOW : HIGH);
    } else {
      digitalWrite(ENABLE_PIN[i], actif ? HIGH : LOW);
    }
  }
}

// ============================================================================
// VITESSE, BUTEES, JOYSTICKS
// ============================================================================
float mapFloat(float x, float xMin, float xMax, float yMin, float yMax) {
  return (x - xMin) * (yMax - yMin) / (xMax - xMin) + yMin;
}

float facteurSecuriteDistance() {
  if (!SECURITE_ANTICOLLISION || distanceCM < 0 || distanceCM >= (long)DISTANCE_RALENTISSEMENT_CM) return 1.0;
  if (distanceCM <= (long)DISTANCE_VITESSE_MIN_CM) return FACTEUR_VITESSE_MIN;
  return mapFloat(distanceCM, DISTANCE_VITESSE_MIN_CM, DISTANCE_RALENTISSEMENT_CM, FACTEUR_VITESSE_MIN, 1.0);
}

void appliquerVitesseMax() {
  float vmax = VITESSE_CROISIERE * facteurSecuriteDistance();
  for (uint8_t i = 0; i < NB_AXES; i++) stepper[i].setMaxSpeed(vmax);
}

long limiteEnPas(uint8_t axe) {
  return (long)(LIMITE_AXE_DEG[axe] / 360.0 * PAS_PAR_TOUR[axe] / 2.0);
}
long positionMin(uint8_t axe) { return position0[axe] - limiteEnPas(axe); }
long positionMax(uint8_t axe) { return position0[axe] + limiteEnPas(axe); }

void gererJoysticks() {
  lireDonneesSuivi();
  float facteurSecu = facteurSecuriteDistance();
  bool buteeDeclenchee = false;
  uint8_t axeButee = 0;
  bool cibleHorsPortee = suiviHumainActif && (millis() - dernierPaquetSuivi > SUIVI_TIMEOUT_MS);
  bool lienManettePerdu = (millis() - dernierPaquetManette > MANETTE_TIMEOUT_MS);

  for (uint8_t i = 0; i < NB_AXES; i++) {
    bool axePiloteParSuivi = suiviHumainActif && (i == AXE_SUIVI_HORIZONTAL || i == AXE_SUIVI_VERTICAL);
    float vitesse = 0;

    if (axePiloteParSuivi) {
      if (!cibleHorsPortee && cibleDetectee) {
        bool suiviHorizontal = (i == AXE_SUIVI_HORIZONTAL);
        int offset = suiviHorizontal ? suiviOffsetX : suiviOffsetY;
        int sens   = suiviHorizontal ? SUIVI_SENS_HORIZONTAL : SUIVI_SENS_VERTICAL;
        int zoneMorte = suiviHorizontal ? SUIVI_ZONE_MORTE_HORIZONTAL : SUIVI_ZONE_MORTE_VERTICAL;
        float vitesseMin = suiviHorizontal ? VITESSE_SUIVI_MIN_HORIZONTAL : VITESSE_SUIVI_MIN_VERTICAL;
        float vitesseMax = suiviHorizontal ? VITESSE_SUIVI_MAX_HORIZONTAL : VITESSE_SUIVI_MAX_VERTICAL;
        offset *= sens;
        if (abs(offset) >= zoneMorte) {
          vitesse = mapFloat(abs(offset), zoneMorte, 100, vitesseMin, vitesseMax);
          vitesse = constrain(vitesse, vitesseMin, vitesseMax);
          if (offset < 0) vitesse = -vitesse;
        }
      }
      vitesse *= facteurSecu;
    } else if (!lienManettePerdu) {
      int lecture = derniereLectureJoystick[i];
      int ecart = lecture - JOY_CENTRE;
      if (abs(ecart) >= JOY_ZONE_MORTE) {
        int ecartUtile = abs(ecart) - JOY_ZONE_MORTE;
        int ecartMax = JOY_CENTRE - JOY_ZONE_MORTE;
        vitesse = mapFloat(ecartUtile, 0, ecartMax, VITESSE_MIN, VITESSE_CROISIERE);
        vitesse = constrain(vitesse, VITESSE_MIN, VITESSE_CROISIERE);
        if (ecart < 0) vitesse = -vitesse;
        vitesse *= facteurSecu;
      }
    }

    vitesse *= AXE_SENS[i];

    long posActuelle = stepper[i].currentPosition();
    if (vitesse > 0 && posActuelle >= positionMax(i)) { vitesse = 0; buteeDeclenchee = true; axeButee = i+1; }
    else if (vitesse < 0 && posActuelle <= positionMin(i)) { vitesse = 0; buteeDeclenchee = true; axeButee = i+1; }

    stepper[i].setSpeed(vitesse);
    stepper[i].runSpeed();
  }

  if (buteeDeclenchee) {
    if (!buteeEtaitDeclenchee) jouerBip(FREQ_BUTEE_HZ, DUREE_BUTEE_MS);
    char ligne2[17]; snprintf(ligne2, sizeof(ligne2), "Axe %d", axeButee);
    afficherMessageTemporaire("Butee atteinte", ligne2, 800);
  } else if (cibleHorsPortee) {
    if (!cibleEtaitHorsPortee && lcdMessageJusqua == 0 && !messageFixeActif) {
      afficherMessageTemporaire("Suivi humain", "Cible perdue", 300);
    }
  }
  buteeEtaitDeclenchee = buteeDeclenchee;
  cibleEtaitHorsPortee = cibleHorsPortee;
}

// ============================================================================
// SUIVI HUMAIN - RÉCEPTION
// ============================================================================
void lireDonneesSuivi() {
  while (Serial2.available()) {
    char c = Serial2.read();
    if (c == '\n') { tamponSuivi[tamponSuiviLen] = '\0'; traiterLigneSuivi(tamponSuivi); tamponSuiviLen = 0; }
    else if (c != '\r' && tamponSuiviLen < sizeof(tamponSuivi)-1) tamponSuivi[tamponSuiviLen++] = c;
  }
}
void traiterLigneSuivi(const char* ligne) {
  if (strncmp(ligne, "T,NONE", 6) == 0) { cibleDetectee = false; dernierPaquetSuivi = millis(); return; }
  if (ligne[0] == 'T' && ligne[1] == ',') {
    int x, y; if (sscanf(ligne+2, "%d,%d", &x, &y) == 2) { suiviOffsetX=x; suiviOffsetY=y; cibleDetectee=true; dernierPaquetSuivi=millis(); }
  }
}

// ============================================================================
// LIAISON MANETTE - AVEC VALIDATION
// ============================================================================
void lireDonneesManette() {
  while (Serial3.available()) {
    char c = Serial3.read();
    if (c == '\n') {
      tamponManette[tamponManetteLen] = '\0';
      traiterLigneManette(tamponManette);
      tamponManetteLen = 0;
    } else if (c != '\r' && tamponManetteLen < sizeof(tamponManette)-1) {
      tamponManette[tamponManetteLen++] = c;
    }
  }
}

void traiterLigneManette(const char* ligne) {
  if (ligne[0] != 'J' || ligne[1] != ',') return;
  int j[NB_AXES], btns;
  if (sscanf(ligne+2, "%d,%d,%d,%d,%d,%d,%d", &j[0],&j[1],&j[2],&j[3],&j[4],&j[5],&btns) != 7) return;
  // Validation
  for (uint8_t i=0; i<NB_AXES; i++) if (j[i] < 0 || j[i] > 1023) return;
  if (btns < 0 || btns > 0x3FF) return;

  for (uint8_t i=0; i<NB_AXES; i++) derniereLectureJoystick[i] = j[i];
  boutonsBrut = (uint16_t)btns;
  dernierPaquetManette = millis();
}

void gererLedAlerteLien() {
  digitalWrite(LED_ALERTE_LIEN, (millis() - dernierPaquetManette > MANETTE_TIMEOUT_MS) ? HIGH : LOW);
}

// ============================================================================
// BOUTONS - VERSION ROBUSTE
// ============================================================================
bool frontDescendant(uint8_t indice) {
  Bouton &b = boutons[indice];
  bool lecture = (boutonsBrut >> indice) & 1;
  if (lecture != b.dernierEtatLu) b.dernierChangement = millis();
  bool front = false;
  if ((millis() - b.dernierChangement) > DEBOUNCE_MS) {
    if (lecture != b.etatStable) {
      b.etatStable = lecture;
      if (b.etatStable == LOW) {
        if (millis() - dernierFrontAutorise > INTERVALLE_FRONT_MIN_MS) {
          front = true;
          dernierFrontAutorise = millis();
        }
      }
    }
  }
  b.dernierEtatLu = lecture;
  return front;
}

void lireBoutons() {
  bool stopPressed = ((boutonsBrut >> I_STOP) & 1) == 0;

  if (stopPressed && !stopWasPressed) {
    stopWasPressed = true;
    jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS);
    arreterMouvementManuel();
    stopAppuiDebut = millis();
    stopLongDeclenche = false;
    stopAvertissementAffiche = false;
    if (!appuiLongEnCours) {
      setLED(255, 0, 0);
      delay(1000);
      setLED(0, 0, 0);
    }
    if (messageFixeActif) {
      messageFixeActif = false;
      lcdMessageJusqua = 0;
      afficherEcranAccueil();
    }
  }

  if (!stopPressed && stopWasPressed) {
    stopWasPressed = false;
    if (appuiLongEnCours) {
      desactiverAppuiLongLED();
      if (messageFixeActif) {
        messageFixeActif = false;
        lcdMessageJusqua = 0;
        afficherEcranAccueil();
      }
    }
    stopLongDeclenche = false;
    stopAvertissementAffiche = false;
  }

  if (stopPressed) {
    if (!stopLongDeclenche) {
      unsigned long duree = millis() - stopAppuiDebut;
      if (duree >= STOP_APPUI_LONG_MS) {
        stopLongDeclenche = true;
        jouerBip(FREQ_STOP_CONFIRME_HZ, DUREE_STOP_CONFIRME_MS);
        effacerSequence();
        setLED(255, 0, 0);
        delay(DUREE_STOP_CONFIRME_MS);
        setLED(0, 0, 0);
        if (messageFixeActif) {
          messageFixeActif = false;
          lcdMessageJusqua = 0;
          afficherEcranAccueil();
        }
        desactiverAppuiLongLED();
      } else if (duree >= 300) {
        if (!stopAvertissementAffiche) {
          stopAvertissementAffiche = true;
          afficherMessageFixe("Maintenir stop", "pour effacer");
          activerAppuiLongLED();
        }
        unsigned long intervalle = map(duree, 300, STOP_APPUI_LONG_MS,
                                        INTERVALLE_STOP_DEBUT_MS, INTERVALLE_STOP_FIN_MS);
        if (millis() - dernierBipStopLong >= intervalle) {
          dernierBipStopLong = millis();
          setLED(255, 0, 0);
          jouerBip(FREQ_STOP_SERIE_HZ, DUREE_STOP_SERIE_MS);
          setLED(0, 0, 0);
        }
      }
    }
    return;
  }

  if (frontDescendant(I_SAUVER)) { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); sauvegarderPosition(); }
  if (frontDescendant(I_LIRE))   { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); lireSequence(); }
  if (frontDescendant(I_MAJHOME)) { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); mettreAJourPosition0(); }
  if (frontDescendant(I_GOHOME))  { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); allerAPosition0(); }
  if (frontDescendant(I_SUIVI))   { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); basculerSuiviHumain(); }
  if (frontDescendant(I_PHOTO))   { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); prendrePhotoManuelle(); }
  if (frontDescendant(I_FLASH))   { jouerBip(FREQ_BOUTON_HZ, DUREE_BOUTON_MS); basculerFlash(); }
}

void arreterMouvementManuel() {
  for (uint8_t i=0; i<NB_AXES; i++) stepper[i].setSpeed(0);
  demandeArret = false;
  afficherMessageTemporaire("Arret", "mvt manuel", 1000);
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    desactiverVertClignotant();
    setLED(0,0,0);
  }
}

// ============================================================================
// SÉQUENCE
// ============================================================================
void sauvegarderPosition() {
  if (nbPositionsEnregistrees >= NB_SEQ_MAX) { afficherMessageTemporaire("Seq. pleine", "Max 20 pos.", 1500); return; }
  for (uint8_t i=0; i<NB_AXES; i++) sequence[nbPositionsEnregistrees][i] = stepper[i].currentPosition();
  sequencePinceAngle[nbPositionsEnregistrees] = pinceAngleCible;
  nbPositionsEnregistrees++;
  sauvegarderEEPROM();
  char ligne2[17]; snprintf(ligne2, sizeof(ligne2), "Pos %d/%d OK", nbPositionsEnregistrees, NB_SEQ_MAX);
  afficherMessageTemporaire("Enregistrement", ligne2, 1500);
  if (!appuiLongEnCours) activerRougeFlash(500);
}

void effacerSequence() {
  nbPositionsEnregistrees = 0;
  sauvegarderEEPROM();
  afficherMessageTemporaire("Sequence", "effacee", 1500);
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    desactiverVertClignotant();
    setLED(0,0,0);
  }
}

void lireSequence() {
  if (nbPositionsEnregistrees == 0) { afficherMessageTemporaire("Sequence", "vide !", 1500); return; }
  demandeArret = false;
  if (!appuiLongEnCours) activerBlancClignotant();
  while (true) {
    for (int p=0; p<nbPositionsEnregistrees; p++) {
      char ligne2[17]; snprintf(ligne2, sizeof(ligne2), "Position %d/%d", p+1, nbPositionsEnregistrees);
      afficherMessageFixe("Lecture seq.", ligne2);
      delay(150);
      afficherMessageFixe("Lecture seq.", ligne2);
      delay(50);
      appliquerVitesseMax();
      for (uint8_t i=0; i<NB_AXES; i++) {
        long cible = constrain(sequence[p][i], positionMin(i), positionMax(i));
        stepper[i].moveTo(cible);
      }
      if (!executerMouvementJusquaFin("Sequence", "stoppee", false)) {
        if (!appuiLongEnCours) {
          desactiverBlancClignotant();
          setLED(0,0,0);
        }
        return;
      }
      pinceAngleCible = sequencePinceAngle[p];
      if (!attendreFinMouvementPince()) {
        afficherMessageTemporaire("Sequence", "stoppee", 1500);
        if (!appuiLongEnCours) {
          desactiverBlancClignotant();
          setLED(0,0,0);
        }
        return;
      }
    }
    if (!attendrePauseSequence(SEQUENCE_PAUSE_MS)) {
      afficherMessageTemporaire("Sequence", "stoppee", 1500);
      if (!appuiLongEnCours) {
        desactiverBlancClignotant();
        setLED(0,0,0);
      }
      return;
    }
  }
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    setLED(0,0,0);
  }
}

bool attendrePauseSequence(unsigned long dureeMs) {
  afficherMessageFixe("Sequence", "Pause...");
  delay(150);
  unsigned long debut = millis();
  while (millis() - debut < dureeMs) {
    lireDonneesManette();
    gererPince();
    mesurerDistance();
    if (!appuiLongEnCours) gererClignotementBlanc();
    if (((boutonsBrut >> I_STOP) & 1) == 0) return false;
  }
  return true;
}

bool attendreFinMouvementPince() {
  while (pinceAngleActuel != pinceAngleCible) {
    gererPince();
    lireDonneesManette();
    if (!appuiLongEnCours) gererClignotementBlanc();
    if (((boutonsBrut >> I_STOP) & 1) == 0) return false;
  }
  return true;
}

// ============================================================================
// POSITION 0 (HOME)
// ============================================================================
void mettreAJourPosition0() {
  for (uint8_t i=0; i<NB_AXES; i++) position0[i] = stepper[i].currentPosition();
  sauvegarderEEPROM();
  afficherMessageTemporaire("Position 0", "mise a jour", 1500);
  if (!appuiLongEnCours) activerRougeFlash(500);
}

void allerAPosition0() {
  afficherMessageFixe("Retour", "position 0...");
  delay(150);
  demandeArret = false;
  if (!appuiLongEnCours) activerBlancClignotant();
  appliquerVitesseMax();
  for (uint8_t i = 0; i < NB_AXES; i++) {
    long cible = constrain(position0[i], positionMin(i), positionMax(i));
    stepper[i].moveTo(cible);
  }
  if (!executerMouvementJusquaFin("Retour pos. 0", "interrompu")) {
    if (!appuiLongEnCours) {
      desactiverBlancClignotant();
      setLED(0,0,0);
    }
    return;
  }
  afficherMessageTemporaire("Position 0", "atteinte", 1500);
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    setLED(0,0,0);
  }
}

// ============================================================================
// EXECUTION D'UN MOUVEMENT - AVEC VIDAGE DU BUFFER EN CAS D'ERREUR
// ============================================================================
bool executerMouvementJusquaFin(const char* msgArretL1, const char* msgArretL2, bool gererPinceEnParallele) {
  bool enMouvement = true;
  unsigned long debutMouvement = millis();
  const unsigned long TIMEOUT_MOUVEMENT_MS = 15000;

  while (enMouvement) {
    if (millis() - debutMouvement > TIMEOUT_MOUVEMENT_MS) {
      afficherMessageTemporaire("ERREUR", "Mvt bloque", 1000);
      demandeArret = true;
    }

    enMouvement = false;
    appliquerVitesseMax();

    for (uint8_t i = 0; i < NB_AXES; i++) {
      if (stepper[i].distanceToGo() != 0) {
        stepper[i].run();
        enMouvement = true;
      }
    }

    if (gererPinceEnParallele) gererPince();

    lireDonneesManette();
    mesurerDistance();
    if (!appuiLongEnCours) {
      gererClignotementBlanc();
      gererClignotementVert();
    }

    if (millis() - dernierPaquetManette > MANETTE_TIMEOUT_MS) demandeArret = true;
    if (((boutonsBrut >> I_STOP) & 1) == 0) demandeArret = true;

    if (demandeArret) {
      for (uint8_t i = 0; i < NB_AXES; i++) stepper[i].stop();

      bool decel = true;
      unsigned long debutDecel = millis();
      const unsigned long TIMEOUT_DECEL_MS = 3000;
      while (decel) {
        if (millis() - debutDecel > TIMEOUT_DECEL_MS) {
          afficherMessageTemporaire("ERREUR", "Decel forcee", 1000);
          break;
        }
        decel = false;
        for (uint8_t i = 0; i < NB_AXES; i++) {
          if (stepper[i].distanceToGo() != 0) {
            stepper[i].run();
            decel = true;
          }
        }
      }

      afficherMessageTemporaire(msgArretL1, msgArretL2, 1000);
      demandeArret = false;
      if (!appuiLongEnCours) {
        desactiverBlancClignotant();
        desactiverVertClignotant();
        setLED(0,0,0);
      }

      // VIDER LE BUFFER SÉRIE DE LA MANETTE
      while (Serial3.available()) Serial3.read();

      return false;
    }
  }
  return true;
}

// ============================================================================
// PINCE
// ============================================================================
void gererBoutonsPince() {
  bool ouvrirAppuye = ((boutonsBrut >> I_OUVRIR) & 1) == 0;
  bool fermerAppuye = ((boutonsBrut >> I_FERMER) & 1) == 0;
  int direction = 0;
  if (ouvrirAppuye && !fermerAppuye) direction = 1;
  else if (fermerAppuye && !ouvrirAppuye) direction = -1;
  if (direction != pinceDirectionPrecedente) {
    if (direction == 1) afficherMessageTemporaire("Pince", "Ouverture...", 800);
    else if (direction == -1) afficherMessageTemporaire("Pince", "Fermeture...", 800);
    pinceDirectionPrecedente = direction;
  }
  if (direction == 1) pinceAngleCible = PINCE_OUVERTE_ANGLE;
  else if (direction == -1) pinceAngleCible = PINCE_FERMEE_ANGLE;
  else pinceAngleCible = pinceAngleActuel;
}

void gererPince() {
  if (pinceAngleActuel == pinceAngleCible) return;
  if (millis() - dernierPasPince < PINCE_PAS_MS) return;
  dernierPasPince = millis();
  if (pinceAngleActuel < pinceAngleCible) pinceAngleActuel++;
  else pinceAngleActuel--;
  pince.write(pinceAngleActuel);
}

// ============================================================================
// ULTRASON
// ============================================================================
void mesurerDistance() {
  if (millis() - dernierMesureUS < US_INTERVALLE_MS) return;
  dernierMesureUS = millis();
  digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long duree = pulseIn(ECHO_PIN, HIGH, 20000UL);
  distanceCM = (duree == 0) ? -1 : duree / 58;
}

// ============================================================================
// EEPROM
// ============================================================================
void sauvegarderEEPROM() {
  EEPROM.update(EEPROM_ADR_MAGIC, EEPROM_MAGIC);
  EEPROM.update(EEPROM_ADR_NBPOS, (byte)nbPositionsEnregistrees);
  int adr = EEPROM_ADR_POSITION0;
  for (uint8_t i=0; i<NB_AXES; i++) { EEPROM.put(adr, position0[i]); adr += sizeof(long); }
  adr = EEPROM_ADR_SEQUENCE;
  for (int p=0; p<NB_SEQ_MAX; p++) {
    for (uint8_t i=0; i<NB_AXES; i++) { EEPROM.put(adr, sequence[p][i]); adr += sizeof(long); }
  }
  adr = EEPROM_ADR_PINCE;
  for (int p=0; p<NB_SEQ_MAX; p++) { EEPROM.put(adr, sequencePinceAngle[p]); adr += sizeof(int); }
}

void chargerEEPROM() {
  if (EEPROM.read(EEPROM_ADR_MAGIC) != EEPROM_MAGIC) return;
  nbPositionsEnregistrees = EEPROM.read(EEPROM_ADR_NBPOS);
  if (nbPositionsEnregistrees < 0 || nbPositionsEnregistrees > NB_SEQ_MAX) nbPositionsEnregistrees = 0;
  int adr = EEPROM_ADR_POSITION0;
  for (uint8_t i=0; i<NB_AXES; i++) { EEPROM.get(adr, position0[i]); adr += sizeof(long); }
  adr = EEPROM_ADR_SEQUENCE;
  for (int p=0; p<NB_SEQ_MAX; p++) {
    for (uint8_t i=0; i<NB_AXES; i++) { EEPROM.get(adr, sequence[p][i]); adr += sizeof(long); }
  }
  adr = EEPROM_ADR_PINCE;
  for (int p=0; p<NB_SEQ_MAX; p++) { EEPROM.get(adr, sequencePinceAngle[p]); adr += sizeof(int); }
}

// ============================================================================
// LIAISON ESP32-CAM (PHOTO + SUIVI)
// ============================================================================
bool attendreAckESP32(unsigned long timeoutMs) {
  unsigned long debut = millis();
  unsigned long dernierBip = 0;
  while (millis() - debut < timeoutMs) {
    if (Serial2.available()) {
      if (Serial2.read() == 'K') return true;
    }
    if (millis() - dernierBip >= INTERVALLE_PHOTO_MS) {
      dernierBip = millis();
      if (!appuiLongEnCours) {
        setLED(0, 255, 0);
        jouerBip(FREQ_PHOTO_SERIE_HZ, DUREE_PHOTO_SERIE_MS);
        setLED(0, 0, 0);
      } else {
        jouerBip(FREQ_PHOTO_SERIE_HZ, DUREE_PHOTO_SERIE_MS);
      }
    }
  }
  return false;
}

void prendrePhotoManuelle() {
  afficherMessageFixe("Photo", "Envoi...");
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    desactiverVertClignotant();
    setLED(0, 255, 0);
  }
  Serial2.write('P');
  if (attendreAckESP32(PHOTO_TIMEOUT_MS)) {
    jouerBip(FREQ_PHOTO_CONFIRME_HZ, DUREE_PHOTO_CONFIRME_MS);
    afficherMessageTemporaire("Photo", "Enregistree", 1500);
    if (!appuiLongEnCours) {
      activerVertFlash(500);
    }
  } else {
    afficherMessageTemporaire("Photo", "Pas de reponse", 1500);
    if (!appuiLongEnCours) {
      setLED(0, 0, 0);
    }
  }
  if (!appuiLongEnCours) {
    if (suiviHumainActif) {
      activerBleuFixe();
    } else {
      setLED(0, 0, 0);
    }
  }
}

void basculerSuiviHumain() {
  suiviHumainActif = !suiviHumainActif;
  if (!appuiLongEnCours) {
    desactiverBlancClignotant();
    desactiverVertClignotant();
  }
  if (suiviHumainActif) {
    Serial2.write('T');
    cibleDetectee = false;
    dernierPaquetSuivi = millis();
    afficherMessageTemporaire("Suivi humain", "Active", 1200);
    if (!appuiLongEnCours) activerBleuFixe();
  } else {
    Serial2.write('t');
    stepper[AXE_SUIVI_HORIZONTAL].setSpeed(0);
    stepper[AXE_SUIVI_VERTICAL].setSpeed(0);
    afficherMessageTemporaire("Suivi humain", "Desactive", 1200);
    if (!appuiLongEnCours) setLED(0,0,0);
  }
}

void basculerFlash() {
  flashActif = !flashActif;
  Serial2.write(flashActif ? 'F' : 'f');
  afficherMessageTemporaire("Flash ESP32-CAM", flashActif ? "Allume" : "Eteint", 1000);
}

// ============================================================================
// ECRAN LCD
// ============================================================================
void ecrireLCD(const char* l1, const char* l2) {
  Serial3.print("L,");
  Serial3.print(l1);
  Serial3.print("|");
  Serial3.println(l2);
  Serial3.flush();
}

void afficherMessageTemporaire(const char* l1, const char* l2, unsigned long dureeMs) {
  ecrireLCD(l1, l2);
  lcdMessageJusqua = millis() + dureeMs;
  messageFixeActif = false;
}

void afficherMessageFixe(const char* l1, const char* l2) {
  ecrireLCD(l1, l2);
  lcdMessageJusqua = 0;
  messageFixeActif = true;
}

void afficherEcranAccueil() {
  char ligne2[17];
  if (distanceCM >= 0 && distanceCM < (long)DISTANCE_AFFICHAGE_SEUIL_CM) snprintf(ligne2, sizeof(ligne2), "Dist: %ld cm", distanceCM);
  else ligne2[0] = '\0';
  ecrireLCD("Bras robotique", ligne2);
}

void gererAffichageLCD() {
  if (messageFixeActif) return;
  unsigned long maintenant = millis();
  if (lcdMessageJusqua != 0) {
    if (maintenant > lcdMessageJusqua) {
      lcdMessageJusqua = 0;
      dernierRafraichissementIdle = 0;
      afficherEcranAccueil();
    }
    return;
  }
  if (maintenant - dernierRafraichissementIdle > 500) {
    dernierRafraichissementIdle = maintenant;
    afficherEcranAccueil();
  }
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial2.begin(LIAISON_ESP32_BAUD);
  Serial3.begin(LIAISON_MANETTE_BAUD);

  strip.begin();
  strip.show();

  chargerEEPROM();

  for (uint8_t i = 0; i < NB_AXES; i++) {
    pinMode(ENABLE_PIN[i], OUTPUT);
  }
  activerMoteurs(true);

  for (uint8_t i = 0; i < NB_AXES; i++) {
    stepper[i].setMaxSpeed(VITESSE_CROISIERE);
    stepper[i].setAcceleration(ACCEL_AUTO);
    stepper[i].setCurrentPosition(0);
  }

  pince.attach(SERVO_PIN);
  pince.write(PINCE_OUVERTE_ANGLE);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  pinMode(LED_ALERTE_LIEN, OUTPUT);
  digitalWrite(LED_ALERTE_LIEN, LOW);
  dernierPaquetManette = millis();

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Test du buzzer
  Serial.println("Test du buzzer...");
  for (int i = 0; i < 3; i++) {
    jouerBip(2000, 100);
    delay(200);
  }

  // ---------- ANIMATION DE DÉMARRAGE ----------
  // Affiche les messages d'avertissement pendant que la LED fait un dégradé
  // ROUGE -> VERT -> BLEU -> BLANC sur 4 secondes
  animerDemarrage(4000);

  // Après l'animation, on affiche l'écran d'accueil et on éteint la LED
  messageFixeActif = false;
  lcdMessageJusqua = 0;
  dernierRafraichissementIdle = 0;
  afficherEcranAccueil();
  desactiverBlancClignotant();
  desactiverVertClignotant();
  setLED(0, 0, 0);
}

// ============================================================================
// LOOP
// ============================================================================
void loop() {
  lireDonneesManette();
  lireBoutons();
  mesurerDistance();
  gererBipRadar();
  gererJoysticks();
  gererBoutonsPince();
  gererPince();
  gererAffichageLCD();
  gererLedAlerteLien();
  if (!appuiLongEnCours) {
    gererClignotementBlanc();
    gererClignotementVert();
  }
}