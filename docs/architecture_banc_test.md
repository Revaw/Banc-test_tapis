# Architecture du banc de test

## Objectif

Le STM32 du banc doit centraliser :

- l'alimentation de la carte tapis
- la programmation de l'`ESP32-C3`
- les mesures analogiques
- les tests `RS485`
- le verdict et les logs

## Decoupage logiciel

### `BancTestBenchApp`

Orchestration principale :

- demarrage global
- console serie de debug
- machine d'etats du banc
- enchainement `detect -> power -> flash -> boot -> tests -> verdict`

### `BenchPowerControl`

Responsable de :

- `POWER_42V_EN`
- retour `POWER_GOOD`
- coupure en fin de sequence ou en defaut

### `BenchMeasurements`

Responsable de :

- presence carte
- rail `12 V`
- rail `3.3 V`
- courant sortie tapis

### `Esp32Programmer`

Responsable de :

- commande `BOOT/GPIO9`
- commande `EN`
- entree en bootloader serie
- synchro protocole ROM `ESP32-C3`
- futur televersement du firmware depuis microSD

### `Rs485Port`

Abstraction simple pour :

- `HardwareSerial`
- direction `DE/RE`
- ecriture half-duplex

### `ModbusLib`

Utilitaires :

- CRC16
- construction de trames au meme format que le projet tapis chauffant
- socle pour les futurs tests BMS et Modbus externe

## Sequence cible

1. `READY`
2. detection carte
3. activation `42 V`
4. validation `12 V` et `3.3 V`
5. programmation `ESP32-C3`
6. reset en mode application
7. test `RS485_BMS_SIM`
8. test `RS485_EXT_TEST`
9. test sortie tapis
10. `PASS` ou `FAIL`

## Choix d'implementation initiaux

- code modulaire comme le projet `tapis chauffant`
- point d'entree `app_entry.cpp` minimal
- etats lisibles et courts
- mode simulation actif dans cette premiere revision
- flash `ESP32-C3` prepare, puis complete dans une revision suivante

## Pinout retenu

Le mapping STM32 retenu pour la branche `dev` est documente dans :

- [pinout_stm32_mapping.md](pinout_stm32_mapping.md)
