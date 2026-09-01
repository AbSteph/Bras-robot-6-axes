/* =============================================================================
   ESP32-CAM - FLUX VIDEO + PHOTOS + SUIVI HUMAIN (réécriture avec correction couleur)
   =============================================================================
   Ce module ESP32-CAM (AI-Thinker), fixé sur la pince du bras robotique :
     - diffuse un flux vidéo accessible par navigateur (http://<IP>/)
     - prend des photos sur ordre de la Mega (commande 'P'), les enregistre
       dans la mémoire flash (LittleFS) et accuse réception ('K')
     - mode suivi humain : détection d'un marqueur de COULEUR (bleu par défaut)
       et envoi des offsets à la Mega via UART pour asservir le bras.
     - commande de flash ('F' allume, 'f' éteint)

   IMPORTANT : La caméra reste toujours en mode JPEG (pas de changement de format
   à la volée) pour garantir la stabilité. Le suivi décode chaque image JPEG en
   RGB888 avant analyse.

   COULEUR SUIVIE : par défaut BLEU. Vous pouvez ajuster les seuils ci-dessous
   en fonction de votre marqueur. Utilisez le diagnostic série pour lire les
   valeurs RGB du centre de l'image et régler les constantes.

   BROCHAGES UART avec la Mega : GPIO14 (RX), GPIO15 (TX), 9600 bauds.
   ============================================================================= */

#include "esp_camera.h"
#include <WiFi.h>
#include <LittleFS.h>
#include "img_converters.h"

// ============================================================================
// CONFIGURATION WIFI
// ============================================================================
const char* WIFI_SSID     = "Livebox-36A0";
const char* WIFI_PASSWORD = "aPDTzGKngsYVKw3NWQ";

// ============================================================================
// BROCHES CAMERA (module AI-Thinker)
// ============================================================================
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

WiFiServer serveur(80);

// ============================================================================
// FLASH (LED blanche intégrée)
// ============================================================================
const uint8_t LED_FLASH_PIN = 4;

// ============================================================================
// LIAISON SERIE VERS LA MEGA
// ============================================================================
const int MEGA_RX_PIN = 14; // reçoit depuis Mega TX2 (via pont diviseur 5V->3.3V)
const int MEGA_TX_PIN = 15; // envoie vers Mega RX2
const long MEGA_BAUD = 9600;
HardwareSerial SerialMega(2);

// ============================================================================
// SUIVI HUMAIN - DÉTECTION DE COULEUR (par défaut : BLEU)
// ============================================================================
bool modeSuivi = false;
const unsigned long SUIVI_DELAI_MS = 80;                // pause entre deux analyses
const int SUIVI_SOUS_ECHANTILLONNAGE = 2;               // analyse 1 pixel sur 2 (performance)
const long SUIVI_PIXELS_MIN = 15;                       // seuil minimum de pixels pour valider une détection

// ---------- SEUILS POUR LA COULEUR BLEUE (ajustez selon votre marqueur) ----------
// Un pixel est considéré comme appartenant à la cible si :
//   ROUGE   <= COULEUR_R_MAX
//   VERT    <= COULEUR_G_MAX
//   BLEU    >= COULEUR_B_MIN
// Pour un bleu vif (ex: bleu roi), typiquement R~50, G~80, B~200
const uint8_t COULEUR_R_MAX = 60;//100;
const uint8_t COULEUR_G_MAX = 120;
const uint8_t COULEUR_B_MIN = 130;//150;

// Si vous voulez suivre une autre couleur, modifiez les seuils ci-dessus.
// Pour le ROUGE : COULEUR_R_MIN=150, G_MAX=100, B_MAX=100
// Pour le VERT  : R_MAX=100, G_MIN=150, B_MAX=100

// ---------- ROTATION DE L'IMAGE (90° vers la gauche) ----------
// Si la caméra est montée sur le côté, activez cette rotation pour que
// le flux et les photos soient dans le bon sens.
const bool ROTATION_GAUCHE_90 = true;

// ============================================================================
// FONCTIONS DE CONFIGURATION CAMERA
// ============================================================================
bool configurerCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0  = Y2_GPIO_NUM;
  config.pin_d1  = Y3_GPIO_NUM;
  config.pin_d2  = Y4_GPIO_NUM;
  config.pin_d3  = Y5_GPIO_NUM;
  config.pin_d4  = Y6_GPIO_NUM;
  config.pin_d5  = Y7_GPIO_NUM;
  config.pin_d6  = Y8_GPIO_NUM;
  config.pin_d7  = Y9_GPIO_NUM;
  config.pin_xclk  = XCLK_GPIO_NUM;
  config.pin_pclk  = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href  = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn  = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format  = PIXFORMAT_JPEG;   // toujours JPEG (stable)
  config.grab_mode     = CAMERA_GRAB_WHEN_EMPTY;

  if (psramFound()) {
    config.frame_size   = FRAMESIZE_VGA;    // 640x480
    config.jpeg_quality = 12;
    config.fb_count     = 2;
    config.fb_location  = CAMERA_FB_IN_PSRAM;
  } else {
    config.frame_size   = FRAMESIZE_QVGA;   // 320x240
    config.jpeg_quality = 15;
    config.fb_count     = 1;
    config.fb_location  = CAMERA_FB_IN_DRAM;
  }

  esp_err_t resultat = esp_camera_init(&config);
  if (resultat != ESP_OK) {
    Serial.printf("Erreur initialisation camera : 0x%x\n", resultat);
    return false;
  }
  return true;
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.println();

  SerialMega.begin(MEGA_BAUD, SERIAL_8N1, MEGA_RX_PIN, MEGA_TX_PIN);

  pinMode(LED_FLASH_PIN, OUTPUT);
  digitalWrite(LED_FLASH_PIN, LOW);

  if (!LittleFS.begin(true)) {
    Serial.println("Erreur montage LittleFS (les photos ne pourront pas être sauvegardées)");
  }

  if (!configurerCamera()) {
    Serial.println("Impossible de démarrer la camera, vérifiez le cablage.");
  }

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connexion WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Flux vidéo (tourné) : http://");
  Serial.println(WiFi.localIP());
  Serial.print("Flux vidéo brut     : http://");
  Serial.print(WiFi.localIP());
  Serial.println("/stream");
  Serial.print("Photos              : http://");
  Serial.print(WiFi.localIP());
  Serial.println("/photos");

  serveur.begin();
}

// ============================================================================
// LOOP PRINCIPAL
// ============================================================================
void loop() {
  if (modeSuivi) {
    executerSuiviHumain(); // boucle dédiée ; revient quand le suivi est arrêté ('t')
    return;
  }

  verifierCommandeMega(); // vérifie les ordres même sans client HTTP

  WiFiClient client = serveur.available();
  if (!client) {
    delay(2);
    return;
  }

  String requete = client.readStringUntil('\r');

  if (requete.indexOf("GET /photos") >= 0) {
    envoyerListePhotos(client);
  } else if (requete.indexOf("GET /delete-all") >= 0) {
    supprimerToutesPhotos(client);
  } else if (requete.indexOf("GET /delete/") >= 0) {
    supprimerPhoto(client, requete);
  } else if (requete.indexOf("GET /photo/") >= 0) {
    envoyerPhoto(client, requete);
  } else if (requete.indexOf("GET /stream") >= 0) {
    envoyerFluxVideo(client);
  } else {
    envoyerPageAccueil(client);
  }

  client.stop();
}

// ============================================================================
// PAGE D'ACCUEIL : flux vidéo tourné par CSS
// ============================================================================
void envoyerPageAccueil(WiFiClient &client) {
  client.print("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n\r\n");
  client.print("<html><head><style>");
  client.print("body{margin:0;background:#000;height:100vh;display:flex;align-items:center;justify-content:center;overflow:hidden;}");
  if (ROTATION_GAUCHE_90) {
    client.print("img{transform:rotate(-90deg);max-width:100vh;max-height:100vw;}");
  } else {
    client.print("img{max-width:100vw;max-height:100vh;}");
  }
  client.print("</style></head><body>");
  client.print("<img src=\"/stream\">");
  client.print("</body></html>");
}

// ============================================================================
// FLUX VIDEO MJPEG EN DIRECT
// ============================================================================
void envoyerFluxVideo(WiFiClient &client) {
  Serial.println("Début du flux vidéo");
  client.print(
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n"
  );

  while (client.connected()) {
    verifierCommandeMega();
    if (modeSuivi) break;

    camera_fb_t * frame = esp_camera_fb_get();
    if (!frame) {
      Serial.println("Erreur de capture d'image");
      break;
    }

    client.print("--frame\r\n");
    client.print("Content-Type: image/jpeg\r\n");
    client.printf("Content-Length: %u\r\n\r\n", frame->len);
    client.write(frame->buf, frame->len);
    client.print("\r\n");

    esp_camera_fb_return(frame);

    if (!client.connected()) break;
    delay(30);
  }

  Serial.println("Flux vidéo terminé");
}

// ============================================================================
// ROTATION D'IMAGE 90° GAUCHE (RGB888)
// ============================================================================
uint8_t* rotationGauche90_RGB888(uint8_t *src, int largeur, int hauteur) {
  uint8_t *dst = (uint8_t*) malloc((size_t)largeur * hauteur * 3);
  if (!dst) return NULL;

  int largeurDst = hauteur;
  for (int y = 0; y < hauteur; y++) {
    for (int x = 0; x < largeur; x++) {
      int srcIdx = (y * largeur + x) * 3;
      int nx = y;
      int ny = largeur - 1 - x;
      int dstIdx = (ny * largeurDst + nx) * 3;
      dst[dstIdx]     = src[srcIdx];
      dst[dstIdx + 1] = src[srcIdx + 1];
      dst[dstIdx + 2] = src[srcIdx + 2];
    }
  }
  return dst;
}

// ============================================================================
// LIAISON SERIE : TRAITEMENT DES COMMANDES DE LA MEGA
// ============================================================================
void verifierCommandeMega() {
  if (SerialMega.available()) {
    char commande = SerialMega.read();
    if (commande == 'P') {
      prendreEtSauverPhoto();
    } else if (commande == 'T') {
      modeSuivi = true;
    } else if (commande == 't') {
      modeSuivi = false; // peut aussi être reçu pendant le suivi pour l'arrêter
    } else if (commande == 'F') {
      digitalWrite(LED_FLASH_PIN, HIGH);
    } else if (commande == 'f') {
      digitalWrite(LED_FLASH_PIN, LOW);
    }
  }
}

// Capture une nouvelle photo et la sauvegarde (hors suivi)
void prendreEtSauverPhoto() {
  camera_fb_t * frame = esp_camera_fb_get();
  if (!frame) {
    Serial.println("Echec de la capture (photo)");
    return;
  }
  traiterEtSauverFrame(frame);
  esp_camera_fb_return(frame);
}

// Traite et sauvegarde une frame déjà capturée (utilisé pendant le suivi pour réutiliser l'image courante)
void traiterEtSauverFrame(camera_fb_t *frame) {
  bool ok = false;
  String nomFichier = "/photo_" + String(millis()) + ".jpg";

  // Décodage JPEG -> RGB888
  size_t rgbLen = (size_t)frame->width * frame->height * 3;
  uint8_t *rgb = (uint8_t*) malloc(rgbLen);
  bool rgbOk = false;

  if (rgb) {
    rgbOk = fmt2rgb888(frame->buf, frame->len, frame->format, rgb);
  }

  if (rgbOk) {
    // Appliquer éventuellement une rotation
    uint8_t *finalBuf = rgb;
    int finalLargeur = frame->width;
    int finalHauteur = frame->height;
    uint8_t *tourne = NULL;

    if (ROTATION_GAUCHE_90) {
      tourne = rotationGauche90_RGB888(rgb, frame->width, frame->height);
      if (tourne) {
        finalBuf = tourne;
        finalLargeur = frame->height;
        finalHauteur = frame->width;
      }
    }

    // Ré-encodage JPEG et sauvegarde
    // fmt2jpg attend l'ordre B,G,R pour PIXFORMAT_RGB888, alors que fmt2rgb888 produit R,G,B.
    // Nous devons donc inverser les canaux 0 et 2 pour que les couleurs soient correctes.
    // Cette inversion est appliquée sur le buffer final avant de l'envoyer à fmt2jpg.
    uint8_t *bufPourJpg = (uint8_t*) malloc((size_t)finalLargeur * finalHauteur * 3);
    if (bufPourJpg) {
      memcpy(bufPourJpg, finalBuf, (size_t)finalLargeur * finalHauteur * 3);
      for (int i = 0; i < finalLargeur * finalHauteur; i++) {
        uint8_t tmp = bufPourJpg[i*3];
        bufPourJpg[i*3] = bufPourJpg[i*3+2];
        bufPourJpg[i*3+2] = tmp;
      }

      uint8_t *jpgBuf = NULL;
      size_t jpgLen = 0;
      if (fmt2jpg(bufPourJpg, (size_t)finalLargeur * finalHauteur * 3, finalLargeur, finalHauteur, PIXFORMAT_RGB888, 80, &jpgBuf, &jpgLen)) {
        File f = LittleFS.open(nomFichier, FILE_WRITE);
        if (f) {
          f.write(jpgBuf, jpgLen);
          f.close();
          ok = true;
        } else {
          Serial.println("Erreur ouverture fichier LittleFS");
        }
        free(jpgBuf);
      }
      free(bufPourJpg);
    } else {
      Serial.println("Erreur allocation mémoire pour inversion couleur");
    }

    if (tourne) free(tourne);
  } else {
    Serial.println("Erreur de conversion RGB888 (memoire insuffisante ?)");
  }

  if (rgb) free(rgb);

  if (ok) {
    Serial.println("Photo enregistree : " + nomFichier);
    SerialMega.write('K');
  } else {
    Serial.println("Erreur lors de l'enregistrement de la photo");
  }
}

// ============================================================================
// SUIVI HUMAIN - DÉTECTION DE COULEUR
// ============================================================================
unsigned long dernierDiagnosticCouleur = 0;

// Vérifie si un pixel (R,G,B) correspond à la couleur cible (ici BLEU)
bool couleurCorrespond(uint8_t r, uint8_t g, uint8_t b) {
  return (r <= COULEUR_R_MAX && g <= COULEUR_G_MAX && b >= COULEUR_B_MIN);
}

// Calcule le barycentre des pixels correspondant à la couleur cible
// Renvoie false si pas assez de pixels.
// Note : le buffer rgb est au format RGB (3 octets par pixel)
bool trouverCentroidCouleur(uint8_t *rgb, int largeur, int hauteur, int &cx, int &cy) {
  long sommeX = 0, sommeY = 0, nbPixels = 0;

  for (int y = 0; y < hauteur; y += SUIVI_SOUS_ECHANTILLONNAGE) {
    for (int x = 0; x < largeur; x += SUIVI_SOUS_ECHANTILLONNAGE) {
      int idx = (y * largeur + x) * 3;
      uint8_t r = rgb[idx];
      uint8_t g = rgb[idx + 1];
      uint8_t b = rgb[idx + 2];
      if (couleurCorrespond(r, g, b)) {
        sommeX += x;
        sommeY += y;
        nbPixels++;
      }
    }
  }

  // Diagnostic périodique : affiche les valeurs RGB du centre de l'image
  if (millis() - dernierDiagnosticCouleur > 500) {
    dernierDiagnosticCouleur = millis();
    int idxCentre = ((hauteur / 2) * largeur + (largeur / 2)) * 3;
    int r_centre = rgb[idxCentre];
    int g_centre = rgb[idxCentre + 1];
    int b_centre = rgb[idxCentre + 2];
    Serial.printf("Diag suivi : centre R=%d G=%d B=%d | pixels detectes=%ld (seuil=%d)\n",
                  r_centre, g_centre, b_centre, nbPixels, SUIVI_PIXELS_MIN);
  }

  if (nbPixels < SUIVI_PIXELS_MIN) return false;
  cx = sommeX / nbPixels;
  cy = sommeY / nbPixels;
  return true;
}

// Boucle dédiée au suivi : capture, analyse et envoi des offsets
void executerSuiviHumain() {
  Serial.println("Suivi humain : demarré");
  while (modeSuivi) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) {
      size_t rgbLen = (size_t)fb->width * fb->height * 3;
      uint8_t *rgb = (uint8_t*) malloc(rgbLen);
      bool rgbOk = rgb && fmt2rgb888(fb->buf, fb->len, fb->format, rgb);

      if (rgbOk) {
        int cx, cy;
        if (trouverCentroidCouleur(rgb, fb->width, fb->height, cx, cy)) {
          // Appliquer la rotation si nécessaire pour que les offsets soient dans le même sens que l'affichage
          int cxR = cx, cyR = cy, largeurR = fb->width, hauteurR = fb->height;
          if (ROTATION_GAUCHE_90) {
            cxR = cy;
            cyR = fb->width - 1 - cx;
            largeurR = fb->height;
            hauteurR = fb->width;
          }
          int offsetX = (cxR - largeurR / 2) * 100 / (largeurR / 2);
          int offsetY = (cyR - hauteurR / 2) * 100 / (hauteurR / 2);
          SerialMega.print("T,");
          SerialMega.print(offsetX);
          SerialMega.print(",");
          SerialMega.println(offsetY);
        } else {
          SerialMega.println("T,NONE");
        }
      } else {
        SerialMega.println("T,NONE");
      }
      if (rgb) free(rgb);

      // Vérifier les commandes entrantes (arrêt 't', photo 'P', flash...)
      if (SerialMega.available()) {
        char c = SerialMega.read();
        if (c == 't') {
          modeSuivi = false;
        } else if (c == 'P') {
          traiterEtSauverFrame(fb); // réutiliser la frame courante pour la photo
        } else if (c == 'F') {
          digitalWrite(LED_FLASH_PIN, HIGH);
        } else if (c == 'f') {
          digitalWrite(LED_FLASH_PIN, LOW);
        }
      }

      esp_camera_fb_return(fb);
    } else if (SerialMega.available()) {
      char c = SerialMega.read();
      if (c == 't') modeSuivi = false;
    }

    delay(SUIVI_DELAI_MS);
  }

  Serial.println("Suivi humain : arrêté");
}

// ============================================================================
// GESTION DES PHOTOS (listage, affichage, suppression)
// ============================================================================
void envoyerListePhotos(WiFiClient &client) {
  client.print("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n\r\n");
  client.print("<html><body><h3>Photos du bras robotique</h3>");

  int nbPhotos = 0;
  client.print("<ul>");
  File racine = LittleFS.open("/");
  File fichier = racine.openNextFile();
  while (fichier) {
    String nom = fichier.name();
    if (!nom.startsWith("/")) nom = "/" + nom;
    if (nom.endsWith(".jpg")) {
      nbPhotos++;
      client.print("<li><a href=\"/photo" + nom + "\">" + nom + "</a> - ");
      client.print("<a href=\"/delete" + nom + "\" onclick=\"return confirm('Supprimer " + nom + " ?')\">supprimer</a></li>");
    }
    fichier = racine.openNextFile();
  }
  client.print("</ul>");

  if (nbPhotos == 0) {
    client.print("<p>Aucune photo enregistrée.</p>");
  } else {
    client.print("<p><a href=\"/delete-all\" onclick=\"return confirm('Supprimer les " + String(nbPhotos) + " photos ?')\">Tout supprimer (" + String(nbPhotos) + ")</a></p>");
  }
  client.print("</body></html>");
}

void envoyerPhoto(WiFiClient &client, String requete) {
  int debut = requete.indexOf("/photo/") + 7;
  int fin = requete.indexOf(' ', debut);
  String nom = "/" + requete.substring(debut, fin);

  File f = LittleFS.open(nom, FILE_READ);
  if (!f) {
    client.print("HTTP/1.1 404 Not Found\r\n\r\n");
    return;
  }

  client.print("HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\n\r\n");
  uint8_t tampon[512];
  while (f.available()) {
    size_t lu = f.read(tampon, sizeof(tampon));
    client.write(tampon, lu);
  }
  f.close();
}

void supprimerPhoto(WiFiClient &client, String requete) {
  int debut = requete.indexOf("/delete/") + 8;
  int fin = requete.indexOf(' ', debut);
  String nom = "/" + requete.substring(debut, fin);

  if (LittleFS.exists(nom)) {
    LittleFS.remove(nom);
    Serial.println("Photo supprimée : " + nom);
  }

  client.print("HTTP/1.1 302 Found\r\nLocation: /photos\r\n\r\n");
}

void supprimerToutesPhotos(WiFiClient &client) {
  int nbSupprimees = 0;
  File racine = LittleFS.open("/");
  File fichier = racine.openNextFile();
  while (fichier) {
    String nom = fichier.name();
    if (!nom.startsWith("/")) nom = "/" + nom;
    bool estPhoto = nom.endsWith(".jpg");
    fichier = racine.openNextFile(); // avancer avant suppression
    if (estPhoto) {
      LittleFS.remove(nom);
      nbSupprimees++;
    }
  }
  Serial.println(String(nbSupprimees) + " photo(s) supprimée(s)");

  client.print("HTTP/1.1 302 Found\r\nLocation: /photos\r\n\r\n");
}