# Direction artistique globale — Best Slayer

> **Statut : VALIDÉE par Juan David le 2026-12-14** (« je valide la DA avec tes recommandations ») : choix A, B, C et D
> du § 11 tranchés comme recommandé. Il a ajouté : **ombres au sol des personnages, boss et ennemis** (§ 6).
> Prolonge, sans les remplacer : `art-bible.md` § 0 (ambiance) et § 4 (couleurs réservées), `planche-direction.md`
> (héros, 2026-12-09). En cas d'écart, ce document tranche pour **tout ce qui n'est pas un héros** (monde, ennemis,
> boss, lumière, interface) ; la planche du 2026-12-09 reste la règle des héros.
> Sources : `moodboard/` (dont `arene-industrielle.png`), `design/art/da-jeu/` (cité gothique, rue néon, splash arts
> LoL), concept v2 de la Fonderie futuriste (cuivre ambré, `/mnt/project-files/decor-tripo/concept-fonderie-futuriste-v2-2026-12-07.png`).

## 1. L'idée en une phrase

**« Un vieux monde gothique éteint, que la magie et les machines rallument par endroits — et chaque lumière veut dire
quelque chose. »**

Le moodboard est une ambiance, pas une liste d'objets : on n'impose ni néons, ni vapeur, ni cuivre partout. Ce qui
est commun à toutes les images, c'est **la façon dont la lumière est utilisée** : un monde sombre et riche, des
lueurs rares et fortes qui guident l'œil, un rendu peint et détaillé. C'est ça qu'on rend systématique.

Les 4 piliers de Juan David, traduits en règles visibles :

| Pilier | Ce qu'on voit dans le jeu | Ce qu'on évite |
|---|---|---|
| **Dark fantasy** | Pierre gothique, ogives, flèches, ruines, nuit ou ciel bas ; formes verticales et pointues | Le château de conte propre, le soleil de midi |
| **Magie** | Lueurs qui ne viennent d'aucune lampe : Faille, énergie des héros, runes, braseros froids | La magie « paillettes » partout ; les auras permanentes sur tout |
| **Cyberpunk** | Technologie greffée sur le vieux monde : câbles, tubes, lignes de lumière fines, panneaux, machines rondes | Les villes de verre et d'acier, le néon en grands aplats |
| **Style LoL** | Rendu peint (70 % réalisme / 30 % illustration), silhouettes franches, lumière dirigée comme un splash art | Le low-poly brut, le toon à contour noir, le photoréalisme gris |

## 2. Les 3 couches de l'image (la règle qui unifie tout)

Toute image du jeu se lit en trois couches. Chaque couche a son budget de surface, de saturation et de luminosité.

| Couche | Surface | Saturation | Luminosité | Contenu |
|---|---|---|---|---|
| **1. Le monde** | ≈ 70 % | Basse (≤ 0,35) | Basse à moyenne | Pierre, fer, sol, ciel, ennemis au repos |
| **2. Les lueurs d'ambiance** | ≈ 20 % | Moyenne | Forte, mais en petites touches | Forges, lampes, fenêtres, néons, lune, liserés de cuivre |
| **3. Le jeu** | ≈ 10 % | Forte | La plus forte | Héros, télégraphes, tirs, effets, récompenses |

Conséquences :
- **Le plus saturé et le plus lumineux de l'écran est toujours du gameplay.** Si une lueur du décor est plus vive
  qu'un télégraphe, c'est le décor qui baisse.
- **Hiérarchie des valeurs** (du plus lisible au moins lisible) : héros > dangers > ennemis > bord de l'arène > sol central.
- Les lueurs d'ambiance vivent **au bord et au loin** ; le centre de l'arène reste sombre, mat et dégagé (règle
  inchangée).

## 3. Palette

**Couche 1 — Monde** (reprend la planche du 2026-12-09) : nuit ardoise `#1E2633`, pierre d'ombre `#3A3F4A`, pierre
pâle `#8B848A`, fer noirci `#2E2B2A`, cuivre patiné `#6E4A2E`, vapeur `#9AA4AE`.

**Couche 2 — Lueurs : une paire chaude / froide par arène.** C'est la signature de chaque lieu, toujours dans les
mêmes rôles : le **chaud** = le vieux monde qui brûle encore (feu, forge, bougie) ; le **froid** = l'étrange ou la
technologie (lune, énergie, néon).

| Arène | Chaud (vieux monde) | Froid (étrange / tech) | Ciel |
|---|---|---|---|
| La Fonderie | cuivre ambré `#E8A25A` | blanc lunaire `#D8E4F0` | nuit nuageuse, lune |
| Cour des Astres Morts | flamme de brasero `#FFB366` | cyan pâle `#7FE3DA` (fissures) | orage nocturne |
| Radôme | soleil rasant doré `#F2D29A` | contre-jour froid `#7C8CC4` | crépuscule doré (choix de Juan David du 2026-12-14, profil `radome_crepuscule`) |
| Arène PvP / futures | à choisir dans la même logique | | |

Les néons saturés du moodboard (magenta `#E05AA8`, cyan `#2FE0D0`) : **au loin seulement** (enseignes, silhouettes de
ville), jamais à moins de 15 m du centre, pour ne pas concurrencer la Faille (violet) et le Fantassin (turquoise).

**Couche 3 — Réservées** (bible § 4, inchangé) : rouge corps à corps, vert acide tirs, orange feu/explosions, bleu
foudre, violet Faille, or récompenses. **Jamais en grand dans le décor, jamais sur le corps entier d'un ennemi.**

## 4. Matières

| Matière | Rugosité | Comment elle se lit | Où |
|---|---|---|---|
| Pierre gothique | 0,8 – 1,0 | Arêtes claires, creux sombres, mousse ou suie désaturée | Murs, sol, arches |
| Fer noirci | 0,7 – 0,85 | Presque noir, arêtes usées gris acier ; prend le liseré | Machines, ennemis, grilles |
| Cuivre et laiton patinés | 0,55 – 0,7 | Brun-vert terni au repos, **seules les arêtes** brillent ambre | Tuyaux, cerclages, liserés |
| Tissus, cuir, bois | 0,85 – 1,0 | Couleurs profondes, sans brillance | Tentures, capes, établis |
| Énergie | émissif | Fines lignes et cœurs lumineux, jamais de grandes plaques | Fissures, runes, cœurs des machines |

Règle d'or : **le métal se lit par ses arêtes et par le liseré, pas par un reflet miroir.** Aucune surface
« plastique » (rugosité < 0,4) hors effets.

## 5. Formes

- **Monde** : vertical et pointu (ogives, flèches, contreforts) ; les machines greffées sont **rondes et
  cylindriques** (cuves, tuyaux, anneaux) ; la tech se dessine en **lignes fines** lumineuses. Trois familles de
  formes qui se reconnaissent sans couleur.
- **Sol central** : plat, grandes dalles calmes ; aucune forme qui imite un télégraphe ; pas de cercle plat au sol
  (règle du 2026-12-10).
- **Ennemis** : la forme dit le rôle (Faucheur pointu, Tireur rond à orifice, Tank large et carré, Pétard petit et
  rond à mèche, Fissureur massif et rocheux). Tous appartiennent à la même famille : **machines de la Fonderie**, fer
  noirci et cuivre patiné (§ 7).
- **Boss** : 3 à 5 fois un héros, silhouette en triangle, un point lumineux qui dit où frapper.

## 6. Lumière

Une scène = **une clé, un contre-jour, des lueurs locales** (comme un splash art).
- **Clé** : la lumière froide de la paire (lune, ciel), assez douce, qui donne la forme.
- **Contre-jour** : la lumière chaude de la paire, au bord de l'arène, qui détache les silhouettes du fond.
- **Lueurs locales** : forges, braseros, néons, en petites sources fortes, au bord.
- **Ombres jamais noires** : bleu nuit dans la Cour et au Radôme ; à la Fonderie, noirs francs mais pas bouchés
  (profil validé le 2026-12-07).
- **Ombres au sol** (demande de Juan David, 2026-12-14) : héros, ennemis et boss projettent une **vraie ombre portée**
  de la lumière principale, assez nette pour lire la silhouette depuis la caméra de jeu. Une tache ronde sous les pieds
  (Decal) a été essayée puis refusée par Juan David : « pas digne d'un jeu AAA ». Jamais de faux substitut.
- **À bannir** : les barres de lumière blanche pure façon tube d'atelier (elles « font bureau » et sont la chose la
  plus blanche de l'écran) ; l'éclairage plat sans direction.
- Fin de partie : le monde se désature encore, les effets restent vifs (bible § 2, inchangé).

## 7. Ennemis : la famille « machines de la Fonderie »

Constat actuel (captures du 2026-12-11 au 2026-12-13) : les modèles Tripo arrivent avec des textures de saturation et
de teinte différentes (Faucheur rouge sang, Tank vert-brun, Pétard brun chaud). En horde, cela fait une **masse
rouge-brune** : le rouge du corps des Faucheurs concurrence le rouge des télégraphes et les ennemis se confondent
entre eux.

Proposition :
- **Corps** : ramenés dans la matière commune — saturation de la texture réduite, teinte fer froid commune, comme les
  héros l'ont été le 2026-12-09. La variété (acier, suie, bronze…) reste, mais dans le même registre.
- **Couleur de rôle seulement là où ça menace** : lame du Faucheur, bouche du Tireur (vert), mèche du Pétard (orange),
  veines du Fissureur (orange) ; le Tank n'a pas de couleur de danger, ses cerclages de laiton ambre le signalent.
- **Liseré** : un peu plus marqué et neutre, pour que la silhouette se détache du sol sombre (la forme d'abord).
- L'Élite garde sa règle (taille + liseré, pas d'or).

## 8. Interface

**Validé le 2026-12-14 (choix D) et appliqué** : l'interface « sobre » (verre sombre mat, filet fin, Cormorant + Source
Sans 3) prend le **froid de l'arène en cours** pour ses filets de HUD, et un liseré cuivre pâle pour les titres et le
bouton principal. Guide complet : `design/ux/style-interface.md`. L'ancienne interface « astrale » (Cinzel + Inter)
n'est plus la base.

## 9. Planche d'essai (preuve de la direction)

Sujet : la horde à La Fonderie, vue de la caméra de jeu (couche 1 « ennemis » du § 7), avant / après.
Capture : `tools/qa/capture_da_horde.gd` (Forward+), images dans `production/qa/evidence/da-globale-2026-12-14/`.
Réglages essayés : `enemies.json > look` (saturation, teinte, liseré communs aux ennemis), voir la PR.

## 10. Lisibilité : les règles chiffrées

1. Couleurs réservées : ≤ 5 % de la surface du décor (inchangé), 0 % au centre.
2. Le point le plus lumineux du décor à moins de 15 m du centre est moins lumineux que le télégraphe le plus faible.
3. Corps d'ennemi : saturation moyenne ≤ 0,35 ; la couleur de rôle n'occupe que la partie qui menace.
4. Héros : son bord est plus clair que le fond qui l'entoure (planche du 2026-12-09, mesuré par
   `tools/qa/mesure_reperage_heros.py`).
5. Toute couleur de danger a un doublon de forme (daltonisme).

## 11. Choix tranchés par Juan David (2026-12-14 : les 4 recommandations)

- **A. Paire de lumière** : une paire chaude/froide **par arène** (recommandé : chaque lieu a sa signature) ou une seule
  paire pour tout le jeu.
- **B. Néons saturés** (magenta, cyan) : **au loin seulement** (recommandé) ou bannis.
- **C. Ennemis** : corps ramenés dans la matière commune (recommandé, planche § 9) ou textures Tripo telles quelles.
- **D. Interface** : filets à la couleur froide de l'arène (recommandé) ou bleu céleste partout comme aujourd'hui.

## 12. Déploiement proposé (après validation, un lot = une PR)

1. Ennemis (matière commune, couleur de rôle localisée) — prêt, c'est la planche.
2. Boss : même matière commune, point lumineux de faiblesse. **Fait le 2026-12-14** : `bosses.json > <boss> > model`
   (saturation 0,45 à 0,65, teinte quasi neutre) ; le doré et l'orange vif des corps disparaissent, les lueurs
   (gueule, cœur, fourneau) restent saturées. Captures `boss-<boss>-avant/apres.jpg`.
3. Lumière des arènes : paire chaude/froide de chaque arène, retrait des barres blanches (avec le fil « graphismes »,
   qui tient l'éclairage).
4. Interface : couleur froide de l'arène sur les filets.
5. Art bible : sections 1, 2, 6, 7 et 9 réécrites dans cette direction (l'ancienne « ferraille peinte » retirée).
