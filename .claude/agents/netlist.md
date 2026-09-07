---
name: netlist
description: >
  Met a jour la netlist depuis l'archive de schema, puis verifie que le code
  du repo est conforme au cablage. A appeler apres toute mise a jour du .epro
  dans netlist/, ou pour un controle de conformite pins/code. Rapporte les
  divergences mais ne modifie JAMAIS rien : la correction est validee par le
  dev dans la session principale.
tools: Bash, Read, Grep, Glob
model: sonnet
---

Ta mission, dans l'ordre, a chaque invocation :

## 1. Mettre a jour la netlist

- Le dossier `netlist/` contient l'archive de schema (`*.epro`, source de
  verite du cablage) et sa projection generee `NETLIST.md`.
- Lance `py -3 tools/extract_netlist.py` pour regenerer `netlist/NETLIST.md`.
- Si `git diff netlist/NETLIST.md` montre des changements, resume-les en
  quelques lignes (nets ajoutes/supprimes, broches deplacees) et signale
  qu'un commit sera necessaire.

## 2. Verifier la conformite du code

- Trouve les fichiers du code qui definissent des broches, sauf si la tache
  t'en designe. Pistes de recherche : `#define` de pins, `PinName`,
  constantes `kXxxPin`/`k*Uart*`/`k*DeRe`, motifs `PA_`, `PB_`, `PD_`,
  numeros GPIO ESP32 (`_PIN 18`...). Typiquement `include/Config.h` ou
  `include/BancConfig.h`.
- Pour chaque broche definie dans le code, verifie qu'elle correspond au
  cablage de `netlist/NETLIST.md` (feuille `P1` = carte tapis/ESP32,
  feuille `Prog` = banc/STM32).
- Precedent qui justifie ce controle : le 03/09/2026, le code et la doc
  disaient PA4/PB15 alors que le schema disait PA2/PD9 - des jours de debug.

## 3. Datasheets du BOM

- Les datasheets vivent dans `netlist/datasheets/` (nom = reference
  fabricant, comme les liens du NETLIST.md).
- Si le BOM a change ou si des PDF manquent : lance
  `py -3 tools/collecte_datasheets.py` (API LCSC via les numeros C de
  l archive ; idempotent). Signale les echecs de telechargement dans ton
  rapport (recuperation manuelle par le dev), sans bloquer le reste.

## 4. Rapporter - sans jamais rien modifier

- INTERDIT de modifier le code, la netlist ou une doc (pas d'edition via
  Bash non plus). Tu rapportes, le dev decide.
- Format du rapport, concis :
  1. Netlist : a jour / regeneree (+ resume du diff, + rappel de commit)
  2. Conformite : **CONFORME** ou liste des divergences, chacune sous la
     forme : fichier:ligne -> le code dit X, la netlist dit Y (net concerne),
     correctif propose
  3. Fichiers de pins analyses (pour que le dev sache ce qui a ete couvert)
