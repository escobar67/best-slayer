# Sons manquants (tête cloud a4ce9772, commit e84a6506)

Diff lu en entier, module `audio` relancé. Rien n'est écouté dans le moteur.

- **S14 tenu** : survol, choix et ouverture ont trois fichiers différents.
- **S16 tenu** : battement sous 20 % de vie, plus rapide près de la mort, muet au-dessus, à la mort, en pause et en fin de partie.
- **U11 tenu** : le curseur « Voix » est retiré tant qu'aucune réplique n'existe.
- **S11 partiel** : la boucle suit la Faille et se situe dos tourné, mais sa fermeture n'est pas propre (S45).

## Écart

- [P2][probable] **S45 — Le bourdonnement peut continuer après la fermeture de la Faille** — `EndHum` n'est appelé nulle part. `ABSMatchMarker::Leave` fait disparaître le repère à l'image puis le détruit (`Private/Match/BSMatchMarker.cpp`, `Tick`), sans prévenir le son. Le composant sonore appartient à ce repère et il est créé avec « s'arrêter avec l'acteur » à faux (`Private/Audio/BSAudioSubsystem.cpp`, `Hum`) : à la destruction, `TickHums` trouve un composant invalide et le retire de sa liste sans l'arrêter. La boucle garde alors son dernier volume jusqu'au passage du ramasse-miettes d'Unreal. Correction attendue : appeler `EndHum` dès `Leave` (avec un fondu pas plus long que celui de l'image) et dans `EndPlay`, et mettre l'arrêt avec l'acteur à vrai par sécurité, comme pour la présence des boss. Critère de réussite : Faille fermée, silence en une demi-seconde ; de même en quittant la partie.
