# Pour Armand 👋 — Banc de flash tapis

Ce repo = le firmware du **banc de test** : une carte **STM32 WeAct H743** qui
**flashe les tapis** (via la microSD) et **valide leurs tensions** (rails 12 V /
3,3 V) avant de les laisser partir.

Ce fichier explique surtout **comment REFLASHER le firmware DU BANC** (le STM32),
parce que ça se fait en mode **DFU** avec une petite manip de boutons — et il y a
2-3 pièges qui coûtent 1 h si on ne les connaît pas (vécu le 26/10/2026 😅).

---

## 1. Reflasher le firmware du banc (STM32) — en DFU

Le STM32 se programme par **USB en mode DFU** (bootloader ROM, toujours
accessible même si l'appli est plantée).

### Les 3 boutons du module WeAct
De **gauche à droite** (repère : la **LED est tout à droite**) :

| Position | Bouton | Rôle |
| --- | --- | --- |
| **1er (gauche)** | **RESET** | reset |
| **2e (milieu)** | **BOOT0** | entrée DFU |
| **3e (droite)** | **K1** | utilisateur — *non utilisé par le banc* |

### La procédure
1. **Câble USB-C AVEC DATA** branché sur le **port du module WeAct** (⚠️ voir pièges).
2. Mettre en DFU : **maintenir BOOT0** (milieu) → **appui bref sur RESET** (gauche)
   → **garder BOOT0 ~0,5 s** puis relâcher.
   ✅ Signe que c'est bon : **l'écran s'éteint** et Windows détecte **« STM32 Bootloader »**.
3. Flasher : `pio run -t upload` (le projet est en `upload_protocol = dfu`).
4. Le module **redémarre tout seul** sur l'appli (sinon : appui bref sur RESET).

### ⚠️ Les pièges (tous rencontrés le 26/10)
- **Câble « charge seule ».** Beaucoup de câbles USB-C ne font **que le courant**,
  pas les données → le PC **ne voit RIEN** (ni COM, ni DFU). Prends un câble dont
  tu es sûr qu'il transfère des fichiers (ex. câble téléphone↔PC). Si en DFU
  Windows ne montre **aucun** « STM32 Bootloader », c'est le câble (ou le port).
- **Bon port USB-C.** Il doit aller sur **le petit module WeAct**, **pas** sur une
  prise d'alimentation du boîtier (certaines ne font que le courant).
- **COLD BOOT obligatoire après un flash DFU.** Juste après avoir reflashé le
  STM32, **débranche tout (secteur + USB-C), attends 5 s, rebranche les deux.**
  Sinon le contrôleur **microSD ne se ré-initialise pas** et le banc plante avec
  **`E_SD` « ouverture log echouee »** au moment de flasher un tapis (alors que la
  SD est parfaitement OK). Un simple reset ne suffit pas — il faut une vraie
  coupure d'alim.

---

## 2. Faire tourner le banc (flasher / valider un tapis)

Il faut **LES DEUX alimentations** branchées :
- **Secteur (prise du boîtier)** → génère le **42 V** qui alimente la carte tapis
  et produit ses rails 12 V / 3,3 V.
- **USB-C (module WeAct)** → alimente proprement le **STM32** ; sa **référence de
  mesure ADC** en dépend. Sans USB-C, les mesures de tension sont **faussées
  (basses)** → faux rejets `E_12V` / `E_3V3`.

**Retiens : secteur + USB-C, toujours les deux, pour un run de test.**

---

## 3. Les plages de tension acceptées (si un faux rejet revient)

Tout est dans **`include/BancConfig.h`**, namespace **`BancThresholds`** :

| Constante | Valeur | Rail |
| --- | --- | --- |
| `kRail12VMin` / `kRail12VMax` | **11.0 / 13.0 V** | rail 12 V |
| `kRail3V3Min` / `kRail3V3Max` | 3.22 / 3.35 V | rail 3,3 V |
| `kInputSupplyMin` / `Max` | 39 / 41 V | entrée « 42 V » |

Si une vraie carte saine est rejetée (`E_12V` / `E_3V3`), c'est souvent la
**fenêtre trop serrée** : demande la bonne plage à Julien, élargis la constante
(1 ligne), rebuild (`pio run`), reflashe le STM32 (§1). Le check `12V` est à
`lib/BancTestBenchApp/BancTestBenchApp.cpp:307`, le `3V3` à `:313`.

---

## 4. La microSD (firmware à flasher sur les tapis)

Le banc lit `/firmware.z` (prioritaire) et `/firmware.bin` (secours) **à la
racine** de la microSD. Ces images doivent être la **variante « banc »** du
firmware tapis = le **WiFi atelier `Revaw` pré-injecté en NVS**, pour que le tapis
flashé **rejoigne tout seul le WiFi** et remonte sur MQTT. (Côté repo tapis :
`pio run` génère `firmware_banc.z` / `merged_firmware_banc.bin` quand
`tools/banc_wifi.json` existe ; on les copie sur la SD en `firmware.z` /
`firmware.bin`.)

---

## 5. Le câblage

La **seule référence de câblage** = le schéma/netlist du projet (feuille `Prog` =
banc/flasheur). Pins dans `include/BancConfig.h`. En cas de doute sur une broche,
ne devine pas : vérifie le schéma.

---

Bon courage ! La règle d'or du banc : **câble USB-C DATA**, **secteur + USB-C**,
et **cold boot après un flash DFU**. — Evan
