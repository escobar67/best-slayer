# Stats & modificateurs

> **Status**: Approved
> **Author**: Juan David + Claude (agents : systems-designer, qa-lead)
> **Last Updated**: 2026-11-07 (révision : résistances par type)
> **Last Verified**: 2026-11-07
> **Implements Pillar**: Pilier 2 — Le hasard au service du joueur (le build prend forme) ; Pilier 4 — Le skill décide (plafonds)

## Summary

Stats & modificateurs est le propriétaire unique des statistiques de tous les combattants (héros, ennemis, boss,
structures PVP). Objets, niveaux, mutateurs et comeback y ajoutent des modificateurs étiquetés par source, en trois couches
(plat, additif, multiplicatif rare), bornés par des plafonds ; le joueur voit son build grandir de façon lisible, sans
qu'aucune combinaison ne remplace le skill, et tout disparaît en fin de partie.

> **Quick reference** — Layer: `Core` · Priority: `MVP` · Key deps: `Données d'équilibrage`

## Overview

Stats & modificateurs est le **propriétaire unique de toutes les statistiques de combat** de Best Slayer : PV max,
dégâts, vitesse d'attaque, vitesse de déplacement, recharges, critique, armure, portée de ramassage, etc. Chaque
combattant — héros, ennemi, boss, structure PVP — possède un **bloc de stats** ; tout ce qui veut modifier une stat
(objet, niveau, mutateur, comeback, artisanat, malédiction, effet temporaire) y ajoute un **modificateur étiqueté par sa
source**, et le système calcule la valeur finale. Le joueur le ressent comme la croissance de son build au fil de la
partie : les bonus courants s'additionnent de façon lisible, et quelques effets rares les **multiplient**, créant les
synergies que les experts chercheront. Des **plafonds** empêchent qu'une combinaison remplace le skill. Tout disparaît
à la fin de la partie.

*(Framing : couche de données + impact joueur. Pas d'ADR existante.)*

## Player Fantasy

**« Mon build grandit, et je comprends pourquoi. »** Chaque objet pris rend le héros visiblement plus fort dans une
direction choisie ; découvrir qu'un objet rare multiplie tout ce qu'on a accumulé procure le frisson du combo « cassé »
— mais sans jamais rendre l'adversaire impuissant, parce que les plafonds gardent le skill au centre.

*`creative-director` not consulted — Lean mode. Review manually before production.*

## Detailed Design

### Core Rules

1. **Un bloc de stats par combattant.** Héros, ennemis, Élites, boss et structures PVP ont tous un bloc. Ses
   **valeurs de base** viennent des Données d'équilibrage (fichier du héros, de l'ennemi…) ; la croissance par
   vague des ennemis est un modificateur comme un autre.
2. **Catalogue fermé de stats.** Liste initiale : `max_health`, `damage`, `attack_speed`, `move_speed`,
   `dash_cooldown`, `skill_cooldown`, `skill_damage`, `crit_chance`, `crit_damage`, `armor`, `pickup_radius`,
   `knockback_resist`, et les résistances `resist_physique`, `resist_feu`, `resist_foudre`, `resist_faille` (ajoutées par le GDD Combat & dégâts) et `luck` (ajoutée par le GDD Objets & raretés). Chaque stat déclare dans les données : sa valeur par défaut, son **plancher** et son **plafond**.
   Une stat inconnue est une erreur.
3. **Trois couches de modificateurs**, appliquées dans cet ordre :
   - **Plat** (`flat`) : ajout direct en unités (ex. +20 PV max, +2 m de ramassage) ;
   - **Additif** (`add`) : pourcentages qui **s'additionnent entre eux** (+15 % et +15 % = +30 %). C'est la couche
     de la grande majorité des objets, niveaux et bonus ;
   - **Multiplicatif** (`mult`) : facteurs qui **se multiplient** entre eux et avec le reste (×1,5 puis ×1,2 = ×1,8).
     **Réservée aux effets rares** : épiques, légendaires, Uniques, mutateurs, malédictions, comeback.
   Puis **bornage** au plancher et au plafond de la stat (voir Formulas).
4. **Chaque modificateur porte une source et une durée.** Source : `item:<id>`, `level`, `mutator:<id>`,
   `comeback`, `craft:<id>`, `buff:<id>`… Durée : permanente pour la partie, ou temporaire (en secondes de jeu).
   Retirer une source retire tous ses modificateurs ; un modificateur temporaire expire tout seul.
5. **Recalcul à la modification, pas à chaque image.** La valeur finale est mise en cache et recalculée seulement
   quand un modificateur est ajouté, retiré ou expire. Le bloc émet `stat_changed(stat, ancienne, nouvelle)`.
6. **Les PV max sont une stat comme les autres** ; quand ils changent, les PV actuels suivent la règle des PV (Formulas).
7. **Rien ne persiste entre les parties.** En fin de partie, tous les blocs sont détruits. La méta-progression ne
   fournit **jamais** de modificateur (anti-pilier 1).
8. **Le serveur fait autorité.** Le serveur tient les blocs et calcule les valeurs ; les clients reçoivent les valeurs
   finales (et la liste des sources pour l'affichage), jamais l'inverse.
9. **Transparence pour le joueur.** Une fiche de stats (touche Tab) montre la valeur finale de chaque stat et le
   détail par source ; une stat qui atteint son plafond est signalée.

### States and Transitions

Un bloc de stats n'a pas d'états de jeu : il est **créé** à l'apparition du combattant (valeurs de base + modificateurs
de partie applicables, ex. mutateurs, croissance de vague), **modifié** au fil des ajouts/retraits/expirations, et
**détruit** à la mort de l'ennemi ou à la fin de la partie (héros).

### Interactions with Other Systems

| Système | Échange | Sens |
|---------|---------|------|
| Données d'équilibrage (1) | Valeurs de base, planchers, plafonds, catalogue de stats | Données → Stats |
| Contrôleur du héros (3) | Lit `move_speed`, `dash_cooldown` | Stats → Contrôleur |
| Combat & dégâts (5) | Lit `damage`, `attack_speed`, `crit_*`, `armor`, `knockback_resist`, `max_health` | Stats → Combat |
| XP & niveaux (7) | Ajoute des modificateurs `level` (si les niveaux donnent des stats) | XP → Stats |
| Objets & raretés (8) | Ajoute/retire les modificateurs `item:<id>` | Objets → Stats |
| Héros & compétences (9) | Valeurs de base du héros ; lit `skill_*` | ↔ |
| Vagues & apparitions (11) | Croissance des ennemis par vague (modificateur à l'apparition) | Vagues → Stats |
| Mutateurs (14), Comeback (17), Artisanat (19) | Ajoutent des modificateurs (souvent multiplicatifs) | → Stats |
| HUD (25), Écran d'amélioration (26), Menus (27) | Lisent valeurs finales et détail par source | Stats → UI |
| Réseau (22) | Réplique les valeurs finales | Stats → Réseau |

## Formulas

*Proposées par `systems-designer` (mode lean), adoptées le 2026-11-07 ; modèle d'armure choisi par l'auteur.*

**F1 — Valeur finale** (une seule formule pour toutes les stats ; bornage **une seule fois, à la fin**, donc l'ordre
d'ajout n'a aucun effet)

```
v = clamp( (base + Σflat) × max(0, 1 + Σadd) × Πmult , plancher, plafond )
```

| Variable | Sens | Plage |
|---|---|---|
| `base` | Valeur de départ (Données d'équilibrage) | > 0 |
| `Σflat` | Somme des ajouts en unités | libre |
| `Σadd` | Somme des pourcentages (une réduction est un `add` négatif) | libre, ramené à ≥ 0 |
| `Πmult` | Produit des facteurs rares | > 0 |

La valeur est **toujours recalculée depuis la liste des modificateurs** (jamais par `+=`), ce qui évite la dérive
des flottants et permet le retrait.

**F2 — Stats « plus bas = mieux » (recharges)** : réductions additives et linéaires, plancher 30 %

```
cooldown = base × clamp( (1 − Σréductions) × Πmult , 0,3 , 2,0 )
```

« −20 % » signifie vraiment −20 % (lisibilité, pilier 2) ; le plancher empêche l'abus (dash 0,7 s → 0,21 s minimum,
cohérent avec le Contrôleur du héros).

**F3 — Armure : points avec rendements décroissants**

```
réduction = min( A / (A + K) , 0,60 )        K = 100
PV effectifs = PV × (1 + A / K)
```

| Variable | Sens | Plage |
|---|---|---|
| `A` | Points d'armure (stat `armor`) | 0 – 150 |
| `K` | Constante de rendement | 100 |

Chaque point d'armure apporte toujours la même quantité de PV effectifs : pas de seuil brutal (important en PVP).
Plaques de Blindage = **+10 points** (≈ 9 %) ; 150 points = 60 %.

**F4 — Critique** : dégâts attendus `E = D × (1 + p × (c − 1))`, avec `p = crit_chance` ∈ [0 ; 0,75] et
`c = crit_damage` ∈ [1 ; 3,5] (défaut 2,0 — remplace le ×2 écrit en dur dans le code).

**F5 — Changement de PV max** : gain → les PV actuels augmentent du même montant ; perte → PV actuels = `min(PV actuels, nouveau maximum)`,
**jamais sous 1** (un changement de stat ne tue jamais). Pas de règle au ratio (elle offrirait des
PV gratuits en échangeant des objets).

**F6 — Catalogue des stats**

| Stat | Défaut | Plancher | Plafond | Couches | Unité |
|---|---|---|---|---|---|
| `max_health` | 100 | 10 | 500 | flat / add / mult | PV |
| `damage` | 1,0 | 0,1 | 5,0 | add / mult | facteur |
| `attack_speed` | 1,0 | 0,3 | 2,5 | add / mult | facteur (durée ÷ v) |
| `move_speed` | 1,0 (× 7 m/s) | 0,5 | 2,5 | add / mult | facteur |
| `dash_cooldown` | 1,0 | 0,3 | 2,0 | add / mult | facteur de durée |
| `skill_cooldown` | 1,0 | 0,3 | 2,0 | add / mult | facteur de durée |
| `skill_damage` | 1,0 | 0,1 | 5,0 | add / mult | facteur |
| `crit_chance` | 0 | 0 | 0,75 | flat | probabilité |
| `crit_damage` | 2,0 | 1,0 | 3,5 | flat / add | facteur |
| `armor` | 0 | 0 | 150 | flat | points |
| `pickup_radius` | 3 m | 1 | 12 | flat / add | m |
| `luck` | 0 | 0 | 1,0 | flat | facteur (décale les raretés, GDD Objets F1) |
| `knockback_resist` | 0 | 0 | 0,8 | flat | fraction |
| `resist_physique` | 0 | −0,50 | +0,75 (ennemis uniquement) | flat / add | fraction |
| `resist_feu`, `resist_foudre`, `resist_faille` | 0 | −0,50 | +0,75 ennemis / +0,50 héros | flat / add | fraction |

**Exemple** : 2 × Lame Aiguisée (+15 % chacune) + Cœur de Réacteur Maudit (×1,5) + Œil du Chasseur (+10 % critique).
Coup de combo de base 10 → 10 × (1 + 0,30) × 1,5 = **19,5** (le code actuel, tout additif, donne 18) ; avec critique
attendu : **21,45**. PV max : 100 − 30 = 70. Recharge du dash avec 2 × Réflexes Vifs (−20 %) + un Unique à −30 % :
plancher atteint → **0,21 s**.

**F7 — Format des données** : chaque modificateur d'objet s'écrit `{"stat": "damage", "layer": "add", "value": 0.15}`
(plus de suffixe `_mult` dans les clés). Couche `mult` réservée aux épiques, légendaires, Uniques, mutateurs,
malédictions et comeback ; communs, rares et super rares restent en `add` / `flat`.

## Edge Cases

| Cas | Résolution |
|---|---|
| Total négatif | `max(0, 1 + Σadd)` puis plancher : une stat ne passe jamais sous son plancher |
| Source retirée pendant un bonus temporaire | Tous ses modificateurs et minuteries supprimés, puis recalcul |
| Même Unique obtenu deux fois | Chaque exemplaire a sa source `item:<uid>` ; ils s'empilent |
| Ordre des ajouts | Sommes et produits commutatifs, bornage final uniquement : résultat identique quel que soit l'ordre |
| Dérive des flottants (code actuel en `+=`) | Recalcul depuis la liste des modificateurs à chaque changement |
| Bonus temporaire qui expire pendant un hit-stop | Durée comptée en temps de jeu ; recalcul au tick suivant |
| Stat modifiée pendant une attaque | Dégâts et durée **figés au début** de l'attaque ; une recharge en cours garde son ratio restant |
| PV max qui tombent à 0 ou moins | Plancher 10 ; PV actuels ≥ 1 : un changement de stat ne tue jamais |
| Réseau | Seules les valeurs finales sont répliquées, une fois par tick après recalcul |
| Ennemi recevant une stat réservée aux héros | Chaque type de bloc déclare ses stats autorisées ; modificateur ignoré, avertissement en développement |
| Stat atteinte au plafond | Valeur bornée ; la fiche de stats l'indique (le surplus est perdu, le joueur le sait) |

*Cas proposés par `systems-designer` (mode lean).*

## Dependencies

**Amont** : Données d'équilibrage (1) — catalogue, valeurs de base, planchers et plafonds (**GDD écrit**).

**Aval** (provisoires) : Contrôleur (3, **GDD écrit** : bornes compatibles), Combat (5), XP (7), Objets (8), Héros (9),
Vagues (11), Mutateurs (14), Comeback (17), Artisanat (19), HUD (25), Écran d'amélioration (26), Menus (27), Réseau (22).

**Interface proposée (provisoire, à figer par ADR)** : `StatBlock` par combattant avec
`add_modifier(stat, layer, value, source, duration := -1)`, `remove_source(source)`, `get(stat) -> float`,
`get_breakdown(stat) -> Array`, signal `stat_changed(stat, old, new)`.

## Tuning Knobs

Tous dans `assets/data/` (fichier `stats_catalog.json` proposé) :

| Réglage | Valeur | Effet |
|---|---|---|
| Plancher / plafond de chaque stat | table F6 | Bornent la puissance possible d'un build |
| `K` de l'armure | 100 | Plus haut : armure moins efficace ; plus bas : plafond atteint plus vite |
| Plafond de réduction d'armure | 60 % | Garde une part de dégâts toujours subie |
| `crit_damage` par défaut | 2,0 | Valeur d'un critique |
| Plancher des recharges | 0,3 | Fréquence maximale des compétences et du dash |

## Visual/Audio Requirements

Aucun effet propre. La montée d'une stat est mise en valeur par l'Écran d'amélioration et le Feedback (flash au gain d'objet, déjà présent).

## Game Feel

Effet indirect : le build doit se **sentir** grandir (vitesse, dégâts visibles via les chiffres de dégâts) sans jamais devenir illisible ; atteindre un plafond doit être perceptible (fiche de stats).

## UI Requirements

- **Fiche de stats (Tab)** : liste des stats avec valeur finale ; au survol, détail par source (« Lame Aiguisée : +15 % », « Cœur de Réacteur Maudit : ×1,5 ») ; icône « plafond atteint ».
- **Écran d'amélioration** : chaque carte d'objet affiche l'effet prévu sur les stats (avant → après).

## Cross-References

- `design/gdd/systems-index.md` — Note du directeur technique (point 1 : propriétaire unique des stats) ; note du directeur créatif (aucune puissance persistante).
- `design/gdd/controleur-du-heros.md` — bornes de `move_speed` (×0,5 – ×2,5) et plancher de recharge du dash (30 %).
- `design/gdd/donnees-equilibrage.md` — valeurs de base et schémas.
- Code actuel : `src/gameplay/player/player.gd` (`stats`, `stat()`, `add_item()`, `_change_max_health()`), `assets/data/loot_items.json` (`stat_labels`, `stats` des objets).

## Acceptance Criteria

*Rédigés par `qa-lead` (mode lean). Tests Logic dans `tests/unit/stats/` (`test_stat_block.gd`, `test_formulas.gd`, `test_catalog_loading.gd`) ; tests Integration dans `tests/integration/stats/`.*

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | Règles 1, 2 · F6 · F7 | **Étant donné** `stats_catalog.json` et `loot_items.json` au format F7, **quand** un bloc est créé pour un héros, **alors** chaque stat vaut le défaut F6. Une stat inconnue, une clé `_mult` ou une couche `mult` sur un objet commun, rare ou super rare lève une erreur de chargement. | Logic |
| CA-02 | Règle 3 · F1 · F4 | **Étant donné** une base de 10, 2 × `add` +0,15, 1 × `mult` ×1,5 et `crit_chance` 0,10, **quand** on lit `damage`, **alors** le coup vaut **19,5** (pas 18) et le dégât attendu vaut **21,45** (± 1e-6). | Logic |
| CA-03 | Ordre des ajouts | **Étant donné** les 4 modificateurs de CA-02 plus un `flat`, **quand** on les ajoute dans chacune des 120 permutations, **alors** `get()` renvoie une valeur identique au bit près. | Logic |
| CA-04 | Règles 4, 5 · retrait/expiration | **Étant donné** une source `item:A` avec 3 modificateurs et un `buff:B` de 5 s, **quand** on appelle `remove_source("item:A")` puis qu'on avance 5 s de temps de jeu (hit-stop compris), **alors** aucun modificateur de A ne reste, B expire au tick suivant ses 5 s de jeu (pas en temps réel), et chaque changement émet un seul `stat_changed(stat, ancienne, nouvelle)` correct. | Logic |
| CA-05 | Règle 5 · dérive des flottants | **Étant donné** `damage` de base 1,0, **quand** on fait 10 000 cycles d'ajout puis de retrait d'un `add` +0,1, **alors** la valeur finale est exactement 1,0 ; `get()` sans changement ne déclenche aucun recalcul. | Logic |
| CA-06 | Bornage · total négatif · plafond | **Étant donné** Σadd = −1,5 sur `move_speed`, puis Σadd = +3, **quand** on lit la stat, **alors** elle vaut 0,5 (plancher), puis 2,5 (plafond), et `get_breakdown` marque `at_cap = true`. | Logic |
| CA-07 | F2 · plancher des recharges | **Étant donné** un dash à 0,7 s, 2 × −20 % et un Unique ×0,7, **quand** on lit la recharge, **alors** elle vaut **0,21 s** et ne descend jamais sous 30 % de la base ; sans modificateur, 0,7 s. | Logic |
| CA-08 | F3 · armure | **Étant donné** A = 0 / 10 / 50 / 100 / 150, **quand** on calcule la réduction, **alors** on obtient 0 / 0,0909 / 0,3333 / 0,50 / 0,60 (± 1e-4) et des PV effectifs (100 PV) de 100 / 110 / 150 / 200 / 250 ; au-delà de 150, la stat est bornée. | Logic |
| CA-09 | F4 · `crit_damage` | **Étant donné** `crit_damage` = 2,5 et un critique forcé de 10, **quand** Combat applique le critique, **alors** le coup vaut 25 (pas 20) ; aucun ×2 écrit en dur ne subsiste dans `src/gameplay/` (vérification grep en CI). | Logic + Integration |
| CA-10 | Règle 6 · F5 | **Étant donné** 70/100 PV, **quand** on ajoute +20 PV max, **alors** 90/120. **Étant donné** 1/100 PV, **quand** les PV max tombent à 10, **alors** 1/10, vivant. **Étant donné** 100/100 PV, **quand** on applique −30, **alors** 70/70. Aucun cas n'émet `died`. | Logic |
| CA-11 | Règle 1 · N combattants · stats autorisées | **Étant donné** 4 héros et 200 ennemis avec croissance de vague, **quand** un mutateur ajoute `pickup_radius` à tous, **alors** seuls les héros le reçoivent ; les ennemis l'ignorent (avertissement en développement uniquement) ; les blocs ne partagent aucun état. | Integration |
| CA-12 | Règle 7 | **Étant donné** une partie terminée avec 30 modificateurs actifs, **quand** une nouvelle partie démarre, **alors** tous les blocs sont neufs, à leurs valeurs de base ; aucune source `meta:*` n'existe et toute tentative d'en créer une lève une erreur. | Integration |
| CA-13 | Règle 8 · réseau | **Étant donné** 1 serveur et 2 clients, **quand** un client tente `add_modifier`, **alors** l'appel est rejeté sans effet ; quand le serveur ajoute un objet, les clients reçoivent valeur finale et sources au plus une fois par tick, jamais la liste brute à recalculer. | Integration |
| CA-14 | Règle 9 · fiche de stats | **Étant donné** le build de CA-02, **quand** le joueur appuie sur Tab et survole `damage`, **alors** la fiche affiche la valeur finale, « Lame Aiguisée : +15 % » ×2 et « Cœur de Réacteur Maudit : ×1,5 » ; une stat au plafond porte l'icône dédiée. | UI (capture archivée) |

**Classement** : CA-01 à CA-10 **Logic** (bloquants, automatisés ; à écrire en premier : CA-02, 03, 05, 10) ;
CA-11 à 13 **Integration** (bloquants, harnais multi-combattants et serveur/clients) ; CA-14 **UI** (capture).

## Historique des réglages de `assets/data/stats.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`stats.json` `_doc`** : GDD Stats & modificateurs (F1, F2) et GDD Multijoueur PVE F12 (2026-11-22). soft_cap (K) : rendements décroissants sur la somme S > 0 de la couche add, S / (1 + S / K) (K = 3 : +2,0 → +1,2). kind haste : recharge = base × Πmult / (1 + R), R = somme des réductions, plancher 0,3 (−0,48 et −0,62 → × 0,476) ; kind cooldown : (1 + Σadd) × Πmult, plancher 0,3.

## Open Questions

1. ~~Les montées de niveau donnent-elles des stats ?~~ **Résolu** (GDD XP & niveaux) : +3 PV max (flat) et +1,5 % dégâts (add) par niveau, source `level`.
2. Migration des données : convertir `loot_items.json` au format F7 (couches explicites), passer Cœur de Réacteur Maudit en `mult` ×1,5, Plaques de Blindage en +10 points d'armure, et la stat principale des Uniques en `mult` — à faire avec le GDD Objets & raretés.
3. Faut-il des plafonds différents en PVP et en PVE (ex. armure) ? À revoir avec Sessions & classement (32).
