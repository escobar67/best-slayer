# Gestes de Sévère, Demain-9 et Brèche : relevé avant refonte

Relevé du 1er janvier 2027 sur la version locale du jeu (gestes et modèles du projet, aucun geste de pack ici).

- **Planches** : `severe-1` à `3`, `demain-9-1` à `4`, `breche-1` à `4`. Chaque ligne montre un geste à 0, 20, 40, 60, 80 et 100 % de sa durée, de dos puis de face, dans l'éditeur.
- **Chiffres** : `mesures.json` (`unreal/tools/heros/releve_roster.py`).
- **Limites** : images fixes, sans fondu entre gestes, sans mouvement du corps ajouté par le jeu, sans tissu animé et sans armes (éclats de Sévère, remparts de Brèche). Un défaut noté ici est à confirmer en jeu avant d'être corrigé. Le rythme se juge en vidéo.

## Bilan

| Héros | État | Première chose à refaire |
|---|---|---|
| Sévère | Le plus faible : les bras jouent seuls | Combo, coups reçus, ultime : faire participer buste, bassin et jambes |
| Brèche | Gestes lourds corrects, coups de base faibles | Combo 1, 2, 3 et relâché de charge |
| Demain-9 | Le meilleur des trois : vraies poses, jambes vivantes | Coup reçu léger, plongeon, préparation de l'ultime |

Défaut commun : le coup reçu léger se voit à peine (main à 1,0 à 1,2 m/s au plus vite, corps presque droit).

## Squelettes

| Héros | Os | Base commune | Tissu | Mains |
|---|---|---|---|---|
| Sévère | 130 | les 65 os `mixamorig_` du Fantassin | 40 `robe_*`, 25 `traine_*` | 5 doigts |
| Demain-9 | 77 | les mêmes 65 | 12 `voile_*` | 5 doigts |
| Brèche | 65 | les mêmes 65 | aucun | 5 doigts |

Aucun geste actuel n'anime les os de tissu ; le jeu a ses propres réglages d'étoffes (`Data/etoffes.json`). Un geste reciblé n'a donc rien à fournir pour eux.

## Est-ce que `recibler_packs.py` marche ?

**Oui pour les trois**, après l'ajout d'un choix de héros (`BS_HEROS`, `BS_HEROS_GLB`) : le script ne connaissait que le Fantassin. Essai réel dans le projet à part BS_Packs : 8 gestes par héros (attente, course, deux attaques, incantation, coup reçu, mort), sans erreur.

Écart de direction le plus fort entre le pack et le héros, en degrés :

| Héros | Bras | Avant-bras | Cuisse | Tibia | Orteil le plus bas |
|---|---|---|---|---|---|
| Fantassin (repère, 7 gestes) | 0 | 8 | 12 | 11 | 2,4 cm |
| Sévère | 0 | 9 | 14 | 14 | 5,7 cm |
| Demain-9 | 0 | 6 | 4 | 4 | -1,0 cm |
| Brèche | 0 | 6 | 6 | 6 | 4,1 cm |

L'orteil est mesuré au centre de l'os, pas à la semelle. Ces essais sont contrôlés par les chiffres seulement : je ne les ai pas regardés en image.

Ce qui ne marche pas encore :

- `controler_packs.py` (corrections, prise en main, enchaînements, cuisson) est écrit pour l'épée du Fantassin. Il lui faut une version sans arme en main.
- Greystone et Kwang sont des épéistes. Leurs déplacements, coups reçus, sauts et morts peuvent servir ; leurs attaques conviennent mal à Sévère (sorts à mains nues) et à Demain-9 (coups de pied).

## Sévère (`severe-1`, `2`, `3`)

Défaut général mesuré : les genoux gardent exactement le même angle (22° et 30°) dans tous les gestes sauf la mort, et le bassin bouge de 5 cm au plus. Le héros flotte, mais son corps reste une statue avec des bras.

| Moment | Geste | Défaut visible |
|---|---|---|
| Attente | `banque__Spell_Simple_Idle_Loop` | Presque immobile (moins de 12 cm/s) |
| Course | `Float` | Même pose droite qu'à l'arrêt : aucune inclinaison dans le geste, main droite posée devant le ventre |
| En l'air | `Hover` | Quasi identique à la course |
| Saut, atterrissage | `kit__jump_start`, `kit__land` | Seules les mains bougent ; ni élan ni amorti |
| Combo 1, 2 | `kit__combo_1`, `kit__combo_2` | De dos, les mains passent devant le torse : le coup est presque caché par la robe |
| Combo 3 | `kit__combo_3` | Bonne pose bras levés, puis mains cachées et 0,23 s sans mouvement |
| Esquive | `kit__dash` | Se distingue à peine de la course |
| Attaque après esquive | `kit__dash_attack` | Un seul bras, balayage court |
| Plongée | `kit__plunge` | Bras en croix très raides, corps vertical |
| Coup reçu léger et lourd | `kit__hit_front`, `kit__hit_heavy` | Le lourd bouge moins que le léger (0,6 contre 1,2 m/s) |
| Mort | `banque__Death01` | La plus complète, mais les poignets se cassent à 81° |
| Départ, arrêt | `kit__run_start`, `kit__run_stop` | Corrects, bras seulement |
| Charge | `banque__Incantation` | Lisible, figée pendant 2 s |
| Relâché de charge | `kit__charge_release` | Bras en croix à l'horizontale, pose de mannequin |
| Compétence | `kit__skill` | Un bras se lève, retour immédiat |
| Annulation de saut | `kit__ember_rise` | Mains cachées devant le torse |
| Préparation, ultime | `kit__ult_windup`, `kit__ultimate` | La montée des bras se lit bien ; la frappe ramène les mains devant le ventre, donc hors de vue |

## Demain-9 (`demain-9-1` à `4`)

| Moment | Geste | Défaut visible |
|---|---|---|
| Attente | `Idle_Loop` | Neutre, sans personnalité ; très peu de mouvement |
| Course | `Sprint_Loop` | Bonne |
| En l'air | `Jump_Loop` | Bras en croix |
| Saut | `kit__jump_start` | Pose groupée proche d'une grenouille, bras en croix ; ne rejoint pas la pose en l'air (jambe tendue) |
| Atterrissage | `kit__land` | Bon amorti |
| Combo 1 | `kit__combo_1` | Bonne amplitude ; mains grandes ouvertes |
| Combo 2 | `kit__combo_2` | Buste plié au point de cacher la tête de dos |
| Combo 3 | `kit__combo_3` | La jambe qui frappe est cachée par le corps vue de dos |
| Esquive | `kit__dash` | Bonne glissade ; finit au sol, loin de l'attente (119 cm) |
| Attaque après esquive | `kit__dash_attack` | Pose basse réussie ; poignets jusqu'à 76° |
| Coup reçu léger | `kit__hit_front` | Presque invisible |
| Coup reçu lourd | `kit__hit_heavy` | Un bras s'ouvre, le buste et les jambes ne reculent pas |
| Mort | `Death01` | Correcte, commune aux trois héros |
| Départ, arrêt | `kit__run_start`, `kit__run_stop` | Corrects |
| Charge | `Crouch_Idle_Loop` | Accroupi générique, presque immobile |
| Relâché de charge | `kit__charge_release` | Bonne fente ; peu de différence entre 40 et 80 % |
| Compétence aller | `kit__skill_out` | Belle vrille ; poignet gauche à 86°, finit tête en bas |
| Compétence retour | `kit__skill_return` | Correcte |
| Préparation de l'ultime | `temps__incantation` | Jambes droites et serrées, bras symétriques : pose de mannequin, la plus faible du lot |
| Pas de l'ultime | `kit__ult_step` | Bon |
| Coup final après pause | `kit__heel_echo` | Le plus beau geste ; buste très renversé |
| Plongeon | `kit__dive` | Une seule pose tenue, debout sur une jambe : ne se lit pas comme une descente |
| Rebond | `kit__dive_bounce` | Bon salto ; finit tête en bas (248 cm de l'attente) |
| Réception | `kit__dive_land` | Reste sur une jambe, jambes croisées à la fin, aucun amorti |

## Brèche (`breche-1` à `4`)

| Moment | Geste | Défaut visible |
|---|---|---|
| Attente, garde immobile | `Idle_Shield_Loop` | Bonne assise ; mains ouvertes et vides sans les remparts |
| Course | `Walk_Loop` | C'est une marche tranquille : bras le long du corps, buste droit, aucun poids |
| En l'air | `Jump_Loop` | Bras en croix |
| Saut, saut annulé | `kit__jump_start`, `kit__leap` | Pose de grenouille, bras en croix ; `kit__leap` fige la même pose de 40 à 100 % |
| Atterrissage | `kit__land` | Bon poids |
| Combo 1, 2 | `kit__combo_1`, `kit__combo_2` | Garde de boxe et petites poussées ; de dos, le coup est caché par le torse. Très loin de la puissance du personnage |
| Combo 3 | `kit__combo_3` | Le bras s'écarte puis revient : pas de coup final lisible |
| Esquive | `kit__dash` | Bonne, lourde |
| Attaque après esquive | `kit__dash_attack` | Bonne idée ; saut de main brutal (46 m/s) et 0,23 s figées après l'impact |
| Plongée | `kit__plunge` | Une pose tenue, plutôt debout |
| Réception de plongée | `kit__plunge_land` | Bon impact ; les pieds glissent d'environ 1 m, à vérifier en jeu |
| Coup reçu léger | `kit__hit_front` | Presque invisible |
| Coup reçu lourd | `kit__hit_heavy` | Un bras s'ouvre, le corps ne recule pas |
| Mort | `Death01` | Correcte, commune aux trois héros |
| Départ, arrêt | `kit__run_start`, `kit__run_stop` | Corrects, un peu légers |
| Charge | `kit__charge_hold` | Bonne |
| Relâché de charge | `kit__charge_release` | Le plus cassé : coudes tendus à 0°, poignets pliés à 81°, bras immobiles pendant tout le geste |
| Garde levée | `kit__guard_up` | Bonne |
| Lancer | `kit__skill_throw` | Bon, le plus lisible |
| Préparation de l'ultime | `kit__ult_windup` | Un bras se lève, jambes inertes |
| Ultime | `kit__ultimate` | Très bon élan et bon impact |
| Garde en marche | `Walk_Carry_Loop` | Avant-bras tendus comme pour porter une caisse ; à juger avec les remparts |

## Refaire le relevé

```
python unreal/tools/heros/releve_roster.py mesures <BestSlayer>/SourceArt/characters <mesures.json>
BS_ROSTER_SORTIE=<dossier> UnrealEditor.exe <BestSlayer.uproject> -NoLiveCoding -ExecCmds="py <chemin absolu>/releve_roster.py"
python unreal/tools/heros/releve_roster.py planches <dossier> <mesures.json> production/qa/evidence/animations-roster
```
