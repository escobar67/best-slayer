# Réponses de Juan David

## 2026-11-10 (dans le chat)
1. Migration F5 du catalogue d'objets : **oui, appliquer**.
2. Contrôleur du héros : **oui, tout aligner sur le GDD** (coyote time 0,10 s, `move_speed_mult` borné à [0,5 ; 2,5], dash de 9 ticks, un seul dash en l'air rechargé à l'atterrissage).
3. Objet de secours `fallback_item` = Cœur Robuste : **oui**.
4. Autonomie des sessions de nuit : **totale**, y compris les décisions de design (« si le design ne me plaît pas ce n'est pas grave, c'est facile à changer ; le plus important c'est d'avancer dans le développement du jeu avec tous les systèmes prévus »).

## 2026-11-21 (dans le chat, questionnaire après la PR #48)
1. Suite du travail : **préparer le code** (test d'or du solo puis préparation à plusieurs héros, J0 du plan
   `design/multijoueur/plan-de-realisation.md`).
2. Architecture réseau (ADR-0015 et ADR-0016) : **« Oui, je valide »** — hôte-joueur, ENet d'abord derrière une prise
   interchangeable, Steam ensuite, authentification avant tout échange, 40 ko/s au plus par invité.
3. Enchaînement des dashs : **borné partout** (solo, coop, PVP) : recharge minimale = durée du dash + 0,25 s.
4. Mode PVP de départ pour le 2v2 entre amis : **Débordement**.
Restent sans réponse : Q1 à Q10 du rapport du 2026-11-21 (puissance, vagues et boss en coop, mort, touche, solo, hôte
qui quitte, Steam, testeurs, déconnexion) et les questions PVP Q2 à Q5.

## 2026-11-22 (en direct, ciblage des boss en coop)
1. Ciblage des boss : « il faudrait plutôt que le boss change de cible en fonction de qui est le plus proche ou qui
   l'attire le plus plutôt que de faire chacun son tour, comme dans la plupart des grands jeux coop ». Appliqué : ciblage
   à la menace (distance, dégâts récents, provocation de la garde de Brèche, cible fixe pendant une attaque) ; la rotation
   « tour à tour » (ancienne B4) est abandonnée, B5 et B6 ne sont pas retenus pour l'instant (GDD Multijoueur PVE,
   « Boss en coop » ; données v35).

## 2026-11-23 (dans le chat, refonte de l'interface et lisibilité)
Demande : « améliore la lisibilité du jeu globalement. J'aimerais que le jeu soit digne d'un AAA », refonte des boutons,
titres et cases du HUD (« vieillot », « très primitif »), d'après `design/art/concepts/ui_hud_faille_organique_v1.png`,
`ui_selection_celeste_v1.png` et `ambiance_jour_v1.png`.
1. Style d'interface : **Céleste + Faille** — menus en lignes fines et constellations (planches Céleste), HUD de combat
   en éclats d'obsidienne fins à fêlures cyan (planche Faille organique), même cyan et même typographie.
2. Ambiance : « le jour et la nuit doivent être inclus dans le jeu, ça va dépendre de la map qu'on choisit avant chaque
   game » (référence jour : `ambiance_jour_v1.png`).
3. Logo : **garder le logo actuel**, « je ne sais même pas encore si le jeu va s'appeler Best Slayer ».
4. Méthode : **maquette en jeu d'abord** (HUD, titre, sélection) à valider, puis extension à tous les écrans par la tâche
   du matin.

