# 🤖 Arduino Mega 2560 - Système de Contrôle Industriel

[![PlatformIO CI](https://img.shields.io/badge/PlatformIO-Compatible-orange.svg)](https://platformio.org/)
[![Arduino](https://img.shields.io/badge/Arduino-Mega%202560-blue.svg)](https://www.arduino.cc/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

## 📋 Description

Système de contrôle avancé pour Arduino Mega 2560 conçu pour des applications industrielles de précision. Le système intègre :

- **Contrôle moteur pas-à-pas** avec profils de vitesse personnalisables
- **Mesure de force** via capteur HX711 avec seuils de sécurité
- **Interface utilisateur** avec écran LCD I2C et pavé numérique 4x4
- **Séquences automatisées** pour processus industriels complexes
- **Contrôles de vide et UV** pour applications spécialisées

## 🔧 Composants Matériels

### Microcontrôleur
- **Arduino Mega 2560** (ATmega2560, 16MHz)

### Actuateurs
- Moteur pas-à-pas (6400 pas/tour)
- Système de vide double (pièce + chambre)
- Lampe UV pour polymérisation

### Capteurs
- **HX711** - Capteur de force/poids haute précision
- **Pavé numérique 4x4** - Interface de contrôle

### Affichage
- **LCD I2C 16x2** - Affichage d'état temps réel

## 📊 Pinout Arduino Mega 2560

```
┌─────────────────────────────────────┐
│            ARDUINO MEGA 2560        │
├─────────────────────────────────────┤
│ Moteur Pas-à-Pas:                  │
│   Pin 4  → stepPin (impulsions)     │
│   Pin 5  → directionPin (direction) │
│   Pin 6  → enablePin (activation)   │
├─────────────────────────────────────┤
│ Capteur HX711:                      │
│   Pin 2  → DT_PIN (données)         │
│   Pin 3  → SCK_PIN (horloge)        │
├─────────────────────────────────────┤
│ Contrôles Système:                  │
│   Pin 7  → Vide pièce               │
│   Pin 8  → Vide chambre             │
│   Pin 38 → Lampe UV                 │
├─────────────────────────────────────┤
│ LCD I2C:                            │
│   Pin 20 → SDA (données I2C)        │
│   Pin 21 → SCL (horloge I2C)        │
│   Adresse: 0x27                     │
├─────────────────────────────────────┤
│ Pavé Numérique 4x4:                 │
│   Lignes: 22, 24, 26, 28            │
│   Colonnes: 30, 32, 34, 36          │
└─────────────────────────────────────┘
```

## 🎮 Guide d'Utilisation

### Touches de Mouvement (Maintien)
| Touche | Action | Vitesse |
|--------|--------|---------|
| **A** | Montée rapide | 80 RPM |
| **B** | Montée lente | 10 RPM |
| **C** | Descente lente | 10 RPM |
| **D** | Descente rapide | 80 RPM |

### Séquences Automatiques (Clic)
| Touche | Séquence | Description |
|--------|----------|-------------|
| **1** | Phase 1 | Compression → Traction → Vide |
| **2** | Phase 2 | Assemblage final + UV (25s) |
| **3** | Phase 3 | Retour position + Reset vides |

### Contrôles Manuels
| Touche | Action | État |
|--------|--------|------|
| **7** | Vide chambre | ON |
| **8** | Vide pièce | ON |
| **9** | Lampe UV | ON |
| **\*** | Vide chambre | OFF |
| **0** | Vide pièce | OFF |
| **#** | Lampe UV | OFF |

## 🛠️ Installation et Compilation

### Prérequis
- [VS Code](https://code.visualstudio.com/)
- [PlatformIO Extension](https://platformio.org/install/ide?install=vscode)
- Arduino Mega 2560

### Bibliothèques (Installation Automatique)
```ini
lib_deps = 
    bogde/HX711@^0.7.5                    # Capteur de force
    chris--a/Keypad@^3.1.1                # Pavé numérique
    marcoschwartz/LiquidCrystal_I2C@^1.1.4 # LCD I2C
    Wire                                   # Communication I2C
```

### Compilation
```bash
# Cloner le repository
git clone https://github.com/Lauvick/arduino-mega-control-system.git
cd arduino-mega-control-system

# Compiler avec PlatformIO
pio run

# Compiler et téléverser
pio run --target upload

# Moniteur série (115200 baud)
pio device monitor
```

## ⚙️ Configuration Avancée

### Paramètres de Force (via série)
```
SC<valeur>   → Seuil compression (défaut: 2000)
ST<valeur>   → Seuil traction (défaut: 30000)
```

### Profils de Vitesse (via série)
```
RCD<valeur>  → RPM compression début (défaut: 60)
RCF<valeur>  → RPM compression fin (défaut: 5)
RTD<valeur>  → RPM traction début (défaut: 5)
RTF<valeur>  → RPM traction fin (défaut: 60)
RR<valeur>   → RPM rapide (défaut: 80)
RL<valeur>   → RPM lent (défaut: 10)
```

## 📈 Spécifications Techniques

| Paramètre | Valeur | Unité |
|-----------|--------|-------|
| Tension d'alimentation | 7-12 | VDC |
| Fréquence processeur | 16 | MHz |
| RAM disponible | 8 | KB |
| Flash disponible | 256 | KB |
| Résolution capteur | 24 | bits |
| Vitesse série | 115200 | baud |
| Précision moteur | 6400 | pas/tour |

## 🔒 Sécurités Intégrées

- ✅ **Arrêt automatique** sur seuils de force
- ✅ **Protection sur-course** moteur
- ✅ **Surveillance continue** capteurs
- ✅ **Mode d'urgence** via touches
- ✅ **Timeouts** sur séquences longues

## 📊 Utilisation Mémoire

```
RAM:   [===       ]  26.6% (2182/8192 bytes)
Flash: [=         ]   7.6% (19230/253952 bytes)
```

## 🐛 Dépannage

### Problèmes Courants

**LCD ne s'affiche pas :**
- Vérifier l'adresse I2C (scanner avec `i2c_scanner.ino`)
- Contrôler les connexions SDA/SCL

**Capteur HX711 instable :**
- Recalibrer avec `balance.tare()`
- Vérifier les connexions DT/SCK

**Moteur ne répond pas :**
- Contrôler `enablePin` (LOW = activé)
- Vérifier l'alimentation moteur

## 📝 Changelog

### v1.0.0 (2024-10-03)
- ✨ Version initiale PlatformIO
- ✨ Système de contrôle complet
- ✨ Interface pavé numérique
- ✨ Séquences automatisées
- ✨ Contrôles de sécurité

## 🤝 Contribution

Les contributions sont les bienvenues ! Pour contribuer :

1. Fork le projet
2. Créer une branche feature (`git checkout -b feature/AmazingFeature`)
3. Commit les changements (`git commit -m 'Add AmazingFeature'`)
4. Push vers la branche (`git push origin feature/AmazingFeature`)
5. Ouvrir une Pull Request

## 📄 License

Ce projet est sous licence MIT. Voir `LICENSE` pour plus de détails.

## 👨‍💻 Auteur

**Lauvick** - [GitHub](https://github.com/Lauvick)

## 🙏 Remerciements

- Arduino Community
- PlatformIO Team
- Contributeurs des bibliothèques utilisées