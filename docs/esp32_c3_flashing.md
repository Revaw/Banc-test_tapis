# Programmation de l'ESP32-C3 depuis le STM32

## But

Le STM32 du banc doit televerser un firmware stocke sur microSD vers l'`ESP32-C3` de la carte tapis, sans PC.

## Bibliotheques retenues

### Base actuelle du projet

- `HardwareSerial` : liaison `UART0` entre STM32 et `ESP32-C3`
- `Esp32Programmer` : encapsulation locale du pilotage `BOOT` / `EN` et de la synchro
- `SdFat` : lecture du binaire depuis microSD
- `ModbusRtu` : independant du flash, pour les tests RS485

### Bibliotheque a integrer pour le flash complet

- `esp-serial-flasher` d'Espressif

Reference officielle :

- https://github.com/espressif/esp-serial-flasher

Cette bibliotheque est le choix le plus robuste car elle est faite pour programmer un ESP depuis un autre microcontroleur.

## Algorithme de televersement

Le code suit cet enchainement logique :

1. le STM32 verifie que la carte tapis est alimentee et stable
2. le STM32 force `GPIO9/BOOT` en etat download
3. le STM32 pulse `EN` pour reset l'ESP32-C3
4. l'ESP32-C3 demarre dans le bootloader ROM serie
5. le STM32 envoie une commande `SYNC`
6. le STM32 attend une reponse valide du bootloader
7. le STM32 initialise l'acces flash
8. le STM32 envoie les blocs du firmware
9. le STM32 demande une verification `MD5`
10. le STM32 relache `BOOT`
11. le STM32 reset l'ESP32-C3 en mode application

## Ce que fait deja le code

La classe [Esp32Programmer.cpp](../lib/Esp32Programmer/Esp32Programmer.cpp) implemente deja :

- la commande des broches `BOOT` et `EN`
- l'entree en bootloader
- la generation d'une trame `SYNC`
- l'encapsulation `SLIP`
- l'attente d'une reponse du bootloader

## Ce qui manque encore

La premiere revision ne fait pas encore :

- la lecture du binaire sur microSD
- l'envoi `FLASH_BEGIN`
- l'envoi des paquets `FLASH_DATA`
- l'envoi `FLASH_END`
- la verification `SPI_FLASH_MD5`
- la gestion des erreurs detaillees du bootloader

## Pourquoi la synchro `SYNC` est importante

Le bootloader ROM ESP attend des paquets `SLIP`. Avant tout flash, il faut verifier que :

- la ligne serie fonctionne
- le `BOOT` a bien ete force
- le reset a bien mis l'ESP dans le bon mode

Sans `SYNC` valide, il ne faut pas commencer l'ecriture flash.

## Format logique des paquets

Le protocole ROM utilise :

- un paquet commande
- un encodage `SLIP`
- un identifiant de commande
- une taille de payload
- un checksum pour les commandes de type `*_DATA`

Dans la base code actuelle :

- `sync()` prepare le payload de synchro
- `writeCommand()` construit l'entete du paquet
- `slipEncodeByte()` echappe `0xC0` et `0xDB`
- `readResponseForCommand()` attend la trame retour

## Strategie recommande pour la suite

La suite recommandee est :

1. garder `Esp32Programmer` comme facade locale du projet
2. brancher `esp-serial-flasher` a l'interieur de cette facade
3. faire lire le fichier `merged-flash.bin` depuis microSD
4. televerser a l'adresse `0x0`
5. verifier le hash avant verdict `PASS`

## Fichier binaire conseille

Le plus simple pour le banc est d'utiliser un binaire fusionne :

- `merged-flash.bin`

Ce binaire contient deja les segments a programmer et evite d'avoir plusieurs fichiers a flasher.

## Sources officielles

- https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html
- https://docs.espressif.com/projects/esptool/en/release-v4/esp32/advanced-topics/serial-protocol.html
- https://docs.espressif.com/projects/esptool/en/latest/esp32/esptool/basic-commands.html
- https://github.com/espressif/esp-serial-flasher

