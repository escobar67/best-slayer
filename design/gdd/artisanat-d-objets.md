---
status: draft
date: 2026-11-08
source: docs gdd-best-slayer-v0 §6
verified-by: —
---

# Artisanat d'objets (19)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôles : systems-designer, economy-designer)
> **Palier**: Vertical Slice (forge, fusion, enchantement) ; Alpha (forge avancée, **mutation**)
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur (le build prend forme) ; Pilier 4 — Le skill décide

## Summary
Pendant la partie, le joueur peut **forger** (monter un objet d'un cran), **fusionner** (deux objets de même rareté → un objet de rareté supérieure aux effets mélangés), **enchanter** (ajouter un effet secondaire). Aucune casse, aucune perte : l'artisanat transforme, il ne détruit pas le risque d'un build.

## Overview
Un **atelier** (station dans l'arène entre deux vagues, ou panneau du Tab en pause) consomme des matériaux (Monnaies & matériaux, 20). Chaque action produit un **objet résultat** décrit par des données (`crafting.json`) et appliqué via le StatBlock sous la source `item:<id>`. Les tirages (effets de fusion, enchantements proposés) viennent du flux `craft`.

## Player Fantasy
**« Je construis mon objet signature. »** Choisir quoi fusionner et quoi enchanter est un second niveau de build, avec de vrais arbitrages.

## Detailed Design

### Core Rules
1. **Forge** : +1 « cran » (jusqu'à +5) sur un objet : ses valeurs de stats montent de `+20 % × cran` ; coûte Or + Ferrite d'Écho croissants.
2. **Fusion** : 2 objets de **même rareté** (consommés) → 1 objet de rareté supérieure ; l'objet résultat est tiré (flux `craft`) parmi les objets de cette rareté en gardant **une** ligne de stat de chaque ancêtre ; coûte Cendre d'Étoile Morte. Les **Uniques** ne se fusionnent pas.
3. **Enchantement (« Renforcer un pouvoir »)** : ajoute **un** bonus à un pouvoir détenu (carte du level-up), choisi parmi les 3 bonus de **sa famille** ; même force quelle que soit la rareté ; un seul par pouvoir ; coûte 1 Sève de Néon (révisé le 2026-12-14, voir plus bas).
4. **Mutation** (Alpha) : à un palier, l'objet choisit entre 2 évolutions qui changent son gameplay ; coûte Os de Rouille.
5. **Aucune perte** : l'artisanat ne détruit jamais un objet sans demander confirmation ; la fusion affiche l'objet résultat probable *avant* validation (fourchette de stats, pas le tirage final).
6. **Relances** : chaque aperçu de fusion/enchantement peut être relancé (partagé avec les 3 relances de la partie, `rerolls_per_game`).
7. **Information** : coût, ancêtres, résultat attendu toujours visibles.
8. **Autorité** : toute action est validée par le serveur ; effets posés dans le StatBlock du héros.

### Implémenté (2026-12-03) — enchantement, règle 3
- **Où** : section « Enchantements » de l'écran du Forgeron (même fenêtre que la forge de l'arme : préparation et pauses
  entre les vagues, héros vivant). Sélecteur « ◀ objet ▶ », puis 3 cartes ; 2 clics (choisir l'objet, enchanter).
- **Propositions** : 3 tirées dans le flux `craft:<slot>` au premier affichage de l'objet, puis **gardées** pour cet objet
  (rouvrir l'écran ne relance pas ; la relance de R6 n'est pas encore branchée).
- **Effets** (décision de Claude, à valider) : 8 effets de stats (dégâts, vitesse d'attaque, vitesse, chance et dégâts
  critiques, armure, PV, recharge des compétences), de la moitié d'un objet commun ; F3 : × `rarity_power`
  (commun 1, rare 2, super rare 3, épique 4, légendaire 5, unique 4). Les effets « feu, foudre, vol de vie » sur coup
  demandent des effets de combat qui n'existent pas encore : reportés.
- **Coût** : 1 Sève de Néon + 30 or (`forge.json > enchant > cost`). Stats posées sous `enchant:<objet>` (ADR-0008).
- **Pas encore** : invité réseau (section cachée, refus `forge.refusal.enchant_host_only`), garde-fou F4, son et flash.

### Révision du 2026-12-14 — « Renforcer un pouvoir » (option A validée par Juan David)
- **Pourquoi** : l'onglet était jugé incompréhensible. La forge disait « objets », le level-up « pouvoirs » ; le bonus
  n'avait aucun lien avec l'objet, qui ne servait que de multiplicateur (×1 à ×5) ; donc on enchantait toujours le plus
  rare ; noms jargon (« Fil d'astre ») sans chiffre ; deux monnaies.
- **Règle** : chaque famille de pouvoir (`loot_items.json > family`) a 3 bonus fixes (`forge.json > enchant > families`) :
  puissance = dégâts, chance de critique, dégâts critiques ; cadence = vitesse d'attaque, déplacement, recharge du dash ;
  vitalité = PV, armure, déplacement ; armure = armure, PV, recharge du dash ; canalisation = dégâts de compétence,
  recharge de la compétence, chance de critique ; recharge = recharge de la compétence, recharge du dash, vitesse
  d'attaque. Pouvoirs de kit ou sans famille : 3 bonus tirés dans `fallback` (flux `craft:<slot>`, gardés).
- **Force** : identique à toute rareté (`rarity_power` retiré ; F3 caduque). Valeurs de départ ≈ 2,5 × l'ancienne base :
  +12 % dégâts, +17 % vitesse d'attaque, +12 % déplacement, +10 % chance de critique, +25 % dégâts critiques, +18 armure,
  +25 PV, −15 % recharges, +20 % dégâts de compétence. À équilibrer en jeu.
- **Coût** : 1 Sève de Néon, sans or. **Noms** : l'effet en clair (« Plus de dégâts »).
- **Reste** : l'écran (onglet « Renforcer un pouvoir », maquette `/mnt/project-files/enchantement/maquette-renforcer-pouvoir-v2.png`)
  est confié au fil HUD et menus ; la relance (R6) n'est toujours pas branchée.

### States and Transitions
`Fermé` → `Sélection` (objets/matériaux) → `Aperçu` → `Confirmé` (résultat appliqué) / `Annulé`. L'atelier est indisponible pendant un boss et pendant une vague, sauf le panneau Tab en lecture seule.

### Interactions with Other Systems
Objets (8) : catalogue, raretés. Monnaies (20) : coûts. Stats (4) : modificateurs. Hasard (2) : flux `craft`. Gestion de partie (9) : fenêtres d'atelier. HUD/Tab : fiche d'objet. Écran d'amélioration (26) : cohérence visuelle des cartes.

## Formulas
**F1 — Forge** : `valeur_cran = valeur_base × (1 + 0,2 × cran)`, plafond +5 ; `coût_Or = 40 × 1,6^cran`, `coût_Ferrite = cran + 1`.
**F2 — Fusion** : rareté résultat `= r + 1` ; stats = 1 ligne de chaque ancêtre × 1,1 ; `p_bonus` (ligne en plus) = 0,15.
**F3 — Enchantement** : 3 propositions pondérées ; puissance de l'effet `× rareté_objet`.
**F4 — Garde-fou de puissance** : le résultat d'un craft ne dépasse jamais la valeur de l'objet **légendaire équivalent × 1,25** ; un unique n'est jamais strictement meilleur qu'un légendaire.

## Edge Cases
- Pas assez de matériaux : action grisée avec le manque exact.
- Objet maudit (événement 15) : forgeable, mais l'inconvénient s'applique aussi.
- Fusion de deux exemplaires du même objet : autorisée ; l'objet résultat est différent (rareté +1).
- Suspension : l'atelier ne peut pas être ouvert au moment de la suspension.
- Objet à effet spécial unique (ex. Cape du Dernier Souffle) : ne peut être ni fusionné ni dupliqué.

## Dependencies
**Amont** : Objets & raretés (8), Monnaies (20), Stats (4), Hasard (2). **Aval** : HUD, PNJ (29, Vulcain 2.0 explique les crafts), Profil (statistiques).

## Tuning Knobs
Coûts, % par cran, plafond de cran, nombre de propositions d'enchantement, `p_bonus`, `cap_vs_legendaire` — `crafting.json`.

## Visual/Audio Requirements
Établi dans l'arène (étincelles, marteau) ; son de forge distinct par action ; flash de rareté à la fusion.

## Game Feel
Chaque craft est un petit événement : montée de tension (0,5 s) puis révélation ; jamais plus de 3 clics par action.

## UI Requirements
Panneau à trois colonnes (objets, matériaux, aperçu) ; gamepad navigable ; coûts toujours visibles.

## Cross-References
`design/gdd/objets-et-raretes.md`, `design/gdd/monnaies-et-materiaux.md`, `design/gdd/stats-et-modificateurs.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Forge +1 : valeurs × `(1 + 0,2 cran)` ; coût conforme à F1. | Logique |
| CA-02 | Fusion de deux objets de même rareté → rareté +1, ancêtres consommés. | Logique |
| CA-03 | Un Unique ne se fusionne pas. | Logique |
| CA-04 | Même graine et mêmes actions ⇒ même résultat de fusion. | Logique |
| CA-05 | Aucun résultat ne dépasse le garde-fou F4. | Logique (batch) |

## Historique des réglages de `assets/data/forge.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`forge.json` `_doc`** : Forge de l'arme (Vulcain 2.0), par héros. Chaque achat monte une voie d'un rang ; le rang de l'arme est la somme des voies. Coût du prochain rang r (0 = premier) : or = ceil(gold_base × gold_growth^r), ferrite = r + 1. Les stats d'une voie utilisent les clés d'objet (item_stat_map de stats.json) et se cumulent par rang. Mutations : or + os de rouille, débloquées aux rangs d'arme `ranks`.
- **`forge.json` `enchant/_doc`** : Enchantement d'objets (GDD Artisanat d'objets n° 19, règle 3 et F3). Un objet détenu reçoit UN effet secondaire choisi parmi `choices` propositions tirées (flux craft:<slot>, pondérées par `weight` (entier), gardées pour cet objet : rouvrir l'écran ne relance pas). Puissance = stats × rarity_power[rareté de l'objet] (commun ×1 ≈ la moitié d'un objet commun de la même stat). Coût : `cost` (Sève de Néon + or). Stats en clés d'objet (item_stat_map de stats.json), posées sous la source enchant:<objet>.

## Open Questions
1. La forge a-t-elle un coût qui devient prohibitif tard (douceur de la courbe) ?
2. Fusion : le joueur choisit-il une ligne conservée, ou tout est tiré ?
3. L'atelier est-il fixe dans l'arène ou apparaît-il comme un événement ?
4. Quand ajouter la Mutation (Alpha) : dépend de la lisibilité des objets à effet.
