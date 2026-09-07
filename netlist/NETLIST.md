# NETLIST - source de verite du cablage

> FICHIER GENERE - NE JAMAIS EDITER A LA MAIN.
> Toute affirmation de cablage (docs, code, discussions) doit se
> conformer a ce fichier. S'il contredit une doc, c'est la doc qui a tort.

- Archive source : `ProPrj_Tapis chauffant 2_2026-09-03.epro`
- SHA-256 archive : `6ff5862228d2a6201bf4ef27b6404a068cdf507d72734f19d30a98d15d1f7c18`
- Genere le : 2026-09-07 par `tools/extract_netlist.py`
- Regenerer apres toute mise a jour du schema : `py -3 tools/extract_netlist.py`
- Datasheets (archive commune) : https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/ (nom = reference fabricant ; collecte geree dans le repo Tapis_chauffant)

## Feuille `Prog`

99 composants, 26 nets nommes.

| Net | Broches connectees |
|---|---|
| `` | C1.1, C10.2, D1.A, H13.1, H14.1, H17.1, H18.1, Q1.G, Q2.B, R1.1, R11.1, R12.1, R12.2, R13.2, R14.2, R2.1, R3.2, R4.2, R57.2, R59.1, R59.2, R60.1, R60.2, R62.2, R63.2 |
| `+3.3V` | C2.2, C3.2, C4.2, C5.1, C8.2, R9.1, U1.OUT+, U2.VCC, U3.VCC, U4.3V3 |
| `ALIMENTATION_CARTE_TAPIS` | H15.1, H16.1, Q1.D |
| `BOOT` | H2.1, Q4.C |
| `EN` | H1.1, Q3.C |
| `GND` | C10.1, C2.1, C3.1, C4.1, C5.2, C6.1, C7.1, C8.1, C9.1, H3.1, H4.1, H5.1, Q2.E, Q3.E, Q4.E, R13.1, R4.1, R58.1, R62.1, R7.1, R8.1, U1.IN-, U1.OUT-, U2.GND, U3.GND, U4.GND |
| `MESURE_12V` | R63.1, U4.PC1 |
| `MESURE_3.3V` | C9.2, R57.1, R58.2, U4.PC2 |
| `MESURE_PUISSANCE` | C7.2, R11.2, U4.PC0 |
| `PILOTAGE_ALIM` | R3.1, U4.PA0 |
| `PILOTAGE_BOOT` | R6.2, U4.PA7 |
| `PILOTAGE_EN` | R5.2, U4.PA5 |
| `PRESENCE_CARTE` | C6.2, H7.1, R9.2, U4.PC5 |
| `RS485A` | H8.1, R10.1, U2.A |
| `RS485A2` | H12.1, R56.1, U3.A |
| `RS485B` | H6.1, R10.2, U2.B |
| `RS485B2` | H11.1, R56.2, U3.B |
| `RS485_DI` | U2.DI, U4.PA2 |
| `RS485_DI2` | U3.DI, U4.PD8 |
| `RS485_RE_DE` | U2.DE, U2.RE#, U4.PB0 |
| `RS485_RE_DE2` | U3.DE, U3.RE#, U4.PB1 |
| `RS485_RO` | U2.RO, U4.PA3 |
| `RS485_RO2` | U3.RO, U4.PD9 |
| `RX` | H10.1, U4.PA10 |
| `TX` | H9.1, U4.PA9 |
| `VCC` | C1.2, D1.K, Q1.S, R1.2, R55.1, U1.IN+ |

### BOM de la feuille

| Ref fabricant | Fabricant | Valeur | Qte | Designators | LCSC | Datasheet |
|---|---|---|---|---|---|---|
| - | - | HDR-M_2.54_1x1P | 18 | H1, H2, H3, H4, H5, H6, H7, H8, H9, H10, H11, H12, H13, H14, H15, H16, H17, H18 | - |  |
| - | - | LM2596HVS module | 1 | U1 | - |  |
| - | - | STM32H7xx_WeActStudio_CoreBoard_STM32H7xx_WeActStudio_CoreBoard_STM32H7xx_Core_Board | 1 | U4 | - |  |
| 0603WAF1002T5E | UNI-ROYAL(厚声) | 10kΩ | 7 | R5, R6, R9, R13, R57, R58, R62 | C25804 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1002T5E.pdf) |
| 0603WAF1003T5E | UNI-ROYAL(厚声) | 100kΩ | 5 | R4, R7, R8, R59, R60 | C25803 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1003T5E.pdf) |
| 0603WAF1200T5E | UNI-ROYAL(厚声) | 120Ω | 2 | R10, R56 | C22787 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1200T5E.pdf) |
| 0603WAF1503T5E | UNI-ROYAL(厚声) | 150kΩ | 1 | R12 | C22807 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1503T5E.pdf) |
| 0603WAF2702T5E | UNI-ROYAL(厚声) | 27kΩ | 2 | R2, R3 | C22967 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF2702T5E.pdf) |
| 0603WAF2703T5E | UNI-ROYAL(厚声) | 270kΩ | 1 | R1 | C22965 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF2703T5E.pdf) |
| 0603WAF3301T5E | UNI-ROYAL(厚声) | 3.3kΩ | 2 | R11, R63 | C22978 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF3301T5E.pdf) |
| 1206W4F100JT5E | UNI-ROYAL(厚声) | 10Ω | 42 | R14, R15, R16, R17, R18, R19, R20, R21, R22, R23, R24, R25, R26, R27, R28, R29, R30, R31, R32, R33, R34, R35, R36, R37, R38, R39, R40, R41, R42, R43, R44, R45, R46, R47, R48, R49, R50, R51, R52, R53, R54, R55 | C17903 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/1206W4F100JT5E.pdf) |
| BZT52C15 | R+O(宏嘉诚) | BZT52C15_C19077412 | 1 | D1 | C19077412 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/BZT52C15.pdf) |
| CC0603KRX7R9BB104 | YAGEO(国巨) | 100nF | 8 | C2, C4, C5, C6, C7, C8, C9, C10 | C14663 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CC0603KRX7R9BB104.pdf) |
| CL10A105KB8NNNC | SAMSUNG(三星) | 1uF | 2 | C1, C3 | C15849 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CL10A105KB8NNNC.pdf) |
| IRFR9120NTRPBF | Infineon(英飞凌) | IRFR9120NTRPBF | 1 | Q1 | C3019 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/IRFR9120NTRPBF.pdf) |
| MMBT5551(RANGE:200-300) | CJ(江苏长电/长晶) | MMBT5551(RANGE:200-300) | 3 | Q2, Q3, Q4 | C2145 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/MMBT5551_RANGE_200-300_.pdf) |
| SP3485EN-L/TR | MaxLinear(迈凌) | SP3485EN-L/TR | 2 | U2, U3 | C8963 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/SP3485EN-L_TR.pdf) |

### Limites d'extraction sur cette feuille

- broches sans net nomme (alims via drapeaux non tracees, NC, etc.) : 160

## Feuille `P1`

84 composants, 21 nets nommes.

| Net | Broches connectees |
|---|---|
| `-TAPIS` | Q1.D, TP17.1, TP19.1, U1.K |
| `12V` | C18.1, C2.2, C28.1, C29.1, C3.2, C7.2, C8.2, C9.1, L2.2, R6.2, R7.1, TP6.1, U3.VIN, U5.VDD |
| `3.3V` | C27.2, C30.1, C31.2, C32.2, C33.2, C4.2, C5.2, C6.2, FTDI1.3, R21.2, R27.1, R29.2, R31.2, R32.1, R33.1, R4.2, TP5.1, U12.VCC, U16.3V3, U4.1, U9.VCC |
| `48V` | FH1.2 |
| `BOOT` | C25.1, R27.2, SW1.A, SW1.B, TP2.1, U16.IO9 |
| `EN` | C34.2, R31.1, TP1.1, U16.EN |
| `GND` | C25.2, C27.1, C30.2, C31.1, C32.1, C33.1, C34.1, C4.1, C5.1, C6.1, D5.K, D6.K, FTDI1.1, LED1.K, LED2.-, R20.1, R26.2, R28.1, R5.1, RJ4.3, RJ5.3, SW1.C, SW1.D, TP15.1, TP16.1, TP9.1, U12.GND, U16.EP, U16.GND, U3.GND, U9.GND |
| `LED_JAUNE` | R14.1, U16.IO1 |
| `LED_VERTE` | R13.1, U16.IO0 |
| `PGND` | C10.1, C11.1, C12.1, C17.1, C18.2, C2.1, C28.2, C29.2, C3.1, C7.1, C8.1, D1.A, Q1.S, R10.1, R11.1, R26.1, R8.1, TP14.1, U1.A, U2.EN, U2.GND, U5.GND, U6.A |
| `PILOTAGE_TAPIS` | R11.2, U16.IO7, U5.IN |
| `RS485A` | D6.A1, R29.1, R30.1, RJ5.2, TP10.1, U12.A |
| `RS485A2` | D5.A1, R21.1, R22.1, RJ4.2, TP12.1, U9.A |
| `RS485B` | D6.A1, R28.2, R30.2, RJ5.1, TP11.1, U12.B |
| `RS485B2` | D5.A1, R20.2, R22.2, RJ4.1, TP13.1, U9.B |
| `RS485_DI` | U12.DI, U16.IO18 |
| `RS485_RE_DE` | U12.DE, U12.RE#, U16.IO10 |
| `RS485_RE_DE2` | U16.IO6, U9.DE, U9.RE# |
| `RS485_RO` | U12.RO, U16.IO19 |
| `RX0` | FTDI1.4, TP4.1, U16.RXD, U9.RO |
| `TX0` | FTDI1.5, TP3.1, U16.TXD, U9.DI |

### BOM de la feuille

| Ref fabricant | Fabricant | Valeur | Qte | Designators | LCSC | Datasheet |
|---|---|---|---|---|---|---|
| - | - | HDR-M_2.54_1x6P | 1 | FTDI1 | - |  |
| - | - | Test-Point | 18 | TP1, TP2, TP3, TP4, TP5, TP6, TP7, TP9, TP10, TP11, TP12, TP13, TP14, TP15, TP16, TP17, TP18, TP19 | - |  |
| 0603WAF0000T5E | UNI-ROYAL(厚声) | 0Ω | 1 | R26 | C21189 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF0000T5E.pdf) |
| 0603WAF1002T5E | UNI-ROYAL(厚声) | 10kΩ | 12 | R5, R6, R10, R11, R20, R21, R27, R28, R29, R31, R32, R33 | C25804 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1002T5E.pdf) |
| 0603WAF100JT5E | UNI-ROYAL(厚声) | 10Ω | 1 | R9 | C22859 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF100JT5E.pdf) |
| 0603WAF1200T5E | UNI-ROYAL(厚声) | 120Ω | 2 | R22, R30 | C22787 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF1200T5E.pdf) |
| 0603WAF3302T5E | UNI-ROYAL(厚声) | 33kΩ | 2 | R4, R7 | C4216 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF3302T5E.pdf) |
| 0603WAF3901T5E | UNI-ROYAL(厚声) | 3.9kΩ | 1 | R8 | C23018 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF3901T5E.pdf) |
| 0603WAF4700T5E | UNI-ROYAL(厚声) | 470Ω | 2 | R13, R14 | C23179 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/0603WAF4700T5E.pdf) |
| CC0603KRX7R9BB104 | YAGEO(国巨) | 100nF | 8 | C1, C25, C27, C28, C29, C30, C31, C33 | C14663 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CC0603KRX7R9BB104.pdf) |
| CL10A105KB8NNNC | SAMSUNG(三星) | 1uF | 1 | C34 | C15849 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CL10A105KB8NNNC.pdf) |
| CL10B333KB8NNNC | SAMSUNG(三星) | 33nF | 1 | C9 | C21117 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CL10B333KB8NNNC.pdf) |
| CL21B104KCFNNNE | SAMSUNG(三星) | 100nF | 1 | C17 | C28233 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CL21B104KCFNNNE.pdf) |
| CL31A106KBHNNNE | SAMSUNG(三星) | 10uF | 9 | C2, C3, C4, C5, C6, C7, C8, C18, C32 | C13585 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/CL31A106KBHNNNE.pdf) |
| ESP32-C3-WROOM-02-N4 | ESPRESSIF(乐鑫) | 2.4GHz | 1 | U16 | C2934560 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/ESP32-C3-WROOM-02-N4.pdf) |
| FS32X106K101EGG | PSA(信昌电陶) | 10uF | 3 | C10, C11, C12 | C5156756 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/FS32X106K101EGG.pdf) |
| FTC252012S3R3MBCA | cjiang(长江微电) | 3.3uH | 1 | U4 | C5832373 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/FTC252012S3R3MBCA.pdf) |
| KT-0805G | KENTO | KT-0805G | 1 | LED1 | C2297 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/KT-0805G.pdf) |
| KT-0805Y | KENTO | KT-0805Y | 1 | LED2 | C2296 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/KT-0805Y.pdf) |
| MCP1416T-E/OT(UMW) | UMW(友台半导体) | MCP1416T-E/OT(UMW) | 1 | U5 | C20623197 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/MCP1416T-E_OT_UMW_.pdf) |
| PSM712-LF-T7 | PROTEK | PSM712-LF-T7_C32677 | 2 | D5, D6 | C32677 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/PSM712-LF-T7.pdf) |
| R-RJ45R08P-A004 | Ckmtw(灿科盟) | R-RJ45R08P-A004 | 3 | RJ4, RJ5, RJ6 | C385834 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/R-RJ45R08P-A004.pdf) |
| SMAJ54A | MDD(辰达半导体) | SMAJ54A_C113971 | 1 | D1 | C113971 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/SMAJ54A.pdf) |
| SP3485EN-L/TR | MaxLinear(迈凌) | SP3485EN-L/TR | 2 | U9, U12 | C8963 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/SP3485EN-L_TR.pdf) |
| SS510C | MSKSEMI(美森科) | SS510C_C5449121 | 2 | U1, U6 | C5449121 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/SS510C.pdf) |
| STB15810 | ST(意法半导体) | STB15810 | 1 | Q1 | C620154 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/STB15810.pdf) |
| TPS562201DDCR | TI(德州仪器) | TPS562201DDCR | 1 | U3 | C90061 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/TPS562201DDCR.pdf) |
| TS-1187A-B-A-B | XKB Connection(中国星坤) | TS-1187A-B-A-B | 1 | SW1 | C318884 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/TS-1187A-B-A-B.pdf) |
| XF-506P | XFCN(兴飞) | XF-506P | 1 | FH1 | C492610 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/XF-506P.pdf) |
| XL7015E1 | XLSEMI(芯龙) | XL7015E1 | 1 | U2 | C73013 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/XL7015E1.pdf) |
| ZEMS0650-101M | ZE(增益) | 100uH | 1 | L2 | C41422294 | [pdf](https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/ZEMS0650-101M.pdf) |

### Limites d'extraction sur cette feuille

- broches sans net nomme (alims via drapeaux non tracees, NC, etc.) : 63
