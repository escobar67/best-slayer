# Guide de style de l'interface — style « nouveau » (Céleste v2)

> **Statut : validé par Juan David le 2026-11-25** (refonte AAA : « Passer au style des planches » + HUD « Céleste v2 »).
> Remplace la ligne « sobre, sans étoiles » du brouillon du 2026-11-23. Le style classique reste disponible :
> Options > Jeu > Style d'interface > Classique.

Direction : les planches `design/art/concepts/ui_*_celeste_v1.png` et `ui_hud_celeste_v2.png`,
`ui_hud_faille_{proposition,cyber,organique}_v1.png` servent désormais de **modèle de style** (constellations,
étoiles à quatre branches, filets ivoire fins, accents cyan), pas seulement d'inspiration.

## 1. Principe

Un cadre = un filet ivoire fin, un liseré dégradé, une étoile d'angle et, selon la place, une petite constellation.
Les surfaces restent sombres et mates (fond ≥ 0,85 d'opacité sous le texte). Le cyan marque l'actif (survol, focus,
recharge prête) ; l'or les récompenses ; la rareté se lit par la couleur ET le libellé ET la forme du cadre.
Les ornements ne passent jamais sous un texte à lire et ne portent aucune information seule.

Briques (code) : `CelesteBox` (pilule, panneau, éclat, barre, bandeau ; ornements RIFT/STAR), `CelestePlate` (plaques du
HUD : arche de vague, plaques latérales, bloc de vie à courbes, cartes), `CelesteOrnament` (étoile, constellation,
filet lumineux, anneau, capsule), `HudAbilityIcon` (anneau de compétence avec recharge en secteur), `UiTheme`
(`celeste_button`, `celeste_panel`, `card_style`). Les faisceaux 3D des balises (Autel, Marchand, Faille) :
`fx_beacon.gdshader` + `fx_light_pool.gdshader` (flaque de lumière ; plus aucun anneau au sol depuis le 2026-12-10), montés par `event_poi.gd`.

## 2. Couleurs

| Rôle | Couleur | Où |
|---|---|---|
| Texte principal | ivoire `#ECE6DA` | titres, boutons, chiffres du HUD |
| Texte secondaire | ivoire à 66-72 % | légendes (« Éliminations »), liens secondaires |
| Actif | cyan `#5FE3F2` | survol, focus, reflet de cadre, losanges du menu |
| Liseré au repos | ivoire chaud `#E0D6C2` à 72 % | contour des boutons et panneaux |
| Fond de cadre | noir bleuté, 80-90 % d'opacité | boutons, panneaux, plaques du HUD |
| Récompense | or `#FFC93C` | forge disponible, série d'éliminations, objets |

Le code couleur du combat (rouge corps à corps, vert acide tirs, orange feu, bleu foudre, violet Faille, or
récompenses) ne change pas. Couleurs des héros : celles des concepts.

## 3. Typographie

| Usage | Police | Taille indicative (1080p) |
|---|---|---|
| Titres d'écran, nom du héros | Cinzel 500, petites capitales | 75 % de la taille du style classique (`UiTheme.heading_size`) |
| Entrées du menu principal | Cinzel 500 | 23 px |
| Libellés courts (vague, « Attaque », « Mode ») | Cinzel 600 | 13-22 px |
| Boutons | Inter 600 | 19 px |
| Lecture (descriptions, aides) | Inter 500 | 15-18 px |
| Chiffres du HUD | Inter 600, chiffres de même largeur | 16-32 px |

Cinzel est réservée aux textes courts : elle est trop large pour un bouton de plus de trois mots.

**Décision du 2026-12-02 (Juan David)** : Cinzel + Inter est la typographie de tout le jeu. Le style classique les
utilise aussi (titres ramenés à 75 % comme ici, boutons en Inter) et les chiffres de dégâts au-dessus des ennemis
passent en Inter gras à chiffres de même largeur. Pirata One et Oxanium ne sont plus affichées.

## 4. Composants

- **Bouton** : pilule à liseré ivoire fin, étoile d'angle ; survol et focus : liseré et halo cyan. Appuyé : fond cyan sombre.
- **Entrée de menu principal** (refonte AAA du 2026-12-10, `production/audits/2026-12-10-accueil-aaa.md`) : Cinzel 27 px,
  texte seul au repos, aligné à gauche sur une marge commune ; un seul état actif (le survol de la souris déplace le
  focus) : bandeau acier pâle désaturé (< 25 % de saturation, rien de cyan vif) ancré à gauche qui s'estompe vers la
  droite, filets haut et bas, losange ivoire à gauche ; appuyé : bandeau plus plein et bouton écrasé à 0,97. Liens
  secondaires en grille à deux colonnes (Inter 18 px, filet vertical à gauche au focus), sous un filet de séparation.
  Voile sombre derrière la colonne, aide des touches (clavier ou manette) en bas à droite.
- **Panneau** : double arc, rayon ≥ 22, étoile d'angle, liseré à 40 % d'opacité.
- **Plaques du HUD** (`CelestePlate`) : arche en lentille pour la vague, plaques latérales à dégradé fondu
  (éliminations, bourse), bloc de vie en capsule avec arcs montants et constellations.
- **Capacités** : anneaux ronds (54 px), recharge en secteur sombre, arc cyan, étoile quand prête, croix si barrée.
- **Cartes d'offre** : panneau teinté de la rareté, liseré à sa couleur, halo au survol ; le libellé et les losanges
  de rareté restent affichés.
- **Balises 3D** : faisceau à cœur incandescent, anneau de sol gradué, étincelles ; couleur sémantique (or marchand,
  violet Faille).

## 5. Règles de lisibilité

1. Tout texte du HUD reste lisible sur le décor le plus clair de l'arène : fond de plaque à 88 % minimum et ombre
   portée sous le texte.
2. Un seul élément cyan vif par cadre au repos.
3. Pas de couleur seule pour porter une information : forme ou libellé en plus (rareté, état prêt, danger).
4. Tout écran se vérifie en 1920×1080 et à une autre taille d'interface, au clavier et à la manette.

## 6. Changer de style

Options > Jeu > Style d'interface. Sur l'accueil, l'écran se recharge aussitôt dans le style choisi ; en partie, au
hub ou au tutoriel, le style s'applique à l'écran suivant (jamais deux styles mélangés sur un même écran).

## 7. État de l'implémentation (2026-11-25)

Restylés : thème global (boutons, panneaux, cartes), HUD de combat (arche, vie, capacités, plaques), écran titre,
sélection du héros, bourse du Forgeron, faisceaux des balises. À faire ensuite : plaque de cœurs (vies), détail des
boutiques et écran du hub. À valider par Juan David : ensemble du style, couleur de la vie à mi-niveau (ivoire ici ;
vert sur la planche), densité des ornements.
