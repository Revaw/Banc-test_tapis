# Base commune Revaw (tous les repos IoT)

Regles partagees par toute l'equipe. Ce fichier est importe par le CLAUDE.md
de chaque repo ; les particularites personnelles vont dans CLAUDE.local.md
(gitignore) ou ~/.claude/CLAUDE.md, jamais ici.

## Prudence materiel et production

- Des devices tournent CHEZ DES CLIENTS sur le meme broker MQTT que les
  tests. Toute commande sortante (flash, OTA, publication MQTT, ssh/scp vers
  un VPS) exige une validation humaine explicite - un hook garde-fou
  (.claude/hooks/garde_iot.py) force la confirmation, ne le contourne pas.
- Aucune commande `cmd/...` vers un device qui n'est pas explicitement
  designe comme device de test par le dev.
- Sur les VPS : le port 80 du VPS broker doit rester libre (certbot
  standalone) ; ne jamais redemarrer un service de prod sans accord.

## Cablage : la netlist fait foi

- La source de verite du cablage est le dossier `netlist/` du repo :
  l'archive de schema (.epro) et sa projection generee NETLIST.md.
- Toute question ou verification de cablage passe par l'agent `netlist`.
- INTERDIT d'ecrire une table de pins a la main dans une doc ou un
  commentaire : si une doc contredit la netlist, c'est la doc qu'on corrige
  (precedent : enquete RS485 du 03/09/2026, doc PA4 vs schema PA2).

## Garde-fous metier par projet

Chaque repo Revaw possede un `GARDE_FOUS.md` a la racine, ecrit par les
devs : les regles metier absolues du projet (incidents vecus, contraintes
materiel). Elles priment sur toute autre consideration ; en cas de conflit
avec une tache demandee, s'arreter et le signaler. L'IA ne modifie JAMAIS
ce fichier. Une regle verifiable mecaniquement peut etre promue en motif
du hook garde-fou (.claude/hooks/garde_iot.py) par le dev.

## Hygiene de repo

- Jamais de secret versionne (identifiants MQTT, cles, mots de passe WiFi) :
  fichiers de config gitignores + un exemple `*.example.*` versionne.
- Les fichiers generes portent un bandeau "GENERE - ne pas editer" et la
  reference de leur source (hash) ; on regenere, on n'edite pas.
- Commits en francais, messages qui expliquent le pourquoi.

## Facon de travailler

- REGLE D'OR : ouvrir la session Claude Code DANS le repo du projet
  (jamais depuis le dossier parapluie) - c'est ce qui charge le
  CLAUDE.md, les agents, le GARDE_FOUS.md et les hooks du repo. Pour
  travailler sur un repo voisin, l'ajouter via /add-dir ou
  permissions.additionalDirectories dans .claude/settings.local.json
  (fichier par dev, gitignore).

- Expliquer avant d'agir sur du materiel ou de la prod ; l'equipe reprend
  du code herite, la pedagogie fait partie du travail.
- Toute modification de firmware : compiler avant de commit, et rapporter
  RAM/Flash si elles bougent.
