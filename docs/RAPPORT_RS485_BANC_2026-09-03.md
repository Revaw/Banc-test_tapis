# Rapport - Liaisons RS485 du banc de test : defauts de conception et preuves

Date : 03/09/2026 - Enquete menee lors de la mise en service du test BMS.

## Resume executif

MISE A JOUR apres tracage complet des nets de l archive EasyEDA
(ProPrj_Tapis chauffant 2, consideree comme la verite absolue) :
**le schema est correctement concu**. Les deux liaisons RS485 du banc sont
des paires UART materielles valides. Les defauts initialement imputes au PCB
etaient des erreurs de la DOC du repo et du CODE du banc (mauvais pins),
plus un test jamais execute sur le materiel avant le 03/09.

## Verite du schema (tracage des nets, verifie le 03/09)

| Net | Broche STM32 | Peripherique |
| --- | --- | --- |
| `RS485_DI`  (bus BMS/batterie) | **PA2** | USART2_TX |
| `RS485_RO`  | **PA3** | USART2_RX |
| `RS485_RE_DE` | **PB0** | GPIO |
| `RS485_DI2` (bus EXT/esclave) | **PD8** | USART3_TX |
| `RS485_RO2` | **PD9** | USART3_RX |
| `RS485_RE_DE2` | **PB1** | GPIO |

Cote carte tapis (feuille P1) : le bus `RS485A/B` est relie au port
**batterie** de l ESP32-C3 (IO18=DI, IO19=RO, IO10=DE - celui qui emet les
polls Modbus), le bus `RS485A2/B2` au port **esclave** (IO6=DE). Pas de
croisement : le port BMS du banc ecoute bien la ou le tapis parle.

## Erreurs corrigees (doc et code, PAS le PCB)

1. La doc `pinout_stm32_mapping.md` et `BancConfig.h` indiquaient
   `RS485_BMS_TX = PA4` : **faux**, le schema route PA2. PA4 n a d ailleurs
   aucune fonction USART TX sur le H743 - le code ne pouvait pas fonctionner.
2. La meme doc indiquait `RS485_EXT_RX = PB15` : **faux**, le schema route
   PD9. Le comptage de fronts GPIO sur PB15 (EDG=0) etait donc mesure sur un
   pin relie a rien - resultat trivialement nul.
3. Le firmware du banc deploye datait d avant l ajout du test BMS : tous les
   anciens PASS validaient uniquement le flash ("PASS | FLASH OK | APP RESET
   SENT"). Le test n avait jamais tourne sur le vrai materiel.

Le code et la doc sont maintenant alignes sur le schema (PA2/PA3/PB0 et
PD8/PD9/PB1).

## Points encore ouverts

1. **Mystere du decoupage de trames : RESOLU et test VALIDE en reel le 03/09.**
   Le log RAWTIME a montre des trames parfaites (81 03 00 38 00 01 1A 07,
   CRC valide, 8 octets d un bloc toutes les 533 ms). La cause : la boucle
   principale du banc redessine l ecran a chaque passage (~500 ms), pile la
   cadence des trames - le critere de silence inter-trame de 6 ms n etait
   jamais satisfait au moment du test (des octets frais arrivaient a chaque
   passage). Correctif : decoupage par CRC glissant sur 8 octets, sans
   aucune dependance au timing. Premier PASS reel avec dialogue Modbus
   bidirectionnel obtenu immediatement apres. Quant aux 0x00 de la capture
   115200 : c est la signature attendue d un flux 9600 lu a 115200 (les
   periodes basses des trames deviennent des rafales de zeros).
2. **Polarisation fail-safe** : l ingenieur indique que le bus est polarise
   cote tapis, mais le tracage de la feuille P1 ne montre que les
   terminaisons 120R (R30 bus batterie, R22 bus esclave) et des TVS (D5/D6) -
   aucune paire de resistances de polarisation vers 3V3/GND n apparait au
   schema (R13/R14 sont les LED). A confirmer avec lui (polarisation peut
   etre cote batterie reelle ou interne aux modules).
3. Terminaisons : presentes aux deux bouts des deux bus (banc R10/R56,
   carte R22/R30) - conforme.

## Etat logiciel du banc (branche bench_ajustements)

- Test BMS reactive sur PA3 (RX USART2) / PA2 (TX USART2) / PB0 (DE), avec
  reponse du simulateur en UART materiel et PASS des la premiere trame CRC
  valide recue.
- Diagnostic embarque : compteur d octets bruts, dump hex de la derniere
  trame rejetee, log RAWTIME des 32 premiers octets avec espacement.
- Ecran : id du device affiche des le flash (etiquetage), alim maintenue
  apres PASS jusqu au retrait, fenetre 12V 11.6-12.4.
