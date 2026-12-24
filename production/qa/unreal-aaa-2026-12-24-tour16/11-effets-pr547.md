# PR 547 (1a80db8c), relue par ce contrôle

Code lu en entier, image de la détonation regardée (`11-cadran.jpg`), modules vfx 33/33, match_effets 5/5, scene 11/11 relancés. Rien vu dans Unreal : 7/10 au plus.

- U78 tenu : couleurs traduites à l'affichage (`BSVfxDanger`), ennemis, boss, zones, flaques, invité compris ; l'option change en pleine partie.
- B30 tenu : seuls les quartiers qui frappent éclatent, le couloir du héros reste vide à l'image ; une seule secousse.
- V81 et V82 tenus : chiffre des objets du Fantassin, couleur du type, gris si la cible garde moins que `reduced_ratio`, critique prioritaire.
- V83 tenu : éclair du corps sous la limite photosensible.
- V84 tenu : quatre teintes, violet en vague de Faille, transmises à l'invité dans leur couleur d'origine.

À la fusion : conflit avec la PR 546 dans `BSNetGuestWorld.cpp` et `BSVfxWorld.cpp`. L'énumération `EBSNetStrike` change ce qui passe sur le réseau : garder la version de protocole 103 de la PR 546, ou plus.
