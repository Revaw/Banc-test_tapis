# Banc-test_tapis - banc de flash et de test des cartes tapis chauffant

@CLAUDE_BASE_REVAW.md
@GARDE_FOUS.md

## Ce repo

Firmware du banc (STM32H743 WeAct MiniSTM32H7xx, PlatformIO env
`weact_mini_h743vitx`, Arduino STM32). Le banc alimente une carte tapis,
verifie ses rails, flashe l'ESP32-C3 depuis la microSD, joue le role du
BMS sur le RS485 batterie, et affiche PASS avec l'id du device pour
l'etiquetage. Inventaire complet : `docs/technique/TESTS_BANC.md`.

- Build : `pio run` (env par defaut fige sur weact_mini_h743vitx).
- Flash du banc : mode DFU obligatoire - procedure et reperage physique
  des boutons dans le README (BOOT0 = bouton du milieu).
- La microSD porte le firmware tapis a flasher (`firmware.z` prioritaire,
  format BZF1) et les logs (`bench_log.txt`, `flash_diag.txt`).

## Cablage (regle stricte)

`netlist/NETLIST.md` (genere depuis l'archive .epro du meme dossier,
COMMUNE avec le repo Tapis_chauffant) est la SEULE reference - feuille
`Prog` = CE banc (STM32), feuille `P1` = la carte tapis testee. Pins du
code : `include/BancConfig.h`. Question ou mise a jour -> agent `netlist`.
Les datasheets du BOM vivent dans le repo Tapis_chauffant (archive
commune, pas de duplication) - liens directs depuis le NETLIST.md.

## Tests unitaires natifs (zone verte)

- `pio test -e native` : tests sur PC en ~2 s (gcc portable
  C:/w64devkit/bin). Stubs Arduino + surface STM32 dans `test/stubs/`.
- AUCUN COMMIT ROUGE : le hook tests_avant_commit.py execute la suite a
  chaque `git commit` et refuse si un test echoue.
- AVANT tout `git push` : SI le delta touche du code ou des tests
  (`git diff @{u}..HEAD --stat -- src/ lib/ include/ test/
  platformio.ini` non vide), lancer l'agent `test`. Delta sans code :
  pas d'agent test.

## Documentation (regle de push)

- Structure : `docs/technique/` (reference dense - TESTS_BANC.md y vit),
  `docs/guide/`, `docs/archives/` (dont l'ancien pinout manuel, remplace
  par la netlist). Le reste de `docs/` attend un tri (agent doc, mode
  migration).
- AVANT tout `git push` : lancer l'agent `doc` sur le delta, laisser son
  commit, puis pousser. EXCEPTION economique : delta de pure config
  Claude (.claude/, CLAUDE*.md, GARDE_FOUS.md) ou `netlist/` -> push
  direct sans agent doc.

## Pieges connus

- Les liaisons RS485 : RO=PA3/DI=PA2 (USART2) et RO2=PD9/DI2=PD8 (USART3)
  - une doc historique disait PA4/PB15, c'etait FAUX (enquete 03/09/2026,
  jours de debug). La netlist fait foi.
- L'UART de flash ESP (PA9/PA10) partage l'USART1 : ne jamais y mapper
  autre chose pendant un flash.
- La boucle principale redessine l'ecran a chaque passage (~500 ms) :
  toute logique de timing fin dans les etats est piegeuse (le decoupage
  de trames est passe au CRC glissant pour cette raison).
- Init materielle (timers, series soft) UNIQUEMENT apres WeAct03_Begin()
  - avant, les horloges ne sont pas configurees (ecran noir vecu).
- L'id device affiche = MAC avec le quirk "00" du firmware tapis
  (reproduit expres pour coller a l'UI et aux etiquettes).
