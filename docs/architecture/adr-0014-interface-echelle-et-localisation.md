# ADR-0014: Interface : échelle, thèmes et localisation (traductions)

## Status

Proposed

> **Who may move this to `Accepted`: the user, or `technical-director` on the
> user's explicit confirmation. No other agent, and no skill on its own.**
> Rédigé le 2026-11-08 en session autonome.

## Date

2026-11-08

## Last Verified

2026-11-08

## Decision Makers

Juan David (auteur) + Claude

## Summary

Toute l'interface est construite en code (Control/CanvasLayer) à partir de composants communs ; les textes passent par le `TranslationServer` de Godot (clés + fichiers de traduction, français de référence), l'échelle et la taille de texte sont des réglages joueur, et la pause laisse l'interface active (`PROCESS_MODE_ALWAYS`).

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Godot 4.7 (GDScript) |
| **Domain** | UI |
| **Layer** | Presentation |
| **Knowledge Risk** | MEDIUM (APIs de thème et de traduction stables ; comportement des polices CJK/Windows à vérifier) |
| **References Consulted** | `docs/engine-reference/godot/modules/ui.md` |
| **Post-Cutoff APIs Used** | Aucune connue |
| **Verification Required** | `Window.content_scale_factor` avec stretch `canvas_items` à 1080p/1440p/ultrawide ; fallback de langue |

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-0001, ADR-0002, ADR-0009, ADR-0010 |
| **Enables** | Épopées HUD, Menus & hub, Tutoriel & accessibilité, PNJ du hub |
| **Blocks** | Aucune |
| **Ordering Note** | Comble les lacunes « échelle d'interface » et « traductions » de la revue d'architecture. |

## Context

### Problem Statement
Le HUD, le menu principal, l'écran d'amélioration, les options et le hub contiennent des chaînes françaises en dur et des tailles de police en pixels. Le GDD HUD exige une échelle de 75 à 125 % et le GDD Menus exige que tous les textes soient dans des fichiers de traduction.

### Current State
UI construite en code (`hud.gd`, `hud_extra.gd`, `pause_menu.gd`, `options_menu.gd`, `levelup_ui.gd`, `main_menu.gd`, `hub.gd`) ; réglages dans `SettingsService`. Aucune traduction.

### Constraints
- Interface lisible en 1080p et 1440p, 16:9 et ultrawide
- Pause : l'interface fonctionne alors que `tree.paused` est vrai
- Manette : navigation par focus

### Requirements
- Échelle d'interface 75–125 %, taille de texte 3 niveaux (GDD Tutoriel & accessibilité)
- Aucune chaîne de gameplay en dur
- Français de référence, autres langues ajoutables sans toucher au code

## Decision

1. **Échelle** : `Window.content_scale_mode = CANVAS_ITEMS`, `content_scale_aspect = EXPAND`, base 1920×1080. Le réglage joueur « Échelle de l'interface » (0,75–1,25) multiplie `content_scale_factor` ; la « taille du texte » (1,0 / 1,25 / 1,5) agit sur le thème par défaut (`Theme.default_font_size`). Les tailles de police explicites passent par une fonction `UiScale.font(base)`.
2. **Thème** : un `Theme` projet (couleurs, contours, boutons, focus visible) chargé au démarrage ; palettes alternatives (daltonisme) = variantes du thème choisies par réglage. La direction artistique habillera ce thème (métal peint) sans changer les scripts.
3. **Localisation** : `TranslationServer` avec fichiers `assets/i18n/<langue>.po` (source `fr.po` + modèle `messages.pot`) ; clés stables `domaine.sens` (`hud.kills`, `hub.door.title`) ; paramètres par `%d`/`%s` positionnels via `tr()` + `String.format`. Fallback : français. La langue est un réglage joueur (par défaut : langue du système si traduite, sinon français).
4. **Contenu de données** : les noms/descriptions d'objets, d'ennemis et de mutateurs gardent leur texte français dans les JSON (ADR-0001) **avec une clé de traduction optionnelle** (`name_key`, `description_key`) ; un contenu sans clé s'affiche tel quel.
5. **Lint** : un test échoue si un script de `src/ui/` ou `src/levels/hub/` contient une chaîne littérale française non encapsulée par `tr()` (liste de violations historiques décroissante, comme le lint du hasard).
6. **Pause et focus** : tout nœud d'interface interactif en pause a `process_mode = ALWAYS` ; chaque écran donne le focus à son premier contrôle à l'ouverture (`grab_focus`) ; Échap/retour ferme d'abord le niveau le plus interne (capture de touche, sous-panneau).
7. **Polices** : une police sans empattement lisible, avec couverture latin étendu (accents) ; polices CJK uniquement si une langue CJK est ajoutée.

### Architecture Diagram
```
Settings (échelle, texte, langue, palette) --> Window.content_scale_factor / Theme / TranslationServer
src/ui/*, hub --> tr("clé") --> assets/i18n/<langue>.po
JSON de données --(name_key optionnel)--> tr()
```

### Key Interfaces
`Settings.set_ui_scale(f)`, `Settings.set_text_size(i)`, `Settings.set_language(code)` ; `UiScale.font(base) -> int` ; `tr("clé", ...)`.

### Implementation Guidelines
- Pas de chaîne affichable en dur dans les scripts d'interface (must never, après migration)
- Pas de positions en pixels absolues hors ancrages/containers (must never)
- Chaque nouvel écran teste l'ouverture à 75 %, 100 %, 125 % (should)

## Alternatives Considered

### Alternative 1: Chaînes en dur en français
- **Pros**: Rapide ; aucune infrastructure
- **Cons**: Impossible à traduire sans réécrire ; contraire au GDD Menus
- **Rejection Reason**: Exigence GDD (TR-menus-002)

### Alternative 2: Fichiers CSV de traduction
- **Pros**: Éditables dans un tableur
- **Cons**: Pas de pluriel/contexte ; clés fragiles
- **Rejection Reason**: Les `.po` gèrent contexte et pluriels ; un export CSV reste possible

## Consequences

### Positive
- Langues ajoutables sans code ; accessibilité (échelle, texte) transversale
- La direction artistique ne touche que le thème

### Negative
- Migration des chaînes existantes (~300 estimées) et du lint

### Neutral
- Les données JSON restent lisibles en français pour l'équilibrage

## Risks
- Débordements de texte dans les langues longues (allemand) → cartes d'objets à hauteur flexible.
- Oublier `process_mode = ALWAYS` sur un nouveau nœud d'interface → test d'intégration « ouvrir chaque panneau en pause ».

## GDD Requirements Addressed

| GDD System | Requirement | How This ADR Addresses It |
|------------|-------------|--------------------------|
| hud-de-combat.md | TR-hud-002 échelle 75–125 %, opacité | Échelle de contenu + réglages |
| menus-et-hub.md | TR-menus-002 aucun texte en dur | `.po` + `tr()` + lint |
| tutoriel-et-accessibilite.md | Taille de texte, palettes | Thème et variantes |

## Performance Implications
- **CPU** : négligeable ; reconstruire un écran = quelques ms.
- **Memory** : < 5 Mo de textes et polices.

## Migration Plan
1. Créer `assets/i18n/fr.po` et extraire les chaînes par écran (HUD d'abord). 2. Ajouter l'échelle/texte/langue aux options. 3. Activer le lint avec la liste historique.

**Rollback plan** : `tr()` renvoie la clé si absente ; le français en dur reste affichable via le fallback.

## Validation Criteria
Tous les écrans s'ouvrent sans chevauchement à 75/100/125 % ; changer de langue met à jour l'interface sans redémarrage ; lint des chaînes vert.

## Related
- design/gdd/hud-de-combat.md
- design/gdd/menus-et-hub.md
- design/gdd/tutoriel-et-accessibilite.md
- ADR-0001, ADR-0009, ADR-0010
