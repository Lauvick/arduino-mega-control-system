// Arduino Mega 2560 - Version PlatformIO avec LCD I2C
#include <Arduino.h>
#include "HX711.h"
#include <Keypad.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ============ LCD I2C (SDA=20, SCL=21) ============
LiquidCrystal_I2C lcd(0x27, 16, 2); // Adresse 0x27 (à changer si besoin)

// ============ PINS MOTEUR, CAPTEURS et LAMPE UV (Mega 2560) ============
#define DT_PIN 2
#define SCK_PIN 3
#define stepPin 4
#define directionPin 5
#define enablePin 6
#define Vide 7
#define VideChambre 8
#define Lampe 38 //PIN de la lampe UV

// ============ CONFIGURATION PAVÉ 4x4 ============
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

// Pins pavé (utilise les pins hautes du Mega)
byte rowPins[ROWS] = {22, 24, 26, 28};
byte colPins[COLS] = {30, 32, 34, 36};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// HX711
HX711 balance;
const float FACTEUR_CALIBRATION = -917.418270;
float zero_reference = 6075;

// Seuils de force
float SEUIL_COMPRESSION = 2000;//2000 avant
float SEUIL_TRACTION = 30000;

// Profil de vitesse
float RPM_COMPRESSION_DEBUT = 60, TOURS_COMPRESSION_DEBUT = 4.5, RPM_COMPRESSION_FIN = 5;
float RPM_TRACTION_DEBUT = 5, TOURS_TRACTION_DEBUT = 0.4, RPM_TRACTION_FIN = 60, TOURS_TRACTION_FIN = 4.6;
float RPM_RAPIDE = 80; // Augmenté de 50 à 80 RPM
float RPM_LENT = 10;   // Vitesse lente pour touches B et C

// Variables moteur
const int PAS_PAR_TOUR = 6400;
bool motorRunning = false, motorEnabled = false;
int motorDirection = 0; // 0=descente, 1=montée
bool modeRapide = false; // Mode descente rapide avec touche D
bool modeAscensionRapide = false; // Mode montée rapide avec touche A
bool modeAscensionLente = false; // Mode montée lente avec touche B
bool modeDescenteLente = false; // Mode descente lente avec touche C

// Variables pour touches à maintien (A, B, C, D)
bool toucheAActive = false;
bool toucheBActive = false;
bool toucheCActive = false;
bool toucheDActive = false;
unsigned long dernierScanTouches = 0;
const unsigned long INTERVALLE_SCAN_TOUCHES = 50; // Scan touches à maintien toutes les 50ms

// Profil et calcul vitesse
long pasTotal = 0, pasChangementVitesse = 0;
float rpmActuel = 5;
int stepDelay = 0;

// Protection directionnelle
bool compressionReached = false, tractionReached = false;

// Timing
unsigned long lastStepTime = 0, derniereMesureForce = 0, dernierTraceur = 0;
const unsigned long INTERVALLE_FORCE = 200, INTERVALLE_TRACEUR = 50;

// Force
float force_relative = 0;

// Mode traceur
bool modeTraceur = true;

// Contrôle vide
bool videActive = false;

// Épaisseur colle et palier final
float X = 0.005;
float TOURS_PALIER_FINAL = 0.1 * (1.7 - X) / 1.7;

// ---------------- Déclarations des fonctions ----------------
void calculerVitesse();
void stepMoteur();
void avancerMoteurVers(long pasMax);
void handleKeypadInput(char key);
void handleSerialCommand();

// ---------------- Fonctions utilitaires ----------------
void calculerVitesse() {
  if (modeRapide || modeDescenteLente) {
    rpmActuel = (modeRapide) ? RPM_RAPIDE : RPM_LENT;
  } else if (modeAscensionRapide || modeAscensionLente) {
    rpmActuel = (modeAscensionRapide) ? RPM_RAPIDE : RPM_LENT;
  } else if (motorDirection == 0) {
    rpmActuel = (pasTotal < pasChangementVitesse) ? RPM_COMPRESSION_DEBUT : RPM_COMPRESSION_FIN;
  } else {
    rpmActuel = (pasTotal < pasChangementVitesse) ? RPM_TRACTION_DEBUT : RPM_TRACTION_FIN;
  }

  stepDelay = int((60L * 1000000L) / (rpmActuel * PAS_PAR_TOUR));
}

void stepMoteur() {
  digitalWrite(stepPin, HIGH);
  delayMicroseconds(stepDelay / 2);
  digitalWrite(stepPin, LOW);
  delayMicroseconds(stepDelay / 2);
  pasTotal++;
  calculerVitesse();
}

void avancerMoteurVers(long pasMax) {
  while (pasTotal < pasMax) {
    unsigned long currentTime = micros();
    if (motorRunning && motorEnabled && (currentTime - lastStepTime >= stepDelay)) {
      stepMoteur();
      lastStepTime = currentTime;
    }
  }
}

// ---------------- Setup ----------------
void setup() {
  pinMode(stepPin, OUTPUT);
  pinMode(directionPin, OUTPUT);
  pinMode(enablePin, OUTPUT);
  pinMode(Vide, OUTPUT);
  pinMode(VideChambre, OUTPUT);
  pinMode(Lampe, OUTPUT);

  digitalWrite(directionPin, LOW);
  digitalWrite(enablePin, LOW);
  digitalWrite(VideChambre, LOW);
  digitalWrite(Lampe, LOW);

  motorEnabled = true;
  Serial.begin(115200);

  // Initialisation HX711
  balance.begin(DT_PIN, SCK_PIN);
  balance.set_scale(FACTEUR_CALIBRATION);
  balance.tare();
  delay(1000);

  // Initialisation LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Systeme Pret");

  if (!modeTraceur) {
    Serial.println("=== PlatformIO Mega 2560 - Système Unifié ===");
    Serial.println("Pavé numérique intégré:");
    Serial.println("- Touche 1 : Phase 1 (Compression + Traction + Vide)");
    Serial.println("- Touche 2 : Phase 2 (Compression finale avec colle)");
    Serial.println("- Touche 3 : Phase 3 (Retour position + vides OFF)");
    Serial.println("=== Système prêt ===");
  }
}

// ---------------- Loop ----------------
void loop() {
  unsigned long currentTime = micros();
  unsigned long currentMillis = millis();

  // ========== GESTION PAVÉ NUMÉRIQUE ==========
  char key = keypad.getKey();
  if (key && key != 'A' && key != 'B' && key != 'C' && key != 'D') {
    // Touches à clic : arrêter toutes les actions en cours et exécuter la fonction
    if (toucheAActive || toucheBActive || toucheCActive || toucheDActive) {
      // Arrêter toute action en cours
      toucheAActive = false;
      toucheBActive = false;
      toucheCActive = false;
      toucheDActive = false;
      modeRapide = false;
      modeAscensionRapide = false;
      modeAscensionLente = false;
      modeDescenteLente = false;
      motorRunning = false;
      Serial.println("Action en cours arrêtée - nouvelle touche");
    }
    handleKeypadInput(key);
  }
  
  // ========== GESTION TOUCHES À MAINTIEN (A, B, C, D) - SCAN PÉRIODIQUE ==========
  if (currentMillis - dernierScanTouches >= INTERVALLE_SCAN_TOUCHES) {
    dernierScanTouches = currentMillis;
    
    // Vérifier l'état actuel de chaque touche à maintien
    bool aPressed = false, bPressed = false, cPressed = false, dPressed = false;
    
    // Scanner le keypad pour détecter les touches maintenues (scan rapide)
    for (byte r = 0; r < ROWS; r++) {
      pinMode(rowPins[r], OUTPUT);
      digitalWrite(rowPins[r], LOW);
      delayMicroseconds(10); // Délai minimal pour stabilisation
      
      for (byte c = 0; c < COLS; c++) {
        if (digitalRead(colPins[c]) == LOW) {
          switch(keys[r][c]) {
            case 'A': aPressed = true; break;
            case 'B': bPressed = true; break;
            case 'C': cPressed = true; break;
            case 'D': dPressed = true; break;
          }
        }
      }
      digitalWrite(rowPins[r], HIGH);
    }
    
    // ========== TRAITEMENT TOUCHE A (MONTÉE RAPIDE) ==========
    if (aPressed && !toucheAActive) {
      toucheAActive = true;
      modeAscensionRapide = true;
      digitalWrite(directionPin, HIGH);
      motorDirection = 1;
      motorRunning = true;
      pasTotal = 0;
      calculerVitesse();
      Serial.println("Montée rapide activée - maintenir A");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Montee rapide");
      lcd.setCursor(0, 1);
      lcd.print("80 RPM - Hold A");
    } else if (!aPressed && toucheAActive) {
      toucheAActive = false;
      modeAscensionRapide = false;
      motorRunning = false;
      Serial.println("Montée rapide désactivée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Arret montee");
      lcd.setCursor(0, 1);
      lcd.print("rapide");
    }
    
    // ========== TRAITEMENT TOUCHE B (MONTÉE LENTE) ==========
    if (bPressed && !toucheBActive) {
      toucheBActive = true;
      modeAscensionLente = true;
      digitalWrite(directionPin, HIGH);
      motorDirection = 1;
      motorRunning = true;
      pasTotal = 0;
      calculerVitesse();
      Serial.println("Montée lente activée - maintenir B");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Montee lente");
      lcd.setCursor(0, 1);
      lcd.print("10 RPM - Hold B");
    } else if (!bPressed && toucheBActive) {
      toucheBActive = false;
      modeAscensionLente = false;
      motorRunning = false;
      Serial.println("Montée lente désactivée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Arret montee");
      lcd.setCursor(0, 1);
      lcd.print("lente");
    }
    
    // ========== TRAITEMENT TOUCHE C (DESCENTE LENTE) ==========
    if (cPressed && !toucheCActive) {
      toucheCActive = true;
      modeDescenteLente = true;
      digitalWrite(directionPin, LOW);
      motorDirection = 0;
      motorRunning = true;
      pasTotal = 0;
      calculerVitesse();
      Serial.println("Descente lente activée - maintenir C");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Descente lente");
      lcd.setCursor(0, 1);
      lcd.print("10 RPM - Hold C");
    } else if (!cPressed && toucheCActive) {
      toucheCActive = false;
      modeDescenteLente = false;
      motorRunning = false;
      Serial.println("Descente lente désactivée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Arret descente");
      lcd.setCursor(0, 1);
      lcd.print("lente");
    }
    
    // ========== TRAITEMENT TOUCHE D (DESCENTE RAPIDE) ==========
    if (dPressed && !toucheDActive) {
      toucheDActive = true;
      modeRapide = true;
      digitalWrite(directionPin, LOW);
      motorDirection = 0;
      motorRunning = true;
      pasTotal = 0;
      calculerVitesse();
      Serial.println("Descente rapide activée - maintenir D");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Descente rapide");
      lcd.setCursor(0, 1);
      lcd.print("80 RPM - Hold D");
    } else if (!dPressed && toucheDActive) {
      toucheDActive = false;
      modeRapide = false;
      motorRunning = false;
      Serial.println("Descente rapide désactivée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Arret descente");
      lcd.setCursor(0, 1);
      lcd.print("rapide");
    }
  }
  
  // ========== VÉRIFICATION SEUIL EN MODE RAPIDE ==========
  if (modeRapide && toucheDActive) {
    // Vérifier le seuil de compression en mode rapide
    if (force_relative > SEUIL_COMPRESSION) {
      toucheDActive = false;
      modeRapide = false;
      motorRunning = false;
      Serial.println("Descente rapide arrêtée - seuil compression atteint");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Seuil compression");
      lcd.setCursor(0, 1);
      lcd.print("atteint!");
    }
  }

  // Mouvement moteur
  if (motorRunning && motorEnabled && (currentTime - lastStepTime >= stepDelay)) {
    stepMoteur();
    lastStepTime = currentTime;

    if (motorDirection == 1 && pasTotal >= (TOURS_TRACTION_DEBUT + TOURS_TRACTION_FIN) * PAS_PAR_TOUR) {
      motorRunning = false;
      if (!modeTraceur) Serial.println("!!! Limite de tours atteinte en traction !!!");
    }
  }

  // Mesure force
  if (currentMillis - derniereMesureForce >= INTERVALLE_FORCE) {
    derniereMesureForce = currentMillis;
    if (balance.is_ready()) {
      float force = balance.get_units(1);
      force_relative = force - zero_reference;

      // Seuil compression
      if (force_relative > SEUIL_COMPRESSION) {
        compressionReached = true;
        if (motorDirection == 0 && motorRunning && !modeRapide) {
          motorRunning = false;
          if (!videActive) {
            digitalWrite(Vide, HIGH);
            delay(5000);
            videActive = true;
            if (!modeTraceur) Serial.println("Seuil compression atteint, vide activé");
          }
        }
      } else if (force_relative < SEUIL_COMPRESSION * 0.9) {
        compressionReached = false;
      }

      // Seuil traction
      if (force_relative < -SEUIL_TRACTION) {
        tractionReached = true;
        if (motorDirection == 1 && motorRunning) {
          motorRunning = false;
          if (!modeTraceur) Serial.println("Seuil traction atteint");
        }
      } else if (force_relative > -SEUIL_TRACTION * 0.9) {
        tractionReached = false;
      }
    }
  }

  // Traceur série
  if (modeTraceur && (currentMillis - dernierTraceur >= INTERVALLE_TRACEUR)) {
    dernierTraceur = currentMillis;
    Serial.println(force_relative);
  }

  // Commandes série
  static unsigned long lastSerialCheck = 0;
  if (currentMillis - lastSerialCheck > 10) {
    lastSerialCheck = currentMillis;
    if (Serial.available()) handleSerialCommand();
  }
}

// ================ GESTION PAVÉ NUMÉRIQUE ================
void handleKeypadInput(char key) {
  switch (key) {
    // === Phase 1 : Compression + Traction + Vide ===
    case '1':
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Etape 1 :");
      lcd.setCursor(0, 1);
      lcd.print("Compression");

      if (!compressionReached && !tractionReached) {
        // Réinitialisation profils
        RPM_COMPRESSION_DEBUT = 100; TOURS_COMPRESSION_DEBUT = 4.5; RPM_COMPRESSION_FIN = 5;
        RPM_TRACTION_DEBUT = 5; TOURS_TRACTION_DEBUT = 0.4; RPM_TRACTION_FIN = 100; TOURS_TRACTION_FIN = 4.6;

        // Compression
        videActive = false;
        digitalWrite(Vide, LOW);
        digitalWrite(directionPin, LOW);
        motorDirection = 0;
        motorRunning = true;
        pasTotal = 0;
        pasChangementVitesse = TOURS_COMPRESSION_DEBUT * PAS_PAR_TOUR;
        calculerVitesse();
        Serial.println("Début compression...");

        while (!compressionReached) {
          if (balance.is_ready()) {
            float force = balance.get_units(1);
            force_relative = force - zero_reference;
            if (force_relative > SEUIL_COMPRESSION) {
              compressionReached = true;
              motorRunning = false;
              Serial.println("Seuil compression atteint !");
              lcd.setCursor(0, 0);
              lcd.print("Etape 1 :");
              lcd.setCursor(0, 1);
              lcd.print("Compression terminee");
            }
          }
          if (motorRunning && motorEnabled) stepMoteur();
        }

        // Activer vide
        if (!videActive) {
          delay(300);
          digitalWrite(Vide, HIGH);
          delay(3000);
          videActive = true;
          Serial.println("Vide activé !");
        }

        // Traction
        digitalWrite(directionPin, HIGH);
        motorDirection = 1;
        motorRunning = true;
        pasTotal = 0;
        pasChangementVitesse = TOURS_TRACTION_DEBUT * PAS_PAR_TOUR;
        calculerVitesse();
        Serial.println("Début traction...");
        lcd.setCursor(0, 0);
        lcd.print("Etape 1 :");
        lcd.setCursor(0, 1);
        lcd.print("Traction en cours...");
        avancerMoteurVers((TOURS_TRACTION_DEBUT + TOURS_TRACTION_FIN) * PAS_PAR_TOUR);

        motorRunning = false;
        Serial.println("Phase 1 terminée");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Etape 1 :terminee");
        lcd.setCursor(0, 1);
        lcd.print("Vide Piece Actif");
      }
      break;

    // === Phase 2 : Compression finale avec colle ===
    case '2':
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Etape 2 :");
      lcd.setCursor(0, 1);
      lcd.print("Descente assemblage");

      if (!compressionReached) {
        Serial.println("Début phase 2");

        digitalWrite(directionPin, LOW);
        motorDirection = 0;
        motorRunning = true;

        // Palier 1
        pasTotal = 0; 
        pasChangementVitesse = 4.5 * PAS_PAR_TOUR; 
        RPM_COMPRESSION_DEBUT = 80; 
        calculerVitesse();
        avancerMoteurVers(pasChangementVitesse);

        // Palier 2
        pasTotal = 0; 
        pasChangementVitesse = 0.4 * PAS_PAR_TOUR; 
        RPM_COMPRESSION_DEBUT = 5; 
        calculerVitesse();
        avancerMoteurVers(pasChangementVitesse);

        // Palier 3 : final
        pasTotal = 0; 
        pasChangementVitesse = TOURS_PALIER_FINAL * PAS_PAR_TOUR; 
        RPM_COMPRESSION_DEBUT = 1; 
        calculerVitesse();
        avancerMoteurVers(pasChangementVitesse);
        
        motorRunning = false;
        
        // Activer vide chambre
        delay(3000);
        digitalWrite(VideChambre, HIGH);
        Serial.println("Vide chambre activé !");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Etape 2 :");
        lcd.setCursor(0, 1);
        lcd.print("Vide chambre actif");
        
        // Attendre 15 secondes
        Serial.println("Attente 15 secondes...");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Attente...");
        for(int i = 15; i > 0; i--) {
          lcd.setCursor(0, 1);
          lcd.print("                "); // Effacer la ligne
          lcd.setCursor(0, 1);
          lcd.print(String(i) + " secondes");
          delay(1000);
        }
        
        // Activer la lampe pendant 25 secondes
        digitalWrite(Lampe, HIGH);
        Serial.println("Lampe activée pour 25 secondes");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Lampe UV ACTIVE");
        for(int i = 25; i > 0; i--) {
          lcd.setCursor(0, 1);
          lcd.print("                "); // Effacer la ligne
          lcd.setCursor(0, 1);
          lcd.print("Reste: " + String(i) + "s");
          delay(1000);
        }
        
        // Éteindre la lampe
        digitalWrite(Lampe, LOW);
        Serial.println("Lampe désactivée");
        
        // Désactiver tous les vides
        digitalWrite(VideChambre, LOW);
        digitalWrite(Vide, LOW);
        videActive = false;
        Serial.println("Tous les vides désactivés");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Vides desactives");
        lcd.setCursor(0, 1);
        lcd.print("Attente 300ms...");
        delay(3000);
        
        // Traction pour retour position initiale
        digitalWrite(directionPin, HIGH);
        motorDirection = 1;
        pasTotal = 0;
        pasChangementVitesse = TOURS_TRACTION_DEBUT * PAS_PAR_TOUR;
        motorRunning = true;
        calculerVitesse();
        Serial.println("Traction vers position initiale activée !");
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Etape 2 :");
        lcd.setCursor(0, 1);
        lcd.print("Retour pos init");
        
        Serial.println("Phase 2 terminée avec séquence complète");
      }
      break;

    // === Phase 3 : Remonter à position initiale ===
    case '3':
      digitalWrite(Vide, LOW);
      digitalWrite(VideChambre, LOW);
      videActive = false;
      Serial.println("Phase 3 : vides désactivés, attente 300 ms...");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Etape 3 :");
      lcd.setCursor(0, 1);
      lcd.print("Desactivation vides");
      delay(300);
      digitalWrite(directionPin, HIGH);
      motorDirection = 1;
      pasTotal = 0;
      pasChangementVitesse = TOURS_TRACTION_DEBUT * PAS_PAR_TOUR;
      motorRunning = true;
      calculerVitesse();
      Serial.println("Traction vers position initiale activée !");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Etape 3 :");
      lcd.setCursor(0, 1);
      lcd.print("Traction en cours...");
      break;

    // === Contrôles vides individuels ===
    case '7': // Activer VideChambre
      digitalWrite(VideChambre, HIGH);
      Serial.println("Vide chambre activé manuellement");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Vide chambre");
      lcd.setCursor(0, 1);
      lcd.print("ACTIVE");
      break;

    case '8': // Activer Vide
      digitalWrite(Vide, HIGH);
      videActive = true;
      Serial.println("Vide pièce activé manuellement");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Vide piece");
      lcd.setCursor(0, 1);
      lcd.print("ACTIVE");
      break;

    case '*': // Désactiver VideChambre
      digitalWrite(VideChambre, LOW);
      Serial.println("Vide chambre désactivé manuellement");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Vide chambre");
      lcd.setCursor(0, 1);
      lcd.print("DESACTIVE");
      break;

    case '0': // Désactiver Vide
      digitalWrite(Vide, LOW);
      videActive = false;
      Serial.println("Vide pièce désactivé manuellement");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Vide piece");
      lcd.setCursor(0, 1);
      lcd.print("DESACTIVE");
      break;

    case '9': // Activer Lampe
      digitalWrite(Lampe, HIGH);
      Serial.println("Lampe activée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Lampe");
      lcd.setCursor(0, 1);
      lcd.print("ACTIVE");
      break;

    case '#': // Désactiver Lampe
      digitalWrite(Lampe, LOW);
      Serial.println("Lampe désactivée");
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Lampe");
      lcd.setCursor(0, 1);
      lcd.print("DESACTIVE");
      break;

    default:
      if (!modeTraceur) {
        Serial.print("Touche non assignée: ");
        Serial.println(key);
      }
      break;
  }
}

void handleSerialCommand() {
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.startsWith("RCD")) RPM_COMPRESSION_DEBUT = cmd.substring(3).toFloat();
  else if (cmd.startsWith("TCD")) TOURS_COMPRESSION_DEBUT = cmd.substring(3).toFloat();
  else if (cmd.startsWith("RCF")) RPM_COMPRESSION_FIN = cmd.substring(3).toFloat();
  else if (cmd.startsWith("RTD")) RPM_TRACTION_DEBUT = cmd.substring(3).toFloat();
  else if (cmd.startsWith("TTD")) TOURS_TRACTION_DEBUT = cmd.substring(3).toFloat();
  else if (cmd.startsWith("RTF")) RPM_TRACTION_FIN = cmd.substring(3).toFloat();
  else if (cmd.startsWith("TTF")) TOURS_TRACTION_FIN = cmd.substring(3).toFloat();
  else if (cmd.startsWith("SC")) SEUIL_COMPRESSION = cmd.substring(2).toFloat();
  else if (cmd.startsWith("ST")) SEUIL_TRACTION = cmd.substring(2).toFloat();
  else if (cmd.startsWith("RR")) RPM_RAPIDE = cmd.substring(2).toFloat();
  else if (cmd.startsWith("RL")) RPM_LENT = cmd.substring(2).toFloat();
  else if (cmd == "VIDE_OFF") {
    digitalWrite(Vide, LOW);
    videActive = false;
    if (!modeTraceur) Serial.println("Vide désactivé manuellement");
  }
}