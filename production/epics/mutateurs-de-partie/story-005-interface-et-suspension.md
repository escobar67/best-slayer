# Story 005: Bandeau, fiche Tab, suspension et historique

> **Epic**: Mutateurs de partie
> **Status**: Complete
> **Layer**: Presentation
> **Type**: UI
> **Estimate**: 2h
> **Last Updated**: 2026-11-12

## Context

**GDD**: `design/gdd/mutateurs-de-partie.md` — R7, R8 ; UI Requirements ; Edge Case « reprise après suspension »
**ADR Governing Implementation**: ADR-0014, ADR-0009, ADR-0011
**Engine**: Godot 4.7 | **Risk**: LOW

---

## Acceptance Criteria

- [x] Bandeau au début de la partie : une ligne « Mutateur : <nom> — <description> » par mutateur, pendant `banner_seconds` ; rien si la partie n'a pas de mutateur
- [x] Fiche Tab : lignes « Mutateurs » sous la graine ; le détail d'une stat nomme le mutateur comme source
- [x] Suspension : les mutateurs sont écrits dans le fichier de suspension et restaurés à la reprise, sans nouveau tirage et sans cumul de modificateurs
- [x] Historique du profil : chaque partie garde la liste de ses mutateurs ; aucune récompense persistante liée
- [x] Textes d'interface dans `assets/i18n/fr.po` via `tr()`
- [ ] Annonce des mutateurs dans le hub avant le départ — reportée (voir notes)

---

## Implementation Notes

`hud_mutators.gd` est un petit `Control` ajouté par le HUD ; il lit `MatchServer.mutators.lines()`. `MatchServer.snapshot()/restore()` portent la clé `mutators` ; le directeur de vagues la recopie dans le fichier de suspension. `ProfileService.set_match_mutators()` mémorise la liste pour l'entrée d'historique.

---

## Files

- src/ui/hud_mutators.gd
- src/ui/hud.gd
- src/ui/hud_sheet.gd
- src/ui/hud_model.gd
- src/gameplay/match/match_server.gd
- src/core/profile_service.gd
- assets/i18n/fr.po
- tools/qa/capture_mutators.gd
- tests/integration/mutators/mutator_ui_and_suspend_test.gd
- production/qa/evidence/mutateurs-bandeau-2026-11-12.png
- production/qa/evidence/mutateurs-fiche-tab-2026-11-12.png

---

## Test Evidence

**Story Type**: UI
**Status**: [x] Captures retenues (xvfb, opengl3, 1280×720, 2026-11-12) : `mutateurs-bandeau-2026-11-12.png`, `mutateurs-fiche-tab-2026-11-12.png`. Tests : mutator_ui_and_suspend_test.gd (10). Suite complète : 866 cas, 1 échec hors périmètre (voir notes).

---

## Dependencies

- Depends on: 002
- Unlocks: —

---

## Completion Notes (2026-11-12, session autonome)

- Annonce dans le hub reportée : la graine aléatoire est tirée par `MatchServer.start`, donc le hub ne connaît les mutateurs à l'avance que si une graine est saisie. Il faudrait tirer la graine dans le hub avant le lancement. Le bandeau et la fiche Tab couvrent la transparence en attendant.
- Le bandeau est placé sous la zone des avis de sauvegarde (y = 176) ; il peut encore être visible quand l'annonce « VAGUE 1 » apparaît (délai 0,6 s + 6 s d'affichage contre 5 s de préparation). Réglable par `banner_seconds`.
- La capture du bandeau montre aussi l'avis « profil d'une version plus récente » : le profil local de la VM a été écrit par une autre branche de la nuit (schéma 3). Sans rapport avec les mutateurs.
- Suite complète : seul échec `profile_save_perf_test.gd > test_full_profile_save_under_50ms`, pour la même raison (profil en lecture seule, `save()` renvoie faux). Les dossiers profil et mutateurs passent (84 cas) avec un dossier utilisateur vierge (`XDG_DATA_HOME`).
- Les stats propres aux mutateurs (`damage_taken_mult`, `gravity_mult`…) n'ont pas de ligne dans la colonne Statistiques de la fiche Tab ; les recharges, elles, montrent bien la source « Cadence Folle ».
