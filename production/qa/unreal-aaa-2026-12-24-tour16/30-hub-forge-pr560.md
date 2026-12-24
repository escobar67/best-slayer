# Contrôle PR 560 : hub et forge (tête 5c706152, base 8caea429)

**Verdict : fusion possible.** Aucun P0 ni P1. La caisse est saine partout. Trois P2 à corriger ensuite : deux touchent le compte rendu du matin, un le foyer de près.
Rien n'a été vu dans Unreal : 7/10 au plus. Images : rendus hors moteur de l'auteur (`tour2/`).
Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`, sauf mention contraire.

Tests relancés : hub_forge 22/22, menus 27/27, items 26/26, pvp 72/72, tutoriel 11/11, vagues_elites 25/25, modeles 0 écart. La suite entière n'a pas été lancée.

## Notes
| Bloc | Note | Pourquoi |
|---|---|---|
| Caisse et règles d'achat | 7/10 (code et tests) | Payer puis poser, une seule caisse pour tous les modes |
| Écran de forge | 7/10 (aperçu) | Armes nettes, texte lisible pendant l'effet |
| Icônes d'enchantement | 7/10 (aperçu) | Dix silhouettes distinctes, encore reconnaissables à 32 px |
| Hub, vue de la caméra de jeu | 7/10 (aperçu) | Mannequin, armurerie et établi crédibles, étiquettes dégagées |
| Hub à 2 m | 6/10 (aperçu) | Foyer et braises encore pauvres |
| Lumières et ombres | 6/10 (code) | Trois lampes à ombres, coût et fuites jamais mesurés |
| Compte rendu de `matin.ps1` | 5/10 (code) | Une vraie alerte effacée, 52 fausses |

## Caisse IBSForgeTill : aucun prix perdu ni amélioration gratuite trouvés
Chemin lu en entier : écran, session, `FBSWeaponForge`, `FBSRunProgression::Spend`, hôte réseau, invité, Débordement.

| Cas | Résultat | Preuve |
|---|---|---|
| Ordre | Contrôle, paiement réel, puis pose. Tout se fait dans le même appel | `Private/Hub/BSForgeSession.cpp`, `Ask` |
| Paiement refusé | Rang, stats, renfort et bourse intacts | Test `Forge.PaiementRefuse` |
| Refus après paiement | Remboursé et signalé. Inatteignable par le code : mêmes règles, même copie de bourse | `Ask`, `GiveBack` ; branche sans test |
| Page relue pendant le paiement | La copie de bourse est reposée, un seul débit | Test `Forge.PageRelueEnPayant` |
| Double clic, solo | Chaque validation est jugée sur la bourse à jour : deux clics donnent deux rangs, payés tous les deux. Godot fait pareil | `Private/Hub/BSForgeScreen.cpp:312` ; Godot `forge_sheet.gd:810` |
| Double clic, invité | Seconde demande ignorée tant que la première attend | `Private/Net/BSNetGuestWorld.cpp:841` |
| Fermeture pendant l'achat, solo | Impossible : l'achat finit dans l'appel | `Private/Hub/BSForgeSubsystem.cpp`, `HandleEvent` |
| Fermeture pendant l'achat, invité | L'hôte termine ; rang et bourse reviennent par l'état, écran ouvert ou non | `BSNetHostSession.cpp:903`, `FollowRemote` |
| Fin de vague, mort, fin de partie | L'hôte relit l'accès à la réception : refus sans débit | `BSNetHostWorld.cpp:1412` |
| Coupure avant réception | Rien n'est payé | Une demande jamais reçue n'est pas traitée |
| Coupure après achat, réponse perdue | L'état de l'hôte fait foi, la demande en attente est effacée au retour | `BSNetGuestWorld.cpp`, `OnItems(bFresh)` |
| Demande déformée | Refusée sans débit | Test `Forge.Demandes` |
| Débordement, joueurs et bots | Même caisse, réservée au serveur | `Private/PvP/BSPvpForge.cpp:118` |
| Partie suspendue | Bourse et forge ne peuvent pas être sauvées entre paiement et pose | Même fil, aucun abonné à `OnWalletChanged` |

## Écarts revérifiés
| N° | Verdict | Preuve |
|---|---|---|
| E48 | **Tenu (code)** | L'hôte retient la pause (`BSNetHostWorld.cpp:1207` et `:1213`, `BSWaveFlow.cpp:210`), dans la limite prévue ; l'invité achète chez l'hôte. Pas joué à deux |
| E49 | **Tenu** | Voir la caisse |
| E50 | **Tenu (code)** | `BSForgeSubsystem.cpp` : commande et `FillPurse` sous `#if !UE_BUILD_SHIPPING`. Version livrée non construite |
| U45 | **Tenu (code)** | Lampe brève et surcouche sur le vrai modèle, coque pour le repli : `BSMenuHubActor.cpp`, `TickFlash` ; `eclair2m.jpg`. Capture Unreal due |
| U46 | **Partiel** | Modèles bons (`enclume2m`, `armure2m`, `mannequin2m`, `lutrin2m`). Le foyer ne tient pas de près : R78 |
| U47 | **Partiel** | Ombres sur trois lampes et décor en maillage importé. Les autres lampes traversent toujours les murs ; ni capture ni temps d'image |
| U48 | **Tenu (aperçu)** | Planches de 24 poses de 510 × 720 px, affichées en 491 × 693 px à 1440p : aucun agrandissement ; `armes.jpg` |
| U49 | **Tenu (aperçu)** | L'or reste sur le liseré, fond inchangé : `BSForgeScreen.cpp`, `PaintRows` ; `forge-ouverture.jpg` |
| U50 | **Tenu** | Une icône par bonus, essayées à 72, 44 et 32 px ; `icones.jpg` |
| U51 | **Partiel** | Menus et HUD corrigés ; le canevas du Débordement dessine le texte brut : U110 |
| U52 | **Tenu pour les matières du hub** | `unreal/tools/matin.ps1:241-246`. L'alerte voisine des effets est effacée : E104 |
| U53 | **Tenu** | Rien entre le héros et sa cible : `hub_atelier.jpg`, `BSMenuHub.cpp`, `NamesToShow` |

## Modèles
- 21 fichiers, tous déclarés dans `models.json`, tous présents. Échelle 1, pieds au sol, face vers +Z.
- De 2 648 triangles (bougie) à 66 000 (armure), 72 502 pour le décor en 8 pièces. Nanite sur 19 meubles ; mannequin (53 768) et décor en LOD ordinaires.
- Couleur, normales et rugosité en WebP, converties en PNG par `prepare-models.ps1` avant l'import. Jusqu'à 2048 px.
- Les collisions sont des boîtes à part, posées sur le plan : voulu. Manques : E105.
- Vus de la caméra de jeu : silhouettes lisibles, bonne hiérarchie. À juger en jeu : le bois sort clair et rosé (saturation 0,48, luminosité 0,72 sur `etabli.jpg`) dans un décor censé être désaturé.

## Ordre de `matin.ps1`
Bon : préparation, import, matières, puis hub. Un modèle absent est nommé et le jeu garde ses volumes simples.

## Décisions HF-26 à HF-35
- **Acceptables** : HF-27 à HF-34. HF-28 renforce les règles sans changer un prix.
- **HF-26** : change le résultat. Godot montre toujours tous les noms. Le motif (ne rien cacher) est bon, un effet de bord reste : U109.
- **HF-35** : la vitrine de Sévère et de Brèche montre une arme plus belle que celle portée en jeu. Dette reconnue par l'auteur, à garder ouverte.

## Comparaison au hub Godot
Mêmes cinq stations, même mannequin, même départ, mêmes positions, même aire de 30 × 20 m, même portée de 2,2 m. Aucune fonction perdue par cette PR.

## Nouveaux écarts

- [P2][certain] **E104 — Alerte des effets effacée du résumé** — si une matière ou une planche de flammes manque, le hub revient aux flammes découpées et le résumé du matin ne le dit pas. Godot : sans objet. Unreal : `unreal/tools/matin.ps1:239` écrit « ROUGE » dans `$Resume["effets"]`, puis la partie de contrôle (section 4) réécrit la même clé avec « effets et animateurs actifs ». Correction attendue : une clé à part, par exemple « matieres des effets ». Critère de réussite : une planche retirée exprès apparaît encore en rouge à la fin du cycle.
- [P2][certain] **R77 — 52 fausses alertes « SANS TEXTURE »** — le joueur ne voit rien, mais une vraie matière grise passera inaperçue parmi elles. Godot : sans objet. Unreal : `unreal/tools/setup_materials.py:584` compte une erreur par emplacement sans texture de couleur ; `hub_decor.glb` en a 48 (le jeu pose ses matières ensuite) et les lueurs 4 (enclume, foyer, stèle, vasque). Correction attendue : déclarer ces emplacements voulus dans `models.json` et les ignorer. Critère de réussite : cycle complet sans alerte du hub, et une texture vraiment retirée reste signalée.
- [P2][certain] **R78 — Foyer de la forge pauvre à 2 m** — les braises des bûches sont des carrés, les charbons des cailloux à facettes, le lit de braises une nappe saumon unie. Godot : non comparé. Unreal : `foyer2m.jpg`, `unreal/tools/props/hub_foyer.glb` (texture de braise de 256 px). Correction attendue : lueur à bords doux, charbons plus découpés, cœur jaune orangé. Critère de réussite : capture à 2 m sans carré ni aplat rose.
- [P3][certain] **R79 — Cœur de l'étoile de la stèle éteint** — le point froid visible sur l'aperçu sera presque noir en jeu. Godot : sans objet. Unreal : `stele_lueur` n'a pas de texture d'émission (`unreal/tools/blender/hub_props.py:1247`) ; or la matière maître multiplie la couleur d'émission par une texture noire par défaut (`unreal/tools/setup_materials.py:268-271`). Correction attendue : texture d'émission blanche dans le modèle. Critère de réussite : étoile cyan sur une capture Unreal.
- [P3][certain] **U109 — Le nom du guide disparaît quand on s'en approche** — en venant du départ, « Guide » s'affiche de loin, s'efface à 6 m du mannequin et ne revient qu'à 2,2 m du lutrin. Godot : `hub_station.gd:48-66`, noms toujours visibles. Unreal : `Private/UI/Menus/BSMenuHub.cpp:239` ; le lutrin est à 3,8 m du mannequin. Correction attendue : hors atelier, garder la station la plus proche si son nom ne touche pas le mannequin. Critère de réussite : du départ au lutrin, son nom reste visible sur les derniers mètres.
- [P3][probable] **U110 — Apostrophe droite dans la forge du Débordement** — un objet comme « Tempête d'Emprise » garde l'ancienne apostrophe. Godot : textes mélangés aussi. Unreal : `Private/PvP/BSPvpSlateCanvas.cpp:101` ne passe pas par `Curly` ; nom tiré du JSON (`Private/PvP/BSPvpForgeBand.cpp:101`). Correction attendue : `Curly` dans `EmitText`. Critère de réussite : aucune apostrophe droite sur la bande.
- [P3][certain] **E105 — Candélabres et rondache traversables** — le héros passe au travers des deux candélabres de la stèle et du bouclier posé contre l'armoire. Godot : meubles sans collision non plus. Unreal : `Private/UI/Menus/BSMenuHubLayout.cpp`, `Candelabra` et `hub_bouclier` n'ajoutent aucun `Block`, contrairement aux autres meubles. Correction attendue : une petite boîte pour chacun. Critère de réussite : le héros bute dessus.
- [P3][certain] **R80 — L'arme achetée est plus belle que l'arme portée** — Sévère et Brèche combattent avec une arme plus simple que celle de la vitrine de la forge. Godot : même modèle partout. Unreal : reconnu par l'auteur dans `DECISIONS.md`, HF-35. Correction attendue : porter le modèle de la vitrine en jeu, ou une version allégée. Critère de réussite : vitrine et main montrent la même silhouette et les mêmes matières.

## Non vérifié
- Rien dans Unreal : import, Nanite, matières, ombres, flammes, éclair du mannequin.
- `matin.ps1` ne lance jamais le hub : les captures exigées par U45, U46 et U47 doivent être prises à la main.
- Temps d'image des trois lampes à ombres, mémoire des planches.
- Achat à deux joueurs avec coupure réelle ; lu dans le code seulement.
- Compilation MSVC et version livrée.
- Sons : aucun nouveau fichier, rien d'écouté.
- Navigation manette : lue dans le code et sur `forge-4-3-manette.jpg`, pas jouée.

## Suite : PR 565 (`d5127905`), sept écarts revérifiés

Diff lu en entier, trois aperçus regardés ; hub_forge 23/23, menus 27/27, pvp 77/77, `check_models.py` 53 modèles sans écart. Jamais vu dans Unreal.

- **E104 tenu** : l'alerte a sa propre clé, et une planche absente est signalée.
- **R77 tenu** : `bare_slots` déclare les emplacements voulus ; tout autre reste signalé, même avant le PC.
- **R78 tenu sur aperçu** : braises dans les gerçures, plus de carrés ni de nappe rose. Les charbons du foyer restent bruns, à juger en capture.
- **R79 tenu** : l'étoile a sa texture d'émission, le contrôle refuse toute lueur sans texture.
- **U109 tenu** : le nom de la station visée monte au-dessus du mannequin, sans saut.
- **U110 tenu** : apostrophe typographique à la mesure comme au dessin, dans tout l'écran du Débordement.
- **E105 tenu** : candélabres et rondache arrêtent le héros.
- Ajout utile : `matin.ps1 -Retour` ouvre le hub, prend 12 captures et mesure le temps d'image.

Notes (plafond 7 sans Unreal) : hub à 2 m 7 ; compte rendu du matin 7.
