---
status: draft
date: 2026-11-08
source: docs vision-du-jeu (« déblocage de personnages sans mur de progression », « aucune puissance persistante »)
verified-by: —
---

# Méta-progression (18)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : systems-designer)
> **Palier**: Vertical Slice
> **Implements Pillar**: Pilier 6 — Chaque partie repart de zéro (aucune puissance persistante)

## Summary
La progression **entre les parties** ne donne **jamais de puissance** : elle débloque de la **variété** (héros, cosmétiques, titres, mutateurs et modes), du **statut** (rang, statistiques) et des **options de confort**. Le StatBlock refuse déjà tout modificateur de source `meta:` (ADR-0008).

## Overview
Un **rang de compte** (échelle de maîtrise) et des **objectifs de maîtrise** (« gagner avec le Fantassin en moins de 25 min ») alimentent un journal de déblocages. Les déblocages sont stockés dans le profil (ADR-0009), vérifiés par la somme de contrôle. Aucune ressource de jeu (monnaies et matériaux de partie) ne survit à la partie.

## Player Fantasy
**« Je progresse comme joueur, pas comme personnage. »** Le plaisir de montrer sa maîtrise (titre, cosmétique, rang), de découvrir de nouveaux héros, sans mur ni obligation de grind.

## Detailed Design

### Core Rules
1. **Aucune puissance** : pas de stat, pas d'objet de départ, pas de réduction de coût, pas de relance en plus. Un lint (`meta:` interdit dans le StatBlock) et un test de contrat vérifient qu'aucun déblocage ne modifie une valeur de jeu.
2. **Catégories de déblocage** : héros (hub), cosmétiques (apparence, effets d'ultime), titres, emotes (Alpha), mutateurs et modes supplémentaires, options de confort (aide visuelle, annonces).
3. **Rang de maîtrise** : points de maîtrise (PM) gagnés par partie selon des **objectifs de skill**, pas par la durée (victoire, temps de boss, séries, esquive parfaite, partie sans dégâts d'un boss). Plafond de PM par partie pour éviter le grind.
4. **Déblocage de héros sans mur** : tout héros peut être débloqué par un **défi unique** (ex. Colosse : terminer une partie complète) *ou* par le rang ; jamais payé en monnaie.
5. **Objectifs de maîtrise** : liste en données (`meta.json`), 3 actifs en rotation lente, visibles au hub (Tableau des records).
6. **Aucune perte** : un déblocage ne s'efface jamais ; les stats ne se « reset » pas.
7. **Cosmétiques** : purement visuels, jamais de pay-to-win (décision Steam à prendre plus tard, hors périmètre).
8. **Intégrité** : profil sous somme de contrôle (ADR-0009) ; un profil altéré est ignoré avec avertissement ; le jeu reste jouable.

### States and Transitions
Objectif : `Actif` → `Accompli` (fin de partie) → `Récompensé` (déblocage visible au hub). Rang : monotone croissant.

### Interactions with Other Systems
Profil & sauvegarde (21) : stockage. Hub (27) : Tableau des records, Garde-robe. PNJ (29) : commentaires. Héros (7) : disponibilité. Gestion de partie (9) : événements de fin de partie. Mutateurs (14) : modes débloqués.

## Formulas
**F1 — PM d'une partie** : `PM = min(PM_max, Σ objectifs_atteints × valeur_i + bonus_victoire)` avec `PM_max = 120`.
**F2 — Palier de rang** : `PM_cumulés(r) = 100 × r^1,5`, rang max 50.
**F3 — Rythme visé** : un premier héros débloqué en 3 à 5 parties ; tout le contenu VS en ~40 heures.

## Edge Cases
- Partie abandonnée : 0 PM (une défaite ne rapporte que les objectifs « cumulés »).
- Partie suspendue puis reprise : les PM sont calculés à la fin réelle.
- Profil illisible : repli sur un profil neuf après sauvegarde de secours.
- Objectif déjà accompli : remplacé au prochain tirage de la rotation.

## Dependencies
**Amont** : Profil & sauvegarde (21). **Aval** : Hub (27), PNJ (29), Héros (7), Mutateurs (14).

## Tuning Knobs
`PM_max`, valeurs d'objectifs, courbe de rang, liste de déblocages — `meta.json`.

## Visual/Audio Requirements
Fanfare brève, bandeau « Débloqué : … » à la fin de partie ; rangs avec iconographie.

## Game Feel
La récompense arrive **à la fin de partie, pas pendant** (ne perturbe pas le flow) ; jamais de bannière en plein combat.

## UI Requirements
Écran de fin : PM gagnés, objectifs accomplis ; hub : rang, déblocages récents, liste des objectifs.

## Cross-References
`design/gdd/profil-et-sauvegarde.md`, `docs/architecture/adr-0008-stats-et-modificateurs.md` (source `meta:` interdite), `docs/architecture/adr-0009-sauvegarde-profil-suspension.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Aucun déblocage n'ajoute de modificateur de stat (test de contrat sur `meta.json`). | Logique |
| CA-02 | PM d'une partie plafonnés à `PM_max`. | Logique |
| CA-03 | Un déblocage persiste après redémarrage (somme de contrôle valide). | Intégration |
| CA-04 | Profil altéré ⇒ ignoré avec avertissement, jeu jouable. | Intégration |
| CA-05 | Un héros se débloque par défi unique. | Logique |

## Historique des réglages de `assets/data/meta.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`meta.json` `_doc`** : Méta-progression (GDD design/gdd/meta-progression.md). AUCUNE PUISSANCE : rien ici ne modifie une valeur de jeu (CA-01, test de contrat tests/unit/meta/meta_contract_test.gd). F1 : PM d'une partie = min(pm_max, somme des objectifs ACTIFS atteints + victory_bonus si victoire) ; abandon = 0 PM. F2 : PM cumulés pour le rang r = rank.base × r^rank.exponent, rang maximal rank.max.
- **`meta.json` `_doc_run_limits`** : Audit point 71 : bornes des mesures d'une partie en réseau reçues de l'hôte (un hôte modifié peut envoyer n'importe quoi). Une mesure négative, non numérique ou non entière (sauf duration et best_boss_time) est écartée ; au-delà de la borne, ramenée à la borne. wave, level et bosses_killed sont bornés en plus par les règles (arena_waves.json > modes > final_wave et boss ; progression.json > max_level) ; les autres n'ont pas de règle de jeu et prennent ces plafonds généreux par partie (2400 s = hard_cap de la partie complète, 60 ennemis vivants au plus).
- **`meta.json` `_doc_rotation`** : active_objectives objectifs actifs. Un objectif accompli est remplacé dès la fin de la partie par le suivant de la liste (ordre du fichier, point de départ dérivé de l'identifiant de profil : aucun tirage au hasard). Toutes les rotation_every_matches parties terminées sans objectif accompli, les objectifs actifs sont remplacés. Quand tous sont accomplis, le cycle recommence.
- **`meta.json` `_doc_objectives`** : metric : completed (1 si la partie n'est pas abandonnée), won (1/0), wave, level, kills, max_streak, bosses_killed, best_boss_time (secondes, absent sans boss vaincu), respawns_used, duration, damage_dealt. op : >=, <=, ==. hero (facultatif) : héros exigé. result (facultatif) : résultat exigé (won). pm : points de maîtrise.
- **`meta.json` `_doc_unlocks`** : kind : hero (id = identifiant du héros) ou title. default : acquis d'office. challenges : défi unique, une seule des conditions suffit (même format qu'un objectif). rank : rang de maîtrise qui débloque aussi. Un déblocage ne s'efface jamais. Mutateurs et modes : à ajouter ici plus tard (kind supplémentaire).

## Open Questions
1. Rang public (classement) ou privé au départ ? (lien avec Sessions & classement, Alpha.)
2. Le défi de déblocage d'un héros est-il rejouable ou unique ?
3. Cosmétiques gagnés par le jeu uniquement, ou boutique future (décision économique) ?
4. Prestige / réinitialisation de rang : à exclure ?
