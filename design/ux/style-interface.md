# Guide de style de l'interface — style « nouveau » (Céleste + Faille)

> **Statut : brouillon, maquette jouable du 2026-11-23. Non validé.** Tant que cette ligne n'indique pas « validé
> par Juan David », aucune autre session ne modifie les écrans d'interface. Le style classique reste disponible :
> Options > Jeu > Style d'interface > Classique.

Choix de Juan David du 2026-11-23 : menus en style **Céleste**, HUD de combat en style **Faille** raffiné, même cyan
et même typographie ; logo actuel conservé (le nom du jeu n'est pas définitif). Retour du même jour : les planches
sont une **inspiration**, pas un modèle à copier ; le thème céleste ne doit pas être mis partout.

Références : `design/art/concepts/ui_selection_celeste_v1.png`, `ui_menu_celeste_v1.png`, `ui_composants_celeste_v1.png`,
`ui_hub_celeste_v1.png`, `ui_forge_celeste_v1.png`, `ui_hud_faille_organique_v1.png`.

## 1. Principe

Sobre d'abord, céleste par touches. Les surfaces sont sombres et mates, le texte ivoire, les coins coupés ; le cyan
n'apparaît que sur ce qui est actif (survol, focus, recharge prête) et en un seul reflet discret par cadre. Pas
d'étoiles, de constellations ni de fêlures qui traversent les cadres.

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

## 4. Composants

- **Bouton** : rectangle aux coins coupés (haut gauche et bas droit plus marqués), liseré ivoire ; au survol, liseré
  et halo cyan avec un reflet sur le bord du haut ; appuyé, fond cyan sombre.
- **Entrée de menu principal** : texte seul au repos ; au survol ou au focus, bandeau sombre teinté de cyan qui
  s'estompe vers les deux bouts, filets haut et bas, un petit losange de chaque côté.
- **Panneau** : même découpe que le bouton, fond plus sombre, un reflet cyan droit sur le liseré du haut.
- **Plaque du HUD** : éclat d'obsidienne (contour légèrement ébréché, découpe propre à chaque plaque), un filet cyan
  à l'intérieur du bas.
- **Capacités** : losanges ; la recharge assombrit un secteur et un trait de la couleur de la capacité fait le tour.
- **Compteur d'éliminations** : légende « Éliminations » au-dessus d'un grand nombre sur trois chiffres.

## 5. Règles de lisibilité

1. Tout texte du HUD reste lisible sur le décor le plus clair de l'arène : fond de plaque à 88 % minimum et ombre
   portée sous le texte.
2. Un seul élément cyan vif par cadre au repos.
3. Pas de couleur seule pour porter une information : forme ou libellé en plus (rareté, état prêt, danger).
4. Tout écran se vérifie en 1920×1080 et à une autre taille d'interface, au clavier et à la manette.

## 6. Changer de style

Options > Jeu > Style d'interface. Sur l'accueil, l'écran se recharge aussitôt dans le style choisi ; en partie, au
hub ou au tutoriel, le style s'applique à l'écran suivant (jamais deux styles mélangés sur un même écran).

## 7. État de la maquette (2026-11-23)

Restylés : thème global (boutons, panneaux, onglets, champs, barres), HUD de combat, écran titre, sélection du héros,
bandeau de la forge. Hérités du thème sans retouche : forge, pause, options, marchand, fin de partie, hub, tutoriel.
À valider par Juan David : ensemble du style, couleur de la vie à mi-niveau (jaune proche de l'or des récompenses),
nombre sur trois chiffres, menu principal sans cases.
