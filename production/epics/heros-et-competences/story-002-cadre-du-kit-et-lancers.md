# Story 002: Cadre du kit piloté par les données, lancers validés par le serveur

> **Epic**: Héros & compétences
> **Status**: Complete
> **Layer**: Feature
> **Type**: Logic
> **Estimate**: 2h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/heros-et-competences.md` — Core Rules R1, R3, R4, R11, R12 ; Formula F4 ; CA-01, CA-08
**Requirement**: `TR-heros-001`, `TR-heros-002`
*(Requirement text lives in `docs/architecture/tr-registry.yaml` — read fresh at review time)*

**ADR Governing Implementation**: ADR-0003 / ADR-0006
**ADR Decision Summary**: base commune + kit configuré par `heroes/<id>.json` ; le serveur valide lancers, recharges et jauge, le client prédit
**ADR Version**: 2026-11-08

**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Chaque fiche `heroes/<id>.json` déclare `schema_version`, nom, rôle (`role` affiché, `role_id` technique), les 4 stats de base et les **4 pièces nommées** (attaque, compétence, ultime, passif) ; une fiche incomplète est signalée avec le nom du héros
- [x] CA-01 : le Fantassin a 100 PV, 7 m/s, 10 armure, dash 0,7 s ; le héros en jeu lit ses valeurs (PV, vitesse, armure, combo, recharge, plafond de jauge) dans la fiche
- [x] CA-08 : étourdi (ou mort), clic droit et E ne lancent rien et ne consomment ni recharge ni jauge ; une relance (rappel de la lame) est aussi refusée
- [x] TR-heros-002 : la décision de lancer est prise par l'autorité (`Rng.is_authority()`) ; un processus client ne consomme ni recharge ni jauge
- [x] F4 : recharge = base × `skill_cooldown_mult`

---

## Implementation Notes

Règles pures dans `HeroKit` (`validate`, `piece_names`, `skill_refusal`, `ultimate_refusal`, `skill_cooldown`) ; `player.gd`
construit l'état (`_kit_state`) et ne garde que les verrous propres à chaque héros (Brèche en dash, Sévère en incantation).

---

## Files

- src/gameplay/player/hero_kit.gd (nouveau), src/gameplay/player/player.gd (`_use_skill`, `_use_ultimate`, `_kit_state`)
- assets/data/heroes/*.json (`role_id` ; noms des 4 pièces du Fantassin ; rôle du Fantassin affiché « Combattant »)
- tests/unit/heroes/heroes_kit_rules_test.gd, tests/integration/heroes/heroes_kit_launch_test.gd

---

## Test Evidence

**Story Type**: Logic
**Status**: [x] Tests passés (gdUnit4, Godot 4.7.2 headless Linux, 2026-11-12) — 10 tests unitaires + 4 d'intégration

---

## Dependencies

- Depends on: story-001
- Unlocks: story-004 (bandes de rôle via `role_id`)

---

## Completion Notes (2026-11-12, session autonome de Claude)

- **Écart GDD** : CA-01 annonce un combo 10 / 10 / 22 ; la fiche contient 10 / 10 / **34** (finisher retouché en jeu,
  recul 14 au lieu de 12). Le test vérifie que le jeu lit la fiche, pas la valeur 22. À trancher par Juan David :
  garder 34 (et corriger le GDD) ou revenir à 22 dans `fantassin.json`.
- Le client ne prédit pas encore l'animation et le son (pas de client réseau à ce stade) : il refuse simplement le lancer.
- `role_id` ajouté (`combattant`, `rempart`, `assassin`, `arcaniste`) pour ne pas dépendre du texte affiché
  (« Assassine »). Le rôle affiché du Fantassin passe de « combattant » à « Combattant » (menu et lancement).
