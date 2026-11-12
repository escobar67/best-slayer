# Story 005: Textes des menus dans des fichiers de traduction + lint

> **Epic**: Menus & interface du hub
> **Status**: Blocked (partiel) — première étape livrée et testée le 2026-11-12 (fr.po + tr() sur pause/confirmation/sauvegarde + lint à compteur décroissant) ; migration complète bloquée tant qu'ADR-0014 est « Proposed » (acceptation par Juan David)
> (`adr-0014-interface-echelle-et-localisation.md`) existe : vérifier s'il couvre TR-menus-002 et, si oui, mettre à jour
> la traçabilité avant de débloquer.
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 13, CA-09)
**Requirement**: `TR-menus-002`

---

## Acceptance Criteria

- [ ] CA-09 — Un lint analyse `src/ui/` et `src/levels/hub/` : aucune chaîne affichée en dur (toutes passent par `tr()`).
- [x] Fichier de traduction français (PO, ADR-0014) importé ; le jeu affiche les mêmes textes qu'avant (écrans migrés).

---

## Files

- tests/unit/ui/string_lint_test.gd (nouveau), fichier de traduction, fichiers `src/ui/*` concernés

---

## Test Evidence

**Story Type**: Logic
**Status**: Blocked (partiel) — première étape livrée et testée le 2026-11-12 (fr.po + tr() sur pause/confirmation/sauvegarde + lint à compteur décroissant) ; migration complète bloquée tant qu'ADR-0014 est « Proposed » (acceptation par Juan David)

---

## Dependencies

- Depends on: un ADR couvrant TR-menus-002

---

## Completion Notes

- **Pourquoi bloquée** : TR-menus-002 n'avait pas d'ADR. ADR-0014 (`docs/architecture/adr-0014-interface-echelle-et-localisation.md`)
  le couvre (§3 `.po` + `tr()`, §5 lint, tableau « GDD Requirements Addressed ») **mais il est au statut `Proposed`** et
  seul Juan David peut le passer à `Accepted`. La traçabilité (`requirements-traceability.md`) le note encore « Lacune ».
- **Première étape livrée le 2026-11-12, réversible, conforme à l'ADR** :
  - `assets/i18n/fr.po` (français de référence, clés `domaine.sens`) déclaré dans `project.godot`
    (`[internationalization] locale/translations`, `locale/fallback="fr"`) ;
  - migrés vers `tr()` : `src/ui/pause_menu.gd`, `src/ui/confirm_dialog.gd` (accepte une clé ou un texte déjà
    traduit), `src/ui/save_indicator.gd`, `src/ui/save_indicator_model.gd` ; l'affichage est identique ;
  - lint `tests/unit/ui/string_lint_test.gd` : zéro chaîne en dur dans les fichiers migrés, et pour les autres un
    compteur historique `tests/unit/ui/string_lint_baseline.json` qui ne peut que baisser (254 chaînes restantes dans
    13 fichiers, surtout `hub.gd`, `hud_model.gd`, `options_menu.gd`) ; test de chargement de la traduction.
- **Reste à faire (après acceptation d'ADR-0014)** : migrer les autres écrans (titre, hub, options, HUD — fichiers aussi
  touchés par d'autres agents), puis mettre la traçabilité à jour et passer CA-09 à [x].
- Limite du lint : un mot isolé en minuscules ou capitalisé (« Options ») n'est pas détecté.
