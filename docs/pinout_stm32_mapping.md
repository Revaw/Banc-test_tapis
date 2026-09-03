# Pinout STM32 du banc

Ce document fige le mapping STM32 retenu pour la branche `dev`.

## Base utilisee

- carte : `WeAct Studio MiniSTM32H743VITX`
- MCU : `STM32H743VIT6`
- framework : `Arduino STM32`
- projet PlatformIO : `weact_mini_h743vitx`

## Sources de reference

Le mapping ci-dessous est base sur :

- le `.md` de specification du banc
- le schema reel `SchematicProg`
- le variant PlatformIO/Arduino STM32 de la carte WeAct pour l'ecran et la microSD onboard

## Principes de choix

- garder le `microSD` onboard sur `SDMMC1`
- garder l'ecran `ST7735` onboard sur son cablage natif
- reprendre en priorite les nets du schema reel
- eviter les conflits avec `SDMMC1` et l'ecran onboard quand le schema le permet

## Mapping retenu

| Signal banc | STM32 | Peripherique | Statut | Remarque |
| --- | --- | --- | --- | --- |
| `DEBUG_TX` | `PA9` | `Serial` / UART partage | confirme | meme net que `ESP_TX` |
| `DEBUG_RX` | `PA10` | `Serial` / UART partage | confirme | meme net que `ESP_RX` |
| `ESP_TX` | `PA9` | UART partage | confirme | STM32 vers `RX0` ESP32-C3 |
| `ESP_RX` | `PA10` | UART partage | confirme | STM32 depuis `TX0` ESP32-C3 |
| `RS485_BMS_TX` | `PA4` | AUCUNE fonction USART | INVALIDE | net `RS485_DI` ; PA4 n est pas un TX USART sur H743, le firmware utilise PA2 (non cable) et un mode ecoute seule |
| `RS485_BMS_RX` | `PA3` | UART soft-map STM32 | confirme | net `RS485_RO` |
| `RS485_EXT_TX` | `PD8` | USART3_TX | INVALIDE avec PB15 | net `RS485_DI2` ; PB15 est un RX USART1, paire incoherente, le firmware ecoute via USART1 (TX declare PB14 non cable) |
| `RS485_EXT_RX` | `PB15` | UART soft-map STM32 | confirme | net `RS485_RO2` |
| `RS485_BMS_DE_RE` | `PB0` | GPIO | confirme | direction transceiver BMS, net `RS485_RE_DE` |
| `RS485_EXT_DE_RE` | `PB1` | GPIO | confirme | direction transceiver externe |
| `POWER_42V_EN` | `PA0` | GPIO | confirme | commande high-side 42 V nominale, net `PILOTAGE_ALIM` |
| `POWER_42V_GOOD` | `non cable` | - | absent du schema | firmware traite ce retour comme optionnel |
| `ESP_BOOT_EN` | `PA7` | GPIO | confirme | commande `GPIO9/BOOT` ESP32-C3 via `Q4` |
| `ESP_RESET_EN` | `PA5` | GPIO | confirme | commande `EN` ESP32-C3 via `Q3` |
| `PRESENCE_CARTE` | `PC5` | GPIO | confirme | detection presence carte par `R9/C6` |
| `MEAS_12V` | `PC1` | ADC | confirme | mesure rail 12 V |
| `MEAS_3V3` | `PC2` / `PC2_C` | ADC | confirme | mesure rail 3.3 V |
| `MEAS_PUISSANCE` | `PC0` | ADC | confirme | mesure sortie tapis / puissance |

## Ecran ST7735 onboard

| Signal ecran | STM32 | Peripherique | Statut | Remarque |
| --- | --- | --- | --- | --- |
| `TFT_SCK` | `PE12` | `SPI4_SCK` | board fixe | ecran onboard |
| `TFT_MOSI` | `PE14` | `SPI4_MOSI` | board fixe | ecran onboard |
| `TFT_CS` | `PE11` | `SPI4_NSS` | board fixe | ecran onboard |
| `TFT_DC` | `PE13` | GPIO | board fixe | releve du board DTS Zephyr |
| `TFT_BL` | `PE10` | GPIO | board fixe | backlight releve du board DTS Zephyr |
| `TFT_RST` | `non documente` | - | a confirmer | pas de ligne reset separee confirmee |

## microSD onboard

| Signal SD | STM32 | Peripherique | Statut | Remarque |
| --- | --- | --- | --- | --- |
| `SD_CMD` | `PD2` | `SDMMC1_CMD` | board fixe | socket onboard |
| `SD_CLK` | `PC12` | `SDMMC1_CK` | board fixe | socket onboard |
| `SD_D0` | `PC8` | `SDMMC1_D0` | board fixe | socket onboard |
| `SD_D1` | `PC9` | `SDMMC1_D1` | board fixe | socket onboard |
| `SD_D2` | `PC10` | `SDMMC1_D2` | board fixe | socket onboard |
| `SD_D3` | `PC11` | `SDMMC1_D3` | board fixe | socket onboard |
| `SD_DETECT` | `PD4` | GPIO | present sur la carte WeAct | non bloquant dans le firmware tant que la polarite et la reprise PCB ne sont pas confirmees |

## Politique microSD retenue

- le projet utilise la `microSD onboard WeAct` en `SDMMC1`
- les broches `PD2`, `PC12`, `PC8`, `PC9`, `PC10`, `PC11` sont considerees comme figees
- `PD4` est conserve comme reference hardware possible pour `SD detect`
- tant que le schema PCB final ne confirme pas la polarite et le cablage identique du detect, le firmware ne bloque pas l'usage de la SD sur `PD4`
- la presence reelle de carte est validee par `HAL_SD_Init` puis `f_mount`, pas par `PD4` seul

## Notes importantes

- le schema reel partage `PA9/PA10` entre `Serial` debug et la programmation `ESP32-C3`
- il ne faut donc pas supposer un UART debug distinct sur la carte finale
- `PRESENCE_CARTE` est un signal de banc, pas un detect `microSD`
- aucun net `POWER_42V_GOOD` dedie n'apparait sur le schema fourni

## Ressources onboard a ne pas reutiliser

| Ressource | Pins | Pourquoi |
| --- | --- | --- |
| `SPI1 NOR flash` | `PB3`, `PB4`, `PD7`, `PD6` | memoire SPI onboard |
| `QSPI flash` | `PB2`, `PB6`, `PD11`, `PD12`, `PE2`, `PD13` | memoire QSPI onboard |
| `USB FS` | `PA11`, `PA12` | USB natif |
| `USER_LED` | `PE3` | LED onboard |
| `USER_BUTTON` | `PC13` | bouton utilisateur |

## Impact code

Ce mapping est reporte dans :

- [BancConfig.h](C:/Users/abdel/Documents/PlatformIO/Projects/projet_banc_test_tapis_chauffant/include/BancConfig.h:1)
- [BancTestBenchApp.cpp](C:/Users/abdel/Documents/PlatformIO/Projects/projet_banc_test_tapis_chauffant/lib/BancTestBenchApp/BancTestBenchApp.cpp:1)

Le firmware n'utilise plus des `Serial1/2/3` implicites pour les bus du banc.
Il cree maintenant des `HardwareSerial` explicites relies aux broches retenues.

## Points encore ouverts

- strategie finale de debug car `PA9/PA10` sont partages avec l'ESP
- besoin ou non d'une ligne `TFT_RST` dediee
- polarite finale de `SD_DETECT` si cette ligne est bien recopiee sur le PCB final
