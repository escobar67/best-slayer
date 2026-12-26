# Musique propre à Unreal

Rendue par `unreal/tools/music/construire.py`, contrôlée par `unreal/tools/music/controle.py`. Rien ici ne change `assets/audio/`.

| Fichiers | Ce que c'est | Sources |
|---|---|---|
| `<thème>_0`, `_1`, `_2` (dont `boss_<id>_final`, dernière phase) | Boucle refaite sur la mesure, en trois couches : le morceau sans ses coups ; sa batterie, plus la forge ; les voix ajoutées et le motif | piste CC0 du même nom (`assets/audio/CREDITS.md`) + prises CC0 ci-dessous |
| `hub_0` | la piste du hub, telle quelle | « Cathedral in the forest », congusbongus, CC0 |
| `hub_1`, `hub_2` | le motif de loin en loin ; le souffle de la chaudière | prises CC0 ci-dessous |
| `bs_victoire`, `bs_defaite`, `bs_egalite` | compositions originales du jeu | prises CC0 ci-dessous |
| `../sfx/ue_mus_boss_*`, `ue_mus_phase_*`, `ue_mus_finale_*`, `ue_mus_ultime_*` | formes courtes du motif | prises CC0 ci-dessous |

Motif « le Rallumage » : composition originale de Best Slayer (notes et rythme dans `unreal/tools/music/motif.py`).

Prises d'instruments, toutes sous [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) (fichier `LICENSE` lu dans chaque dépôt
le 2026-12-24), prises aux versions figées dans `unreal/tools/music/banc.py` :
- [VCSL, Versilian Community Sample Library](https://github.com/sgossner/VCSL) : enclume, tambours de frein, cliquets, cloches
  tubulaires, grandes orgues, didgeridoo, psaltérion à archet, gong, grosses caisses, timbales, cymbale, tambours.
- [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE) : violons, altos, violoncelles, contrebasse, tuba, trombone, cor.
