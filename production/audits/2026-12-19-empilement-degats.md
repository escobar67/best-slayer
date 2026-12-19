# Audit de l'empilement des dégâts, 2026-12-19 (tâche de nuit)

Demande : journal de la nuit du 13 (« autres sources de dégâts hors couche stat, critique, etc., à auditer par une
simulation de build ») et réponse de Juan David au questionnaire du 13 : **pas de plafond fixe, mais un calcul qui évite
×2 + ×2 + ×2**.

## Inventaire : ce qui multiplie un coup de héros (PvE)

| Facteur | Où | Compressé avant cette nuit ? |
|---|---|---|
| `damage_mult` (niveaux, objets, série d'éliminations, anomalie « Rage ») | couche add de `stats.json` | oui (soft_cap 3) |
| `damage_mult` couche mult (Cœur de Réacteur Maudit ×1,5, Unique « dégâts ») | `stats.json` | oui (mult_soft_cap 4 au-delà de ×2) |
| Passif de Brèche « Acier résonant » | `player.damage_multiplier()` | non (borné à +40 %) |
| Esquive lue (+50 % pendant 1,5 s) | `player._hero_opts` | **non** |
| Critique (`crit_damage` jusqu'à ×3,5) | `combat_math` F1 | **non** |
| `skill_damage_mult` couche add | `stats.json` | oui (soft_cap 3) |
| `skill_damage_mult` couche mult (Unique « compétence ») | `stats.json` | **non** |
| Faiblesses de la cible, objets PvP (`incoming` / `outgoing_multiplier`) | `combat.gd` | hors périmètre (côté cible) |

Chaque étage était borné seul, mais les étages se multipliaient entre eux : c'est exactement le ×2 × ×2 × ×2.

## Simulation (`tools/balance/empilement_degats.gd`, vrai StatBlock, objets de `loot_items.json`, niveau 30)

| Build | Coup | Brut | Après correction |
|---|---|---|---|
| Moyen (3 Lames aiguisées, 2 Puissance rare, Œil du chasseur, Canalisation rare) | attaque | ×1,82 | ×1,82 |
| | attaque critique | ×4,56 | ×4,47 |
| | compétence critique | ×6,51 | ×5,37 |
| Tout dégâts (Cœur maudit, Unique dégâts, Puissance légendaire + 4 épiques, 2 Œils) | attaque | ×4,65 | ×4,53 |
| | attaque critique | ×13,94 | ×6,30 |
| Tout dégâts + Rage + esquive lue | attaque critique | ×26,17 | ×6,64 |
| Compétence (Cœur maudit, Unique compétence, Canalisation légendaire + 3 épiques, 2 Œils) | compétence critique | **×33,65** | ×6,72 |

## Correction

1. **Chaîne de dégâts (GDD Combat F1 étape 2 bis)** : pour un coup de héros hors duel PvP, `dégâts × critique ×
   compétence` reste intact jusqu'à ×4 (×2 de dégâts avec un critique ×2 ne perd rien), puis rendement décroissant
   `4 + e / (1 + e / 3)`. ×8 → ×5,7 ; plafond ×7 jamais atteint. Réglage : `stats.json > damage_chain`.
2. **Couche mult de `skill_damage_mult` compressée** comme celle de `damage_mult` (mult_soft_cap 4, intacte jusqu'à ×2).
3. Les dégâts de compétence déjà compris dans la base sont signalés au calcul (`chain_extra`) aux points d'appel :
   couronne et flammèches de Sévère, coups de Brèche, impacts de compétence, lame boomerang et lames de la Tempête.

Tests : `tests/unit/combat/damage_chain_test.gd`, `tests/unit/combat/damage_chain_apply_test.gd` (vu en échec sur
l'ancien code : 800 au lieu de 571).

## À juger par Juan David

- **Le critique pèse moins sur un build déjà très fort** : « Tout dégâts » passe de ×4,53 à ×6,30 en critique (×1,39
  au lieu de ×3). C'est le prix d'une chaîne unique. Si tu préfères garder le critique franc, on peut monter `free_until`
  (5 ou 6) ; la valeur actuelle laisse intacts tous les builds moyens.
- Restent hors chaîne : l'éclat d'Emprise du Fantassin (dégâts par marque × compétence), les multiplicateurs propres aux
  héros bornés à ×2 ou ×3 (Bélier, Pique, éruption, plongeon, échos), les faiblesses des boss. Aucun ne dépasse ×3 seul.
- Le duel PvP garde sa propre formule (Puissance PvP, coup amorti) : non touché.

Reproduire : `<godot> --headless --path . -s res://tools/balance/empilement_degats.gd`
