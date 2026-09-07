# Dossier netlist - source de verite du cablage

Ce dossier contient TOUJOURS deux choses (+ un renvoi) :

1. **L'archive de schema** (`*.epro`, export EasyEDA Pro) - deposez-la ici
   et remplacez-la a chaque evolution du schema.
2. **`NETLIST.md`** - genere depuis l'archive par :

   ```
   py -3 tools/extract_netlist.py
   ```

   Ne JAMAIS l'editer a la main : on regenere. Son en-tete porte le
   SHA-256 de l'archive source, ce qui permet de detecter une netlist
   perimee.

3. Les **datasheets** du BOM vivent dans le repo Tapis_chauffant
   (l'archive .epro est commune aux deux repos, pas de duplication) :
   les liens du NETLIST.md pointent directement dessus (GitHub).

Regle du projet : pour toute question de cablage, c'est ce dossier qui a
raison (via l'agent `netlist`). Si une doc ou un commentaire de code le
contredit, c'est la doc qu'on corrige.
