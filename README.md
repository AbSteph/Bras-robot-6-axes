md
---
# Bras Robotique 6 Axes – Projet Complet (Version Finale)

---

## 1. Résumé du projet

Ce projet est un **bras robotique à 6 axes** motorisés par des NEMA17, équipé d’une pince à servomoteur DS3218, d’une caméra ESP32‑CAM pour la vidéo et le suivi de couleur, d’un capteur ultrason HC‑SR04 pour la sécurité anti‑collision, et d’une manette filaire déportée. L’ensemble est piloté par trois cartes :

- **Arduino Mega 2560** : cerveau principal (moteurs, pince, ultrason, communication, LED d’alerte, buzzer, LED adressable).
- **Arduino Nano** : manette (lecture des 3 joysticks et 10 boutons, afficheur LCD 1602 I2C).
- **ESP32‑CAM** : flux vidéo WiFi, prise de photos, suivi humain par détection de couleur (bleu par défaut).

**Nouveautés de cette version :**
- La **LED adressable (WS2812B)** est pilotée directement par le **Mega** (broche A6), éliminant les commandes série vers le Nano et rendant le système plus fiable.
- **Animation de démarrage** : la LED effectue un fondu ROUGE → VERT → BLEU → BLANC pendant 4 secondes, synchronisé avec l’affichage des messages d’avertissement.
- **Retours lumineux** :
  - **Blanc fixe** pendant les séquences et retours home (clignotement optionnel).
  - **Bleu fixe** en mode suivi humain.
  - **Vert** pendant la prise de photo et flash de confirmation.
  - **Rouge** flash pour les confirmations de sauvegarde, et clignotement synchronisé avec les bips pendant l’appui long STOP.
- **Sens des axes 1 et 4 inversé** (modifiable via le tableau `AXE_SENS`).
- **Validation des trames série** renforcée pour éviter les déclenchements intempestifs.
- **Timeout réduit** à 15 secondes avec messages d’erreur plus courts.
- **Paramètres de suivi humain optimisés** (zones mortes, vitesses, sens) pour un meilleur comportement.

Les fonctionnalités principales sont :

- **Commande manuelle** des 6 axes via les joysticks.
- **Sauvegarde et relecture** d’une séquence de positions (jusqu’à 20) avec mémorisation de l’état de la pince.
- **Retour à la position zéro** (home) enregistrée en EEPROM.
- **Suivi humain** : l’ESP32 détecte un marqueur de couleur (bleu) et transmet sa position à la Mega qui asservit deux axes (pan/tilt) pour le centrer.
- **Prise de photos** manuelle (ou pendant le suivi) avec enregistrement en flash (LittleFS).
- **Flash pilotable** à distance.
- **Sécurité anti‑collision** par ultrason (ralentissement progressif, désactivable).
- **Détection de perte de liaison** avec la manette (arrêt automatique).
- **Retours sonores** (buzzer actif) et **retours lumineux** (LED adressable).

---

## 2. Architecture matérielle

### 2.1. Cartes

| Carte            | Rôle                                                                 |
|------------------|----------------------------------------------------------------------|
| Arduino Mega 2560| Pilote les moteurs (6 axes), la pince, l’ultrason, le buzzer, la LED d’alerte et la LED adressable. Gère les communications série avec la manette et l’ESP32. |
| Arduino Nano     | Manette : lit les 3 joysticks, 10 boutons, pilote l’écran LCD 1602 I2C. Communication série avec la Mega. |
| ESP32‑CAM        | Flux vidéo WiFi, prise de photos (LittleFS), analyse d’image pour le suivi de couleur. Communication série avec la Mega. |

### 2.2. Alimentation

- **Moteurs NEMA17 + TB6600** : alimentation DC 12‑24 V, avec masse commune reliée à la masse de la Mega. Ne pas alimenter les moteurs par le 5 V de l’Arduino.
- **Arduino Mega, Nano, ESP32‑CAM, capteurs, servo, LED** : 5 V (via USB ou régulateur). Une bonne capacité d’alimentation 5 V est recommandée (au moins 2 A).

---

## 3. Brochages détaillés

### 3.1. Arduino Mega 2560

**Moteurs pas à pas (TB6600)**

| Axe | STEP | DIR  | ENABLE |
|-----|------|------|--------|
| 1   | 22   | 23   | 44     |
| 2   | 24   | 25   | 45     |
| 3   | 26   | 27   | 46     |
| 4   | 28   | 29   | 47     |
| 5   | 30   | 31   | 48     |
| 6   | 32   | 33   | 49     |

*Remarque : ENABLE actif à l’état BAS (commun sur les TB6600).*

**Servo pince (DS3218)** : broche 9 (PWM).

**Ultrason HC‑SR04** : TRIG → 42, ECHO → 43.

**Buzzer** (actif) : broche 40 (+, le – à GND).

**LED d’alerte de liaison** : broche 51 (via résistance 220 Ω) – s’allume si la manette est déconnectée.

**LED adressable (WS2812B)** : broche **A6** (pin 60). Alimentation 5V et GND.

**Liaisons série** :

- **Serial2 (vers ESP32)** : TX2 (broche 16) → ESP32 RX (GPIO14) via pont diviseur 5V → 3.3V ; RX2 (broche 17) ← ESP32 TX (GPIO15) direct.
- **Serial3 (vers Nano)** : TX3 (broche 14) → Nano RX (D0) ; RX3 (broche 15) ← Nano TX (D1) – direct (5 V).

---

### 3.2. Arduino Nano (manette)

**Joysticks** (analogiques) :

| Joystick | Axe | Broche Nano |
|----------|-----|-------------|
| J1       | X   | A0          |
| J1       | Y   | A1          |
| J2       | X   | A2          |
| J2       | Y   | A3          |
| J3       | X   | A6          |
| J3       | Y   | A7          |

**Boutons** (pulls‑up internes, actifs à 0 V) :

| Bouton           | Broche | Bit (Mega) |
|------------------|--------|------------|
| Sauvegarder      | 4      | 0          |
| Lire séquence    | 5      | 1          |
| STOP             | 6      | 2          |
| Mettre home      | 7      | 3          |
| Aller home       | 8      | 4          |
| Ouvrir pince     | 9      | 5          |
| Fermer pince     | 10     | 6          |
| Suivi humain     | 11     | 7          |
| Prendre photo    | 12     | 8          |
| Flash            | 2      | 9          |

**LCD 1602 I2C** : SDA → A4, SCL → A5, VCC → 5V, GND → GND. Adresse I2C par défaut `0x27` (modifiable).

---

### 3.3. ESP32‑CAM (module AI‑Thinker)

**Camera pins** : définies dans le code (standard AI‑Thinker) – ne pas modifier.

**Flash LED** : GPIO4.

**Liaison série vers Mega** :  
- RX (GPIO14) ← Mega TX2 (via pont diviseur)  
- TX (GPIO15) → Mega RX2 (direct)  
- GND commun, alimentation 5 V externe (ne pas dépasser 5 V).

---

## 4. Fonctionnalités détaillées

### 4.1. Commandes manuelles (joysticks)

- Joystick 1 : Axe 1 (X) et Axe 2 (Y)
- Joystick 2 : Axe 3 (X) et Axe 4 (Y)
- Joystick 3 : Axe 5 (X) et Axe 6 (Y)

Zone morte de ±40 autour du centre, vitesse croissante jusqu’à `VITESSE_CROISIERE = 3000 pas/s`.

**Inversion de sens** : les axes 1 et 4 sont inversés par rapport à la commande (modifiable via le tableau `AXE_SENS` dans le code Mega).

### 4.2. Boutons

- **Sauvegarder** : enregistre la position courante (tous axes + angle pince) dans la séquence (max 20). Flash rouge sur la LED.
- **Lire** : rejoue la séquence en boucle avec une pause de 1,5 s. LED blanche pendant l’exécution.
- **STOP** :
  - **Appui court** : arrêt immédiat de tout mouvement, flash rouge 1s.
  - **Appui long (3s)** : efface la séquence enregistrée avec confirmation sonore. Pendant l’appui, la LED clignote en rouge synchronisée avec les bips.
- **Mettre home** : définit la position actuelle comme nouvelle position 0 (sauvegarde EEPROM). Flash rouge.
- **Aller home** : retour à la position 0 (LED blanche pendant le mouvement).
- **Ouvrir / Fermer** : contrôle en pression (la pince s’arrête dès relâchement).
- **Suivi humain** : active/désactive le suivi (LED bleue en actif).
- **Photo** : déclenche une photo (LED verte pendant la capture, flash vert de confirmation).
- **Flash** : allume/éteint la LED blanche de l’ESP32.

### 4.3. Suivi humain (couleur bleue)

L’ESP32‑CAM analyse chaque image (en mode JPEG) pour détecter les pixels bleus (seuils paramétrables). Le barycentre est calculé et envoyé à la Mega sous forme `T,offsetX,offsetY`. La Mega pilote les axes 5 (horizontal) et 4 (vertical) avec des paramètres distincts pour la douceur (zone morte, vitesses min/max). La LED de la manette s’allume en bleu lorsque le suivi est actif.

**Paramètres de suivi par défaut (optimisés) :**
- Horizontal : zone morte 14%, vitesse 400‑2000 pas/s, sens inversé (-1).
- Vertical : zone morte 18%, vitesse 200‑1500 pas/s, sens normal (+1).

### 4.4. Sécurité anti‑collision (ultrason)

Le capteur HC‑SR04 mesure la distance en continu. Si la distance est inférieure à 20 cm, la vitesse de tous les axes est réduite progressivement jusqu’à 15 % de la vitesse normale (pour permettre de s’approcher lentement d’un objet). La distance n’est affichée que si elle est inférieure à 30 cm.

### 4.5. Butées logicielles

Plages autorisées (en degrés) :
- Axe 1 : ±180°
- Axe 2 : ±90°
- Axe 3 : ±145°
- Axe 4 : ±180°
- Axe 5 : ±180°
- Axe 6 : ±180°

Les valeurs sont converties en pas moteur (`PAS_PAR_TOUR = 30720`). Un bip et un message temporaire indiquent l’atteinte d’une butée.

### 4.6. Sauvegarde EEPROM

La position 0 et la séquence complète (positions + angles pince) sont stockées en EEPROM sur la Mega, avec un marqueur de validité. Elles persistent après coupure.

### 4.7. Détection de perte de liaison manette

Si aucun message `"J,..."` n’est reçu de la Nano pendant 500 ms, la LED d’alerte (broche 51) s’allume, les joysticks sont ignorés et toute séquence en cours est interrompue.

### 4.8. Buzzer et retours sonores

- **Bouton** : bip bref 40 ms à 2 kHz.
- **Butée** : bip 80 ms à 600 Hz.
- **Appui long sur STOP** : série de bips accélérés sur 3 s, puis bip long de confirmation.
- **Photo** : bips pendant l’attente de l’accusé, puis bip long si réussite.
- **Radar** (optionnel) : bips rapprochés quand un obstacle s’approche (désactivé par défaut).

### 4.9. LED adressable (retour lumineux)

| État                      | Couleur LED                     |
|---------------------------|---------------------------------|
| Démarrage                 | Fondu ROUGE→VERT→BLEU→BLANC (4s) |
| Repos                     | Éteinte                         |
| Suivi humain activé       | **Bleu** fixe                   |
| Lecture séquence / retour home | **Blanc** fixe (ou clignotant selon configuration) |
| Sauvegarde position / home | **Rouge** flash (500ms)        |
| Prise de photo            | **Vert** (pendant la capture)   |
| Confirmation photo        | **Vert** flash (500ms)          |
| Appui court STOP          | **Rouge** flash (1s)            |
| Appui long STOP           | **Rouge** clignotant synchronisé avec les bips |
| Erreur / arrêt forcé      | LED éteinte                     |

**Luminosité** réglable via `LED_BRIGHTNESS` (0‑255) dans le code Mega.

---

## 5. Description détaillée du matériel

**Conception & Crédits :**

Ce projet est basé sur les designs open‑source de **Toolbox Robotics** ([toolboxrobotics.com](https://toolboxrobotics.com)). Les fichiers STL originaux ont servi de base mécanique :

- **Bras robotique** : modèle **EB‑15**
- **Pince** : modèle **EBG‑20**

J’ai apporté des modifications significatives à la pince (EBG‑20) pour y intégrer :

- Un **module ESP32‑CAM** (pour la vision et le suivi de couleur)
- Un **capteur à ultrasons HC‑SR04** (pour la détection d’obstacles)

Ces adaptations ont nécessité des ajustements dimensionnels et la création de supports dédiés pour fixer ces composants tout en conservant un encombrement minimal.

---

### 5.1. La pince

![Pince du bras robotique](IMG_20260901_143723.jpg)

**Description :**

La pince est entièrement imprimée en 3D (noire et blanche) avec un design soigné et optimisé pour la légèreté et la rigidité. Elle embarque directement sur sa structure :

- Un **capteur à ultrasons HC‑SR04** pour la détection d’obstacles et la mesure de distance.
- Un **module ESP32‑CAM** pour la vision et le suivi de couleur.
- Une LED d’état pour les retours visuels.

Le câblage est soigneusement dissimulé dans une gaine tressée noire pour un rendu propre et éviter qu’il ne s’accroche dans les pièces mobiles du bras.

**Actionnement & caractéristiques :**

La pince est actionnée par un **servomoteur DS3218** (modèle numérique à engrenages métalliques). Ce choix permet une force de préhension importante, adaptée à la saisie d’objets variés.

| Caractéristique | Valeur |
|-----------------|--------|
| Modèle | DS3218 (servo numérique à engrenages métalliques) |
| Couple | **20‑25 kg·cm** (selon tension d’alimentation) |
| Tension d’alimentation | 4.8 V – 7.4 V (recommandé : 6 V – 7.4 V pour le couple max) |
| Courant en pic | Jusqu’à 2‑3 A (selon charge) |
| Vitesse | ~0.14 s/60° (à 6 V) |

> **⚠️ Points d’attention :**
> - Avec un tel couple, il est impératif de **gérer la pression** pour ne pas écraser les objets fragiles. Ceci est réalisé par une limitation en PWM ou par l’ajout d’un capteur de force.
> - Le servomoteur doit être alimenté par un **régulateur capable de fournir un courant élevé** (2‑3 A en pic). Une alimentation directe par la carte Arduino n’est pas suffisante.
> - Pour garantir la fiabilité, alimentez le servo en **6 V – 7.4 V** (via le step‑down dédié) et non en 5 V pour profiter de son couple maximal.

---

### 5.2. L’électronique de contrôle

![Électronique du bras robotique](IMG_20260810_203055.jpg)

**Description :**

Le « cerveau » du robot est monté sous la planche de support, sur une architecture robuste et bien organisée. L’ensemble repose sur une **planche en bois isolant** pour éviter les courts‑circuits.

| Composant | Référence / Caractéristiques | Rôle |
|-----------|------------------------------|------|
| **Carte principale** | Arduino Mega 2560 | Pilote les moteurs, la pince, les capteurs et les communications série. |
| **Alimentation principale** | Bloc industriel S‑360‑12 (360 W / 12 V) | Alimente les 6 moteurs pas à pas. |
| **Drivers moteurs** | 6 × TB6600 (montés sur borniers à vis) | Pilotent les moteurs NEMA17 avec un courant élevé et une excellente stabilité. Un ventilateur dédié assure leur refroidissement. |
| **Step‑down (BEC) n°1** | Régulateur abaisseur | Alimente le servomoteur DS3218 (réglé à 6 V – 7.4 V) et le module ESP32‑CAM (5 V). |
| **Step‑down (BEC) n°2** | Régulateur abaisseur | Alimente l’Arduino Mega (5 V). |

**Câblage et distribution :**

- Les **drivers TB6600** sont montés sur des borniers à vis pour faciliter le câblage.
- Les **deux régulateurs step‑down** permettent d’isoler les alimentations :
  - Le premier délivre une tension stable pour le servo (6‑7.4 V) et l’ESP32‑CAM (5 V).
  - Le second délivre la tension nécessaire à l’Arduino Mega (5 V).
- Un **ventilateur** est monté au‑dessus des drivers pour évacuer la chaleur.

---
---

## 6. Conseils de fiabilité et de sécurité

- **Protection électrique** : ajoutez un **fusible principal** sur la ligne 12 V juste après l’alimentation pour protéger l’ensemble du système.
- **Réglage des drivers** : réglez soigneusement le courant (Vref) sur chaque TB6600 pour éviter la surchauffe des moteurs.
- **Câblage** : regroupez les câbles avec des colliers ou de la gaine pour éviter qu’ils ne s’accrochent lors des mouvements du bras.
- **Vérification des connexions** : les borniers à vis des TB6600 ont tendance à se desserrer avec les vibrations → vérifiez‑les régulièrement.
- **Alimentation du servo DS3218** : pour un fonctionnement optimal, réglez le step‑down dédié entre **6 V et 7.4 V**. Une tension trop basse réduira le couple disponible.
- **Alimentation de l’ESP32‑CAM** : l’ESP32‑CAM est sensible à la tension (5 V). Assurez‑vous que le step‑down délivre bien la tension exacte nécessaire pour ne pas endommager le module.

---

## 7. Pour aller plus loin

> **Propositions d’améliorations :**
> - Ajout d’un **capteur de force** dans la pince pour mesurer la pression de serrage.
> - Intégration d’un **écran OLED** sur la manette pour afficher plus d’informations (distance, vitesse, etc.).
> - Ajout d’un **module Bluetooth** pour commander le bras à distance.
> - Remplacement des TB6600 par des **drivers plus silencieux** (type TMC2209) pour réduire le bruit.

---

## 8. Paramètres de réglage importants

### 8.1. Vitesses et accélérations (Mega)

```cpp
const float VITESSE_CROISIERE = 3000.0;   // pas/s
const float VITESSE_MIN = 400.0;
const float ACCEL_AUTO = 2000.0;          // pas/s²
```

### 8.2. Pas par tour et butées

```cpp
const float PAS_PAR_TOUR[NB_AXES] = {30720, 30720, ...}; // 200*4*38.4
const float LIMITE_AXE_DEG[NB_AXES] = {360, 180, 290, 360, 360, 360};
```

### 8.3. Suivi de couleur (ESP32)

Seuils par défaut pour le **bleu** :
```cpp
const uint8_t COULEUR_R_MAX = 60;
const uint8_t COULEUR_G_MAX = 120;
const uint8_t COULEUR_B_MIN = 130;
```
Utilisez le diagnostic série (affiché toutes les 500 ms) pour ajuster selon votre marqueur.

### 8.4. Zones mortes et vitesses du suivi (Mega) – **Valeurs par défaut mises à jour**

```cpp
const int SUIVI_ZONE_MORTE_HORIZONTAL = 14;      // (précédemment 8)
const float VITESSE_SUIVI_MIN_HORIZONTAL = 400.0;
const float VITESSE_SUIVI_MAX_HORIZONTAL = 2000.0; // (précédemment 1500)
const int SUIVI_ZONE_MORTE_VERTICAL = 18;
const float VITESSE_SUIVI_MIN_VERTICAL = 200.0;   // (précédemment 150)
const float VITESSE_SUIVI_MAX_VERTICAL = 1500.0;  // (précédemment 600)
const unsigned long SUIVI_TIMEOUT_MS = 600;
const int SUIVI_SENS_HORIZONTAL = -1;            // (précédemment 1)
const int SUIVI_SENS_VERTICAL   = 1;             // (précédemment -1)
```

### 8.5. Sens des axes (Mega)

Le tableau `AXE_SENS` permet d’inverser le sens de rotation de chaque axe :

```cpp
const int AXE_SENS[NB_AXES] = {-1, 1, 1, -1, 1, 1}; // Axe 1 et 4 inversés
```

- `1` = sens normal (joystick à droite → axe positif)
- `-1` = sens inversé (joystick à droite → axe négatif)

### 8.6. Luminosité de la LED

```cpp
const uint8_t LED_BRIGHTNESS = 60;  // 0-255
```

### 8.7. Anti‑collision

Pour désactiver : `SECURITE_ANTICOLLISION = false`.

---

## 9. Code source

Les trois fichiers sources sont fournis en pièces jointes séparées :

- `bras_robot_6axes.ino` – Arduino Mega
- `manette_nano.ino` – Arduino Nano
- `esp32_cam_stream.ino` – ESP32‑CAM

Reportez‑vous aux annexes pour plus de détails sur le pont diviseur et les paramètres de réglage.

---

## 10. Instructions de montage et mise en service

1. **Câblage** : suivre rigoureusement les tableaux de brochages. Vérifier les niveaux de tension (pont diviseur pour l’ESP32).
2. **Alimentations** : brancher les alimentations séparées (12‑24 V pour moteurs, 5 V pour les cartes). Relier toutes les masses.
3. **Téléversement** :
   - Pour le Nano, débrancher le câble série vers la Mega avant de téléverser.
   - Pour l’ESP32, mettre GPIO0 à GND pour le flash, puis retirer après.
   - Pour la Mega, téléverser normalement.
4. **Test initial** : allumer le tout. La Mega émet 3 bips, la LED effectue un fondu ROUGE→VERT→BLEU→BLANC pendant 4 secondes, l’écran de la manette alterne entre « Axes a la pos.0 » et « Bras robotique ». Ensuite, l’écran affiche « Bras robotique » et la LED s’éteint.
5. **Test des moteurs** : utiliser les joysticks pour vérifier le mouvement de chaque axe. Ajuster les sens si nécessaire (modifier `AXE_SENS` dans le code Mega).
6. **Test de la pince** : appuyer sur Ouvrir / Fermer – la pince doit se déplacer.
7. **Test du suivi** : activer le suivi, la LED de la manette devient bleue. Présenter un objet bleu devant la caméra – les axes 5 et 6 doivent le suivre.
8. **Test de la séquence** : enregistrer quelques positions, puis lire – le bras doit les reproduire.
9. **Test photo** : appuyer sur le bouton Photo – la LED devient verte, un bip confirme la sauvegarde. Consulter les photos via l’IP de l’ESP32.

---

## 11. Points d’attention

- **Pont diviseur** obligatoire sur la ligne Mega → ESP32 (5V → 3.3V) – sinon risque de détruire l’ESP32.
- **Débrancher le câble série Nano ↔ Mega** avant de téléverser le Nano.
- **Alimentation des moteurs** suffisamment puissante (au moins 3 A pour les 6 moteurs).
- **Timeout** : si un mouvement dure trop longtemps (15s), le programme considère un blocage et arrête – cela peut arriver si les butées sont mal configurées.
- **EEPROM** : la sauvegarde est limitée à 20 positions. Au‑delà, un message d’erreur apparaît.
- **Nettoyage des photos** : supprimer régulièrement les photos via l’interface web (`/photos`).

---

## 12. Modifications possibles

- **Changer la couleur suivie** : ajuster les seuils dans `esp32_cam_stream.ino`.
- **Inverser le sens d’un axe** : modifier le tableau `AXE_SENS` dans le code Mega.
- **Ajuster les paramètres de suivi** : modifier les constantes `SUIVI_ZONE_MORTE_*`, `VITESSE_SUIVI_*`, `SUIVI_SENS_*` dans le code Mega.
- **Ajouter un potentiomètre de vitesse** : modifier la trame série du Nano pour inclure une valeur analogique supplémentaire.
- **Augmenter le nombre de positions** : modifier `NB_SEQ_MAX` (attention à la place en EEPROM).
- **Changer les axes de suivi** : modifier `AXE_SUIVI_HORIZONTAL` et `AXE_SUIVI_VERTICAL`.
- **Activer le bip radar** : mettre `SON_RADAR_ACTIF = true`.
- **Utiliser un buzzer passif** : mettre `BUZZER_PASSIF = true` et ajuster `BUZZER_VOLUME`.
- **Désactiver l’animation de démarrage** : commenter l’appel à `animerDemarrage(4000)` dans `setup()`.

---

## 13. Annexes

### Annexe A : Schéma électrique général (descriptif)

```
         +----------------------------------------------+
         |              Arduino Mega 2560                |
         |  (STEP/DIR/ENABLE des 6 TB6600, pin 9 servo, |
         |   pin 40 buzzer, pin 42/43 ultrason,         |
         |   pin 51 LED alerte, Serial2 vers ESP32,     |
         |   Serial3 vers Nano, A6 LED adressable)      |
         +---------------------+------------------------+
                               |
                      [Pont diviseur]
                               |
         +---------------------+------------------------+
         |              ESP32-CAM                       |
         |  (GPIO14/15 liaison série, GPIO4 flash,     |
         |   caméra, WiFi)                             |
         +----------------------------------------------+

         +----------------------------------------------+
         |          Arduino Nano (manette)              |
         |  (A0-A3,A6-A7 joysticks, D2-D12 boutons,    |
         |   A4/A5 LCD I2C, D0/D1 liaison série vers Mega)|
         +----------------------------------------------+
```

### Annexe B : Tableau des couleurs LED

| Action                         | Couleur LED                     |
|--------------------------------|---------------------------------|
| Démarrage                      | Fondu ROUGE→VERT→BLEU→BLANC (4s) |
| Suivi humain activé            | Bleu fixe                       |
| Lecture séquence / retour home | Blanc (fixe ou clignotant)      |
| Sauvegarde position / home     | Rouge flash (500ms)             |
| Prise de photo                 | Vert (pendant la capture)       |
| Confirmation photo             | Vert flash (500ms)              |
| Appui court STOP               | Rouge flash (1s)                |
| Appui long STOP                | Rouge clignotant synchronisé    |
| Repos / arrêt                  | Éteinte                         |

### Annexe C : Commandes série entre Mega et Nano

| Commande      | Format                         | Description                          |
|---------------|--------------------------------|--------------------------------------|
| LCD           | `L,ligne1\|ligne2`              | Affiche deux lignes sur l’écran      |
| Joysticks     | `J,val0,...,val5,boutons`     | Envoi de l’état de la manette        |

### Annexe D : Pont diviseur de tension pour la liaison Mega → ESP32

#### D.1. Pourquoi un pont diviseur est nécessaire

L’Arduino Mega fonctionne avec des niveaux de tension **5 V** sur ses broches de sortie (TX).  
L’ESP32‑CAM, lui, fonctionne en **3.3 V** et ses broches d’entrée **ne sont PAS tolérantes au 5 V**.

Si vous reliez directement la sortie TX2 de la Mega (5 V) à l’entrée RX de l’ESP32 (3.3 V), vous risquez de **détruire l’ESP32** à court ou moyen terme.

Pour adapter le niveau de tension, on utilise un **pont diviseur de tension** composé de deux résistances.

#### D.2. Schéma du pont diviseur

```
    Arduino Mega (5V)                        ESP32-CAM (3.3V)
    TX2 (broche 16)                          RX (GPIO14)
    │                                         │
    │                                         │
    │                                         │
    └────────── R1 = 1 kΩ ──────────────────┐
                                              │
                                              ├─────────── Vers GPIO14
                                              │
                                              │
                                              └────────── R2 = 2 kΩ ────── GND
                                                                           │
                                                                          GND commun
```

Le point milieu du pont (entre R1 et R2) est connecté à la broche RX de l’ESP32.

#### D.3. Calcul de la tension de sortie

Formule du pont diviseur :

```
Vout = Vin × R2 / (R1 + R2)
```

Avec :

- `Vin` = 5 V (tension de la Mega)
- `R1` = 1 kΩ
- `R2` = 2 kΩ

On obtient :

```
Vout = 5 × 2000 / (1000 + 2000)
     = 5 × 2000 / 3000
     = 5 × 2/3
     = 3.33 V
```

La tension appliquée à l’entrée de l’ESP32 est donc d’environ **3.33 V**, parfaitement compatible avec sa logique 3.3 V (tolérance généralement de 3.0 V à 3.6 V).

#### D.4. Choix des résistances

| Valeur | Rôle                    | Remarque                                      |
|--------|-------------------------|-----------------------------------------------|
| 1 kΩ   | Résistance série (R1)   | Limite le courant entrant dans l’ESP32.        |
| 2 kΩ   | Résistance vers GND (R2)| Fixe le point de division.                     |

**Pourquoi ces valeurs ?**  
Elles sont faciles à trouver, donnent un rapport de 2/3, et le courant consommé est faible (< 2 mA). On pourrait utiliser 10 kΩ et 20 kΩ, mais des valeurs plus faibles offrent une meilleure immunité au bruit (impédance plus basse).

#### D.5. Montage pratique

**Matériel nécessaire**

- 1 résistance de **1 kΩ** (code couleurs : marron, noir, rouge)
- 1 résistance de **2 kΩ** (code couleurs : rouge, noir, rouge)
- Fil de liaison ou plaque d’essai

**Étapes**

1. Souder ou connecter la résistance R1 (1 kΩ) entre la broche **TX2 de la Mega (pin 16)** et la broche **RX de l’ESP32 (GPIO14)**.
2. Connecter la résistance R2 (2 kΩ) entre la broche **RX de l’ESP32** et la **masse (GND)** commune.
3. Relier la masse de la Mega à la masse de l’ESP32.
4. Vérifier avec un voltmètre que la tension au point milieu est bien comprise entre 3.0 V et 3.4 V.

> **Important** : la ligne ESP32 → Mega (TX de l’ESP32 vers RX2 de la Mega) peut être connectée **directement** car l’ESP32 envoie du 3.3 V, ce qui est parfaitement détecté comme un niveau HIGH par la Mega (seuil > 2 V).

#### D.6. Précautions

- **Ne pas utiliser de résistances trop faibles** (< 100 Ω) : le courant serait trop élevé (dizaines de mA) et pourrait endommager les sorties.
- **Ne pas utiliser de résistances trop fortes** (> 100 kΩ) : la tension de sortie serait trop sensible au courant d’entrée de l’ESP32 (même s’il est très faible, une résistance trop grande dégraderait le signal).
- **Bien souder ou bien connecter** : un faux contact peut entraîner une tension incorrecte.
- **Vérifier la masse commune** : le GND de la Mega et celui de l’ESP32 doivent être reliés pour que la mesure de tension soit valide.

#### D.7. Schéma complet de la liaison série

```
     Mega (5V)                                  ESP32-CAM (3.3V)
     ┌────────────┐                             ┌────────────┐
     │            │                             │            │
     │  Serial2   │                             │    UART    │
     │            │                             │            │
     │  TX2 (pin16)─── R1=1kΩ ────┐             │            │
     │            │               │             │            │
     │            │               ├─────────────│ RX (GPIO14)│
     │            │               │             │            │
     │            │               │   R2=2kΩ    │            │
     │            │               │   │         │            │
     │            │               │  GND        │            │
     │            │               │             │            │
     │  RX2 (pin17)───────────────│─────────────│ TX (GPIO15)│
     │            │                             │            │
     │    GND     │─────────────────────────────│    GND     │
     └────────────┘                             └────────────┘
```

---

### Annexe E : Photos du projet

#### Photo du bras robotique

![Bras robotique 6 axes](IMG_20260901_143706.jpg)

#### Photo de l’électronique (cartes, câblage, alimentation)

![Électronique du bras robotique](IMG_20260810_203055.jpg)

> **Note** : Placez les fichiers image `IMG_20260901_143706.jpg` et `IMG_20260810_203055.jpg` dans le même dossier que le fichier Markdown pour que les images s’affichent correctement.

---

## 14. Conclusion

Ce bras robotique est un projet complet, modulaire et évolutif. Grâce à la séparation des tâches entre les trois cartes, le câblage est simple et la maintenance aisée. Les nombreuses fonctionnalités (suivi de couleur, séquence, sécurité, retours lumineux et sonores) en font un outil pédagogique ou industriel de qualité.

L’animation de démarrage et les retours lumineux améliorent l’expérience utilisateur, tandis que la validation des trames et la gestion robuste des boutons garantissent un fonctionnement fiable. Les paramètres de suivi optimisés offrent un meilleur comportement en conditions réelles.

**Remerciements :**

Un grand merci à **Toolbox Robotics** ([toolboxrobotics.com](https://toolboxrobotics.com)) pour la mise à disposition des designs originaux du bras EB‑15 et de la pince EBG‑20, qui ont servi de base mécanique à ce projet. Leur travail open‑source a grandement facilité le développement de cette version personnalisée.

---

**Auteur** : [Ab_Steph]  
**Date** : 1er septembre 2026  
**Version** : 4.2 (crédits Toolbox Robotics, modifications pince détaillées)ivi mis à jour, servo DS3218, photos intégrées)
```
