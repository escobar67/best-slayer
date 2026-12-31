# Refonte des bruitages : « La forge et la Faille »

223 événements du jeu Unreal, 864 fichiers. Rien de Godot n'est modifié : `Data/audio_refonte.json` passe après `audio_cues.json` et ne change que les fichiers joués.
Volume, bus, priorité, délai et calage restent ceux d'avant. Retour arrière : vider `audio_overlay > events` dans `audio_refonte.json`.

## Direction sonore

Tout se passe dans une forteresse qui forge des armes contre une déchirure du monde. Chaque coup fort est donc bâti pareil :

| Couche | Rôle | Matière |
|---|---|---|
| Clac (0 à 12 ms) | précis, tranche la musique | épée, marteau sur enclume, arc, roche |
| Corps (5 à 200 ms) | on touche quelque chose | fer, cuve, poing, saturés |
| Coup de bélier | le poids, dans le ventre | grave qui tombe de 130 à 45 Hz, saturé pour s'entendre sur un portable |
| Matière du héros ou du boss | qui frappe | voir plus bas |
| Queue | où l'on est | la « nef de fonte », même halle métallique derrière tous les sons |

- **Fantassin** : acier fêlé, chaque partiel a un jumeau désaccordé qui bat, verre grave.
- **Sévère** : feu qui prend, braises qui craquent, obsidienne.
- **Demain-9** : arcs hachés, verre aigu, sons à l'envers : le coup arrive avant lui-même.
- **Brèche** : fonte, roche qui casse, gravats.
- **Contremaître** : enclume, chaînes, vapeur. **Grand Recycleur** : tôles broyées, scies. **Mère-Crachat** : chair, glu, gorge. **Astrarique** : gong, verre, déchirure.
- **Interface** : un objet de forge qu'on touche ; les récompenses ajoutent des notes ré, la, mi, celles des anciens sons de rareté. La salle s'ouvre en stéréo, le centre reste mono.

`profils.py` fixe la balance visée de chaque famille (cinq bandes). Une annonce de danger n'est jamais touchée : sa lisibilité était déjà réglée.

## Refaire les sons

```
python3 unreal/tools/sfx_aaa/construire.py [mot…]                  rend les sons et la table (40 s, numpy scipy soundfile)
python3 unreal/tools/sfx_aaa/comparer.py [mot…]                    ancien contre nouveau, en chiffres
python3 unreal/tools/sfx_aaa/comparer.py --montage x.ogg mot…      ancien puis nouveau, à écouter
python3 unreal/tools/sfx_aaa/controle.py --prises                  crêtes, clics, attaques, faux seconds coups, montées d'ultime, prises jumelles, petites enceintes
python3 unreal/tools/sfx_aaa/controle.py check_sounds.py           contrôle du projet avec la refonte
python3 unreal/tools/sfx_aaa/controle.py check_melee_mix.py        danger audible dans la mêlée (2 min)
```

Hasard à graine fixe : relancer redonne les mêmes ondes. Sur le PC, `import_audio.py` importe les nouveaux fichiers.

Changer un son : sa recette (`recettes_*.py`), trois à dix lignes de `g.pose(couche, instant, dB)`. `g.p("fer_", 0.9)` = une prise de fer, un peu plus grave ; `g.belier` = le grave ; `salle(x, -15, 1.0)` = la nef.

## Sources

Prises CC0 d'OpenGameArt seulement, auteurs et pages dans `BestSlayer/Audio/sources/cc0/CREDITS_AAA.md`. `recuperer.py` les télécharge en vérifiant la licence,
`prises.json` dit quel morceau est gardé, `retenir.py` le range dans le dépôt. Pas besoin de les relancer : les prises gardées sont versionnées.
La page `27-metal-audio-samples-sfx` et les archives .7z se décompressent à la main.

## Laissés tels quels

Annonces de danger, voix, musique, ambiances, pas ordinaires et tenues (volontairement mats), cloches du Bourdon, portes cinématiques.
