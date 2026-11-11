# Story 005: Textes des menus dans des fichiers de traduction + lint

> **Epic**: Menus & interface du hub
> **Status**: Blocked — `TR-menus-002` n'a pas d'ADR (voir EPIC.md, « Untraced Requirements »). ADR-0014
> (`adr-0014-interface-echelle-et-localisation.md`) existe : vérifier s'il couvre TR-menus-002 et, si oui, mettre à jour
> la traçabilité avant de débloquer.
> **Layer**: Presentation
> **Type**: Logic
> **Estimate**: 4h
> **Manifest Version**: 2026-11-08
> **Last Updated**: 2026-11-11

## Context

**GDD**: `design/gdd/menus-et-hub.md` (Core Rule 13, CA-09)
**Requirement**: `TR-menus-002`

---

## Acceptance Criteria

- [ ] CA-09 — Un lint analyse `src/ui/` et `src/levels/hub/` : aucune chaîne affichée en dur (toutes passent par `tr()`).
- [ ] Fichier de traduction français (CSV ou PO selon l'ADR) importé ; le jeu affiche les mêmes textes qu'avant.

---

## Files

- tests/unit/ui/string_lint_test.gd (nouveau), fichier de traduction, fichiers `src/ui/*` concernés

---

## Test Evidence

**Story Type**: Logic
**Status**: [ ] Bloquée

---

## Dependencies

- Depends on: un ADR couvrant TR-menus-002
