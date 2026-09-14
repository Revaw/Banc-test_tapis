# Banc de test tapis - les fonctionnalites, en clair

Le banc est une carte support pilotee par un module STM32H743 (WeAct) qui
**flashe et teste les cartes tapis a la chaine, sans PC** : on insere la carte
nue, le banc l'alimente, verifie ses tensions, televerse le firmware depuis sa
microSD, verifie que la carte dialogue comme une vraie, puis affiche PASS/FAIL
et l'identifiant de la carte. Un cycle complet dure ~18 secondes.

> Document ecrit a partir du CODE uniquement (branche bench_ajustements,
> commit 23bb964, 14/09/2026). En cas de doute, le code fait foi.

## 1. Le cycle automatique (machine d'etats)

| Etape | Ce qui se passe | Critere |
|---|---|---|
| Attente / insertion | Detection de presence de la carte + anti-rebond | - |
| Montee en puissance | Active le 42 V, mesure les rails | Alim 39-41 V ; 12 V dans [11,6 ; 12,4] ; 3,3 V dans [3,22 ; 3,35] |
| Flash ESP32-C3 | Televersement du firmware depuis la microSD (voir section 2) | Verification MD5 |
| Test BMS | Le banc SIMULE une batterie sur la vraie ligne RS485 et attend que la carte fraichement flashee vienne la scanner (requetes 0x81..0x88) puis lui repond | Premiere requete valide sous 15 s |
| Verdict | PASS/FAIL + identifiant affiches jusqu'au retrait de la carte ; **l'alimentation est maintenue apres PASS** (la carte reste joignable, chauffe impossible : verrous du firmware tapis) | - |

## 2. Le flash de l'ESP32-C3 (sans PC)

| Aspect | Detail |
|---|---|
| Source | microSD du banc : `/firmware.z` prefere (format BZF1, compresse, decompresse a la volee), sinon `/firmware.bin` brut - fichiers generes a chaque build du repo Tapis_chauffant |
| Pilotage | Le banc tient lui-meme BOOT et RESET de l'ESP32-C3 (entree bootloader automatique) |
| Vitesse | Essaie 3 Mbauds puis retombe : 2 M -> 1,5 M -> 460 800 |
| Integrite | Verification MD5 apres ecriture ; image complete ecrite depuis l'adresse 0x0 |
| Identifiant | L'adresse MAC est lue pendant le flash et affichee a l'ecran (avec le "00" du milieu, comme partout) |
| Variante atelier | Une image "banc" avec le WiFi de l'atelier pre-injecte en NVS existe (`firmware_banc.z`, generee cote repo tapis) : la carte flashee rejoint le broker toute seule |

## 3. Journalisation sur la microSD

| Fichier | Contenu |
|---|---|
| `/bench_log.txt` | Evenements de chaque cycle (etapes, verdicts, identifiants) |
| `/power_debug.csv` | Mesures horodatees : rails 12 V / 3,3 V, courant de chauffe |
| `/flash_diag.txt` | Diagnostic detaille du dernier flash |

## 4. Ecran

Petit LCD couleur du module WeAct : etape en cours, valeurs mesurees,
avertissements en jaune, verdict en vert/rouge, identifiant de la carte.

## 5. Ce qui ne va pas de soi (a savoir)

- **Le courant de chauffe est mesure et journalise mais n'est PAS un critere
  de test** dans l'image actuelle (canal de mesure suspect : ~265 mA constants
  meme alim coupee - a corriger sur une future revision).
- **Des rails hors fenetre n'arretent pas forcement le cycle** : selon le cas,
  le banc affiche un avertissement "RAILS BYPASS" et continue vers le flash.
  Lire l'ecran, pas seulement le verdict final.
- Les tests EXT485 et chauffe de l'ancienne version (Codex, branche dev) ne
  sont PAS dans l'image actuelle : le perimetre est rails + flash + test BMS.
- La suite du processus (la carte rejoint le WiFi atelier, apparait dans l'UI
  Qt, impression de l'etiquette Dymo `{MAC}-T`) se passe cote PC, dans le repo
  Tapis_chauffant - pas sur le banc.
- **Mettre a jour le BANC lui-meme** : DFU par la prise USB-C du module WeAct
  (maintenir BOOT0 + coup de RESET) - la prise USB du boitier ne fait pas de
  donnees.
- Le brochage RS485 qui a fait perdre des jours en 09/2026 : DI=PA2/USART2_TX,
  RO=PA3, DE/RE=PB0 - le schema est bon, c'etait la doc qui etait fausse
  (verite etablie par la netlist, `netlist/`).
