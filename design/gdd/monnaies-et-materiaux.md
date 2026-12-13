---
status: draft
date: 2026-11-08
source: docs gdd-best-slayer-v0 §7
verified-by: —
---

# Monnaies & matériaux (20)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : economy-designer)
> **Palier**: Vertical Slice
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur ; Pilier 6 — Chaque partie repart de zéro

## Summary
Six ressources **de partie** : l'**Or** (monnaie de base) et cinq **matériaux** (Ferrite d'Écho, Cendre d'Étoile Morte, Sève de Néon, Os de Rouille, Poussière de Faille). Elles se gagnent en jouant, se dépensent dans la partie (forge, relances de boutique, événements), et **disparaissent à la fin de la partie**.

## Overview
Le `Wallet` du héros est un dictionnaire `{ressource: quantité}` géré côté serveur, sauvegardé avec la partie suspendue. Les sources sont des **drops** (ennemis, coffres, événements) tirés à la graine (flux `loot`) ; les puits sont l'Artisanat (19), les événements (15), les relances de boutique. Aucune conversion entre ressources, aucune ressource persistante.

## Player Fantasy
**« Mon butin a de la valeur. »** Chaque ressource a un usage reconnaissable ; on choisit quoi dépenser, jamais « tout est trop cher ».

## Detailed Design

### Core Rules
1. **Ressources** : Or (boutiques, coffres, relances de boutique) ; Ferrite d'Écho (forge : stats) ; Cendre d'Étoile Morte (fusion) ; Sève de Néon (enchantements) ; Os de Rouille (mutations) ; Poussière de Faille (événements et pactes, rare).
2. **Sources** : ennemis normaux (Or, petite probabilité de Ferrite), Élites (Or + matériau garanti selon l'affixe), coffres de l'arène (lots), boss (matériau rare), événements (Poussière de Faille).
3. **Ramassage** : butin au sol attiré comme l'XP, rayon `pickup_radius` ; en coop, butin **individuel** (pas de vol) ; l'Or tombe en lot par joueur.
4. **Plafonds** : portefeuille plafonné par ressource (Or 9 999, matériaux 99) pour éviter l'accumulation sans dépense ; au-delà, la ressource est convertie en XP (petit bonus) pour ne jamais « perdre » de la valeur visible.
5. **Pas de monnaie premium dans la partie** ; aucune ressource ne s'achète avec de l'argent réel.
6. **Fin de partie** : toutes les ressources disparaissent ; seule la statistique « Or gagné » reste au profil.
7. **Autorité** : toute transaction (gain, dépense) passe par le `MatchServer` ; le client demande, le serveur valide (pas de duplication).
8. **Transparence** : coût et solde toujours affichés ; une dépense refusée dit pourquoi.

### Forge de l'arme chez Vulcain 2.0 (refonte du 2026-11-12)

Décision du créateur : la forge ne vend plus de « % de dégâts » génériques ; chaque héros améliore **son arme**, et
chaque offre dit en clair ce qu'elle change. Données : `assets/data/forge.json`.

- **Voies** : trois par héros, chacune liée à une pièce de son kit. Un achat monte une voie d'un rang ; le **rang de
  l'arme** est la somme des voies (7 au plus). Chaque voie a son propre maximum (3, sauf les croissants de Sévère : 7,
  et ses tessons : 4).

| Héros (arme) | Voies (effet par rang) |
|---|---|
| Fantassin (Épée d'énergie) | Rallonge d'énergie (+10 % de portée du combo, lame d'énergie visible) · Lame boomerang affûtée (+25 % de dégâts de compétence) · Coup de rappel (+30 % au bonus du coup armé) |
| Brèche (Remparts impériaux) | Blindage des remparts (+10 d'armure, donc plus de dégâts par Acier résonant) · Arches télescopiques (+12 % de portée des remparts) · Garde résonante (+25 % d'impact stocké) |
| Sévère (Croissants d'obsidienne) | Croissant supplémentaire (+1 croissant, sans limite) · Gerbe de tessons (+1 tesson au finisher) · Cœur de braise (+25 % à la détonation du sceau) |
| Demain-9 (Talons temporels) | Nouvel appui (+15 % de recharge du dash rendue) · Écho prolongé (+20 % aux échos de l'ultime) · Mesure d'avance (−0,1 s de recharge de l'Aller-retour par coup qui touche) |

- **Coût** du rang suivant r (0 pour le premier achat) : or = ⌈40 × 1,4^r⌉, ferrite = r + 1. Les 7 rangs coûtent
  957 or et 28 ferrite (l'ancienne forge : 884 or et 23 ferrite pour 5 rangs + 2 augmentations).
- **Mutations** inchangées : Tranchant (+20 % de vitesse d'attaque de base), Résonance (recharge de compétence ×0,8),
  75 or + 1 os chacune, débloquées aux rangs d'arme 2 et 4.
- **Écran** : chaque voie et chaque mutation affiche « avant → après » dans les unités du jeu (mètres, PV, secondes,
  points d'armure), calculé sur une copie des stats du héros.
- Les voies se cumulent avec les cartes d'augment de la même stat (bornes de `stats.json`).

### States and Transitions
`Gagnée` → `Détenue` → `Dépensée` ou `Expirée` (fin de partie).

### Interactions with Other Systems
Artisanat (19) : puits principal. Événements (15) : paiements et gains. Objets (8) : prix des boutiques. Gestion de partie (9) : fin de partie, sauvegarde. Hasard (2) : tables de drop (flux `loot`). HUD : compteurs.

## Formulas
**F1 — Or par ennemi** : `or = ceil(base × (1 + 0,04 × vague))`, base 1 (normal) / 12 (Élite). **F2 — Drop de matériau** : probabilité `p = p_base(type) × (1 + Chance × 0,01)`, la Chance du héros augmente légèrement. **F3 — Débit visé** : ~600 Or et ~12 matériaux dépensables sur une partie complète.

## Edge Cases
- Ramassage au plafond : conversion en XP ; message discret.
- Mort pendant le ramassage : butin conservé pour la réapparition.
- Suspension : portefeuille sauvegardé avec la partie.
- Coop : un joueur déconnecté garde son portefeuille 60 s.

## Dependencies
**Amont** : Objets (8), Hasard (2), Gestion de partie (9). **Aval** : Artisanat (19), Événements (15), HUD.

## Tuning Knobs
Tables de drop, plafonds, coûts, conversion en XP — `currencies.json`.

## Visual/Audio Requirements
Icône et couleur par ressource ; son de ramassage différencié (plus grave pour le matériau rare).

## Game Feel
Les ressources s'accumulent visiblement ; un gain rare déclenche un petit effet (hit-stop minime, aucune coupure du rythme).

## UI Requirements
Barre de ressources compacte en coin du HUD (Tab : détail). Info-bulle de chaque ressource : usage.

## Cross-References
`design/gdd/objets-et-raretes.md`, `design/gdd/xp-et-niveaux.md` (aimant), `design/gdd/hasard-a-graine.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Les ressources sont remises à zéro à la fin de partie. | Intégration |
| CA-02 | Une dépense supérieure au solde est refusée avec un motif. | Logique |
| CA-03 | Même graine ⇒ mêmes drops. | Logique |
| CA-04 | Plafond : surplus converti en XP. | Logique |
| CA-05 | Aucune transaction n'est acceptée côté client sans validation du serveur. | Intégration |

## Historique des réglages de `assets/data/currencies.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`currencies.json` `_doc_coop`** : Coop (GDD Multijoueur PVE P7, F9 ; recommandation 10) : si coop_divide_by_scale, les gains d'un ennemi des sources coop_divided_sources (dont le nombre suit M(N)) sont divisés par M(N) pour chaque joueur : or et quantités garanties avec un arrondi aléatoire tiré dans drops:<emplacement>, probabilités des matériaux divisées. En moyenne, chaque joueur reçoit l'or et les matériaux du solo. Boss, primes et coffres ne sont pas divisés.

## Open Questions
1. Les noms (Ferrite d'Écho, etc.) restent-ils les noms finaux du jeu ?
2. Butin individuel ou partagé en coop pour les matériaux rares ?
3. Vente d'objets contre Or : utile ou parasite pour le build ?
4. Cadence des coffres : pilotée par l'arène (16) ou par le temps ?
