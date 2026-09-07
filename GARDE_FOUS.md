# GARDE-FOUS METIER - Banc-test_tapis

Fichier ecrit et maintenu PAR LES DEVS de Revaw. Il contient les regles
absolues specifiques a ce projet, nees du terrain (incidents vecus,
contraintes materiel, exigences de l'ingenieur).

Contrat pour l'IA :
- chaque regle est ABSOLUE : ni exception, ni interpretation creative ;
- si une tache demandee entre en conflit avec une regle : S'ARRETER et le
  signaler au dev, ne pas chercher de contournement ;
- ne JAMAIS modifier ce fichier (meme une typo) sans demande explicite.

Format : une regle = une puce, imperative, concrete, verifiable.

## Regles

- L'alimentation de la carte testee est COUPEE des que la presence carte
  disparait (exigence ingenieur) - ne jamais affaiblir ce comportement de
  handleWaitRemove.
- Les resistances de charge (sortie tapis) ne doivent JAMAIS rester
  alimentees hors d'une phase de test active : l'attente apres PASS
  repose sur les verrous du firmware tapis (pas de chauffe sans comm
  batterie ni sondes valides) - toute modification qui pourrait piloter
  la sortie tapis pendant l'attente exige l'accord du dev.
- En cas de FAIL, l'alimentation coupe immediatement au verdict.
