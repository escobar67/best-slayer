# Polices de l'interface — crédits et licences

Toutes les polices embarquées sont sous **SIL Open Font License 1.1** (usage commercial autorisé, intégration dans un
jeu vendu autorisée ; interdit seulement de vendre la police seule, et de reprendre son nom réservé pour une version
modifiée). Chaque fichier de licence est conservé à côté de sa police.

| Police | Fichier | Rôle dans Best Slayer | Auteurs | Licence | Source |
|---|---|---|---|---|---|
| Pirata One | `PirataOne-Regular.ttf` | Plus affichée depuis le 2026-12-02 (titres du style classique jusque-là) | Rodrigo Fuenzalida, Nicolas Massi (nom réservé « Pirata ») | `PirataOne-OFL.txt` | github.com/google/fonts `ofl/pirataone` |
| Oxanium | `Oxanium-Variable.ttf` | Plus affichée depuis le 2026-12-02 (boutons et chiffres du style classique jusque-là) | The Oxanium Project Authors (Severin Meyer) | `Oxanium-OFL.txt` | github.com/google/fonts `ofl/oxanium` |
| Cinzel | `Cinzel-Variable.ttf` | Typographie du jeu (2026-12-02) : titres, noms de héros et de boss, annonces, libellés courts | The Cinzel Project Authors (Natanael Gama) | `Cinzel-OFL.txt` | github.com/google/fonts `ofl/cinzel` |
| Inter | `Inter-Variable.ttf` | Typographie du jeu (2026-12-02) : boutons, descriptions, aides, statistiques, chiffres (dégâts, ressources, chronomètre) ; police par défaut | The Inter Project Authors (Rasmus Andersson) | `Inter-OFL.txt` | github.com/google/fonts `ofl/inter` |

Licences vérifiées le 2026-11-15 (Cinzel le 2026-11-23) dans les fichiers `OFL.txt` et `METADATA.pb` (`license: "OFL"`) du dépôt officiel
`google/fonts`. Mention à reprendre dans l'écran de crédits du jeu quand il existera :

> Polices : Cinzel © 2020 The Cinzel Project Authors ; Inter © 2016 The Inter Project Authors — SIL Open Font
> License 1.1.

(Pirata One et Oxanium restent dans le dossier mais ne sont plus affichées : à retirer de la mention tant qu'elles ne
reviennent pas à l'écran.)

Réglages (graisse, chiffres tabulaires) : `src/core/ui_fonts.gd` et `src/ui/ui_theme.gd` (`title_font()`,
`tech_font()`, `number_font()`, `body_font()`).
