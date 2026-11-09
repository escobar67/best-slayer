---
status: reverse-documented
source: src/ui/levelup_ui.gd
date: 2026-11-08
verified-by: Juan David
---

# Écran d'amélioration

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `levelup_ui.gd` (pause, 3 cartes, relances, touches 1/2/3/R, offres empilées), le 2026-11-08, complété en mode lean
> (décisions par défaut en Questions ouvertes) et aligné sur Objets & raretés (R4 – R6). Quand ce document et le code ne
> sont pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur ; Pilier 3 — Les objets changent la façon de jouer

## Summary

L'écran d'amélioration présente l'offre de **3 objets** tirée à chaque montée de niveau : cartes lisibles par rareté,
**ce que l'objet change** pour ce build (avant → après), relance (R, 3 par partie), choix au clavier (1/2/3) ou à la
souris. En **solo**, il met le jeu en pause et s'ouvre tout de suite ; en **multijoueur**, l'offre attend et s'ouvre quand
le joueur le décide (touche dédiée) ou à sa mort, **sans pause**.

## Overview

C'est la vitrine du système Objets & raretés : il affiche l'offre, envoie le choix ou la relance au serveur, gère la file
des offres en attente et présente les Uniques (objets générés) de façon spéciale. Le moment doit être rapide (2 – 5 s en
moyenne) mais permettre de comprendre un objet nouveau.

## Player Fantasy

« Chaque niveau est un petit cadeau à déballer. » Trois cartes glissent, la légendaire brille d'or, on voit tout de suite
« Lame boomerang : 1 → 3 lames ». On sourit, on choisit, on repart.

## Detailed Design

### Core Rules

1. **Ouverture** : solo → immédiate à la montée de niveau, jeu en pause (existe). Multijoueur → l'offre est mise **en
   attente** (Objets R6) ; le joueur l'ouvre avec l'action `open_offer` (Tab par défaut, remappable) ou elle s'ouvre
   automatiquement à sa mort. Pas de pause en multijoueur : le héros reste contrôlable à 0 % pendant que l'écran est ouvert
   (il peut fermer avec Échap et garder l'offre en attente).
2. **Trois cartes** côte à côte (nombre venant des données). Chaque carte : nom, rareté (couleur + libellé + forme du cadre),
   icône, description courte, **effet concret sur le build** (« Dégâts : 34 → 39 », « Lame : 1 → 2 lames »), nombre
   d'exemplaires déjà possédés (« ×2 → ×3 »), étiquettes (Feu, Compétence, Défense…).
3. **Uniques** : carte spéciale (cadre animé, nom généré), avec la liste complète de ses effets générés.
4. **Choix** : 1 / 2 / 3 ou clic ; **confirmation implicite** (pas de double clic) mais un **verrou anti-clic** :
   les cartes sont grisées au moins 0,5 s après l'ouverture, puis tant que le joueur continue d'appuyer (il faut 0,35 s
   sans aucun clic/touche/bouton), 1,5 s au plus. Tout appui pendant le verrou est absorbé et le prolonge ; un clic
   commencé pendant le verrou ne valide jamais une carte (déclenchement à l'appui). *(Révisé le 2026-11-09 à la demande
   de Juan David : en plein combat, il mitraille le clic d'attaque et choisissait des cartes par accident.)*
5. **Relance** : R ou bouton ; « Relancer [R] — 2 restantes » ; désactivée à 0. Remplace les 3 cartes (flux `loot_reroll`).
6. **Pas de refus** : une offre ouverte se termine toujours par un choix (Objets R4). Fermer (multijoueur) la remet en attente.
7. **File d'offres** : plusieurs montées de niveau → les offres s'enchaînent dans l'ordre ; le titre indique « Niveau 7 (1/2) ».
8. **Comparaison** : survoler une carte affiche, à côté, les stats du héros qui changent (avant → après).
9. **Accessibilité** : textes ≥ 18 px à 1080p, rareté jamais par la couleur seule, navigation complète au clavier et à la
   manette (gauche/droite, valider).
10. **Autorité serveur** : le choix et la relance sont des demandes ; l'écran attend la confirmation (≤ 100 ms visée) et
    bloque un second envoi.

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Objets & raretés (8) | Offre, relances, choix, Uniques, description des effets | ↔ |
| XP & niveaux (7) | Montée de niveau → nouvelle offre | XP → Écran |
| Stats (4), Héros (9) | Valeurs avant → après | → Écran |
| Gestion de partie (6) | Pause en solo ; ouverture automatique à la mort ; délai de réapparition gelé pendant l'offre (Gestion R8) | ↔ |
| HUD (25) | Compteur d'offres en attente, relances | ↔ |
| Contrôleur (3), Profil (21) | Actions `open_offer`, 1/2/3, R remappables | → Écran |
| Feedback (24), Sons (28) | Apparition des cartes, éclat de rareté, son de choix | → Présentation |

## Formulas

**F1 — Aperçu avant → après** : `après = stat_final(modificateurs actuels + modificateurs de l'objet)` (Stats F1) ; affiché
arrondi à l'entier (ou à 0,1 pour les recharges en secondes) ; seules les stats qui changent sont listées.

## Edge Cases

- **Choix envoyé deux fois** (double appui) : un seul choix est appliqué.
- **Offre ouverte pendant que le héros meurt** (multi) : l'écran reste ouvert ; le délai de réapparition est gelé tant qu'il
  est ouvert (Gestion de partie R8).
- **Moins de 3 objets disponibles** : afficher seulement les cartes tirées (Objets F2).
- **Fin de partie pendant une offre** : l'écran se ferme sans appliquer de choix.
- **Écarts avec le code actuel** : pas de délai anti-erreur, pas d'aperçu avant → après ni d'étiquettes, pas de mode
  multijoueur (offres en attente, `open_offer`), pas de navigation manette, relances lues dans `progression.json`.

## Dependencies

**Amont (GDD écrits)** : Objets & raretés (8), XP (7), Stats (4), Héros (9), Gestion de partie (6), HUD (25).
**Aval** : Tutoriel & accessibilité (VS).

## Tuning Knobs

| Réglage | Valeur | Plage |
|---|---|---|
| Verrou anti-clic : mini / silence requis / maxi | 0,5 / 0,35 / 1,5 s (`offer_lock_*`) | 0,3–0,8 / 0,2–0,5 / 1,0–2,0 |
| Animation d'apparition | 0,15 s (existe) | 0,1 – 0,3 |
| Nombre de cartes | 3 (données) | 2 – 4 |

## Visual/Audio Requirements

Couleurs de rareté : commun gris, rare bleu, super rare violet, épique rose-magenta, légendaire or, unique arc-en-ciel animé
(chacune avec une forme de cadre distincte). Son d'ouverture, son de rareté croissant (le légendaire « sonne »), son de choix.

## Game Feel

Rapide et gratifiant ; l'œil doit trouver la meilleure carte en < 1 s grâce au cadre et à la ligne « avant → après ».

## UI Requirements

Ce document est l'exigence ; maquette de carte et d'écran à produire (UX).

## Cross-References

`design/gdd/objets-et-raretes.md` (R4 – R6, F2), `design/gdd/stats-et-modificateurs.md` (F1), `design/gdd/gestion-de-partie.md` (R8).

## Acceptance Criteria

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1 | **Étant donné** une partie solo, **quand** le héros monte de niveau, **alors** l'écran s'ouvre et `get_tree().paused` est vrai ; après le choix, le jeu reprend. | Intégration — `test_offer_solo.gd` |
| CA-02 | R1 | **Étant donné** une partie multijoueur, **quand** le héros monte de niveau, **alors** rien ne s'ouvre, le compteur « Offre ×1 » apparaît ; Tab ouvre l'offre sans pause ; Échap la remet en attente. | Intégration — `test_offer_multi.gd` (Alpha) |
| CA-03 | R4 | **Étant donné** l'écran ouvert depuis 0,1 s, **quand** on appuie sur 1, **alors** rien n'est choisi ; à 0,4 s, l'objet 1 est choisi. | Logique — `test_offer_guard.gd` |
| CA-04 | R5 | **Étant donné** 1 relance restante, **quand** on appuie sur R deux fois, **alors** une seule relance a lieu et le bouton est désactivé. | Logique — `test_offer_reroll.gd` |
| CA-05 | R2, F1 | **Étant donné** un objet +5 dégâts et un héros à 34, **quand** la carte s'affiche, **alors** elle indique « Dégâts : 34 → 39 » et le nombre d'exemplaires. | Logique — `test_offer_preview.gd` |
| CA-06 | R7 | **Étant donné** 2 montées de niveau d'un coup en solo, **quand** on choisit la première offre, **alors** la seconde s'ouvre aussitôt avec le titre « (2/2) ». | Intégration — `test_offer_queue.gd` |
| CA-07 | R9 | **Étant donné** une manette, **quand** on navigue gauche/droite puis valide, **alors** la carte sélectionnée est choisie. | Intégration — `test_offer_gamepad.gd` |
| CA-08 | R3, R9 | **Étant donné** une offre avec une Unique, **quand** on prend une capture, **alors** la carte Unique a son cadre propre et liste tous ses effets ; chaque rareté est reconnaissable en niveaux de gris. | Visuel — capture |

## Open Questions

1. Touche `open_offer` : Tab est aussi le tableau de bord du HUD. Proposition : Tab ouvre l'offre s'il y en a une en
   attente, sinon le tableau de bord ; ou utiliser C. À trancher au test.
2. Afficher une recommandation (« synergie avec Rouille mordante ») sur les cartes ? Aide les débutants mais réduit la découverte.
