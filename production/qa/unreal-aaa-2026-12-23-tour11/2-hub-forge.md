# Contrôle AAA, tour 11 : hub, forge en partie, enchantement (PR 492, tête 0e6366ef)

Lu dans le code et sur 18 aperçus dessinés hors moteur. Rien n'a tourné dans Unreal : note plafonnée à 7.
**Bloquant pour la fusion : non.** Aucun défaut P0 ni P1. La fusion ne vaut pas validation : il reste la compilation et l'essai sur PC.

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/` sauf mention contraire.

## Vérifications lancées
- `run.sh` : hub_forge 18/18, menus 23/23, match 32/32, core 72/72, progression 31/31.
- `check-engine.sh` : 368 fichiers, 0 erreur, 0 alerte. C'est un faux moteur : il ne prouve ni la compilation MSVC, ni l'édition de liens.
- Fonctions Unreal nouvelles (lumières, ciel, brouillard, flou, images, presse-papiers, tâches de fond) : aucun nom inventé repéré. Jugement de mémoire, sans le vrai moteur.

## Numéros à prouver
| N° | Verdict | Preuve |
|---|---|---|
| U15 manette unique | **Tenu** (code) | Le hub utilise le même contrôleur et le même héros que la partie (`Private/UI/Menus/BSMenuHubActor.cpp`) |
| U16 volumes au hub | **Tenu** (code) | `Private/UI/Menus/BSMenuSubsystem.cpp:139`, appliqués au démarrage du monde, sans attendre le HUD |
| U17 héros choisi incarné | **Tenu** (code) | `WearHero`, `BSMenuHubActor.cpp:559` ; choix gardé, échange sur place depuis le vestiaire |
| U18 quatre matières | **Partiel** | Matières branchées et distinctes à l'aperçu. Le critère demande une capture réelle : elle manque |
| E16 acheter un rang | **Tenu en solo, partiel en coop** | Achat, bourse, puis `SyncHero` (`Private/Hub/BSForgeSubsystem.cpp:444-461`) ; les stats forgées sont lues par les quatre héros. Coop : voir E48 |
| E38 forge après reprise | **Tenu** (code et test) | `BSForgeSubsystem.cpp:315-324`, `Private/Match/BSMatchDirectorSuspend.cpp:85` et `:131`, test `BestSlayer.Forge.PartieReprise` |

## Règles comparées à Godot
Identiques : or 40 × 1,4^rang arrondi au-dessus, ferrite rang + 1, 7 rangs ; mutations aux rangs 2 et 4 pour 75 or et 1 os ; renfort pour 1 sève, 3 choix, un seul par objet.
Coûts et plafonds sont lus dans `forge.json`. Un écart voulu et meilleur : un renfort sans effet est refusé au lieu d'être facturé (HF-18).

## Triche et cas limites
| Cas | Résultat |
|---|---|
| Double validation | Bloquée : délai de 0,2 s, pas de répétition de touche, état revérifié à l'achat |
| Or négatif | Non trouvé : bourse contrôlée avant l'achat |
| Payé mais pas appliqué | Non trouvé. Le cas inverse existe en théorie (E49) |
| Appliqué deux fois après reprise | Non : la source est retirée puis reposée, et le test le vérifie |
| Relance gratuite en suspendant | Non : les propositions sont sauvegardées |
| Forge ouverte en vague, mort, fin | Elle se ferme seule dès que l'accès tombe |

## Commandes
Aucun défaut C50 certain. Marchand, coffre, portail et pacte gardent la touche Interagir ; la forge ne l'utilise que s'il n'y a rien à faire.
B, Menu, Échap et Interagir ferment ; la touche qui ferme ne rouvre pas. La pause ne se superpose pas à la forge : Échap ferme d'abord la forge.
À essayer manette en main.

## Hub : 6/10 (aperçu hors moteur et lu dans le code)
Composition forte, matières lisibles, collisions propres et déplacement identique à la partie.
De près, les accessoires et les flammes restent des formes simples, et l'éclairage n'a jamais été vu.

- [P2][probable] **U45. Le mannequin ne s'éclaire pas quand on le frappe** : le joueur perd une partie du retour de coup. Preuve : `BSMenuHubActor.cpp:182` pose une matière de surcouche sur un `UProceduralMeshComponent`, que ce composant ne dessine pas à ma connaissance. Correction attendue : seconde coque visible 0,1 s, ou paramètre d'émission dans la matière. Critère de réussite : capture Unreal du mannequin éclairé à l'impact.
- [P2][certain] **U46. Accessoires et flammes trop simples de près** : enclume et mannequin à facettes, outils en plaques, flammes découpées, bougies en cônes, stèle avec des barres à la place du texte. Preuve : `Private/UI/Menus/BSMenuHubLayout.cpp` ; `hub-etabli`, `hub-records`, `hub-vestiaire`, `hub-mannequin`. Correction attendue : vrais modèles pour enclume, établi, mannequin, armure et stèle ; flammes en effet animé à bords doux. Critère de réussite : quatre captures à 2 m, aucune facette ni découpe visible.
- [P2][probable] **U47. Lumière plate qui traverse murs et meubles** : 23 lampes, toutes sans ombre. Preuve : `BSMenuHubActor.cpp:432` ; décor en maillage procédural, donc mal pris en compte par Lumen. Correction attendue : ombres sur 2 ou 3 lampes principales, décor converti en maillage statique. Critère de réussite : capture avec ombres de contact sous l'établi et le mannequin, sans fuite derrière les murs, et temps d'image mesuré.
- [P3][certain] **U52. Un échec des matières du hub passe inaperçu** : le hub reste en couleurs unies sans avertissement. Preuve : `unreal/tools/matin.ps1:177` copie `hub-build.json` sans écrire ses erreurs dans le résumé ; aucun groupe « Hub » dans `$Groupes` (ligne 89). L'ordre des scripts est bon (ligne 173). Correction attendue : reporter les erreurs dans le résumé et ajouter le groupe. Critère de réussite : une matière manquante volontaire apparaît dans le résumé.

Performance : environ 54 000 triangles pour le décor, sans danger. Les flammes (environ 4 500 triangles) sont recalculées à chaque image par le processeur : à mesurer.

## Forge en partie : 7/10 (aperçu hors moteur et lu dans le code)
Règles fidèles, reprise solide, écran sobre qui montre avant, après, coût et raison du refus.
La coop et la qualité des armes affichées empêchent d'aller plus haut.

- [P2, P1 dès que la coop en ligne est ouverte][certain] **E48. En coop, la forge n'est pas complète** : la vague part sans attendre le joueur qui forge et l'écran se ferme sous ses doigts ; un invité en ligne n'a pas de forge. Preuve : `BSForgeSubsystem.cpp:218-220` (`GetAuthGameMode`, vide chez un invité) et `:504` ; écart reconnu en HF-25. Godot : `src/gameplay/match/match_server.gd:1234-1258` retient la pause. Correction attendue : retenir la vague tant qu'une forge est ouverte, et faire valider l'achat de l'invité par l'hôte. Critère de réussite : test à deux joueurs, l'invité forge et la vague attend.
- [P3][certain] **E49. L'achat est appliqué avant le paiement** : si le paiement était refusé, le rang serait gratuit. Preuve : `BSForgeSubsystem.cpp:452-461`, simple ligne de journal. Peu de chances d'arriver, car la même bourse vient d'être contrôlée. Correction attendue : payer d'abord, ou annuler. Critère de réussite : test avec paiement refusé, rang et stats inchangés.
- [P3][probable] **E50. Commande de triche sans garde visible** : `bs.Forge riche` remplit la bourse. Preuve : `BSForgeSubsystem.cpp:53-63`. Correction attendue : l'exclure de la version finale. Critère de réussite : commande absente en Shipping.
- [P2][certain] **U48. Armes grossières en grand** : le croissant de Sévère montre ses polygones, l'épée du Fantassin manque de détail. Preuve : `forge-severe.jpg`, `forge-arme.jpg`. Correction attendue : rendu haute définition des armes. Critère de réussite : contours lisses en 1440p.
- [P3][certain] **U49. Texte moins lisible au moment du déblocage** : les lignes de mutation passent en beige clair. Preuve : `Private/Hub/BSForgeScreen.cpp:515-518`, `forge-frappe.jpg`. Correction attendue : éclairer le bord, pas le fond. Critère de réussite : contraste d'au moins 4,5 pendant tout l'effet.

## Enchantement : 6,5/10 (aperçu hors moteur et lu dans le code)
Règle claire, pas de relance gratuite, refus expliqué. Les icônes sont empruntées à d'autres systèmes.

- [P3][certain] **U50. Icônes ambiguës** : le coup critique porte l'icône de la mutation Tranchant ; la braise montre un emblème avec « ... » ; la puissance est en rouge, réservé à la mêlée. Preuve : `Private/Hub/BSForgeSession.cpp:7-9`, `forge-objets.jpg`. Correction attendue : une icône propre à chaque renfort, aux couleurs de son élément. Critère de réussite : chaque renfort reconnu sans lire le texte.

## Écrans : 7/10 (aperçu hors moteur)
Hiérarchie nette, polices et couleurs respectées, 4:3 et manette prévus.

- [P3][certain] **U51. Deux apostrophes différentes** sur le même écran. Preuve : `fr.po:4732` (droite) et `:352` (courbe). Correction attendue : apostrophe courbe partout. Critère de réussite : aucune apostrophe droite dans les textes affichés.

## Est-ce AAA ?
| Écran | Avis franc |
|---|---|
| Hub, vue large | Belle composition, proche du niveau, à confirmer en moteur |
| Établi, mannequin, vestiaire, records en 3D | Non : objets trop simples de près |
| Forge | Oui pour la mise en page, non pour l'image des armes |
| Enchantement | Presque : il manque de vraies icônes |
| Records, 4:3 et manette | Propres |
| Avis « Forge » en partie | Non jugeable : montré seul sur fond noir, jamais sur le HUD |

Les aperçus `hub_atelier` et `hub_etiquettes` trompent un peu : étiquette de la porte posée sur le mannequin, et consigne d'onde montrée pour le Fantassin alors que le code la réserve à Brèche.

## Régressions
Aucune trouvée sur l'accueil, le tutoriel, `BSWeaponForge`, `BSMatchRun`, `BSVfxWorld`, `BSInputBinder` ni la reprise de partie. La branche contient la version cloud la plus récente connue ici (8ae5c776).

## Ce qui est déjà bon
Reprise exacte sans repayer ni relancer. Refus toujours expliqués.
Touche Interagir sans conflit et retour partout.
Onde du mannequin en pics brisés, sans cercle au sol : conforme à la direction artistique.

## Ajout du fil de contrôle

- [P2][probable] **U53. Étiquettes du hub entassées.** Sur `hub_atelier.jpg`, cinq étiquettes flottent au même niveau, « Porte de l'arène » passe devant le mannequin alors que le héros s'entraîne. Attendu : seule la station proche est nommée, les autres seulement de loin et sans se chevaucher ; aucune pendant l'entraînement. Critère : au mannequin, rien entre le héros et sa cible.
