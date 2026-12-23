# Tour 3 — Brèche : H15 et H17 (commit 86bcd8ee, base 3e915ce6)

Méthode : chemins relus du kit à l'affichage, les deux planches du dossier regardées, comparaison à Godot. Tests hors moteur relancés sur une copie (breche, vfx, severe, demain9, match) : 149/149 verts. **Rien n'a été vu ni entendu dans Unreal.**
Les deux planches livrées ne sont pas prises depuis la caméra de jeu, et le héros du Bond y reste immobile. J'ai donc refait un aperçu sur une copie : caméra de jeu (3,9 m, épaule 1,1 m, -10°, 70°), ennemi à 2,5 m, héros qui bondit. Image : `t3-breche-camera-jeu.png` (Bond, coup porté, charge). La montée du saut y est approchée ; la vitesse au sol est proche des 11 m/s de la fiche.
`Private/` = `unreal/BestSlayer/Source/BestSlayer/Private/`.

## Verdicts

- **H15 Bond du bélier : `corrigé dans le code`.** `Leap` est émis une fois, aux pieds (`Private/Hero/Breche/BSBrecheKit.cpp:1491`, position par défaut `:338`), et traité dans `Private/Vfx/BSVfxWorld.cpp:1000-1003`. Abonnement réel en partie : `:294`. Rayon 1,6 m et durées de Godot (`breche_fx.gd:721-725`, `breche.json:242`). Éventail ouvert de ±110°, donc ni cercle fermé ni éclair au sol. Un saut simple, une charge annulée par un saut ou un saut vers l'arrière n'ont pas d'onde, comme dans Godot. Le critère (onde visible au décollage) est rempli sur l'aperçu. Réserve de lisibilité : H33.
- **H17 battement de la charge : `corrigé dans le code`.** `ChargePulse` part toutes les 12 images (`BSBrecheKit.cpp:1345-1348`) et la pleine charge remplace le battement de l'image 60. Cadence et nombre d'éclats de Godot (`hero_moves.gd:230-237`, `breche_fx.gd:706-717`) ; taille, hauteur et écart croissants en plus. La montée se lit sur l'aperçu entre 0,35, 0,67 et 1,07 s, mais les premiers battements sont très faibles : 2 ou 3 petits éclats aux chevilles. Repère « prête » perdu : H34.

## Extinction et situations de partie

- Les deux effets sont de courtes salves, sans rien à éteindre : la mort, l'étourdissement, le dash et l'ultime coupent la charge (`BSBrecheKit.cpp:1322-1327`, `:1779`, `:1801`), donc les battements. La réapparition la referme aussi (`:200`, `:226`).
- Cartes et fin de partie : la charge tombe sans Poussée (`Private/Match/BSMatchHeroRig.cpp:222-236`, `BSMatchPlayerController.cpp:415-423`). **H23 est corrigé pour Brèche** ; un nouvel appui permet de recharger. Il reste ouvert pour Demain-9 et aussi pour le Fantassin dans ce commit, alors que le journal ne cite que Demain-9.
- Menu pause : non traité, voir H24 (relevé aussi ici).
- Sans matériau : ces effets n'ont pas de forme de repli, ni avant ni après. Aucun affichage de secours n'est caché à tort : les remparts de secours ne dépendent que de `bRealProps` (`Private/Match/BSMatchBody.cpp:271-281`). Le défaut H28 de Demain-9 n'existe pas ici.
- Coup raté ou porté : sans objet, ni le Bond ni la charge en cours ne frappent.

## Nouveaux défauts

- [P2][certain sur l'aperçu, à voir en jeu] H33. L'onde du Bond pèse plus lourd qu'un vrai coup — elle ne blesse personne, mais ses deux grands arcs blancs prennent près de la moitié de la largeur de l'image à 0,12 s, puis sortent par le bas quand la caméra les traverse. Un coup porté ne montre qu'un arc fin. Le joueur peut croire à une attaque de zone de 1,6 m. Preuve : `t3-breche-camera-jeu.png`, ligne 1 contre ligne 2 ; `Private/Vfx/BSVfxRecipes.cpp:1701-1704` appelle `BrecheWave`, la recette de la Poussée et des ondes qui frappent, avec éclat, lumière, 14 étincelles et écho. `Power` à 0,1 ne réduit ni l'énergie ni la durée (`:1580-1581`) ; la caméra suit sans retard (`BSMatchHeroRig.cpp:58`). Godot : même recette et même taille (`breche_fx.gd:725`), donc fidèle, mais pas au niveau AAA. Correction attendue : onde propre au Bond, basse, plus fine et plus brève, surtout poussière et pierre, sans écho ni éclat. Critère de réussite : capture Unreal en plein Bond, moins voyante qu'un coup porté, ennemi et bas de l'écran libres.
- [P3][certain] H34. Plus aucun repère quand la charge devient valable — relâcher avant 18 images annule sans coup, relâcher après lance la Poussée, et rien ne le montre. Avant ce lot, un éclat marquait ce moment. Preuve : `ChargeReady` est toujours émis (`BSBrecheKit.cpp:1333`) mais n'a plus de cas dans `OnBreche` (`BSVfxWorld.cpp:990-993`) ; sur l'aperçu, 0,22 s (pas prête) et 0,35 s (prête) sont presque identiques. Aucun son non plus. Godot : pas d'effet en combat non plus, seulement un texte au hub (`src/levels/hub/hub.gd:282`). Correction attendue : petit signe distinct sur « prête », par exemple un reflet sur les remparts, comme Sévère. Critère de réussite : on distingue 0,22 s de 0,35 s sans le son.
- [P2][probable] H24 (relevé aussi ici). Menu pause en pleine charge : la Poussée peut partir seule à la reprise (même cause que H24 de Sévère) — Preuve : `TakeInput` vide les touches sans abandonner la charge (`Private/UI/Menus/BSMenuSubsystem.cpp`, `TakeInput`) ; l'action se termine, `OnAttackStop` relâche le clic (`BSMatchPlayerController.cpp:244`) et le kit appelle `ReleasePush`. Moment exact non vérifié dans le moteur. Godot : clic encore tenu, la charge continue ; relâché, le coup part. Correction attendue : `AbandonCharge` à l'ouverture du menu, pour tous les héros. Critère de réussite : pause en charge pleine puis reprise, aucun coup non voulu.
- [P3][certain] H36. Les preuves ne montrent pas ce que voit le joueur — vue éloignée, héros immobile, pas d'ennemi, donc H33 y est invisible. Preuve : `unreal/tools/vfx-preview/preview.cpp`, `breche_leap` et `breche_charge`, sans la caméra de `ChargeStep` déjà utilisée pour Sévère. Correction attendue : même caméra, héros en mouvement, ennemi ; puis vraies captures Unreal. Critère de réussite : planche refaite où H33 peut se juger.

## Couleurs, pose, régressions

- Couleurs : ivoire, poussière et améthyste (`#EDE3CF`, `#9E9180`, `#B873FF`), les teintes de Brèche dans Godot. Pas de rouge, vert acide, orange, bleu électrique ni or. L'améthyste reste proche du violet de la Faille, choix déjà présent dans Godot.
- Cible : visible pendant la charge ; pendant le Bond, l'arc passe devant ses jambes vers 0,1 à 0,2 s.
- Pose : clips `kit__leap` et `kit__charge_hold` bien appelés (`Private/Presentation/BSRosterPresenter.cpp:244-246`), non vus.
- Autres héros : aucune régression trouvée. Recettes et réglages communs inchangés, et `AbandonCharge` n'agit que sur le héros présent.

## Brèche : 6,5/10 (aperçu hors moteur et lu dans le code)
Les deux écarts sont branchés, à la bonne cadence et au bon endroit, et la charge ne part plus seule aux cartes ni en fin de partie.
Sous 7 : onde du Bond trop voyante, seuil « prête » muet, menu pause, H16 (arrivée, mort et relève) hors de ce lot et non revérifié, aucune image Unreal.

Ce qui est déjà bon : pleine charge évidente sans le son ; aucun flash ajouté par les battements.
Onde au vrai point de départ et orientée dans le sens du saut.
