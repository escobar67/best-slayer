# Planche de direction artistique (2026-12-09)

> Audit AAA du 2026-12-09, constat 5 (« Direction artistique éclatée »). Direction validée par Juan David : **gothique
> cuivré, vapeur, néons, rendu détaillé façon League of Legends, lueurs fortes** ; mots-clés dark fantasy, magie,
> cyberpunk. Le moodboard (`moodboard/`, `design/art/da-jeu/`) est une **ambiance**, pas des éléments à copier.
> Les 4 héros sur leurs modèles Tripo sont la version retenue (PR 254, 256-258, 261).
>
> Image : `production/qa/evidence/direction-artistique-2026-12-09/planche-direction.jpg`, régénérée par
> `python3 tools/art/planche_direction.py production/qa/evidence/direction-artistique-2026-12-09 apres <sortie>`
> à partir des captures de jeu (`tools/qa/capture_direction_heros.gd`). Ce texte fait foi ; l'image l'illustre.

## 1. Palette

| Famille | Couleurs | Règle |
|---|---|---|
| **Monde** (≈ 70 % de l'image) | nuit ardoise `#1E2633`, pierre d'ombre `#3A3F4A`, pierre pâle `#8B848A`, cuivre `#B87333`, cuivre patiné `#6E4A2E`, vapeur `#9AA4AE`, ciel rose lointain `#F0BAAD` | Désaturé ; le centre de l'arène reste sombre et mat. Relevé sur les sources d'ambiance (couleurs dominantes de la cité gothique, de la rue sous la pluie et de l'arène industrielle). |
| **Lueurs du décor** | néon froid `#2FE0D0`, néon rose `#E05AA8`, flamme de brasero `#FFB366` | En bordure de piste et au loin seulement ; petites surfaces, fortes intensités (c'est ce qui guide l'œil). |
| **Réservées** | rouge `#E0331F`, vert acide `#6CFF4F`, orange `#FF8A1F`, bleu `#3FA8FF`, violet `#9B4DFF`, or `#FFC93C` | Dangers et récompenses (bible § 4) ; jamais en grand dans le décor ni comme accent saturé d'un héros. |
| **Accents des héros** | voir § 5 | Une par héros. |

## 2. Matières

- Pierre, cuivre, laiton, cuir, tissus lourds : **rugueux et mats** (rugosité ≥ 0,7 en moyenne). Le métal se lit par le
  liseré et par ses arêtes claires, pas par un reflet miroir.
- **Émissif** réservé aux fissures d'énergie, gemmes, néons, braseros et effets.
- Les 4 héros Tripo partagent une matière commune (bloc `look` de chaque héros) : `roughness_scale` / `metallic_scale`
  sur leurs cartes cuites, `tint` (teinte commune légèrement chaude, la lumière du monde) et `brightness` (valeur de
  la texture ramenée dans la même plage pour les 4).

## 3. Rapport réalisme / peinture

**70 / 30** : volumes, proportions et matières crédibles (les modèles Tripo), lumière et couleurs **dirigées comme une
illustration** (splash art) : une lumière clé, un contre-jour, des lueurs qui racontent quelque chose. Ni aplats toon,
ni contour noir ; les ombres ne sont jamais noires (bleu nuit).

## 4. Proportions

Héros de 1,8 à 2,1 m ; tête un peu forte, épaules, mains et armes exagérées de 10 à 20 % (stylisé LoL) ; une forme
dominante par héros, lisible en ombre chinoise à 64 px de haut (bible § 3). Boss 3 à 5 fois un héros ; ennemis :
silhouettes du brief (Faucheur pointu, Tireur rond à orifice, Tank large et carré, Pétard petit et rond à mèche).

## 5. Accent de couleur par héros

Porté par le **liseré** (contre-jour d'accent, `src/vfx/hero_accent.gd`) et par les effets du héros. Règle : un accent
n'a jamais à la fois la teinte (à moins de 25°) et la saturation (> 0,45) d'une couleur réservée ; quand la teinte
voisine une couleur réservée, l'accent est **pâle**. Vérifié par `tests/unit/vfx/hero_accent_test.gd`.

| Héros | Accent | Pourquoi |
|---|---|---|
| Fantassin Consumé | turquoise `#40F2D9` | Son énergie (bible § 4), déjà validée ; distincte du bleu foudre. |
| Brèche | lilas pâle `#B9A0F0` | Rappelle sa Faille sans prendre le violet saturé réservé aux dégâts de Faille. |
| Sévère | cuivre rosé `#EDAA8A` | La braise royale en version pâle : chaude, mais ni orange feu ni rouge corps à corps. |
| Demain-9 | argent froid `#DCE6F5` | Son blanc argenté (choix du 2026-11-22). |

Les couleurs de kit (`hero_roster.gd > COLORS` : traînes, effets) ne changent pas ici : Brèche (violet de Faille) et
Sévère (feu) gardent leurs effets ; à revoir avec Juan David si l'on veut aligner les effets sur ces accents.

## 6. Silhouette sur fond sombre

- Le héros est la chose **la plus claire de son voisinage** : son bord est plus clair que le fond qui l'entoure
  (contraste du bord > 0, mesuré par `tools/qa/mesure_reperage_heros.py`).
- Contre-jour d'accent derrière le héros, vu de la caméra ; il n'éclaire **que** le héros (calque de rendu propre),
  jamais le sol, les ennemis ni le décor.
- Sol central mat et sombre, sans couleur réservée ; pas de lueur de décor derrière le héros au centre.
- En coop, le contour de couleur du joueur (`player_outline.gd`) s'ajoute ; il ne remplace pas l'accent.

## 7. Ce qui reste à refaire dans cette direction (constat 5)

Ennemis (même famille de formes, matières de cette planche), boss, rhabillage du Radôme et de la Fonderie (la Cour est
la référence), splash art du menu (montre un autre héros dans un autre rendu).
