# Banc de test et de programmation tapis chauffant

Projet PlatformIO pour carte de banc basee sur `STM32H743VIT6` destinee a :

- programmer une carte `tapis chauffant` via `UART0` de l'`ESP32-C3`
- piloter l'alimentation de test `42 V` nominale avec plage acceptee `39-41 V`
- verifier les rails `12 V` et `3.3 V`
- tester les bus `RS485` BMS et `RS485` externe
- tester la sortie tapis avec une charge legere
- afficher un verdict `PASS/FAIL`
- enregistrer les traces et resultats sur microSD

Le projet est initialise comme base de travail modulaire. Les futures fonctions seront ajoutees feature par feature.

## Structure

- `src/main.cpp` : point d'entree minimal
- `include/BancConfig.h` : configuration materielle et seuils
- `lib/BancTestBenchApp` : orchestration globale
- `lib/Esp32Programmer` : logique d'entree bootloader et base du futur flasher
- `lib/ModbusLib` : bibliotheque Modbus reprise du projet tapis chauffant
- `docs/` : documentation initiale et algorithme de programmation ESP32-C3

## Etat actuel

La version active du banc fournit :

- le squelette PlatformIO STM32
- l'application auto de validation alim dans `src/main.cpp`
- la sequence de puissance 1->7 :
- detection carte
- `POWER_42V_EN = OFF`
- verification `12 V` / `3.3 V` proches de `0 V`
- activation `42 V`
- attente de rampe / stabilisation
- validation des rails
- coupure immediate si hors tolerance
- la mesure ADC des rails avec conversion en volts
- l'integration ecran WeAct
- l'integration microSD en `SDMMC1`
- la sequence de programmation `ESP32-C3` preparee mais non chainee a la sequence active

Le projet contient encore des modules legacy (`BancTestBenchApp`, `BenchDisplay`, `BenchBmsSimulator`) mais le firmware actif compile autour de `src/main.cpp`.

## Sequence flash preparee

Le code de flash ESP32-C3 est present et compile :

- firmware attendu : `/firmware.bin` a la racine de la microSD
- entree bootloader ESP32-C3 via `BOOT` et `EN`
- transfert UART0 via `esp-serial-flasher`
- progression et erreurs journalisees par callbacks

Cette sequence n'est pas lancee apres la validation alim. Le flag
`BancOptions::kEnableAutoFlashAfterPowerValidation` reste a `false` dans
`include/BancConfig.h`. Tant que ce flag reste desactive, le banc s'arrete a la
sequence 1->7 avec verdict `PASS/FAIL` puissance.

## Logs et debug

Le banc enregistre automatiquement sur la microSD :

- `/bench_log.txt` : log texte horodate par `millis()`
- `/power_debug.csv` : log CSV avec :
- etape de sequence
- presence carte
- etat power on/off
- ADC bruts `12 V`, `3.3 V`, courant
- tensions reconstruites
- note de debug

Ces logs servent a distinguer :

- un vrai defaut hardware
- une mauvaise calibration ADC
- un probleme de sequence d'alimentation
- un probleme de carte absente / retiree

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
- [docs/archives/pinout_stm32_mapping.md](docs/archives/pinout_stm32_mapping.md) (archive - ancien pinout manuel, remplace par `netlist/NETLIST.md`)
- [docs/roadmap_feature_par_feature.md](docs/roadmap_feature_par_feature.md)

## Flasher le firmware du banc (mode DFU)

Le STM32 se programme par USB en mode DFU (bootloader ROM, toujours
accessible meme si l'application est plantee).

Reperage physique des 3 boutons du module WeAct, de gauche a droite
(la LED est tout a droite) :

1. **RESET** (1er bouton)
2. **BOOT0** (2eme bouton, celui du milieu)
3. K1 utilisateur (3eme, non utilise par le banc)

Procedure :

1. brancher un cable USB-C **avec data** sur le port du module WeAct
   (pas la prise du boitier, qui ne fait que l'alimentation)
2. maintenir **BOOT0** -> appui bref sur **RESET** -> garder BOOT0 encore
   ~0,5 s puis relacher ; l'ecran s'eteint et Windows detecte
   "STM32 Bootloader"
3. lancer `pio run -t upload` (upload_protocol `dfu`)
4. le module redemarre tout seul sur l'application a la fin du flash
   (sinon : appui bref sur RESET)
