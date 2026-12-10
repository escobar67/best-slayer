---
status: draft
date: 2026-11-08
source: docs vision-du-jeu / gdd-best-slayer-v0 §3, design/gdd/vagues-et-apparitions.md
verified-by: —
---

# Arène procédurale (16)

> **Status**: Draft — conçu en session autonome le 2026-11-08, à valider par Juan David
> **Author**: Juan David + Claude (rôle : level-designer)
> **Palier**: Vertical Slice (génération simple) ; Alpha (seed partageable complète, PVP)
> **Implements Pillar**: Pilier 5 — Rejouabilité ; Pilier 2 — hasard maîtrisable (seed)

## Summary
La forme de l'arène, les obstacles, les emplacements de coffres, de points d'intérêt et de couloirs sont **générés à partir de la graine** de la partie (flux `arena`). Même graine ⇒ même arène. La génération est **déterministe, rapide (< 200 ms) et validée** : l'arène produite est toujours jouable (connexe, sans zone morte).

## Overview
Remplace l'arène carrée fixe (60 × 60 m) par une arène de taille voisine dont le **plan** est tiré dans une famille de gabarits (anneau, croix, deux salles reliées, arène ouverte avec piliers). Le générateur travaille sur une **grille logique 2 m** : cases `sol`, `mur`, `obstacle`, puis place les marqueurs (apparition des héros, anneau d'apparition d'ennemis, coffres, points d'intérêt). Un **validateur** rejette et retire une graine dérivée (jusqu'à 8 tentatives) si les règles échouent.

## Player Fantasy
**« Je ne connais pas cette arène, mais je la lis vite. »** Chaque partie a une géographie neuve et un couloir « à moi » à exploiter.

## Detailed Design

### Core Rules
1. **Entrée** : `arena_seed = derive(master, "arena")` (ADR-0007). Aucun autre générateur aléatoire.
2. **Gabarit** : tirage pondéré d'un gabarit ; paramètres (taille, rayon de piliers, largeur de couloirs) tirés dans leurs bornes.
3. **Zone de jeu** : surface jouable entre 1 400 et 2 400 m² ; arène inscrite dans 70 × 70 m maximum (budget perf, ADR-0012).
   **Arènes fixes** (dessinées à la main, sans graine : la Cour des Astres Morts, Le Radôme 12, La Fonderie) : jusqu'à 3 000 m² pour
   jouer à 4 en coop sans se gêner (demande de Juan David du 2026-11-24 ; la Cour fait déjà 2 916 m²), mêmes règles
   4b à 4e et 7. Le Radôme 12 : piste ronde de 60 m, `assets/data/arena_radome.json`, scène de test
   `src/levels/radome/radome_test.tscn`. La Fonderie (jouable depuis le 2026-12-03) : cour carrée de 48 m, deux socles bas,
   `assets/data/arena_fonderie.json`, scène de test `src/levels/fonderie/fonderie_test.tscn`, scène de partie
   `src/levels/fonderie/fonderie_arena.tscn`.
4. **Règles de validité** : (a) toutes les cases sol sont dans **un seul composant connexe** ; (b) largeur de passage ≥ 3 m (le héros + un Tank passent) ; (c) aucun cul-de-sac profond > 6 m sans objet ; (d) au moins 12 points d'apparition d'ennemis valides en anneau 9–22 m du centre ; (e) aucune case d'obstacle à moins de 1,5 m du point d'apparition du héros.
5. **Marqueurs** : héros (1 à 4 selon coop, symétriques si PVP), coffres (2 à 5), points d'intérêt (2 à 4 pour les événements, 15), couloirs de repli, zones de danger décoratives (sans dégâts en VS).
6. **Compatibilité IA** : un graphe de navigation est produit en même temps (cellules + voisinages) ; l'IA ennemie lit ce graphe plutôt que de raycaster.
7. **Visibilité** : les obstacles hauts ne cachent pas plus de 25 % du sol vu d'une caméra à la 3e personne (hauteur max 2,5 m, ou transparents hors axe).
8. **Seed partageable** (Alpha) : le code `BS-…` contient la graine maître ; l'arène, les mutateurs, les événements en découlent. Une version du générateur est ajoutée au code (`gen_version`) pour refuser les graines d'un autre générateur.

### States and Transitions
`Graine` → `Génération` (écran de chargement) → `Validation` (ok / retirage) → `Instanciation` (scènes, collisions, navigation) → `Jeu`. En PVP, les deux équipes reçoivent la même arène avec symétrie miroir.

### Interactions with Other Systems
Hasard (2) : flux `arena`. Vagues (11) : anneau d'apparition = cases valides. IA ennemie (10) : graphe de navigation. Événements (15) : emplacements. Gestion de partie (9) : instanciation au départ. Réseau (Alpha) : graine et `gen_version` diffusées. Performance (ADR-0012).

## Formulas
**F1 — Surface jouable** : `A = Σ cases sol × 4 m²` ∈ [1 400 ; 2 400].
**F2 — Connexité** : BFS 4-voisins depuis le point d'apparition ; `cases atteintes / cases sol = 1`.
**F3 — Largeur de passage** : distance au mur le plus proche ≥ 1,5 m sur le squelette (transformée de distance).
**F4 — Retirage** : `seed_k = derive(arena_seed, "retry:" + k)` pour `k ≤ 8`.

## Edge Cases
- 8 échecs : gabarit de secours « arène ouverte » (toujours valide) ; la partie est marquée `fallback` dans l'historique.
- Taille réduite pour la tranche rapide : surface × 0,6.
- Reprise après suspension : la graine suffit à régénérer ; le `gen_version` doit correspondre sinon la partie suspendue est refusée (comme `content_hash`).
- Coop : points d'apparition héros espacés ≥ 2 m.

## Dependencies
**Amont** : Hasard (2), Données (1), Gestion de partie (9). **Aval** : Vagues (11), IA (10), Événements (15), Réseau.
Chaque carte déclare ses **portes de vague** (`gate_points`, Vagues & apparitions R9b, 2026-12-02) : au bord de la piste, sur
sol plat, à ≥ 22 m du centre ; une nouvelle arène en déclare au moins 5.

## Tuning Knobs
Familles de gabarits, bornes de surface, largeur de passage, nombre de coffres/POI, `retries` — `assets/data/arena_gen.json`.

## Visual/Audio Requirements
Kit de modules (sol, murs, piliers) à l'échelle de 2 m ; ambiances par gabarit (direction artistique, hors périmètre MVP technique).

## Game Feel
Lisibilité d'abord : jamais d'obstacle qui piège la caméra ; les passages étroits restent rares et mémorables.

## UI Requirements
Écran de chargement affichant le code de graine ; minicarte (VS ou Alpha, à décider).

## Cross-References
`design/gdd/vagues-et-apparitions.md` (F6 anneau), `design/gdd/hasard-a-graine.md`, `docs/architecture/adr-0012-budget-de-performance.md`.

## Acceptance Criteria
| ID | Critère | Preuve |
|---|---|---|
| CA-01 | Même graine ⇒ même grille et mêmes marqueurs (hachage de la grille identique). | Logique |
| CA-02 | 1 000 graines : toutes valides (connexité, largeur, apparitions) ou retirées/secours. | Logique (batch) |
| CA-03 | Génération < 200 ms sur la machine cible. | Performance |
| CA-04 | `gen_version` différent ⇒ graine refusée avec motif. | Logique |
| CA-05 | Aucune case d'obstacle sur un point d'apparition héros. | Logique |

## Implémentation (2026-11-14, tâche de nuit, à valider par Juan David)
> **Écart avec ce GDD, signalé** : ce qui suit est une **première étape** et non le générateur à gabarits décrit plus
> haut. Le plan de l'arène reste le carré de 60 × 60 m ; seul le **relief** est tiré de la graine.
- `src/levels/arena/arena_layout.gd` (logique pure) : graine du relief = `derive(master, "arena")` (ADR-0007, sans
  consommer le flux partagé) ; 2–3 estrades à degrés, 1–2 bassins peu profonds, 2 socles drapés face à face, 2–4 fûts
  de colonnes brisées ; deux terrasses fixes (est, ouest). Même graine ⇒ même disposition (CA-01, testé).
- Règles appliquées : centre plat et dégagé sur 12 m de rayon ; passages ≥ 3 m entre éléments (règle 4 b) ; pentes
  ≤ 30° (estrades, terrasses et bords de bassin se gravissent à pied par le héros et les ennemis) ; obstacles à flanc
  droit ≤ 1,1 m (sautables, longés par les ennemis) ; ≥ 12 points d'apparition libres dans l'anneau 9–22 m (règle 4 d).
- Apparitions : seulement sur un sol plat au niveau de la cour (ni bassin, ni pente) — `arena_waves.json` >
  `spawn_ground_*`. Réglages du relief : `assets/data/arena_layout.json`.
- Non fait : gabarits (anneau, croix, deux salles), validateur de connexité et retirage, `gen_version`, graphe de
  navigation, coffres et points d'intérêt placés par le générateur.

## Historique des réglages de `assets/data/arena_maps.json`, `assets/data/arena_layout.json`, `assets/data/arena_radome.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`arena_maps.json` `_doc`** : Cartes proposées au lancement d'une partie (écran de lancement du menu principal, 2026-11-25). Chaque carte : scène de partie, textes (clés de traduction), moment de la journée affiché, et réglages de l'arène qui remplacent ceux de arena_waves.json pour cette carte (arena_overrides). arena_radius > 0 : arène ronde (apparitions et réapparitions dans ce disque, à 1,5 m du muret) ; boss_arena_edge : bord pour les boss qui raisonnent en carré (carré inscrit dans le disque) ; escape_margin : au-delà de arena_radius + escape_margin, un ennemi est derrière le muret (28,5 + 2,2 = 30,7 m, dans l'épaisseur du muret de 30 à 30,8 m) et il est ramené sur la piste. gate_points : portes des vagues de la carte (R9b, voir arena_waves.json > gates) ; Radôme : quatre portes à 25 m du centre, tous les 90°, dont l'entrée sud (porte du décor, +z) ; six avant l'avis extérieur du 2026-12-05. online : proposée en coop en ligne (sinon la coop en ligne joue la carte par défaut). time : moment de la journée de la carte, « day » ou « night » (demande de Juan David du 2026-11-23 : « le jour et la nuit dépendent de la map qu'on choisit avant chaque game ») ; il choisit l'éclairage de la Cour (arena_layout.json > lighting_jour et lighting_peint_jour le jour, src/levels/arena/arena_look.gd). cour_jour : la même Cour en plein jour (référence design/art/concepts/ambiance_jour_v1.png), scène arena_jour.tscn. Coop en ligne : l'hôte choisit la carte au salon et la transmet aux invités avec la graine (src/net/net_session.gd > setup.map, 2026-12-05) ; toutes les cartes y sont proposées. Logique : src/core/map_catalog.gd.
- **`arena_maps.json` `_doc_fonderie`** : La Fonderie (2026-12-03, bible d'art § La Fonderie) : cour carrée de 48 m (muret à 24 m du centre, arena_fonderie.json). arena_half_size 22,5 : apparitions et réapparitions à 1,5 m du muret (comme au Radôme) ; escape_margin 1,8 : au-delà de 24,3 m le centre de l'ennemi (rayon 0,45 m) est dans le muret ou derrière (collision de 24 à 28 m) et il est ramené ; un ennemi plaqué contre la face reste à 23,55 m (bug du 2026-12-04 : à 2,5, un ennemi enfoncé dans le muret n'était jamais ramené) ; boss_arena_edge 24 : la face du muret, comme dans la scène de test. respawn_probe : les points de réapparition de la grille (match_server.gd > safe_point) qui touchent un socle sont écartés. Portes : milieux des côtés à 22,5 m et diagonales à 22,6 m (au-delà de l'anneau d'apparition de 22 m), sur les dalles plates, loin des deux socles.
- **`arena_maps.json` `_doc_reverb`** : Réverbération par carte (audit point 65, 2026-12-04) : « reverb » de chaque carte, recopié sur l'AudioEffectReverb du bus Effets (default_bus_layout.tres, désactivé hors arène) par Audio.set_arena_reverb au chargement de l'arène (wave_manager.gd), coupé à sa sortie. Champs Godot de AudioEffectReverb : room_size 0..1 (taille de la salle), damping 0..1 (absorption des aigus : faible = métal qui sonne), spread 0..1 (largeur stéréo), hipass 0..1 (coupe le grave de la queue, garde les impacts nets), dry / wet 0..1 (son direct / réverbéré : wet ≤ 0,2 pour ne pas noyer les télégraphes P1), predelay_msec (écart avant la première réflexion, ms ; grand = grand volume), predelay_feedback 0..1. Cour : cour ouverte, queue courte et sombre ; Radôme 12 : grand dôme, la plus longue ; Fonderie : cour murée de métal, réflexions vives. Carte sans « reverb » : sèche. Valeurs de départ, à régler à l'oreille.
- **`arena_maps.json` `_doc_ambience`** : Boucle d'ambiance de chaque carte (audit AAA 2026-12-09, constat 15) : nom d'un événement de audio.json (amb_<arène>, boucle stéréo de 60 s sur le bus Ambiance), lancé en fondu par Audio.play_ambience au chargement de l'arène (wave_manager.gd) et coupé en fondu à sa sortie. Cour (nuit et jour) : vent bas, gouttes des bassins, rafales, rumeur de foule lointaine ; Radôme 12 : vent de montagne, bourdonnement d'appareils ; Fonderie : grondement de four, machines, marteaux au loin. Carte sans « ambience » : aucune.
- **`arena_maps.json` `_doc_reflection_probe`** : Sonde de reflets de chaque carte (audit du 2026-12-04, point 45 : ambiance plate, aucune sonde ; src/levels/arena/arena_probe.gd). Une ReflectionProbe capturée une fois (UPDATE_ONCE) au chargement de l'arène. size = boîte entière en m [x, y, z] (l'arène, ses murets et ses galeries) ; center = centre de la boîte ; origin_offset = point de capture par rapport au centre (vers 2 m du sol, hauteur des héros) ; intensity = force des reflets ; blend_distance = fondu au bord de la boîte ; box_projection = reflets recalés sur les murs de la boîte (cours carrées) ; interior false = le ciel reste dans la capture ; shadows = ombres dans la capture (coût payé une fois) ; ambient_mode « environment » = lumière ambiante tirée de la capture, différente selon l'orientation des surfaces (casse l'ambiance plate de la couleur unique ; « color » utilise ambient_color × ambient_energy, « disabled » garde l'ambiance de l'environnement) ; min_quality = qualité des effets minimale (0 bas, 1 moyen, 2 haut) : coupée en qualité basse. LightmapGI non posé : bake à faire dans l'éditeur sur GPU. SDFGI non activé : coût non mesurable ici (pas de Vulkan), à mesurer sur le PC de référence.
- **`arena_layout.json` `_doc`** : Relief de l'arène « Cour des Astres Morts » (GDD Arène procédurale, chantier 2026-11-14). Disposition tirée de la graine de la partie (flux dérivé « arena », sans consommer le flux partagé) : même graine = même arène. Distances en mètres, angles en degrés. Le centre (center_clear_radius) reste plat et dégagé ; tout relief se franchit à pied (pentes ≤ max_slope_deg) ou en sautant (obstacles bas).
- **`arena_layout.json` `_decor_colors`** : Teintes du décor de la Cour lues par src/levels/arena/arena_materials.gd. cloth : draperies (bannières, festons) en brun bordeaux éteint, saturation HSV ≤ 0,4 (audit du 2026-12-04, point 26 : les tentures rouge sombre saturé, #330E0F, concurrençaient les télégraphes ; le rouge est réservé au danger corps à corps, bible artistique §1). Test : tests/unit/levels/decor_reserved_red_test.gd.
- **`arena_layout.json` `_floor_wet_mask`** : Masque radial de l'humidité du sol de la Cour (audit 2026-12-04, point 15 ; bible §6 : centre mat ; src/levels/arena/floor_wet_mask.gd). Humidité effective = mix(min(floor_wet, center), floor_wet, smoothstep(inner, outer, r)), r en m depuis le centre : au plus center au milieu, floor_wet de l'éclairage au-delà de outer (périphérie, pied des terrasses). Vaut pour tous les rendus (peint, classique, jour, nuit).
- **`arena_radome.json` `_doc`** : Arène « Le Radôme 12 », version jour (planche design/art/PNG/arene_radome_12_jour.png, validée par Juan David le 2026-11-23). Plus grande que la planche (Ø 46 m) pour la coop à 4 sans se gêner : piste jouable de 60 m de diamètre, comme la Cour (54 × 54 m). Angles en degrés : 0 = est (+x), 90 = sud (+z, entrée et apparition des héros), 270 = nord (-z, le dôme). Distances en mètres. Logique : src/levels/radome/radome_layout.gd ; scène de test : src/levels/radome/radome_test.tscn.
- **`arena_radome.json` `_barriers`** : Couverts bas (blocs en béton type « jersey ») : hauteur ≤ 0,8 m pour ne jamais cacher un ennemi (GDD arène, règle 7) ; ils gênent la circulation, ils n'arrêtent pas les tirs. Centre libre sur center_clear m pour la mêlée à plusieurs. Anneau de 19 m : trois « portes » de deux blocs (3,6 m d'écart) où regrouper la horde pour les coups de zone ; anneau de 14 m : trois blocs seuls en alternance. Entre les portes et le muret, une bande d'environ 10 m pour tourner autour de la horde (relecture level design du 2026-11-24).
- **`arena_radome.json` `_look_aaa`** : Rendu « AAA » du décor détaillé (2026-11-27, radome_look.gd > apply_aaa). Grain signalé le 2026-11-27 : ssil false (rebond de lumière coupé, bruité) ; la pénombre du soleil (sun_soft_deg) ne joue qu'avec le lissage temporel (option TAA). Réglages : ombres (4 cascades, portée, opacité, pénombre du soleil), SSAO, SSIL, SSR (flaques), brouillard volumétrique éclairé (rayons du soleil), lueur et contraste (exposition commune : arena_grade.json > tonemap, audit point 46). Les effets coûteux ne s'activent qu'en qualité d'effets haute (options).
- **`arena_radome.json` `_decor_detail`** : Décor détaillé de la planche (phase 3, 2026-11-26, src/levels/radome/radome_decor.gd) : remplace les volumes gris sans toucher aux collisions. dome = taille et place du dôme de la planche (Ø ≈ diamètre de la piste, hauteur ≈ 0,74 × Ø), qui priment sur « dome » du blocage ; base_height et base_depth = anneau de bâtiments au pied du dôme. dome_frequency = subdivision de la sphère géodésique ; breach = brèche de panneaux arrachés (azimut en degrés dans le plan XZ autour du centre du dôme, 0 = est, 90 = sud ; demi-largeur ; élévations min et max) ; panel_gap, panel_thickness et strut = joint, épaisseur des plaques et charpente (m) ; rocks = rochers hors piste (repli sans modules) ; nature = rochers (dont boulders gros blocs au pied du muret sud), touffes et plaques de neige modélisés semés hors piste, jusqu'à outer m ; rock_moss et rock_frost = mousse et givre des rochers ; mountain_* = chaîne lointaine ; snow_line = altitude de la neige, snow_slope = pente au-delà de laquelle elle ne tient plus ; mountain_scale = étirement [horizontal, vertical] du fond modélisé ; annexes = place des annexes de la planche (décor seul, remplace celle du blocage). puddles.rough = rugosité de l'eau (normale aplatie dans la flaque) ; puddles.center, inner, outer = masque radial des flaques (audit 2026-12-04, point 15 ; bible §6 : centre mat, pas de reflet du boss au milieu) : au plus center au centre de la piste, amount au-delà de outer m (src/levels/arena/floor_wet_mask.gd) ; asphalt = normal_depth, detail_bias (niveaux de mip de flou des graviers) et speckle (part du contraste des graviers gardée) contre le scintillement. enabled false = blocage gris.

## Open Questions
1. Minicarte en VS ou en Alpha ?
2. Arène unique par partie, ou transformations en cours de partie (murs qui s'ouvrent après un boss) ?
3. Biome unique (v1) : combien de familles de décor faut-il avant de lancer la direction artistique ?
4. PVP : symétrie miroir ou rotation à 180° ?

## Historique des réglages de `arena_fonderie.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/arena_fonderie.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`_doc`** : Carte « La Fonderie » (biome 1, bible d'art § La Fonderie, moodboard/arene-industrielle.png), jouable depuis le 2026-12-03 (scène src/levels/fonderie/fonderie_arena.tscn, héritée de arena.tscn ; terrain src/levels/fonderie/fonderie_terrain.gd). Même géométrie que la scène de test src/levels/fonderie/fonderie_test.tscn : cour carrée de 48 × 48 m (face intérieure du muret à half = 24 m, 2 304 m², GDD Arène procédurale F1), deux socles bas et larges (0,6 m : sautables ; trop bas pour arrêter un tir, qui part à 1 m), remparts, machines et château en périphérie sans collision (fonderie_decor.gd). Réglages des vagues de la carte (arena_half_size, portes…) : arena_maps.json > maps > fonderie > arena_overrides.
- **`_wall`** : Muret de collision tout autour de la cour (hauteur en m, épaisseur en m ; face intérieure à half). Épaisseur 4 m (bug du 2026-12-04, ennemi coincé derrière le garde-corps) : à 1 m, un Faucheur repoussé fort (≥ 70 m/s) au milieu d'une mêlée plaquée au muret traversait la collision (mesuré : sorti à 29,5 m, dans l'alcôve). Le mur reste invisible ; derrière, le décor n'a pas de collision (piliers, alcôves jusqu'à half + 6,5).
- **`_plinths`** : Socles octogonaux (x, z du centre en m, rayon en m, hauteur en m) : 0,6 m de haut = sautables, ennemis les longent ; passages ≥ 3 m avec le muret et entre eux (GDD règle 4b).
- **`_grade_profile`** : Profil d'étalonnage commun de la carte (arena_grade.json > profiles, audit du 2026-12-04, point 13) : « fonderie » = la courbe de couleur du jour, avec une brume grise de ciel couvert (le bleu céleste du profil « day » délavait la cour).
- **`_alcoves`** : Éclairage des alcôves derrière les arcades (rendu AAA du 2026-12-07 ; moodboard/arene-industrielle.png : chaque alcôve est éclairée par son néon, on y lit la presse, les citernes, le mur du fond). Avant : fond et voûte presque noirs (#0A0B0E), lumière faible juste sous l'arc, alcôves vues comme des trous bleu nuit. back_color / back_roughness : fond et voûte ; light_* : une OmniLight3D sans ombre par travée (couleur, énergie, portée en m, atténuation, reflets, part dans le brouillard volumétrique) ; light_z : profondeur depuis la face du muret (m, la presse commence à 2,9 m) ; light_drop : descente sous le néon (m) ; neon_emission : éclat des tubes (au-delà du seuil de lueur, ils rayonnent). Présentation seulement, hors de la cour : rien de jouable n'en dépend.
- **`_sky`** : Ciel couvert de la Fonderie (rendu AAA du 2026-12-07, assets/shaders/fonderie_ciel.gdshader ; moodboard/arene-industrielle.png : plafond de nuages gris-bleu, horizon plus clair, trouée pâle côté soleil). Avant : dégradé uni (ProceduralSkyMaterial), un aplat au-dessus des remparts. Couleurs : zenith, horizon, cloud_lit (crêtes claires), cloud_dark (ventres), ground (sous l'horizon), sun_glow (halo voilé). cover : part du ciel couverte (0 à 1) ; cover_softness : douceur des bords ; cloud_scale : taille des nuages (plus grand = plus petits nuages) ; cloud_offset : variante fixe ; sun_strength : force du halo. La direction du soleil vient de lighting_peint > moon_rotation_deg. Clé absente = ancien dégradé.
- **`_relief`** : Relief de la pierre (rendu AAA du 2026-12-06 ; moodboard/arene-industrielle.png : dalles aux arêtes biseautées et usées) : src/levels/arena/stone_relief.gd pose ces réglages sur assets/shaders/stone_relief.gdshaderinc. floor = sol (fonderie_terrain.gd), stone = arcades et socles (fonderie_decor.gd). bevel_m : largeur du biseau des arêtes (m) ; bevel_strength : pente du biseau (0 = arêtes vives) ; warp : gondolage aléatoire de chaque dalle ou bloc ; grain_m / grain_strength : période (m) et force du grain fin ; stain_m / stain_dark : période (m) et assombrissement maximal des taches ; edge_wear : éclaircissement des arêtes usées. Présentation seulement : aucune collision n'en dépend.
- **`_floor`** : Sol PBR (rendu AAA, 2026-12-07 ; src/levels/arena/pbr_floor.gd, assets/shaders/pbr_floor.gdshader) : vraies textures CC0 (assets/textures/pbr/, licences dans LICENCES.md) à la place des aplats procéduraux. stone / metal = dossiers des jeux de textures (albedo, normal, rough, ao, height, metal en .jpg). stone_m = taille d'une répétition de la pierre (m) ; stone_normal_strength = force du relief ; center_contrast / edge_contrast = contraste des fissures et joints de la photo au centre (lisibilité des télégraphes) et en bordure, fondu de contrast_inner à contrast_outer m ; rough_min / rough_max = rugosité ramenée dans cet intervalle (mat, jamais plastique). tint × value = couleur finale, saturation = part de la couleur de la photo gardée (bible : décor désaturé, aucune couleur de danger) ; macro_variation = variation de ton à grande échelle, stain_dark = taches dans les creux, ao_strength = occlusion de la texture (ancrage). Suie au pied des murs : edge_offset (m au-delà de half), edge_width, edge_dark. Plaques de métal encastrées : grille de inlay_cell m, plaque de inlay_size m, part inlay_chance des cases, jamais dans le carré central de demi-côté inlay_clear_half (centre dégagé), joint sombre inlay_rim m ; dans chaque plaque, grille de passerelle (grate, répétée tous les grate_m m) au-dessus d'une fosse pit_color, entourée d'un cadre de plaque rouillée de grate_frame m ; metal_tint / metal_saturation = rouille éteinte, metal_metallic = part métallique gardée (le métal pur paraît noir sous un ciel couvert) (brune, jamais rouge). Eau en BORDURE seulement (audit point 15, bible : centre mat et lisible) : wet_amount humidité pleine, wet_center au centre, fondu de wet_inner à wet_outer m (distance en carré si wet_square) ; damp_* = sol humide, puddle_* = flaques dans les creux (niveau puddle_level ± puddle_spread selon le bruit d'humidité ; l'eau remplit les creux de la carte de hauteur) (puddle_rough bas = reflets nets de la sonde et du SSR). enabled false = ancien sol procédural.
- **`_lighting_peint`** : Rendu « peint » de la Fonderie (audit du 2026-12-04, point 13 : la carte passe par le pipeline commun de la Cour, src/levels/arena/arena_look.gd, via src/levels/fonderie/fonderie_look.gd). Mêmes clés que arena_layout.json > lighting_peint (moon_* = le soleil couvert) ; les clés de sol, de pierre et de bougies de la Cour sont sans objet ici. Ciel couvert du moodboard arene-industrielle.png. Éclairage chaud / froid (2026-12-05, note du rendu : « lumière bleue plate et uniforme ») : lumière principale chaude et basse (moon_*, moon_rotation_deg en degrés plongée / cap, ombres longues ; moon_fog_energy = rayons dans le brouillard volumétrique), lumière d'appoint froide sans ombre à l'opposé (fill_color, fill_energy, fill_rotation_deg ; qualité moyenne et plus), ambiance gris-bleu plus basse pour garder du contraste, brume de profondeur légère (fog_density, brouillard exponentiel) et brouillard volumétrique clair (l'ancien voile bleu à 0,004 noyait l'arène), centre sombre et mat (sol sec, lueur modérée), contre-jour et lumière du héros discrets, vignette légère. Qualité haute seulement : SSIL, SSR, brouillard volumétrique ; moyenne et plus : contre-jour et lumière du héros. Étalonnage par-dessus : arena_grade.json > profiles > fonderie (clé grade_profile). 2026-12-06 (rendu AAA, écart 1) : lumière principale moins orangée (#FFE0BE au lieu de #FFC890, qui virait au sépia avec les noirs francs du nouveau profil) et ambiance gris neutre un peu plus haute. Valeurs à valider en jeu par Juan David.
