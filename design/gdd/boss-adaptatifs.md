---
status: draft
date: 2026-11-08
source: design/gdd/boss-scriptes.md, docs vision-du-jeu (« boss qui apprennent »)
verified-by: —
---

# Boss adaptatifs (13)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôles : ai-programmer, game-designer)
> **Palier**: Vertical Slice
> **Implements Pillar**: Pilier 4 — Le skill décide ; Pilier 5 — Rejouabilité (les boss changent d'une partie à l'autre)

## Summary
Pendant la partie, chaque boss **mémorise les habitudes du joueur** (direction d'esquive favorite, attaque qui le touche le plus, dépendance à un objet clé) et **incline ses choix d'attaque** pour les contrer. L'adaptation reste une *inclination de tirage*, jamais une triche : aucune attaque nouvelle hors catalogue, aucune information cachée, tout est télégraphié comme pour un boss scripté.

## Overview
Les boss scriptés (12) tirent leurs attaques selon des poids fixes. Un **observateur** (`BossObserver`, côté serveur) compte des comportements du héros pendant les vagues précédentes et le combat de boss ; au moment du choix d'attaque (F3 du GDD 12), les poids de certaines attaques sont multipliés par un **facteur de contre** borné. Le boss « apprend » donc d'une partie à l'autre *dans la même partie* (le boss de 20:00 a vu les 20 premières minutes), pas entre deux parties (pilier 6 : rien ne persiste).

## Player Fantasy
**« Ce boss m'a étudié. »** Le joueur sent le boss s'adapter, comprend pourquoi (un message de boss le dit une fois : « Tu esquives toujours à gauche. ») et change son jeu. Jamais « il triche ».

## Detailed Design

### Core Rules
1. **Observations (compteurs)**, mises à jour par événements du Combat (`hero_dodged`, `hero_hit_by`, `hero_attack_used`) : direction d'esquive (gauche / droite / arrière / avant, dash et saut), part de dégâts par source (mêlée, lame, ultime, objets), distance de combat moyenne (mêlée < 4 m, moyenne, distance), utilisation d'un objet marquant (spécial `special`).
2. **Fenêtre glissante** : les compteurs décroissent (× 0,5 toutes les 3 minutes de partie) pour suivre l'évolution du build.
3. **Profil** (calculé à l'apparition du boss et à chaque changement de phase) : au plus **deux « habitudes »** dépassant leur seuil (F1). Une habitude → un **contre** déclaré dans les données du boss (ex. Contremaître : esquive toujours à gauche → *Charge* avec départ décalé à gauche).
4. **Application** : à chaque tirage d'attaque (GDD 12 F3), poids de l'attaque-contre × `(1 + force)` ; la règle « jamais 3 répétitions » et le poids × 0,5 après usage restent prioritaires.
5. **Catalogue de variations** : un boss adaptatif tire à l'apparition **une variante** (graine, flux `boss`) parmi 2 ou 3 du catalogue : ensemble d'attaques, ordre des phases, **faiblesse** (type de dégât ×1,15 reçu). Même graine = même variante.
6. **Annonce** : la première fois qu'un contre s'applique, un sous-titre de boss le dit (« Tu esquives toujours à gauche. ») ; jamais plus d'une fois par habitude.
7. **Plafonds** : l'adaptation ne change ni PV, ni dégâts, ni temps de télégraphe (minimum 0,5 s, GDD 12) ; elle ne change que les poids de tirage.
8. **Coop** : compteurs **par héros** ; le contre vise l'habitude du héros le plus proche du boss au moment du tirage.

### States and Transitions
`Observation` (vagues) → `Profil figé` (apparition) → `Combat` (recalcul du profil à chaque phase) → `Mort`. Aucun état persistant hors partie.

### Interactions with Other Systems
Boss scriptés (12) : fournit attaques, poids, télégraphes. Combat (5) : événements. Contrôleur (3) : directions d'esquive. Hasard (2) : flux `boss` pour la variante. Gestion de partie (9) : sauvegarde de suspension (compteurs inclus dans `snapshot`). HUD (25) : sous-titre d'annonce.

## Formulas
**F1 — Seuil d'habitude** : une habitude est active si `part_observée ≥ seuil` et `nombre_d_observations ≥ N_min`. Exemple : esquive à gauche ≥ 55 % sur ≥ 12 esquives.
**F2 — Force du contre** : `force = clamp((part − seuil) / (1 − seuil), 0, 1) × force_max`, avec `force_max = 1,0` (poids ×2 au plus). Au plus **2 contres** simultanés ; le second à 60 % de sa force.
**F3 — Poids final** : `poids = poids_base × facteur_usage × (1 + force)` ; ensuite tirage pondéré (GDD 12 F3).
**F4 — Décroissance** : `compteur ← compteur × 0,5` toutes les 180 s de partie.

## Edge Cases
- Pas assez d'observations (< `N_min`) : boss scripté pur.
- Habitude égale sur deux options (50/50) : aucune habitude (pas de seuil franchi).
- Joueur qui change de jeu après l'annonce : la décroissance et le recalcul de phase libèrent le boss.
- Reprise après suspension : les compteurs sont restaurés ; le profil est recalculé, jamais re-annoncé.
- Héros mort pendant le combat : ses compteurs sont conservés ; le contre cible le héros vivant.

## Dependencies
**Amont** : Boss scriptés (12), Combat (5), Contrôleur (3), Héros & compétences (7), Hasard (2). **Aval** : Sons & musique (thème par boss), HUD.

## Tuning Knobs
Seuils d'habitude, `N_min`, `force_max`, période de décroissance, nombre de variantes par boss, bonus de faiblesse ×1,15 — tous dans `assets/data/bosses.json` (bloc `adaptive`).

## Visual/Audio Requirements
Un sous-titre d'annonce par contre ; un son distinct (« il a compris ») ; aucun indicateur permanent du profil.

## Game Feel
Le joueur doit pouvoir *déjouer* l'adaptation en variant son jeu : l'adaptation récompense la variété, ne punit pas la maîtrise d'un style.

## UI Requirements
Sous-titre du HUD ; en fin de partie, l'écran de résultats peut lister « Habitudes repérées par le boss » (statistiques, VS).

## Cross-References
`design/gdd/boss-scriptes.md` (F3 sélection), `design/gdd/hasard-a-graine.md`, `design/gdd/combat-et-degats.md` (événements).

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | **Étant donné** 15 esquives dont 11 à gauche, **quand** le boss tire une attaque, **alors** le poids de l'attaque-contre est multiplié par `1 + force` (≤ 2). | Logique — `boss_adaptive_test.gd` |
| CA-02 | **Étant donné** 6 esquives, **alors** aucune habitude n'est active (`N_min`). | Logique |
| CA-03 | **Étant donné** la même graine et les mêmes actions, **alors** variante et tirages identiques. | Logique |
| CA-04 | Le temps de télégraphe minimal (0,5 s) et les PV du boss ne changent jamais. | Logique |
| CA-05 | Un contre n'est annoncé qu'une fois par habitude. | Intégration |

## Implémentation, premier morceau (2026-12-03, Claude — à valider par Juan David)
Fait : observation des **esquives** (R1, direction seulement), décroissance F4, habitudes F1/F2, poids F3, annonce R6,
compteurs par joueur et sauvegarde de suspension. Logique pure `src/gameplay/bosses/boss_adaptive.gd`, observateur serveur
`boss_observer.gd` (créé par le directeur de vagues), branchement au tirage dans `boss_base.gd > _choose_attack`, sous-titre
dans `hud_extra.gd`. Réglages : `bosses.json > adaptive` ; contres par boss : `bosses.json > <boss> > adaptive > counters`.
Décisions prises (écarts au GDD signalés) :
- **Direction d'esquive** = direction tenue au moment du dash, vue depuis la caméra du joueur (« gauche » = ce que le
  joueur appuie). Un dash sans direction tenue n'est pas compté.
- **Contres du Contremaître** : le GDD citait une « Charge décalée », que ce boss n'a pas. Choix : gauche / droite → Chaîne
  tournoyante, arrière → Crochet, avant → Pilon. Seul le Contremaître a des contres pour l'instant ; les autres boss
  restent scriptés purs.
- **R8 coop** : le contre vise l'habitude du héros que le boss **cible** (ciblage par menace, `bosses.json > targeting`),
  pas forcément du plus proche.
- Pas encore fait : part de dégâts par source, distance de combat, objet marquant, variantes de boss (R5, faiblesse
  ×1,15), son « il a compris », liste des habitudes en fin de partie.

## Open Questions
1. Le boss final apprend-il aussi pendant son propre combat, ou seulement avant ? (Proposition : oui, recalcul à chaque phase.)
2. Combien de variantes par boss pour la VS (2 ou 3) ? Impact : volume de contenu.
3. Faut-il un mode « boss scripté pur » dans les options d'accessibilité ?
4. Les contres doivent-ils être listés dans l'écran de fin (apprentissage du joueur) ?
