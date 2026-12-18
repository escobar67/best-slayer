# Art Bible: Best Slayer

> **Status**: Draft (moodboard = intention, pas un verrou ; héros 1 validé le 2026-11-09) — rédigée le 2026-11-08 par Claude (mode lean) à partir de la vision de l'auteur (game-concept.md,
> réponses du 2026-11-07) ; toutes les sections sont à valider par Juan David.
> **Moteur** : Godot 4.7 (Forward+). **Production** : visuels assistés par IA + outils gratuits (Blender, Krita, GIMP).

## 0. Ambiance du jeu (décision de Juan David, 2026-12-07)

> **Une ambiance à comprendre, pas une liste d'éléments à copier.** Juan David : c'est la DA du **jeu**, pas d'une
> arène ; le moodboard mélange volontairement des choses différentes. Cette section donne le ton ; elle prime sur
> l'ancienne direction « ferraille terne » des sections 1, 2, 6 et 9 quand elles divergent.

**Les 4 piliers (mots de Juan David, 2026-12-07)** : **Dark Fantasy**, **Magie**, **Cyberpunk**, **style League of Legends**.

**Sources d'ambiance** : `design/art/da-jeu/` (cité gothique lumineuse, rue sombre sous la pluie, planche de splash arts
LoL) et le moodboard (`moodboard/`, dont `arene-industrielle.png` pour la composition de La Fonderie).

**Ce qu'on doit ressentir :**
- **Épique et dramatique** : un monde ancien et immense, des héros qui y entrent comme dans un splash art.
- **Contraste ombre / lumière** : des zones sombres et riches, percées de lueurs magiques ou technologiques qui guident
  l'œil. La lumière raconte quelque chose.
- **Mystère et mélange** : le vieux monde (pierre, gothique, ruines) et quelque chose de plus récent ou d'étrange
  (machines, énergie, néons) cohabitent sans qu'on sache tout expliquer.
- **Matière et finition** : rendu peint et détaillé, qualité « illustration de champion » ; jamais du low-poly brut
  (« pas un Megabonk »).

**Planche de direction (2026-12-09, audit AAA constat 5)** : `design/art/planche-direction.md` et son image
`production/qa/evidence/direction-artistique-2026-12-09/planche-direction.jpg` fixent, pour tout le jeu : **gothique
cuivré, vapeur, néons ; rendu détaillé façon LoL, lueurs fortes** ; palette (monde désaturé, lueurs en bordure,
couleurs réservées), matières (rugueuses et mates, émissif réservé), rapport réalisme / peinture **70 / 30**,
proportions, **accent de couleur par héros** et règles de **silhouette sur fond sombre** (contre-jour d'accent qui
n'éclaire que le héros). Elle prime sur les sections 1, 3, 5 et 6 quand elles divergent. Les 4 héros sur modèles
Tripo sont la version retenue (PR 254, 256-258, 261).

**Direction artistique globale (VALIDÉE par Juan David le 2026-12-14, avec les 4 recommandations A-D)** :
`design/art/direction-artistique.md` fait foi pour tout ce qui n'est pas un héros (monde, ennemis, boss, lumière,
interface) : les 3 couches de l'image, une paire de lumière chaude / froide par arène, matières, ennemis « machines de
la Fonderie », vraies ombres portées au sol, règles chiffrées. Planche :
`production/qa/evidence/da-globale-2026-12-14/planche-da-globale.jpg`. Les sections 1, 2, 6 et 9 ci-dessous sont
réécrites dans cette direction (l'ancienne « ferraille peinte » est retirée).

**Ce qui ne change pas** : la lisibilité en combat passe avant tout. Le centre de l'arène reste lisible pour les
télégraphes (pas de reflets ni de couleurs de danger au sol à cet endroit) et les couleurs de danger (section 4) restent
réservées aux dangers.

## 1. Visual Identity Statement

**« Un vieux monde gothique éteint, que la magie et les machines rallument par endroits : chaque silhouette se lit en
un coup d'œil, chaque lumière veut dire quelque chose, chaque danger a sa couleur. »** (2026-12-14)
Quand un choix visuel hésite, on tranche pour la **lisibilité en combat** d'abord, le **caractère** ensuite, le détail en
dernier.

Principes qui en découlent :
- **Lisibilité > réalisme** : formes simples et contrastées, détail concentré sur les visages, les armes et les points faibles.
- **Le danger est codé** : rouge corps à corps, vert tir, orange feu/explosion, bleu foudre, violet faille, or récompense.
  Ces couleurs sont **réservées** et n'apparaissent pas en grand dans les décors.
- **Trois couches** (direction-artistique.md § 2) : le monde (≈ 70 %, sombre, mat, désaturé), les lueurs d'ambiance
  (≈ 20 %, petites touches fortes au bord), le jeu (≈ 10 %, seul vraiment saturé). Le plus vif de l'écran est toujours
  du gameplay.
- **Sérieux en surface, sarcastique dans les détails** : un monde dur et ancien, mais des panneaux absurdes, des affiches
  ironiques et des héros qui ont l'air de s'en moquer.

## 2. Mood & Atmosphere

| État | Ambiance | Lumière | Palette dominante | Énergie |
|---|---|---|---|---|
| **Hub** | Atelier chaleureux, refuge entre deux carnages | Chaude, lampes orangées, néons sci-fi cassés | Bruns, cuivre, cyan doux | Calme, détendu |
| **Arène (début)** | Ruine gothique où la magie et les machines brûlent encore | Une clé froide (lune, ciel), un contre-jour chaud, des lueurs locales au bord ; paire chaude / froide propre à l'arène | Pierre et fer sombres, lueurs de la paire de l'arène | Tension montante |
| **Arène (fin de partie)** | Chaos, fumée, étincelles | Ciel qui s'assombrit, éclairages d'effets dominants | Désaturé, effets saturés au premier plan | Frénétique |
| **Boss** | Duel épique | Contre-jour, halo derrière le boss | Couleur propre à chaque boss | Héroïque |
| **Victoire** | Triomphe ironique | Lumière dorée | Or, blanc chaud | Euphorie |
| **Défaite** | Chute, humour noir | Désaturation, vignette | Gris, rouge sombre | Retombée (jamais déprimant) |

Règle : plus la partie avance, plus **le décor se désature** pour que les effets de gameplay ressortent.

## 3. Shape Language

- **Héros** : silhouettes très reconnaissables **en ombre chinoise à 64 px de haut** ; une forme dominante par héros
  (Fantassin Consumé : épaulière asymétrique + lame boomerang en croix dans le dos). Proportions stylisées LoL : mains,
  armes et épaules légèrement exagérées, tête un peu plus grande que réaliste.
- **Ennemis** : la forme dit le rôle.
  - Corps à corps : formes **pointues / en avant** (Faucheur : dos voûté, bras en lame).
  - Tireurs : formes **rondes / gonflées** avec un orifice visible (Tireur : cuve à bouche).
  - Tanks : formes **carrées / larges** (Tank : bouclier rectangulaire plus large que lui).
  - Kamikazes : petits, **ronds**, avec un élément qui grésille (Pétard : mèche sur la tête).
- **Boss** : 3 à 5 fois la taille d'un héros, silhouette en **triangle** stable avec un point faible lumineux.
- **Décors** : formes **cassées et diagonales** (ruines, poutres tordues), mais un **sol plat et dégagé** au centre de
  l'arène ; aucune forme du décor ne doit ressembler à un télégraphe.
- **Interface** : rectangles biseautés (plaques de métal), coins coupés à 45°.

## 4. Color System

| Rôle | Couleur | Hex indicatif | Usage |
|---|---|---|---|
| Danger corps à corps | Rouge | `#E0331F` | Télégraphes, cercles d'apparition mêlée, vie basse |
| Danger à distance | Vert acide | `#6CFF4F` | Orbes, cercles de tireurs, Tireur |
| Feu / explosion | Orange | `#FF8A1F` | Pétard, sol en feu (l'Emprise et l'ultime du Fantassin sont passés au turquoise le 2026-11-25) |
| Foudre | Bleu électrique | `#3FA8FF` | Dégâts foudre, affixe Instable |
| Énergie du Fantassin | Turquoise | `#40F2D9` | Son énergie qui le consume : entailles, lame, Emprise, ultime. Plus vert et plus pâle que la foudre ; à garder distinct en jeu |
| Faille | Violet | `#9B4DFF` | Dégâts faille |
| Récompense | Or | `#FFC93C` | Légendaire, victoire, sauvetage |
| Décor (base) | Gris-bleu, rouille, mousse (à revoir selon l'ambiance, section 0) | `#4A5560`, `#8C5A3C`, `#5E6E45` | 70 % de l'image ; centre de combat sombre et peu saturé, lueurs permises en bordure |

Raretés (cadre + couleur, jamais la couleur seule) : commun gris `#9AA0A6`, rare bleu `#3D7BFF`, super rare violet `#A35BFF`,
épique magenta `#FF3FA4`, légendaire or `#FFC93C`, unique arc-en-ciel animé.

Règles : les couleurs de danger ne dépassent jamais 5 % de la surface du décor ; tout code couleur a un **doublon de forme**
(daltonisme) ; contraste du texte d'interface ≥ 4,5:1.

## 5. Character Design Direction

- **Archétype du héros 1 — le Fantassin Consumé** (identité changée le 2026-11-25, décision de Juan David : la rouille
  est abandonnée) : soldat que son propre pouvoir dévore, façon Viego (*League of Legends*). Une énergie turquoise fissure
  sa peau, son épée et ses lames ; il dévore l'énergie de ce qu'il frappe (passif « Emprise »). Armure sombre patinée,
  cape déchirée, regard blasé ; épée large et lames boomerang croisées, fissurées de turquoise ; posture prête, un peu nonchalante.
- **Concept validé (2026-11-09)** : `design/art/concepts/chr_fantassin_turnaround_face_dos.png` (référence officielle). Silhouette
  élancée et athlétique (choix de l'auteur, proportions plutôt réalistes) ; épaulière blanche asymétrique sur l'épaule gauche ;
  moitié droite du visage et bras marqués de fissures d'énergie turquoise ; deux lames boomerang en V croisées dans le dos ;
  cape en bandes rigides turquoise ; grande épée dont la lame est fissurée de turquoise ; armure sombre patinée, laiton.
  La planche des profils (`…_profils.png`) est **inversée** (épaulière du mauvais côté) : ne pas l'utiliser pour la 3D.
  Énergie des héros : turquoise ; à vérifier en jeu qu'elle ne se confond pas avec le bleu de la foudre.
- **Distinguer les héros** : chaque héros a une **silhouette** et une **couleur d'accent** propres ; jamais la même arme
  principale. Accents (planche du 2026-12-09, `heroes/<id>.json > look > accent`) : Fantassin turquoise `#40F2D9`,
  Brèche lilas pâle `#B9A0F0`, Sévère cuivre rosé `#EDAA8A`, Demain-9 argent froid `#DCE6F5`. Un accent n'a jamais à
  la fois la teinte et la saturation d'une couleur réservée (§ 4). L'ancienne liste par rôle (Combattant orange,
  Rempart bleu acier…) est abandonnée : elle prenait des couleurs réservées.
- **Matière commune des héros** : textures Tripo ramenées dans la même lumière (`look` : `tint`, `saturation`,
  `brightness`, `roughness_scale`, `metallic_scale`) ; liseré d'accent par contre-jour (`feedback.json > hero_accent`).
  Liseré du matériau (`look > rim`) : rim × (1 − rim_tint) ≤ 0,1 ; celui de Godot ignore l'angle de la lumière et
  couvre tout un modèle rugueux, sinon le héros vire au blanc (Demain-9, 2026-12-10). Valeur retenue : rim 0,3, rim_tint 1.
- **Cosmétiques** (VS) : changent matériaux et couleurs secondaires, **jamais la silhouette** ni la couleur d'accent du rôle.
- **Niveau de détail** : 3 niveaux — silhouette (lisible de loin), formes secondaires (armure, armes), détails (visage,
  rivets) visibles seulement en gros plan (hub, Vestiaire).
- **Animation** : anticipation et relâchement exagérés (style SSBU), images-clés fortes, écrasement-étirement sur les
  actions (déjà présent).

## 6. Environment Design Language

- **Monde** : un ancien royaume gothique éteint ; une technologie étrange y est greffée (machines rondes, tubes, câbles,
  lignes de lumière fines) et la magie y brûle encore. Trois familles de formes : gothique vertical et pointu, machines
  rondes et cylindriques, tech en lignes fines (direction-artistique.md § 5).
- **Lumière** : une paire chaude (vieux monde : feu, forge) / froide (étrange, tech : lune, énergie) par arène ; ombres
  jamais noires ; pas de barres de lumière blanche pure ; néons saturés au loin seulement (§ 3 et § 6 du même document).
- **Ombres au sol** : héros, ennemis et boss projettent une vraie ombre portée, nette et lisible depuis la caméra de
  jeu, avec la forme du personnage (lumière principale de l'arène). Pas de tache ronde sous les pieds : Juan David
  l'a refusée le 2026-12-14 (« pas digne d'un jeu AAA »).
- **Arène du biome 1 — « La Fonderie »** : cour d'une forteresse transformée en usine ; sol de dalles et de grilles,
  bord de l'arène en remparts et carcasses de machines, quelques obstacles bas au milieu (couvert pour casser les tirs).
- **Lisibilité au sol** : centre **mat, sombre et peu texturé** pour que les cercles et télégraphes ressortent ; pas de flaques
  rouges, vertes ou orange au sol.
- **Hub — « L'Atelier »** : intérieur chaleureux, établis, mannequins, grande porte blindée vers l'arène.
- **Narration environnementale** : affiches et panneaux sarcastiques (« Zone sans danger depuis 0 jours »).

## 7. UI/HUD Visual Direction

> **État au 2026-12-18.** Cette section remplace l'ancienne direction (« ferraille », puis « astrale » Cinzel + Inter,
> puis style Céleste v2). Référence détaillée : `design/ux/style-interface.md`. La Fonderie n'est qu'**une** arène :
> l'interface n'a pas d'identité de forge.

- **Style « sobre »** (demande de Juan David du 2026-12-14, « ultra kitsch » → refonte, PR 403) : cadres droits en verre
  sombre mat, filet fin de 1 px, barre d'accent sur un bord pour l'état actif. Aucune étoile, arc, constellation,
  losange ni halo. Le seul saturé de l'écran est du gameplay. Le style classique reste dans Options > Jeu.
- **HUD en écran** (pas diégétique), centre de l'écran vide ; filets à la couleur froide de l'arène (choix D du
  2026-12-14 dans `direction-artistique.md`) ; en multijoueur on garde le HUD solo et on allège seulement ce que le PvP
  ajoute autour.
- **Typographie** (choisie par un agent DA extérieur, 2026-12-14) : **Cormorant** pour les titres, noms de héros et de
  boss ; **Source Sans 3** pour tout le reste (boutons, descriptions, chiffres). Marcellus SC, Barlow, Cinzel et Inter ne
  sont plus utilisées. Crédits et licences : `assets/ui/fonts/CREDITS.md`.
- **Fiche v3** (`hud.json > forged_hud.enabled`) : pause (`pause_sheet.gd`), level-up, forge (`forge_sheet.gd`, onglets
  Arme et Objets), accueil. Rareté lue par la couleur **et** le libellé **et** la forme du cadre ; l'Unique garde une
  lumière multicolore qui fait le tour de la carte. Textes ≥ 20 px dans la forge.
- **Icônes peintes** (Gemini, détourées, 128 px) : héros, voies de forge, familles d'augments (`assets/ui/v3/`,
  `assets/ui/cards/`), mutations (`forge_mut_*.png`), monnaies (`assets/ui/astral/res_*.png`), esquive. Recette :
  détourage par luminance, recadrage, carré. Lisibles à 32 px.
- **Animations d'interface** : rapides (≤ 0,15 s), skippables, respectent les réglages d'accessibilité.
- **Noms** : jamais de blague dans les noms d'augments et d'objets ; titres de cartes sur une ligne.
- **Bannières** : texte très gros et court.

## 8. Asset Standards

| Élément | Norme |
|---|---|
| Modèles 3D | glTF 2.0 (`.glb`), échelle 1 unité = 1 m, origine aux pieds, axe avant −Z (convention Godot) |
| Budget de polygones | Héros 15 – 25 k tris ; ennemi 5 – 10 k ; boss 30 – 50 k ; élément de décor 0,5 – 5 k au centre, jusqu'à 20 k pour une pièce maîtresse de bordure (arche, presse) — à vérifier contre le budget de perf (ADR-0012) |
| Textures | Peintes à la main (albédo dominant, peu de spéculaire), PNG source → import VRAM compressé ; 2048 px héros/boss, 1024 px ennemis, 512 – 1024 px décor ; texel density ~512 px/m |
| Matériaux | `StandardMaterial3D` en rendu peint façon League of Legends (décision de Juan David, 2026-11-13) : textures peintes, éclairage doux, léger liseré de lumière, **ni aplats toon ni contour noir** ; émissif réservé aux points faibles et effets |
| Effets | Particules GPU Godot ; textures d'effets en niveaux de gris teintées par code (couleurs de la section 4) |
| Interface | PNG/SVG, conçue pour 1920×1080, mise à l'échelle |
| Audio (rappel) | OGG Vorbis (voir GDD Sons) |
| Nommage | `snake_case` : `chr_fantassin_rouille.glb`, `enm_faucheur.glb`, `bos_contremaitre.glb`, `env_fonderie_rempart_01.glb`, `vfx_ring.png`, `ui_icon_skill_boomerang.png` |
| Dossiers | `assets/models/{characters,enemies,bosses,environment}/`, `assets/textures/`, `assets/vfx/`, `assets/ui/`, `assets/audio/` |
| Visuels générés par IA | Utilisés comme **concepts et bases** ; chaque asset final est retouché pour respecter silhouette, palette et normes ci-dessus ; outil et droits d'usage commercial notés dans `assets/CREDITS.md` |
| Performance | 60 i/s sur RTX 4060 en 1080p avec 60 ennemis + effets ; ombres dynamiques limitées à la lumière principale |

## 9. Reference Direction

Sources d'ambiance du jeu (2026-12-07, direction validée le 2026-12-14) : `moodboard/` (dont `arene-industrielle.png`),
`design/art/da-jeu/` (cité gothique lumineuse, rue néon sous la pluie, splash arts LoL), concept v2 de la Fonderie
futuriste (cuivre ambré). On en prend la façon d'utiliser la lumière, pas des objets à copier.

| Référence | Ce qu'on prend | Ce qu'on ne prend pas |
|---|---|---|
| **League of Legends** (style des champions, Heartsteel) | Rendu peint, proportions exagérées, lisibilité des sorts au sol, énergie des skins | La surcharge de détails des skins les plus récents |
| **Super Smash Bros. Ultimate** | Impacts (arrêt sur image, éjection), silhouettes lisibles, animations exagérées | Le côté coloré enfantin |
| **Fortnite** | Matériaux simples et propres, lisibilité de loin | La palette très saturée et cartoon |
| **Rocket League** | Clarté des effets en multijoueur, retours visuels des actions | — |
| **Hades** | Hub vivant, couleurs de danger nettes, interface élégante | La vue isométrique (nous sommes en 3ᵉ personne) |

« Je ne veux pas un Megabonk » : on évite l'esthétique low-poly brute et les écrans saturés de projectiles illisibles.
