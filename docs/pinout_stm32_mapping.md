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
- le variant PlatformIO/Arduino STM32 de la carte WeAct
- le mapping board public releve dans la documentation Zephyr/NuttX pour cette carte

## Principes de choix

- garder le `microSD` onboard sur `SDMMC1`
- garder l'ecran `ST7735` onboard sur son cablage natif
- reserver un `UART` dedie par fonction critique
- eviter les conflits avec `QSPI`, `SPI1 flash`, `SDMMC1`, `USB`
- utiliser `Serial` pour le debug simple du banc

## Mapping retenu

| Signal banc | STM32 | Peripherique | Statut | Remarque |
| --- | --- | --- | --- | --- |
| `DEBUG_TX` | `PA9` | `LPUART1` / `Serial` | retenu | port debug du variant WeAct |
| `DEBUG_RX` | `PA10` | `LPUART1` / `Serial` | retenu | port debug du variant WeAct |
| `ESP_TX` | `PB14` | `USART1_TX` | retenu | STM32 vers `RX0` ESP32-C3 |
| `ESP_RX` | `PB15` | `USART1_RX` | retenu | STM32 depuis `TX0` ESP32-C3 |
| `RS485_BMS_TX` | `PD5` | `USART2_TX` | retenu | bus simulation BMS Daly |
| `RS485_BMS_RX` | `PD6` | `USART2_RX` | retenu | bus simulation BMS Daly |
| `RS485_EXT_TX` | `PD8` | `USART3_TX` | retenu | bus Modbus externe |
| `RS485_EXT_RX` | `PD9` | `USART3_RX` | retenu | bus Modbus externe |
| `RS485_BMS_DE_RE` | `PB10` | GPIO | retenu | direction transceiver BMS |
| `RS485_EXT_DE_RE` | `PB11` | GPIO | retenu | direction transceiver externe |
| `POWER_42V_EN` | `PE4` | GPIO | retenu | commande high-side 42 V |
| `POWER_42V_GOOD` | `PE5` | GPIO | retenu | retour etat puissance |
| `ESP_BOOT_EN` | `PE6` | GPIO | retenu | commande `GPIO9/BOOT` ESP32-C3 |
| `ESP_RESET_EN` | `PE15` | GPIO | retenu | commande `EN` ESP32-C3 |
| `PRESENCE_PGND` | `PA0` | `ADC1_INP16` / GPIO | retenu | detection de carte |
| `MEAS_12V` | `PA1` | `ADC1_INP17` | retenu | mesure rail 12 V |
| `MEAS_3V3` | `PA2` | `ADC1_INP14` | retenu | mesure rail 3.3 V |
| `MEAS_TAPIS_LOW` | `PA3` | `ADC1_INP15` | retenu | mesure charge / courant tapis |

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
| `SD_DETECT` | `PD4` | GPIO | board fixe | detection carte SD |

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

## Points a confirmer sur le schema reel

- polarite exacte de `POWER_42V_GOOD`
- polarite finale des drivers `BOOT` et `EN`
- besoin ou non d'une ligne `TFT_RST` dediee
- choix final `ADC` si le schema analogique impose d'autres entrees
- presence de protections ou de niveaux qui imposent un autre sens logique sur `DE/RE`

