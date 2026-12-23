# Tutoriel et Entraînement (Unreal, commit 240329bd)

Rien n'a été vu ni entendu dans le moteur : les deux notes sont plafonnées à 7.

**Vérifications.** `run.sh tutoriel` : 9/9 verts. `check-engine.sh` : 333 fichiers, 0 erreur, 0 alerte (contrôle hors moteur, pas une compilation MSVC).

**Aperçus.** Les 16 images et la planche ont été regardées. Elles viennent du vrai code d'écran : `BSTutorialTest.cpp` enregistre les dessins, `unreal/tools/menu_previews.py` les peint. J'en ai refait trois (forge, fin, panneau d'Entraînement) et le contenu des panneaux est le même (écart moyen de 1 à 2,5 sur 255, mon essai étant sur fond uni). Limites :
- le fond est une capture d'arène, toujours la même, avec le Fantassin à l'écran sous le nom « Sévère » ;
- ni la cour du tutoriel, ni les mannequins, ni la zone rouge au sol n'y figurent. `hub_tuto_zone.png` montre le bandeau « TOUCHÉ », pas la zone.

## Tutoriel : 5,5/10 (aperçu hors moteur + lu dans le code)

Écrans propres, consignes courtes, retour à l'accueil sans trace dans le profil. Mais l'étape du combo échoue avec Sévère à l'endroit où le jeu envoie le joueur, et la leçon des cartes décrit une règle qui n'est pas celle du jeu.

- [P1][certain] **T01. Sévère : « Finir un combo sur un mannequin » ne se valide pas de près** — le joueur frappe trois fois un mannequin devant lui, les coups comptent, l'étape reste ouverte et rien n'explique pourquoi. La zone rouge n'apparaît jamais tant qu'elle n'est pas validée. Preuve : essai sur le vrai kit, 8 départs par distance, mannequins voisins à 5 m : de 1 à 5 m, 0/8 ; de 5,5 à 7,5 m, 8/8 ; à 8 m, 0/8. Sur la disposition réelle (`assets/data/tutorial.json`, `dummies`), l'échec est le cas général à moins de 5 m, hors quelques angles où le croissant touche un mannequin voisin. Le finisher s'écarte sur les côtés (`BSSevereCrescents.cpp:480-494`) ; seul un coup « finisher » valide (`BSTutorialModel.cpp:273-281`). Le repère conduit jusqu'à 2,5 m du mannequin (`BSTutorialStage.cpp:627`), donc au mauvais endroit. Godot : même règle (`severe_crescents.gd:407-415`, `tutorial.gd:438`), donc défaut hérité ; la portée est voulue (DECISIONS D-03), pas le silence du tutoriel. Correction attendue : pour Sévère, valider le troisième coup lancé, ou dire « recule à 6 m » et arrêter le repère à cette distance. Critère de réussite : avec les quatre héros, trois attaques à l'endroit indiqué par le repère valident l'étape.

- [P1][certain] **T02. La leçon des cartes est fausse avec les réglages d'origine** — le joueur lit « À chaque niveau gagné, la partie se met en pause et t'offre 3 cartes ». En partie, rien ne se met en pause : les cartes attendent la touche C (LB à la manette), que le tutoriel ne nomme jamais. Il peut donc jouer sans prendre ses cartes. Preuve : `fr.po:733-734`, visible sur l'écran des cartes ; `BSMenuOptions.h:50` (`bOfferReserve = true`) ; `BSRunHudWidget.cpp:183-198` ; touche dans `BSSettingsModel.cpp:336`. Godot : même texte et même réglage d'origine (`settings_model.gd:91`), défaut hérité. Correction attendue : un texte selon le réglage, avec la touche réelle. Critère de réussite : texte juste réserve allumée et éteinte, au clavier et à la manette.

- [P2][certain] **T03. Les touches changées par le joueur sont ignorées** — la consigne montre toujours les touches d'origine, et F / X restent les seules pour interagir, alors que la partie suit les réglages. Vaut aussi pour les cases de l'Entraînement. Portée actuelle réduite : je n'ai trouvé aucun écran Unreal qui change une touche, il faut passer par le fichier de réglages. Preuve : table fixe `BSTutorialModel.cpp:18-29` ; lecture fixe `BSTrainingController.cpp:371` ; à comparer à `BSMenuSubsystem.cpp:964-971`. Godot : `tutorial.gd` (`_refresh_keys`, `Settings.binding_label`). Correction attendue : lire noms et appuis dans `UBSInputBinder`. Critère de réussite : dash mis sur une autre touche, la consigne l'affiche et l'étape se valide.

- [P2][probable] **T04. Un bouton tenu à la fermeture d'un panneau peut agir sur le héros** — fermer avec A, Espace ou B peut lancer un saut ou un dash. Vaut pour les deux modes. Preuve : `BSTrainingController.cpp:182-199` rend la main sans `ResumeKeys()`, que les autres fermetures appellent (`BSMenuSubsystem.cpp:624`, `:1065` ; `BSMatchPlayerController.cpp:468`). L'absence est certaine, l'effet dépend de la répétition des touches dans le moteur. Correction attendue : appeler `ResumeKeys()` dans `CloseScreen`. Critère de réussite : A tenu une seconde sur « Fermer », le héros ne bouge pas.

- [P2][certain] **T05. Images de cartes inégales** — un gant et une épée au dessin plat, posés dans un carré lumineux aux bords visibles, à côté d'un gantelet peint : l'autel paraît inachevé. Preuve : écran des cartes de Sévère refait avec le code (`hub_tuto_cartes_severe`), cartes du milieu et de droite ; cet écran manque aux aperçus livrés. Correction attendue : images de la même famille, sans carré. Critère de réussite : aucun bord droit visible autour des trois images.

- [P3][certain] **T06. Deux modes portent le même nom** — le Tutoriel s'intitule « ENTRAÎNEMENT · SÉVÈRE » et finit par « Entraînement réussi ! », alors que l'accueil propose aussi « Entraînement » (versions de développement seulement). Preuve : `hub_tuto_debut.png`, `hub_tuto_fin_manette.png` ; `fr.po:637`, `:721`, `:4102`. Godot : mêmes textes. Correction attendue : « Tutoriel · Sévère », « Tutoriel terminé ! ». Critère de réussite : un nom par mode.

- [P3][certain] **T07. Phrase maladroite** — « La survivre rapporte de l'or… » n'est pas du français courant. Preuve : `fr.po:748-749`, panneau de la Faille. Correction attendue : « Si tu survis, tu gagnes de l'or, de la poussière de Faille et une carte rare ou mieux. » Critère de réussite : phrase remplacée.

**Ce qui est déjà bon**
- Compétence, dash et ultime ont une détection cohérente pour les quatre héros ; chute et mort sont couvertes.
- Zone rouge : même matière que les zones des boss, bord cassé et remplissage qui avance, donc pas un disque plat dans le code. Contraste au sol à juger en jeu.
- Écran de fin clair, focus sur « Rester ici » ; les dix sons d'étape contrôlés existent dans les données.

## Entraînement : 6,5/10 (aperçu hors moteur + lu dans le code)

Outil complet et lisible : quatre boss, raccourcis, réglages, alertes. Aucun défaut bloquant trouvé à la lecture ; le comportement réel des boss, relances et effets reste à voir en jeu. T03 et T04 s'appliquent aussi ici.

- [P2][certain] **T08. L'ambiance baisse deux fois avec le volume général** — dans les deux modes, à 50 % de volume général, l'ambiance tombe à 25 %, donc trop faible par rapport au reste. Rien à entendre à 100 %. Preuve : `BSTrainingController.cpp:424-443` multiplie l'Ambiance par le volume général (`BSMenuOptions.cpp:155-158`), puis `BSAudioSubsystem.cpp:860-871` la multiplie par les Effets, où il est déjà. `BSSettingsSubsystem.cpp:238-239` évite justement ce doublon. Correction attendue : supprimer ce réglage local et laisser faire `UBSSettingsSubsystem::ApplyAudio`. Critère de réussite : même volume d'ambiance qu'en partie, à 50 %.

- [P3][certain] **T09. Refuser sonne comme choisir un héros** — même son pour une action refusée et pour un héros validé, alors que les menus ont leur propre son de refus. Preuve : `BSTrainingController.cpp:414` et `:417` (`hero_lock`) ; `BSMenuSubsystem.cpp:893` (`ui.refuse`). Correction attendue : `ui.refuse`. Critère de réussite : deux sons distincts.

- [P3][certain] **T10. « DPS · 5 s » n'est pas expliqué** — le tutoriel écrit « dégâts/s » pour la même mesure. Preuve : `hub_entrainement_panneau.png`, `hub_entrainement_danger.png`, en bas à gauche. Correction attendue : « dégâts/s (5 dernières s) ». Critère de réussite : même terme dans les deux modes.

**Ce qui est déjà bon**
- Changer de boss pendant son arrivée ou son attaque : boss, ennemis, projectiles, œufs, cubes, scies, ferraille, ralenti et porte sont remis à zéro. Pas de reste d'acteur trouvé à la lecture.
- Aucune fin de partie n'est publiée : je n'ai trouvé aucun chemin de ces modes vers les statistiques.
- Le héros à terre revient à distance du boss, et les réglages du panneau restent.

## À vérifier sur le PC
Contraste de la zone rouge, tutoriel complet avec les quatre héros, dix relances de boss d'affilée, volumes, focus clavier et manette après chaque panneau.
