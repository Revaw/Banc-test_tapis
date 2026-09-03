# Rapport - Liaisons RS485 du banc de test : defauts de conception et preuves

Date : 03/09/2026 - Enquete menee lors de la mise en service du test BMS.

## Resume executif

Le test BMS RS485 du banc (ajoute au firmware le 27/08, jamais execute sur le
materiel avant le 03/09) **ne peut pas fonctionner sur le hardware actuel**.
Trois defauts independants ont ete identifies, dont deux prouves formellement.
Le test est desactive dans le firmware du banc en attendant une revision
materielle ; le banc reste pleinement utilisable pour le flash, les tests
d'alimentation et l'etiquetage WiFi.

## Defaut 1 - PROUVE : pins UART invalides dans le schema

Le schema (SchematicProg) assigne aux liaisons RS485 des pins STM32H743 qui
n'ont pas les fonctions UART requises :

| Signal | Pin schema | Realite silicium |
| --- | --- | --- |
| RS485_BMS_TX (DI)  | PA4  | **aucune fonction USART TX** (TX de l'USART2 = PA2) |
| RS485_BMS_RX (RO)  | PA3  | USART2_RX - seul pin correct |
| RS485_EXT_TX (DI2) | PD8  | USART3_TX |
| RS485_EXT_RX (RO2) | PB15 | USART1_RX - **autre USART que PD8 !** |

Consequence : aucun des deux ports ne forme une paire UART materielle
utilisable. Le port serie ne s'initialise pas -> zero octet echange, dans les
deux sens, depuis toujours. La doc du repo parlait de "UART soft-map", ce qui
n'existe pas dans le core Arduino STM32 (il faudrait du SoftwareSerial
bit-bange, non prevu par le code d'origine).

Note : PB15 (USART1) entre de plus en conflit avec l'UART de flash ESP
(PA9/PA10 = USART1 egalement).

## Defaut 2 - PROUVE : aucun signal n'atteint le fil RO2/PB15

Mesure par interruption GPIO brute (comptage de fronts, aucun UART implique)
pendant la fenetre de test de 15 s, tapis sous tension et firmware V0.4 en
train de poller sa batterie (~1 requete/s, verifie sur le produit reel) :

    EDG = 0  (zero front electrique sur PB15)

Le bus batterie de la carte testee n'est donc **pas relie electriquement** au
second transceiver du banc (transceiver non monte ? net non route ? pogo ?).
A verifier a l'oscilloscope / en continuite.

## Defaut 3 - CONSTATE : le port PA3 ne recoit que du bruit

Le seul port electriquement vivant (PA3) recoit ~264 octets a 9600 bauds et
~519 octets a 115200 bauds par fenetre de 15 s, mais la capture brute montre
**exclusivement des 0x00** (96 premiers octets, log SLVRAW du bench_log) :
ce ne sont ni des trames Modbus ni le boot-log ASCII de l'ESP32-C3, mais tres
probablement du bruit de bus flottant.

Piste CONFIRMEE par la BOM du schema : les terminaisons 120R existent bien
(banc : R10, R56 ; carte tapis : R22, R30 - une par bus, aux deux bouts),
mais AUCUNE paire de polarisation fail-safe n'apparait au schema. Un bus
termine mais non polarise a une differentielle ~0 V au repos (zone
indeterminee du recepteur) : le RO du SP3485 bascule au gre du bruit -
exactement les rafales de 0x00 capturees. La terminaison aggrave meme le
phenomene en ecrasant la differentielle residuelle.

## Historique : pourquoi personne ne l'avait vu

Le firmware deploye sur le banc datait d'avant l'ajout du test BMS : tous les
anciens PASS etaient "PASS | FLASH OK | APP RESET SENT" (verdict donne des la
fin du flash, sans aucun test RS485). Le test n'avait jamais tourne sur le
vrai materiel avant le 03/09/2026.

## Corrections materielles recommandees (rev PCB)

1. Router RS485_DI (BMS) vers **PA2** (USART2_TX) - ou choisir une paire
   TX/RX coherente sur un USART libre.
2. Rendre la paire EXT coherente : par ex. PD8/PD9 (USART3 TX/RX complets),
   en evitant USART1 (reserve au flash ESP via PA9/PA10).
3. Verifier/assurer la liaison du **bus batterie** de la carte testee vers le
   transceiver EXT du banc (c'est la que parlent les polls Modbus du tapis).
4. Ajouter des resistances de **polarisation fail-safe** sur les deux bus
   RS485 (ex. 680R vers 3V3 sur A, 680R vers GND sur B). Les terminaisons
   120R sont deja presentes aux deux bouts (banc R10/R56, carte R22/R30),
   rien a changer de ce cote.

## Etat logiciel du banc (branche bench_ajustements)

Tout est pret pour revalider des que le materiel sera corrige :
- simulateur BMS avec mode ecoute seule + compteurs de diagnostic
  (octets bruts, trames CRC valides, dump hex des trames rejetees)
- infrastructure txOverride dans ModbusLib (TX sur un port distinct)
- le test BMS est actuellement **desactive** (verdict PASS a la fin du
  flash + boot), le banc affiche l'ID du device flashe pour l'etiquetage

## Sequence de revalidation apres correction PCB

1. Reactiver l'etat TestBms dans src/main.cpp (un commit dedie le documente)
2. Flasher une carte : l'ecran doit passer PASS en ~2 s avec l'ID
3. Verifier dans bench_log.txt : "BMS | REQ 0x.. -> RESP 0x.." puis PASS
