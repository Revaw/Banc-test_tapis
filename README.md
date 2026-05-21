# Banc de test et de programmation tapis chauffant

Projet PlatformIO pour carte de banc basee sur `STM32H743VIT6` destinee a :

- programmer une carte `tapis chauffant` via `UART0` de l'`ESP32-C3`
- piloter l'alimentation de test `42 V`
- verifier les rails `12 V` et `3.3 V`
- tester les bus `RS485` BMS et `RS485` externe
- tester la sortie tapis avec une charge legere
- afficher un verdict `PASS/FAIL`
- enregistrer les traces et resultats sur microSD

Le projet est initialise comme base de travail modulaire. Les futures fonctions seront ajoutees feature par feature.

## Structure

- `src/app_entry.cpp` : point d'entree minimal
- `include/BancConfig.h` : configuration materielle et seuils
- `lib/BancTestBenchApp` : orchestration globale
- `lib/Esp32Programmer` : logique d'entree bootloader et base du futur flasher
- `lib/ModbusLib` : bibliotheque Modbus reprise du projet tapis chauffant
- `docs/` : documentation initiale et algorithme de programmation ESP32-C3

## Etat initial

Cette premiere version fournit :

- le squelette PlatformIO STM32
- l'architecture logicielle modulaire
- le pilotage de base des etats du banc
- les abstractions alimentation / mesures / RS485 / affichage
- la base de l'algorithme de programmation `ESP32-C3`
- la documentation initiale

Le televersement complet du binaire ESP32 n'est pas encore finalise dans cette revision : la classe `Esp32Programmer` prepare l'entree en bootloader et la synchro serie, et la suite sera branchee sur `esp-serial-flasher`.

## Commandes serie utiles

Via le moniteur serie STM32 :

- `help`
- `status`
- `start`
- `readrails`
- `bootloader`
- `sync`
- `flash`
- `reset_esp`
- `power_on`
- `power_off`

## Documentation

- [docs/README.md](docs/README.md)
- [docs/architecture_banc_test.md](docs/architecture_banc_test.md)
- [docs/esp32_c3_flashing.md](docs/esp32_c3_flashing.md)
- [docs/pinout_stm32_mapping.md](docs/pinout_stm32_mapping.md)
- [docs/roadmap_feature_par_feature.md](docs/roadmap_feature_par_feature.md)
