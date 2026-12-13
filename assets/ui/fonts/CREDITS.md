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
| Marcellus SC | `MarcellusSC-Regular.ttf` | Typographie du jeu (choix de Juan David, 2026-12-11, « gravé + condensé ») : titres, noms de héros et de boss, annonces, libellés courts | Brian J. Bonislawsky DBA Astigmatic (nom réservé « Marcellus ») | `MarcellusSC-OFL.txt` | github.com/google/fonts `ofl/marcellussc` |
| Barlow Semi Condensed | `BarlowSemiCondensed-Medium/SemiBold/Bold.ttf` | Typographie du jeu (2026-12-11) : boutons, descriptions, aides, statistiques, chiffres tabulaires ; police par défaut | The Barlow Project Authors (Jeremy Tribby) | `BarlowSemiCondensed-OFL.txt` | github.com/google/fonts `ofl/barlowsemicondensed` |

Licences vérifiées le 2026-11-15 (Cinzel le 2026-11-23, Marcellus SC et Barlow le 2026-12-11) dans les fichiers `OFL.txt` et `METADATA.pb` (`license: "OFL"`) du dépôt officiel
`google/fonts`. Mention reprise dans l'écran de crédits du jeu (accueil > Crédits, données `assets/ui/credits.json`,
depuis le 2026-12-02) ; les textes complets `MarcellusSC-OFL.txt`, `BarlowSemiCondensed-OFL.txt` et `Inter-OFL.txt` y sont affichés (« Licences complètes »)
et livrés avec le jeu exporté (`include_filter` de `export_presets.cfg`), comme l'exige l'OFL §2 :

> Polices : Marcellus SC © 2012 Brian J. Bonislawsky DBA Astigmatic ; Barlow Semi Condensed © 2017 The Barlow
> Project Authors ; Inter © 2020 The Inter Project Authors — SIL Open Font License 1.1.

(Pirata One, Oxanium et Cinzel restent dans le dossier mais ne sont plus affichées : à retirer de la mention tant qu'elles ne
reviennent pas à l'écran.)

Réglages (graisse, chiffres tabulaires) : `src/core/ui_fonts.gd` et `src/ui/ui_theme.gd` (`title_font()`,
`tech_font()`, `number_font()`, `body_font()`).
