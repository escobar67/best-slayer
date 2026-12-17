# Guide de style de l'interface — style « sobre » (refonte du 2026-12-14)

> **Statut : demandé par Juan David le 2026-12-14** (« le HUD est ultra kitsch, tous les menus aussi »). Remplace le
> style Céleste v2 du 2026-11-25 (étoiles d'angle, pilules, constellations, ellipses, losanges, halos cyan). Le nom
> technique du style reste `celeste` dans le code et les réglages ; le style classique reste disponible :
> Options > Jeu > Style d'interface > Classique.

Références : Diablo IV, Elden Ring, Path of Exile 2, League of Legends. DA globale `design/art/direction-artistique.md`
§ 8 (filets du HUD à la couleur froide de l'arène, cuivre pâle des titres et boutons principaux).

## 1. Principe

Un cadre = un rectangle droit (coins de 3 px au plus) en verre sombre mat, un filet fin, un reflet discret sous le bord
haut. **Aucun ornement** : ni étoile, ni arc, ni constellation, ni losange, ni halo. L'état actif se lit par une barre
pleine sur un bord (ivoire à gauche pour un bouton, couleur de rareté en haut d'une carte, trait sous un onglet) et un
fond un peu plus clair. Les surfaces restent sombres (fond ≥ 0,85 sous le texte). Le seul saturé de l'écran est du
gameplay (DA § 2).

Briques (code) : `UiTheme` (`celeste_button`, `celeste_primary`, `celeste_panel`, `hero_card`, `card_style`,
`tab_style`, `menu_strip`, `hud_plate`), `CelesteBox` (dessin des cadres, `bar_side` / `inner_light`), `CelestePlate`
(plaques du HUD), `CelesteHeader` (en-tête d'écran : titre, sous-titre cuivre, filet fin).

## 2. Couleurs

| Rôle | Couleur | Où |
|---|---|---|
| Texte principal | ivoire `#ECE6DA` | titres, boutons, chiffres du HUD |
| Texte secondaire | ivoire à 55-72 % | légendes, onglets inactifs |
| Accent froid | acier bleuté pâle (`UiTheme.ACCENT`, 158/198/206) ; au HUD : froid de l'arène (`hud_line`) | filets du HUD, étiquettes |
| Actif | ivoire plein (barre de 2-3 px) | focus, survol, choix retenu |
| Bouton principal | cuivre pâle (`UiTheme.COPPER`, 200/145/90) | « Choisir », « Lancer » |
| Récompense | or `#FFC93C` | forge disponible, objets, progression du tutoriel |

## 3. Typographie (choix d'un agent DA extérieur, 2026-12-14)

| Usage | Police | Casse |
|---|---|---|
| Grands titres, noms de héros et de boss, entrées des menus | Cormorant 600 | capitales pour les titres d'écran |
| Libellés courts, onglets | Source Sans 3 600, légèrement espacée | phrase |
| Boutons | Source Sans 3 600 | phrase |
| Lecture (descriptions, aides) | Source Sans 3 450 | phrase |
| Chiffres du HUD et des dégâts | Source Sans 3 600-700, chiffres alignés et de même largeur | — |

Cormorant ne descend pas sous ~24 px. Plus de petites capitales pour les libellés (Marcellus SC, retirée).

## 4. Composants

- **Bouton** : rectangle sombre, filet ivoire à 22 % ; survol/focus : filet plus net, fond plus clair, barre ivoire à
  gauche ; enfoncé (choix retenu) : barre de 3 px et texte doré.
- **Entrées de menu** (accueil, pause) : texte seul aligné à gauche ; au focus, bandeau acier pâle qui s'estompe vers la
  droite et barre à gauche. Le survol de la souris déplace le focus.
- **Onglets** : texte seul, trait ivoire sous l'onglet choisi.
- **Cartes d'offre** : carte droite, barre de la couleur de rareté en haut, libellé de rareté ; légendaire : filet fin à
  sa couleur ; Unique : filet fin dont la teinte tourne lentement.
- **Plaques du HUD** : bandes sombres qui s'estompent vers le centre de l'écran, filet fin, un court trait d'accent.
- **Capacités** : anneaux sombres, recharge en secteur, liseré à la couleur de la capacité quand elle est prête.
- **Progression** (rangs de la forge, étapes du tutoriel) : segments droits, plus de losanges.

## 5. Règles de lisibilité

1. Tout texte du HUD reste lisible sur le décor le plus clair de l'arène : fond de plaque à 88 % minimum et ombre
   portée sous le texte.
2. Aucun élément saturé dans un cadre au repos ; aucun halo.
3. Pas de couleur seule pour porter une information : forme ou libellé en plus (rareté, état prêt, danger).
4. Tout écran se vérifie en 1920×1080 et à une autre taille d'interface, au clavier et à la manette.

## 6. Changer de style

Options > Jeu > Style d'interface. Sur l'accueil, l'écran se recharge aussitôt dans le style choisi ; en partie, au
hub ou au tutoriel, le style s'applique à l'écran suivant (jamais deux styles mélangés sur un même écran).

## 7. État de l'implémentation (2026-12-14)

- Style sobre appliqué : `celeste_box.gd` (barre d'accent, lumière intérieure), `ui_theme.gd` (`_sober_box`, `tab_style`, `card_style`, bouton cuivre), `celeste_plate.gd`, `celeste_header.gd`.
- Écrans repris : HUD, pause, level-up, forge (Arme et Objets), sélection, accueil, réglages, panneaux 3D du hub et des événements, pastilles du tutoriel.
- Polices : Cormorant (titres) et Source Sans 3 (reste). Marcellus SC et Barlow retirés.
- Reste : pastilles de difficulté ◆ de la fiche héros et indicateur « ◆ OFFRE » (gardés, convention lisible).
- Preuves : `production/qa/evidence/aaa-*-apres3.png`, `aaa-hud-layout-apres2.png`, `pause-mid-wave-apres2.png`.
