# PR 537 — effets, relecture (tête cb6d3a06, base 95502eaa)

**Verdict : fusion conseillée.** Aucun défaut bloquant. V68 et V71 sont tenus, V70 l'est sur son critère. **V69, le prioritaire, n'est que partiel** : le coup du Tank se voit nettement mieux, mais le seuil de 2500 pixels brûlés n'est pas atteint. V30 ne bouge presque pas.

Aperçus logiciels avant et après, mêmes scènes, 960 × 540 en pleine taille : 30 scènes hors dépôt, jusqu'à 9 instants chacune, caméra de jeu (102°) ou caméra de l'auteur. **Rien vu dans Unreal : notes plafonnées à 7.** Pixel brûlé = trois canaux à 226 ou plus ; ce seuil redonne exactement les 6471 et 4891 du rapport t13. Images : `t14-effets.jpg` (gauche avant, droite après).

## Foule : 6,5/10 (aperçu hors moteur)
Les deux côtés rouges du Tank se lisent dans la scène de l'auteur, et les pixels brûlés baissent de moitié. Le pic reste au-dessus du seuil, et la règle ne couvre pas les alliés en coop (V74).

## Combat des héros : 6,5/10 (aperçu hors moteur)
Sous le coup du Tank, l'entaille, la gerbe et la taillade restent visibles : le final critique ne devient pas mou. Les étoiles blanches ont disparu. Deux signaux de charge faiblissent encore (V75).

## Zones de danger : 6,5/10 (aperçu hors moteur + mesure)
Bord et forme inchangés. La correction V30 est presque invisible.

## Boss : 6,5/10 (aperçu hors moteur)
Secteur et disque du Contremaître lisibles sous quatre coups finaux, sans traitement particulier. L'onde coûte un peu plus de triangles qu'avant.

## Objets : 7/10 (aperçu hors moteur)
Gris, distincts de la foudre et de la zone bleue, sans retour au blanc.

## Suivi
| Id | État | Preuve |
|---|---|---|
| V69 | **partiel** | Scène de l'auteur, 8 instants : pic 8307 → 3330. Scène du contrôle t13, 9 instants : pic 4891 → 3207. Seuil 2500 dépassé dans les deux. Côtés du cône : lisibles tous les deux dans la scène de l'auteur (image 1) ; dans celle de t13 un seul fragment rouge dépasse, car des corps cachent le reste (image 2). |
| V68 | tenu | Saturation affichée médiane 0,24-0,28 → 0,05-0,06 ; teinte 212° → 147°. Image 5. |
| V70 | tenu sur le critère, extension incomplète | Éclair du héros près d'un danger : 87 → 145 sur 241, soit 60 %, la valeur demandée. Tank, boss, Pétard, orbe : 100 %. Manques : V75 et V76. |
| V71 | tenu | Pierre de 60 cm née près : 18 triangles à 770 comme à 790 cm (avant : 18 puis 10). Onde de boss : choix figé par dalle (`BuildWave`). Fluidité non vue en mouvement. |
| V22 | tenu | Étoile blanche de l'onde de Brèche partie, celle de l'ultime de Demain-9 réduite et teintée. L'amas du coup final reste blanc au centre : compté dans V69. |
| V30 | **partiel** | 24 graines, à 97 % de l'annonce : disque rouge allumé 70 → 69 %, couronne 72 → 71 %, tour inchangé ; lumière moyenne −10 %. Couronne toujours perçue pleine (image 4). |
| V63 | partiel | Au pic : disque de Brèche 2182 → 2020 (−7 %), onde de boss 3594 → **3930 (+9 %)**, disque de boss 892 → 876, Tank 1024 → 1016 (portée réelle 2,7 m), onde de Brèche 1374 inchangée. Mesure Unreal à 60 ennemis toujours à faire. |

## Défauts restants
- [P2][certain pour la mesure] **V69 (suite) — Il reste un amas blanc dans la mêlée** — de 0,1 à 0,2 s après le coup du Tank, le regard va encore au blanc. Preuve : 2677 à 3330 pixels entre 0,09 et 0,2 s, scène de l'auteur ; la plus grosse tache est l'onde de feu de Sévère. Godot : non comparé. Correction attendue : teinter le cœur des flammes et des planches superposées, pas seulement baisser leur intensité. Critère de réussite : moins de 2500 à tous les instants dans les deux scènes.
- [P2][certain dans le code, effet non mesuré] **V74 — En coop, les coups des alliés ne cèdent pas la place au Tank** — l'onde d'un allié peut encore couvrir le coup. Preuve : chaque allié a son propre `ABSVfxWorld`, donc son propre `FBSVfxSim` (`BSVfxWorld.cpp:131-133`) ; `TankSlam` ne note le coup que dans celui du joueur local (`Find` écarte les `bCompanion`, lignes 100 et 114). La scène de l'auteur met les alliés dans la même simulation : elle est plus favorable que le jeu. Godot : non comparé. Correction attendue : les alliés lisent les `FoeBlows` du monde meneur. Critère de réussite : effet d'un allié à 30 % au cœur du coup.
- [P3][certain] **V75 — Des signaux de charge faiblissent encore** — FX-88 annonce « toute leur force ». Preuve : `FBSVfxSignal` ne marque que les particules, pas les flammes, lames ni traits. Charge tenue de Sévère : 100 → 88 % près d'un danger (recul dû à cette PR), 75 % sous un coup de Tank ; charge pleine du Fantassin 56 % sous un coup de Tank. Godot : non comparé. Correction attendue : étendre la marque à `Add` et `Hold`. Critère de réussite : 100 % partout.
- [P3][certain dans le code, mesuré sur un jet reconstitué] **V76 — Le jet du Fissureur est baissé comme un coup du héros** — l'attaque ennemie pâlit quand un autre danger est annoncé. Preuve : `BSEnemyFx.cpp:640` (`FissureErupt`) n'a pas `FBSVfxFoeStones` ; jet 100 → 68 % près d'un danger, 20 % avec un Tank. Recul dû à cette PR. Même oubli pour `HealBurst` (soin ennemi) et `DiveLand` (Volant). L'annonce au sol n'est pas touchée. Godot : non comparé. Correction attendue : poser la marque dans ces recettes. Critère de réussite : 100 %.

## Effets de bord cherchés
- **Retour du héros** : au cœur du coup il reste 30 % de lumière (lame 40 %), et 15 à 18 % si un danger est aussi annoncé. À l'image, un final critique reste net (image 3). Trois Tanks espacés de 0,45 s : le héros reste baissé presque en continu, coups encore lisibles.
- **Critique dans une foule** : touché en dernier parmi cinq, 816 → 745 pixels brûlés. Il ne se perd pas. Un coup isolé est inchangé.
- **Durée** : baisse en 0,04 s, retour entre 0,4 et 0,65 s. Pas de saut vu sur la suite d'images.
- **Autres ennemis** : seul le Tank a ce traitement. Boss et Pétard se lisent sans. Orbes du Tireur : peu visibles au moment du coup final, avant comme après ; l'aperçu ne dessine pas leur corps, donc pas de conclusion.
- **Rouge** : même teinte que le danger au corps à corps, à l'endroit exact qui frappe ; pas de confusion vue, y compris avec l'orange de Sévère.
- **Photosensibilité** : rouge vif du Tank sous 0,7 % de l'écran, même avec trois Tanks. Pas de risque repéré.
- **Coût** : construction des effets, scène chargée hors moteur : 0,31 ms avant, 0,25 ms après en moyenne. Écart dans le bruit de mesure ; pas de surcoût détecté.

## Ce qui est déjà bon
- Le Tank est lisible dès le premier instant, sans débord ajouté (pierres 6 cm, traits 8 cm, comme avant).
- Objets enfin séparés de la foudre.
- Boss et Pétard gardent leur force.

## Tests
aaa 14/14, vfx 30/30, match_effets 5/5, breche 38/38, demain9 32/32, combat 45/45, match 34/34. `check-engine.sh` : 417 fichiers, 0 erreur, 0 alerte, avec des en-têtes factices : ce n'est pas une compilation Unreal. Aucun test ne couvre V74 à V76.

## Non vérifié
Rendu réel (exposition, flou lumineux, ombres), images par seconde, 60 ennemis, coop en jeu, fluidité caméra en mouvement. La correction V30 n'agit qu'après avoir relancé `setup_play_materials.py` sur le PC.
