# Documentation du banc - INDEX

**Cet index est la seule porte d'entree de la doc.** Commencer par
[`../FONCTIONNALITES.md`](../FONCTIONNALITES.md) (racine du repo) : ce que fait
le banc en 2 pages, termes simples, base uniquement sur le code. En cas de
contradiction entre une doc et le code, **le code fait foi** (et pour le
cablage, la reference absolue est `../netlist/`).

## Ou trouver quoi

| Document | Contenu | Statut |
|---|---|---|
| `technique/TESTS_BANC.md` | Les tests du banc, reference pour les devs | **Fait foi** |
| `esp32_c3_flashing.md` | Conception du flash ESP32-C3 depuis la microSD | Conforme a l'implementation actuelle |
| `architecture_banc_test.md` | Architecture d'origine du banc | D'epoque (Codex) - l'image actuelle a un perimetre reduit (rails + flash + test BMS, sans EXT485/chauffe) |
| `archives/` | Figes et dates : pinout d'origine, roadmap initiale | Historique, ne pas mettre a jour |

Rapport d'analyse detaille du banc (03/09/2026, seuils, calibration ADC,
lecons) : `Tapis_chauffant/docs/archives/RAPPORT_BANC_FLASH_TEST_2026-09-03.md`.
