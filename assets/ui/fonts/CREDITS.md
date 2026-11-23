# Polices de l'interface — crédits et licences

Toutes les polices embarquées sont sous **SIL Open Font License 1.1** (usage commercial autorisé, intégration dans un
jeu vendu autorisée ; interdit seulement de vendre la police seule, et de reprendre son nom réservé pour une version
modifiée). Chaque fichier de licence est conservé à côté de sa police.

| Police | Fichier | Rôle dans Best Slayer | Auteurs | Licence | Source |
|---|---|---|---|---|---|
| Pirata One | `PirataOne-Regular.ttf` | Titres, grands titres, noms de boss, annonces | Rodrigo Fuenzalida, Nicolas Massi (nom réservé « Pirata ») | `PirataOne-OFL.txt` | github.com/google/fonts `ofl/pirataone` |
| Oxanium | `Oxanium-Variable.ttf` | Boutons, onglets, libellés courts, compteurs et chiffres (dégâts, ressources, chronomètre) | The Oxanium Project Authors (Severin Meyer) | `Oxanium-OFL.txt` | github.com/google/fonts `ofl/oxanium` |
| Cinzel | `Cinzel-Variable.ttf` | Style d'interface Céleste (2026-11-23) : titres, boutons, libellés en capitales espacées | The Cinzel Project Authors (Natanael Gama) | `Cinzel-OFL.txt` | github.com/google/fonts `ofl/cinzel` |
| Inter | `Inter-Variable.ttf` | Descriptions, aides, statistiques détaillées (police par défaut) | The Inter Project Authors (Rasmus Andersson) | `Inter-OFL.txt` | github.com/google/fonts `ofl/inter` |

Licences vérifiées le 2026-11-15 (Cinzel le 2026-11-23) dans les fichiers `OFL.txt` et `METADATA.pb` (`license: "OFL"`) du dépôt officiel
`google/fonts`. Mention à reprendre dans l'écran de crédits du jeu quand il existera :

> Polices : Pirata One © 2012 Rodrigo Fuenzalida, Nicolas Massi ; Oxanium © 2019 The Oxanium Project Authors ;
> Cinzel © 2020 The Cinzel Project Authors ; Inter © 2016 The Inter Project Authors — SIL Open Font License 1.1.

Réglages (graisse, chiffres tabulaires) : `src/ui/ui_theme.gd` (`title_font()`, `tech_font()`, `number_font()`,
`body_font()`).
