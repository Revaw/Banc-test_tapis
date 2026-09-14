# Roadmap feature par feature

## Base creee

- projet PlatformIO STM32H743
- `git`
- structure modulaire
- etats du banc
- abstractions alimentation / mesures / RS485
- base de programmation `ESP32-C3`

## Etape 1

Finaliser la table de broches reelle :

- `BOOT`
- `EN`
- `POWER_42V_EN`
- `POWER_42V_GOOD`
- `ADC`
- `RS485`
- `ST7735`
- microSD

## Etape 2

Integrer le flash complet `ESP32-C3` :

- microSD
- chargement du binaire
- `esp-serial-flasher`
- verification `MD5`

## Etape 3

Brancher les vraies mesures :

- presence carte
- `12 V`
- `3.3 V`
- courant sortie tapis

## Etape 4

Ajouter le test BMS :

- emulateur Daly
- scenarios `0x0038`, `0x0052`, `0x006B`

## Etape 5

Ajouter le test Modbus externe :

- mode maitre ou esclave
- validation des trames

## Etape 6

Ajouter l'ecran `ST7735`

## Etape 7

Ajouter les logs microSD :

- result csv
- trace txt

