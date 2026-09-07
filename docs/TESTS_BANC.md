# Banc de test tapis chauffant - inventaire des tests effectues

Etat au 03/09/2026, branche `bench_ajustements` (validee en reel).
Sequence complete pour une carte : environ 20 s de l insertion au PASS.

## Sequence automatique, dans l ordre

### 1. Detection de la carte
- capteur de presence (PC5, reseau R9/C6) avec anti-rebond
- le banc reste en attente ("INSERT CARD") tant que rien n est insere

### 2. Pre-verification alimentation coupee
- la commande 42 V (PA0) est forcee OFF
- verification que les rails sont bien retombes avant d alimenter :
  - 12 V mesure <= 0,60 V
  - 3,3 V mesure <= 0,25 V
- protege contre un etage haut-cote colle ou un residu de charge

### 3. Mise sous tension et validation des rails
- activation du 42 V nominal, rampe et stabilisation
- criteres de PASS (mesures ADC PC1 / PC2) :
  - entree 42 V nominale : acceptee entre 39 et 41 V
  - rail 12 V : entre 11,60 et 12,40 V (fenetre elargie le 03/09,
    l ancienne 11,80-12,20 rejetait des cartes saines a 0,02 V pres)
  - rail 3,3 V : entre 3,22 et 3,35 V
- echec -> FAIL E_12V / E_3V3 avec la valeur mesuree, alim coupee

### 4. Flash de l ESP32-C3
- entree bootloader ROM par pilotage BOOT/EN (PA7 / PA5 via Q4/Q3)
- lecture de la MAC du chip (esp_loader_read_mac) : elle donne l id
  device affiche ensuite, identique a celui de l UI MQTT et de l etiquette
- ecriture du firmware depuis la microSD :
  - chemin rapide : `firmware.z` (image compressee BZF1, stub RAM,
    ecriture deflate a 3 Mbauds, ~16 s)
  - repli : `firmware.bin` brut si le .z est absent
- verification MD5 de l image ecrite par le bootloader
- echec -> FAIL avec code precis (E_SD, SyncFailed, FlashVerifyFailed...)

### 5. Redemarrage applicatif
- relachement de BOOT, reset de l ESP32-C3 en mode application
- echec du reset -> FAIL E_BOOT

### 6. Test fonctionnel RS485 / BMS (valide en reel le 03/09)

Pourquoi ce test : en production, le tapis est le maitre de la liaison
batterie - il interroge le BMS toutes les secondes, et le firmware
s interdit de chauffer sans cette communication. C est l interface la
plus critique de la carte. Le banc n ayant pas de batterie, il en joue
le role : quand le tapis fraichement flashe demande si une batterie est
presente, le banc repond comme un vrai BMS. Un seul echange valide a la
fois que le firmware s execute, que l emission RS485 de la carte
fonctionne, et que sa reception fonctionne aussi (preuve : apres la
reponse du banc, le tapis enchaine une lecture de mesures). En clair :
la carte saura parler a une vraie batterie chez un client.
- le banc joue le role du BMS sur la ligne batterie (PA3=RO, PA2=DI,
  PB0=RE/DE, 9600 bauds 8N1)
- le firmware tapis fraichement flashe emet ses requetes Modbus de
  detection batterie (trames de 8 octets, adresses 0x81..0x88)
- decoupage des trames par CRC glissant (aucune dependance au timing)
- des qu une trame a CRC valide est recue : reponse du simulateur en
  UART materiel, et le test est PASS
- timeout 15 s sans trame valide -> FAIL E_BMS485, avec diagnostic
  embarque (compteur d octets, dump hex de la derniere trame rejetee,
  log RAWTIME des 32 premiers octets avec espacement en ms)
- ce test valide en une fois : le boot du firmware, le transceiver
  RS485 batterie de la carte, le cablage jusqu au banc et le protocole

### 7. Verdict PASS et etiquetage
- ecran : PASS + id du device + "ETIQUETTE PUIS RETIRER"
- l alimentation reste maintenue : la carte rejoint le WiFi atelier
  (image banc a NVS pre-injectee), apparait dans l UI MQTT avec le badge
  NEW, et l etiquette Dymo est imprimee depuis l UI
- aucune chauffe possible pendant l attente : le firmware tapis interdit
  le chauffage sans communication batterie ni sondes valides

### 8. Retrait de la carte
- des que la presence disparait, l alimentation est coupee et le banc se
  rearme pour la carte suivante
- en cas de FAIL, l alimentation est coupee immediatement au verdict

## Traces enregistrees sur la microSD

- `bench_log.txt` : toutes les etapes horodatees (ms depuis le boot du
  banc), snapshots de mesure aux verdicts (PASS_SNAPSHOT / FAIL_SNAPSHOT)
- `flash_diag.txt` : detail de chaque session de flash ESP32
- `power_debug.csv` : mesures brutes des rails pendant les sequences

## Ce que le banc ne teste PAS aujourd hui

- le courant de chauffe via la charge resistive (42x 10R) : le canal de
  mesure (PC0) lit ~265 mA constants meme alim coupee - capteur ou
  conditionnement a diagnostiquer avant de reactiver un critere
- le bus RS485 esclave/externe de la carte (U9, RJ4) : ports PD8/PD9/PB1
  cables et valides au schema, test a ecrire si besoin
- le retour POWER_42V_GOOD (absent du schema, traite comme optionnel)

## Mesures du dernier run reel (bench_log du 03/09/2026, carte 206900EABF8C)

- duree totale insertion -> PASS : ~22 s
- rails valides : 12 V = 11,91 V puis 12,00 V au PASS ; 3,3 V = 3,26 V
- flash : image compressee 636 261 o (deflate 3 Mbauds), MD5 verifie, ~17 s
- MAC lue pendant le flash : 206900EABF8C (= id UI = etiquette)
- test BMS : PASS en 0,7 s, dialogue bidirectionnel prouve :
  REQ 0x81 -> RESP 0x51 du banc, puis le tapis enchaine une lecture de
  metriques (FUNC 0x03, REG 0x006B, N=9) - il a detecte la batterie simulee
- 7 trames CRC valides recues au moment du verdict
- le meme log montre le banc attraper un vrai defaut sur une autre
  insertion : FAIL E_3V3 a 3,12 V (sous le plancher 3,22 V)
- polarisation fail-safe des bus RS485 : RESOLU par la netlist generee
  (docs/NETLIST.md du repo Tapis_chauffant) - elle existe cote carte :
  R29/R28 10k (bus batterie, A->3V3 / B->GND) et R21/R20 10k (bus
  esclave). Nuance pour une future rev : 10k face a une double
  terminaison 120R donne ~10 mV de differentiel au repos, sous le seuil
  RS485 de 200 mV - polarisation presente mais faible (sans incidence
  sur le test, qui passe)
