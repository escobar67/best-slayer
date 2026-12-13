---
status: draft
date: 2026-11-08
source: docs vision-du-jeu (« easy to play, hard to master »), design/gdd/menus-et-hub.md
verified-by: —
---

# Tutoriel & accessibilité (31)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôles : ux-designer, accessibility-specialist)
> **Palier**: Vertical Slice (tutoriel minimal + options essentielles) ; Full Vision (accessibilité complète)
> **Implements Pillar**: Pilier 1 — Facile à prendre en main, très haut plafond de skill

## Summary
Un **tutoriel minimal** (5 actions en moins de 2 minutes, dans le hub) et un socle d'**options d'accessibilité** (lisibilité, secousse, daltonisme, remappage, sous-titres des annonces) pour que chacun puisse jouer.

## Overview
Le tutoriel est un **parcours du hub** : indications contextuelles en bas d'écran, le terrain d'entraînement (mannequin, ennemis à la demande du Coach Bot-7) et une **checklist** de 5 actions (déplacement, saut/dash, combo, lame, ultime). Les options d'accessibilité vivent dans l'écran d'Options (déjà présent : remappage complet, secousse, arrêt sur image, FOV, sensibilité) et s'étendent par paliers.

## Player Fantasy
**« Je comprends en deux minutes, je progresse pendant des heures. »** Aucune honte de demander de l'aide, aucune obligation de lire un manuel.

## Detailed Design

### Core Rules
1. **Cinq actions** : déplacer, sauter/dasher, combo (3 coups), lame (clic droit), ultime. Une indication s'affiche tant que l'action n'a pas été réussie une fois ; la checklist se valide d'elle-même.
2. **Non bloquant** : le tutoriel n'est jamais obligatoire ni modal ; la Porte de l'Arène reste utilisable à tout moment.
3. **Indications adaptatives** : les touches affichées suivent le remappage et le périphérique (clavier ou manette).
4. **Première partie** : une aide discrète (3 bulles) sur les moments clés : jauge d'ultime pleine, première montée de niveau, premier boss ; désactivable.
5. **Accessibilité — socle VS** : secousse d'écran réglable (0–100 %), arrêt sur image désactivable, FOV, remappage complet, sensibilité, inversion verticale, taille de texte (3 niveaux), volume par bus.
6. **Daltonisme** : palette alternative pour les raretés et les alertes (protanopie/deutéranopie/tritanopie) ; les raretés ont aussi une **forme** (icône), jamais la couleur seule.
7. **Lisibilité** : contours de texte, contraste ≥ 4,5:1 pour les textes de HUD, marqueurs d'ennemis spéciaux par forme.
8. **Sous-titres** : les annonces sonores essentielles (boss, vague spéciale) ont une version textuelle (déjà : bannières).
9. **Full Vision** : mode une main, assistance à la visée, réduction du flash, narration d'interface.

### States and Transitions
Tutoriel : `Non commencé` → `En cours` (checklist partielle) → `Terminé` (stocké au profil) → `Relançable` (Coach Bot-7). Les options sont persistées dans `user://settings.cfg` (déjà en place).

### Interactions with Other Systems
Contrôleur (3) et Entrées (ADR-0010) : remappage et affichage des touches. Menus & hub (27) : Options, stations. PNJ (29) : Coach Bot-7. Feedback (24) : secousse, arrêt sur image. HUD (25) : taille de texte, palette. Profil (21) : avancement.

## Formulas
**F1 — Rapport de contraste** `(L1 + 0,05) / (L2 + 0,05) ≥ 4,5` pour les textes. **F2 — Échelle de texte** `taille = base × {1,0 ; 1,25 ; 1,5}`.

## Edge Cases
- Joueur qui remappe pendant le tutoriel : les indications se mettent à jour immédiatement.
- Manette débranchée : retour automatique aux indications clavier.
- Tutoriel terminé puis profil réinitialisé : relançable.
- Résolutions extrêmes : l'interface suit l'échelle de texte sans chevauchement.

## Dependencies
**Amont** : Contrôleur (3), Combat (5), Menus & hub (27). **Aval** : aucun.

## Tuning Knobs
Seuils de réussite d'une action, nombre de bulles de première partie, palettes — `tutorial.json`, `ui_palettes.json`.

## Visual/Audio Requirements
Icônes d'actions (clavier/manette) ; palettes daltoniennes ; jamais de flash > 3 par seconde.

## Game Feel
Réussite d'une action = petit retour positif (son, coche) ; échec = silence (pas de « Raté ! »).

## UI Requirements
Checklist en coin du hub ; bulles en bas d'écran ; échelle de texte dans Options → Interface.

## Cross-References
`design/gdd/menus-et-hub.md`, `design/gdd/feedback-et-juice.md`, `docs/architecture/adr-0010-entrees-et-remappage.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Les 5 actions se valident au premier succès et la checklist se complète. | Intégration |
| CA-02 | Les touches affichées suivent le remappage. | Intégration |
| CA-03 | Chaque rareté a une forme distincte en plus de la couleur. | Visuel/Revue |
| CA-04 | Les textes du HUD respectent le contraste F1 dans les 3 palettes. | Logique |
| CA-05 | Le tutoriel n'empêche jamais de lancer une partie. | Intégration |

## Historique des réglages de `assets/data/tutorial.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`tutorial.json` `_doc`** : Tutoriel (GDD Tutoriel & accessibilité, tâche de nuit du 2026-11-15). checklist : actions communes à tous les héros, dans l'ordre où elles sont proposées ; event = signal suivi (move : mètres parcourus, amount = seuil) ; actions = touches montrées à côté de la consigne. keys : bandeau de touches en bas d'écran (actions de settings_model.gd ; « Échap : menu » est affiché à part, sous la consigne). dummies : positions des mannequins (x, z). forge : lignes d'explication (clés de traduction).
- **`tutorial.json` `_drills`** : Étapes ajoutées le 2026-12-02 (feuille de route M1 : télégraphes, cartes, Faille ; validé par Juan David). telegraph : quand c'est la consigne en cours, une zone rouge (couleur du corps à corps, feedback.json > telegraph > colors > faucheur) s'annonce sous le héros pendant windup s puis frappe ; être à plus de radius m de son centre à l'impact = esquive ; interval s de calme entre deux annonces. cards : autel des cartes en position [x, z] ; une carte d'exemple par rareté de rarities (premier objet de loot_items.json de cette rareté permis au héros). rift : portail violet de la Faille en position [x, z] ; l'ouvrir ([Interagir]) explique la Faille et valide l'étape.

## Open Questions
1. Tutoriel jouable *en partie* (bulles) en plus du hub ?
2. Quelle part de l'accessibilité complète avancer dans la VS (taille de texte, daltonisme) ?
3. Assistance à la visée : compatible avec le pilier « skill décide » ?
4. Langues cibles de la localisation (au-delà du français) ?

## Implémentation (2026-11-15, tâche de nuit)
- Scène `src/levels/tutorial/tutorial.tscn` (hérite du hub : même atelier, même héros, aucun dégât subi), ouverte
  par « Tutoriel » sur l'écran d'accueil. Écart assumé avec R1 : sept actions au lieu de cinq (se déplacer, sauter,
  dash, frapper un mannequin, finir un combo sur un mannequin, compétence, ultime), communes à tous les héros ;
  réglages dans `assets/data/tutorial.json`, logique dans `tutorial_model.gd`.
- Panneau de touches (suit le remappage, R3), « Échap : menu » permanent, menu Échap sans abandon (Reprendre,
  Retour à l'accueil avec confirmation, Options), Vestiaire (changer de héros recharge la checklist), Enclume
  (explication de la forge).
- Pas encore fait : état `Terminé` stocké au profil, Coach Bot-7, bulles de première partie (R4).

## Affichage allégé (2026-11-23)
Retour de Juan David : la checklist complète et le panneau de touches couvraient l'écran. Depuis :
- **En haut à gauche**, une petite plaque de deux lignes : progression (losanges, un par action, dorés une fois
  réussie) et **la consigne en cours seulement**, avec sa touche à côté (clé `actions` de chaque action dans
  `tutorial.json`). La consigne en cours est la première action pas encore réussie ; les actions se valident
  toujours dans n'importe quel ordre.
- Une action réussie s'affiche cochée en or 1,2 s, puis la suivante prend sa place. Tout réussi : la plaque indique
  « Entraînement réussi ! » et rappelle où sont le Vestiaire et l'Enclume (rappel masqué avant).
- « Échap : menu » en petit texte sous la plaque, sans cadre.
- **En bas**, les touches sur une seule ligne discrète (fond sombre translucide), centrée ; elles suivent le
  remappage (R3).
- Encombrement garanti par test : plaque de moins de 560 × 110, bandeau de moins de 40 de haut (repère 1920 × 1080).
- Captures : `tools/qa/capture_hud_tutoriel.gd`.

## Étapes télégraphe, cartes et Faille (2026-12-02)
Feuille de route M1 (« tutoriel incomplet : télégraphes, cartes, Faille »), validé par Juan David. La checklist passe à
dix actions ; les trois nouvelles se valident comme les autres, dans n'importe quel ordre, sauf la zone rouge qui ne
s'annonce que quand elle est la consigne en cours.
- **Télégraphe** : un cercle rouge s'annonce sous le héros (`windup` 1,2 s), puis frappe ; être à plus de `radius`
  2,5 m du centre à l'impact valide l'étape. Touché : bandeau « TOUCHÉ · [Dash] », nouvelle annonce après `interval`.
  Aucun dégât (tutoriel).
- **Cartes** : autel des cartes ; son panneau explique l'écran d'amélioration et montre trois vraies cartes (une par
  rareté de `cards.rarities`). En choisir une valide l'étape ; elle ne donne rien au tutoriel.
- **Faille** : portail violet (même voile qu'en partie) ; l'ouvrir montre risque (vague suivante plus dure) et
  récompense (or, poussière de Faille, carte rare ou mieux).
Réglages : `assets/data/tutorial.json > telegraph, cards, rift`. Code : `tutorial.gd`, `tutorial_model.gd`.

