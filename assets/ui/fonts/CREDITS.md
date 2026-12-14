# Polices de l'interface — crédits et licences

Toutes les polices embarquées sont sous **SIL Open Font License 1.1** (usage commercial autorisé, intégration dans un
jeu vendu autorisée ; interdit seulement de vendre la police seule, et de reprendre son nom réservé pour une version
modifiée). Chaque fichier de licence est conservé à côté de sa police.

| Police | Fichier | Rôle dans Best Slayer | Auteurs | Licence | Source |
|---|---|---|---|---|---|
| Pirata One | `PirataOne-Regular.ttf` | Plus affichée depuis le 2026-12-02 (titres du style classique jusque-là) | Rodrigo Fuenzalida, Nicolas Massi (nom réservé « Pirata ») | `PirataOne-OFL.txt` | github.com/google/fonts `ofl/pirataone` |
| Oxanium | `Oxanium-Variable.ttf` | Plus affichée depuis le 2026-12-02 (boutons et chiffres du style classique jusque-là) | The Oxanium Project Authors (Severin Meyer) | `Oxanium-OFL.txt` | github.com/google/fonts `ofl/oxanium` |
| Cinzel | `Cinzel-Variable.ttf` | Plus affichée depuis le 2026-12-11 (titres du 2026-12-02 au 2026-12-11) | The Cinzel Project Authors (Natanael Gama) | `Cinzel-OFL.txt` | github.com/google/fonts `ofl/cinzel` |
| Inter | `Inter-Variable.ttf` | Depuis le 2026-12-11 : seulement en secours pour les symboles absents des autres polices (→ ◆ ♥) | The Inter Project Authors (Rasmus Andersson) | `Inter-OFL.txt` | github.com/google/fonts `ofl/inter` |
| Cormorant | `Cormorant-Variable.ttf` | Typographie du jeu depuis le 2026-12-14 (agent DA extérieur demandé par Juan David) : grands titres, noms de héros et de boss, entrées du menu principal | The Cormorant Project Authors (Christian Thalmann) | `Cormorant-OFL.txt` | github.com/google/fonts `ofl/cormorant` |
| Source Sans 3 | `SourceSans3-Variable.ttf` | Typographie du jeu depuis le 2026-12-14 : libellés, onglets, boutons, descriptions, chiffres (tabulaires) ; police par défaut | Adobe (Paul D. Hunt), nom réservé « Source » | `SourceSans3-OFL.txt` | github.com/google/fonts `ofl/sourcesans3` |
| Marcellus SC | `MarcellusSC-Regular.ttf` | Plus affichée depuis le 2026-12-14 (titres du 2026-12-11 au 2026-12-14) | Brian J. Bonislawsky DBA Astigmatic (nom réservé « Marcellus ») | `MarcellusSC-OFL.txt` | github.com/google/fonts `ofl/marcellussc` |
| Barlow Semi Condensed | `BarlowSemiCondensed-Medium/SemiBold/Bold.ttf` | Plus affichée depuis le 2026-12-14 (texte du 2026-12-11 au 2026-12-14) | The Barlow Project Authors (Jeremy Tribby) | `BarlowSemiCondensed-OFL.txt` | github.com/google/fonts `ofl/barlowsemicondensed` |

Licences vérifiées le 2026-11-15 (Cinzel le 2026-11-23, Marcellus SC et Barlow le 2026-12-11) dans les fichiers `OFL.txt` et `METADATA.pb` (`license: "OFL"`) du dépôt officiel
`google/fonts`. Mention reprise dans l'écran de crédits du jeu (accueil > Crédits, données `assets/ui/credits.json`,
depuis le 2026-12-02) ; les textes complets `Cormorant-OFL.txt`, `SourceSans3-OFL.txt` et `Inter-OFL.txt` y sont affichés (« Licences complètes »)
et livrés avec le jeu exporté (`include_filter` de `export_presets.cfg`), comme l'exige l'OFL §2 :

> Polices : Cormorant © 2015 The Cormorant Project Authors ; Source Sans 3 © 2010-2020 Adobe ; Inter © 2020 The Inter Project Authors — SIL Open Font License 1.1.

(Licences de Cormorant et Source Sans 3 vérifiées le 2026-12-14 dans `METADATA.pb`, `license: "OFL"`.) (Pirata One, Oxanium, Cinzel, Marcellus SC et Barlow restent dans le dossier mais ne sont plus affichées : à retirer de la mention tant qu'elles ne
reviennent pas à l'écran.)

Réglages (graisse, chiffres tabulaires) : `src/core/ui_fonts.gd` et `src/ui/ui_theme.gd` (`title_font()`,
`tech_font()`, `number_font()`, `body_font()`).
