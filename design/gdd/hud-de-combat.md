---
status: reverse-documented
source: src/ui/hud.gd, src/ui/health_bar_3d.gd, assets/shaders/health_bar.gdshader
date: 2026-11-08
verified-by: Juan David
---

# HUD de combat

> **Reverse-documented from implementation**, puis étendu : généré par `/design-system` (rétro-documentation) à partir de
> `hud.gd` (barre de vie, XP, niveau, recharges, vague, kills, objets, bannières, écrans de fin) et `health_bar_3d.gd`,
> le 2026-11-08, complété en mode lean (décisions par défaut en Questions ouvertes). Quand ce document et le code ne sont
> pas d'accord, ne pas supposer que le document est l'exigence.

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean)
> **Last Updated**: 2026-11-12 (R7 : verrou des écrans de fin, décision de Claude en session autonome, à valider)
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 1 — Facile à prendre en main (l'essentiel se lit d'un coup d'œil)

## Summary

Le HUD montre en permanence ce qui sert à décider **en combat** : vie, recharges (dash, compétence), jauge d'ultime, XP et
niveau, vague et chrono. Il reste **en bas et dans les coins** pour laisser le centre aux télégraphes. Au-dessus des
ennemis : barres de vie (et affixes d'Élites) ; en haut : barre de boss. Le reste (objets possédés, stats détaillées) est
sur une touche **Tab** (tableau de bord) pour ne pas encombrer l'écran.

## Overview

Le HUD est une couche d'interface (CanvasLayer) qui écoute les signaux du héros local, des Vagues, des Boss, de Gestion de
partie et des Objets. Il n'a aucune logique de jeu : il affiche. En coop, il ajoute les portraits des alliés. Il partage
le budget de lisibilité du Feedback : rien d'opaque au centre de l'écran.

## Player Fantasy

« Je sais où j'en suis sans quitter l'action des yeux. » Un regard en bas de l'écran suffit : vie, dash prêt, lame prête,
ultime presque plein.

## Detailed Design

### Core Rules

1. **Disposition** (1920×1080, mise à l'échelle) :
   - *Bas centre* : barre de vie (avec valeur), sous elle la barre d'XP et le niveau ; à droite les icônes **Dash (Maj)**,
     **Compétence (clic droit)**, **Ultime (E)** avec recharge circulaire et touche affichée (suit le remappage).
   - *Haut centre* : numéro de vague, type de vague spéciale, temps restant de la vague ; chrono de partie à côté.
     Pendant un boss : barre de boss (nom, marqueurs de phase, jauge de déséquilibre) à la place.
   - *Haut gauche* : compteur de kills, série de kills (killstreak) et bonus actifs avec leur durée.
   - *Haut droite* (coop) : portraits des alliés avec vie, niveau, état (mort, réapparition + temps).
   - *Bas gauche* : relances restantes et **offres en attente** (multijoueur : « Offre ×2 [Tab/clic] »).
   - *Bas droite* : réapparitions restantes (solo, ex. ♥ ×2).
2. **Le centre reste libre** : seul le réticule discret et les messages d'alerte y apparaissent. Les **annonces** (vague,
   boss, événement, transformation, 2 s) sont un bandeau court en haut, sous la vague, sur la plaque commune du HUD
   (audit visuel du 2026-12-03 : « VAGUE 1 » en 84 px au centre écrasait l'action ; réglages `hud.json > banner`).
   **Aide des touches** : en haut à gauche, sur la plaque commune, écrite d'après les liaisons et la disposition du
   clavier (AZERTY : Z Q S D), seulement pendant les premières parties du profil et 25 s au plus
   (`hud.json > controls_hint`).
   **K.O. du héros local** (décision de Juan David, 2026-11-26) : les icônes de compétences, le nom de la compétence et
   le compteur de croissants s'effacent en fondu (`hud.json > ko_skill_bar`, 0,25 s) pour laisser voir le corps filmé
   par la caméra de mort ; ils reviennent en fondu (0,35 s) à la réapparition ou à la relève. La vie, l'XP, le niveau
   et le décompte de réapparition restent affichés.
   **Réticule = viseur fixe type AAA** (décision de Juan David du 2026-12-02, qui remplace le curseur flottant posé
   devant le héros : « pas un grand fan du tout du viseur […] le viseur doit être fixe ») : au centre exact de l'écran,
   un point et quatre traits ivoire cernés de noir, le même pour tous les héros ; il s'écarte un instant à chaque
   attaque, et quatre coins l'entourent quand un ennemi est dessous. Tous les coups partent vers lui, en hauteur aussi
   (Contrôleur du héros, règle 5). Masqué pendant les plans cinématiques, la pause, le K.O. et l'écran de fin ; option
   « Viseur » (Options > Jeu). Réglages `hud.json > aim_cursor > crosshair`.
   Jamais un cercle au sol (réservé aux télégraphes ennemis), jamais une couleur de lecture (rouge, vert, orange,
   bleu, violet, or).
3. **Barres au-dessus des ennemis** (existe) : visibles seulement quand l'ennemi a été touché ou est Élite ; affixe d'Élite
   au-dessus ; marques de Rouille du Fantassin sous la barre. Leur largeur à l'écran suit la perspective mais reste entre
   58 et 104 px pour un écran de 1080 px de haut (×1,3 pour un Élite) : un ennemi au premier plan ne couvre plus la mêlée
   et un ennemi lointain garde une barre lisible (2026-11-23).
4. **Tableau de bord (Tab, maintenu)** : objets possédés avec rareté et nombre d'exemplaires (remplace la liste texte
   actuelle), stats finales du héros, graine de la partie. En solo, le jeu continue (pas de pause).
5. **Alertes** : vie < 30 % → bord de l'écran rouge qui pulse ; recharge prête → petit flash de l'icône (une fois).
6. **Lecture des changements** : la barre de vie montre la perte en deux temps (partie perdue en blanc qui fond en 0,4 s) ;
   les gains d'XP font briller la barre.
7. **Écrans de fin** (existe) : *Victoire* / *Défaite* avec temps, kills, niveau, vague atteinte, cause (ex. « Temps écoulé »),
   boutons **Rejouer** (Entrée) et **Hub** (Échap). Les boutons ne répondent qu'après un court **verrou** pendant lequel
   l'écran apparaît en fondu, puis tant que le joueur martèle une touche (avec un plafond) : saut et « valider »
   partagent Espace / A, un appui lancé en combat ne doit pas relancer la partie avant qu'on ait vu le bilan. Seul
   l'écran de fin réagit à Entrée / Échap. Une seule fin par partie ; aucune offre d'amélioration après la fin.
   **Récapitulatif** (2026-12-02, décision de Claude en mission autonome, à valider par Juan David) : à droite du bilan,
   « D'où viennent vos dégâts » (dégâts du joueur local regroupés par pièce de SON kit, nommée comme dans le jeu, plus
   une ligne par effet d'objet suffixée « (objet) », au plus 6 lignes, le reste dans « Autres coups ») et « Objets
   décisifs » (3 au plus : d'abord ceux dont l'apport est mesuré et pèse ≥ 5 % des dégâts — leurs propres coups, ou la
   pièce qu'un augment renforce —, puis par rareté, exemplaires et ordre de ramassage ; rareté écrite en toutes lettres).
   Classement par l'étiquette du coup (`hud.json > end_recap`) ; caché sans dégât mesuré (invité réseau).
8. **Mise à l'échelle et options** : taille du HUD 75 – 125 %, opacité 50 – 100 % ; textes lisibles à 1080p sur un écran de 24".
9. **Un seul cadre, un seul lexique** (audit visuel du 2026-12-03) : toutes les plaques du HUD viennent de
   `UiTheme.hud_plate` / `CelestePlate` (même fond à 88 %, même filet ivoire, même étoile d'angle ; l'accent seul change :
   or pour les offres, couleur du joueur pour les alliés). On écrit « Éliminations », jamais « Kills », dans le HUD,
   les bilans et les textes d'objets.
10. **Lisibilité des couleurs** : vie vert jade `#4CB88A` (et non plus vert franc, trop proche du vert acide des tirs) → ivoire → rouge (l'ivoire remplace le jaune doré, trop proche de l'or des
   récompenses, 2026-11-23) ; jamais l'information par la couleur seule (formes, icônes, chiffres).

### Interactions with Other Systems

| Système | Données affichées | Sens |
|---|---|---|
| Combat (5), Héros (9) | Vie, recharges, jauge d'ultime, marques | → HUD |
| XP & niveaux (7) | XP, niveau | → HUD |
| Objets (8), Écran d'amélioration (26) | Relances, offres en attente, objets possédés | ↔ HUD |
| Vagues (11), Boss (12) | Vague, type, temps ; barre de boss, déséquilibre | → HUD |
| Gestion de partie (6) | Chrono, réapparitions, bonus actifs, série, écrans de fin | → HUD |
| Contrôleur (3), Profil (21) | Touches remappées affichées ; taille et opacité du HUD | → HUD |
| Feedback (24) | Alertes, budget de lisibilité | ↔ |

## Formulas

**F1 — Couleur de vie** : ratio `r = PV / PV_max` ; vert jade si r > 0,6, ivoire si 0,3 < r ≤ 0,6, rouge si r ≤ 0,3 (+ pulsation du
bord de l'écran sous 0,3).

**F2 — Affichage des recharges** : `remplissage = 1 − restant / total` (existant) ; une compétence « en vol » (lame) affiche
l'icône pleine et barrée tant qu'elle n'est pas revenue.

## Edge Cases

- **Plusieurs montées de niveau d'un coup** : le niveau affiché suit le vrai niveau ; les offres s'empilent (compteur).
- **Boss + vague spéciale** : la barre de boss a la priorité en haut centre.
- **Très grand nombre d'objets** (inventaire illimité) : le tableau de bord défile et regroupe par rareté.
- **Résolutions 16:10 / 21:9** : ancrage aux coins, rien de coupé.
- **Écarts avec le code actuel** : pas de jauge d'ultime, de chrono, de temps de vague, de série, de bonus actifs, de
  réapparitions, de barre de boss, de portraits d'alliés ni de tableau de bord ; liste d'objets en texte ; touches non
  affichées ; pas de réglages de taille/opacité ; barre ennemie toujours visible.

## Dependencies

**Amont (GDD écrits)** : Combat (5), Héros (9), XP (7), Objets (8), Vagues (11), Boss (12), Gestion de partie (6), Profil (21), Feedback (24).
**Aval** : Écran d'amélioration (26), Tutoriel & accessibilité (VS).

**Interface proposée** : scène `CombatHUD` abonnée aux signaux ; aucune lecture directe d'état autre que le héros local.

## Tuning Knobs

| Réglage | Valeur | Plage |
|---|---|---|
| Seuil d'alerte de vie | 30 % | 20 – 40 % |
| Fonte de la vie perdue | 0,4 s | 0,2 – 0,8 |
| Taille / opacité du HUD | 100 % / 100 % | 75 – 125 / 50 – 100 |
| Affichage des barres ennemies | après coup ou Élite | toujours / après coup |
| Largeur des barres ennemies à l'écran (`feedback.json` > `hero_readability.bar_size`) | 58 – 104 px à 1080p, Élite ×1,3 | min 40 – 80, max 80 – 160 (plus grand : barre qui couvre la mêlée ; plus petit : illisible de loin) |
| Récapitulatif de fin (`hud.json` > `end_recap` : `max_sources`, `max_items`, `min_item_share`) | 6 / 3 / 5 % | 4 – 8 / 1 – 4 / 2 – 15 % (plus de lignes : l'écran déborde ; seuil plus bas : un effet anecdotique passe devant un légendaire) |
| Curseur de visée (`hud.json` > `aim_cursor`) | taille 1,3, trait 3,5 px, contour noir 90 %, opacité 0,7 / 0,95 au finisher / 0,25 bloqué, distance = portée × 0,9 (Fantassin), 0,8 (Brèche), 1 (Sévère, Demain-9) | taille 1 – 1,8 (plus grand : il couvre la mêlée ; plus petit : on le perd en mouvement), opacité au repos 0,5 – 0,8 |
| Verrou des écrans de fin (`hud.json` > `end_screen_lock`, `_quiet`, `_max`) | 0,8 s / 0,35 s / 2,5 s | 0,3 – 1,5 / 0,2 – 0,6 / 1,5 – 4 (plus court : relances accidentelles ; plus long : attente ressentie) |

## Visual/Audio Requirements

Cadres sobres façon métal peint, icônes lisibles en silhouette ; l'ultime prêt a un liseré orange animé. Sons courts pour
« recharge prête » (discret) et « ultime prêt » (marqué).

## Game Feel

Le HUD doit se faire oublier : on le lit en périphérie. Aucun élément ne doit clignoter sans raison.

## UI Requirements

Ce document est lui-même l'exigence d'UI ; maquettes à produire avant implémentation (UX).

## Cross-References

`design/gdd/heros-et-competences.md`, `design/gdd/boss-scriptes.md`, `design/gdd/gestion-de-partie.md` (fin, réapparitions),
`design/gdd/ecran-d-amelioration.md`, `design/gdd/feedback-et-juice.md`.

## Acceptance Criteria

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1 | **Étant donné** une partie en cours, **quand** on prend une capture à 1080p, **alors** vie, XP, niveau, 3 icônes avec touches, vague, chrono et kills sont visibles aux emplacements décrits. | Visuel — capture |
| CA-02 | R2 | **Étant donné** une capture en pleine vague, **quand** on mesure le tiers central de l'écran, **alors** aucun élément de HUD opaque n'y figure (hors bannière temporaire et réticule). | Visuel — capture |
| CA-03 | F1, R5 | **Étant donné** PV à 61 %, 45 %, 25 %, **quand** on lit la barre, **alors** vert, ivoire, rouge, et pulsation du bord à 25 %. | Logique — `test_hp_color.gd` |
| CA-04 | F2 | **Étant donné** la lame en vol, **quand** on lit l'icône, **alors** elle est pleine et barrée ; à son retour, la recharge s'affiche. | Logique — `test_skill_icon.gd` |
| CA-05 | R1 | **Étant donné** l'ultime remappé sur F, **quand** le HUD s'affiche, **alors** l'icône indique F. | Logique — `test_hud_keys.gd` |
| CA-06 | R4 | **Étant donné** 12 objets, **quand** on maintient Tab en solo, **alors** le tableau de bord les liste par rareté avec les exemplaires, et le jeu n'est pas en pause. | Intégration — `test_dashboard.gd` |
| CA-07 | R1 boss | **Étant donné** l'arrivée d'un boss, **quand** il apparaît, **alors** la barre de boss remplace la zone de vague et affiche les marqueurs de phase et la jauge de déséquilibre. | Visuel — capture |
| CA-08 | R7 | **Étant donné** une défaite par temps écoulé, **quand** l'écran de fin s'affiche, **alors** il indique « Temps écoulé », temps, kills, niveau, vague, et Entrée relance une partie. | Intégration — `test_end_screen.gd` |
| CA-08b | R7 | **Étant donné** une partie finie où la Lame boomerang a fait 75 % des dégâts du joueur, **quand** l'écran de fin s'affiche, **alors** le récapitulatif montre « Lame boomerang » en tête avec 75 %, et chaque objet décisif porte sa rareté en toutes lettres. | Intégration — `tests/integration/ui/end_recap_server_test.gd` |
| CA-09 | R3 | **Étant donné** un Faucheur jamais touché, **quand** on le regarde, **alors** pas de barre ; après un coup, sa barre apparaît ; un Élite a toujours sa barre et son affixe. | Logique — `test_enemy_bar_visibility.gd` |

## Open Questions

1. Mini-carte au MVP ? (proposition : non, arène unique et lisible ; à revoir avec l'Arène procédurale)
2. Afficher les dégâts par seconde du joueur dans le tableau de bord ?

## Historique des réglages de `hud.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de `assets/data/hud.json` ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`ability_accent/_doc`** : Accent des icônes compétence et ultime (audit du 2026-12-04, point 18) : couleur du héros (hero_roster.gd > COLORS), ou ivoire neutre de l'interface si elle tombe dans un code réservé de la bible § 4 (couleurs de feedback.json : numbers, sparks, telegraph, flash). Tombe dans un code : les deux couleurs ont une saturation ≥ min_saturation et des teintes à moins de hue_margin_deg degrés. Une couleur de héros peu saturée (blanc argenté) est toujours gardée.
- **`banner/_doc`** : Annonces (vague, boss, événement, transformation ; audit visuel du 2026-12-03, axe 3) : bandeau court en haut sous la vague, sur la plaque commune du HUD, au lieu d'un titre de 84 px au centre. top_px : haut du titre à 1080p ; title_px / sub_px : tailles du titre et du sous-titre ; pad_px : marge de la plaque autour du texte ; pop_scale : grossissement à l'apparition (1 = aucun).
- **`announce/_doc`** : File des annonces (audit complet du 2026-12-04, point 41 : elles s'écrasaient au centre) : au plus max_visible lignes empilées en bande haute (gap_px entre deux), max_pending en attente ; la plus prioritaire en haut, une plus prioritaire chasse la dernière ligne quand la bande est pleine. top_px : haut de la première ligne à 1080p hors boss ; boss_top_px : sous la barre de vie du boss. kinds : priorité et durée (s) par genre ; title_px / sub_px facultatifs (ramassage plus petit). boss_card_px : hauteur réservée à la carte-titre du boss (hud_boss_show.gd), posée à boss_top_px. fade_s : fondu de sortie ; pop_s : durée du grossissement d'entrée (banner > pop_scale).
- **`controls_hint/_doc`** : Aide des touches en haut à gauche (audit visuel du 2026-12-03 : la retirer après le tuto) : lignes de tutorial.json > keys, touches lues dans les liaisons. Affichée seulement si le profil a joué moins de max_matches parties ; s'efface après show_s secondes, en fade_s secondes. top_px : haut de la plaque à 1080p.
- **`ability_icon/_doc`** : Icônes de capacités (audit du 2026-12-04, point 39) : secondes restantes en entier au centre de l'icône tant qu'il reste plus de seconds_min_s s (rien en dessous) ; pourcentage de l'ultime pendant la charge, halo net quand il est plein. seconds_px / percent_px : tailles du texte à 1080p (16 px minimum).
- **`aim_cursor/_doc_crosshair`** : Viseur fixe type AAA (décision de Juan David du 2026-12-02, remplace le curseur flottant ; src/ui/hud_aim_cursor.gd) : point (dot_px) et quatre traits (tick_px, écart gap_px, épaisseur width_px, à 1080p × size × taille du HUD) au centre exact de l'écran ; s'écarte de spread_px à chaque attaque, tient spread_hold_s puis revient en spread_back_s ; un ennemi sous le viseur ET à portée du coup de base du héros (+ target_margin_m ; rayon plafonné à target_range_m) fait apparaître quatre petits coins (demi-côté target_px, trait target_width_px, opacité target_alpha, fondu target_fade_s) ; hors portée le viseur reste neutre. alpha : opacité ; outline_px / outline_alpha : liseré sombre fin (retour de Juan David du 2026-12-02 : « beaucoup trop épais et pas assez discret »). color, outline_alpha, size, fade_s et enabled ci-dessous valent pour lui ; option « Viseur » dans Options > Jeu. Les autres clés (formes par héros) ne servent plus qu'à aim_preview.
- **`aim_cursor/_doc`** : Curseur de visée discret (GDD HUD de combat R2, idée retenue par Juan David le 2026-12-02) : posé là où part le prochain coup (direction de la caméra, portée du héros × distance_mult, à height m du sol), forme propre à chaque héros (arc = entaille pleine du Fantassin, brackets, crescent = croissant de lune plein, chevron). Au finisher : forme doublée ou resserrée, finisher_scale, alpha_finisher ; Brèche se place au point de convergence de ses remparts (finisher_at_convergence). alpha_blocked : Sévère sans croissant prêt. size : taille du glyphe (1 = dessin de base à 1080p) ; width_px : épaisseur du trait à 1080p. smooth_k (1/s) et snap_px : lissage à l'écran. fade_s : fondu d'apparition. Option « Curseur de visée » dans Options > Jeu.
- **`end_recap/_doc`** : Récapitulatif de fin de partie (src/ui/end_recap_model.gd) : à quelle pièce du kit revient chaque coup, d'après l'étiquette du coup (DamagePacket.tag). Une étiquette absente de « pieces » et d'« item_tags » compte dans « other ». « item_tags » : étiquette -> effet spécial d'objet (loot_items.json > special), le coup est crédité à l'objet qui porte cet effet.
- **`team_signal/_doc`** : Signal de coop (idée retenue par Juan David le 2026-12-02, src/ui/hud_signals.gd) : un appui sur « Signal » marque ce que vise le centre de l'écran. Ennemi à moins de enemy_pick_px du centre (px à 720p), sinon objet (autel, marchand, portail, stèle, butin) à moins de object_pick_px, sinon point du sol visé (ralliement), à max_range_m au plus. Un signal par joueur, effacé après lifetime_s (fondu fade_s) ou à la mort de l'ennemi marqué ; un toutes les cooldown_s au plus (chez l'hôte aussi). Dessin : glyph_px (rayon à 720p), cadre en coins autour de l'ennemi marqué (largeur = bracket_aspect × hauteur), pop et pop_s (grossit à l'apparition), au-dessus de la barre de vie (above_bar_m), des objets (object_height_m), des boss (boss_height_m), fanion à rally_height_m au-dessus du point visé ; étiquette « J2 · 15 m » (numéro du joueur, distance dès show_distance_from_m, distance_font_px) ; pastille au bord de l'écran edge_radius_px, edge_inset_px plus près du centre que les portes de vague. bound_m : position refusée par l'hôte au-delà. sound : événement de audio.json.
- **`boss_stagger/_doc`** : Jauge de déséquilibre du boss sous la barre de vie (audit point 40) : width_px × height_px à 1080p, libellé « ◆ DÉSÉQUILIBRE » (hud.desequilibre) en label_px à gauche. Remplissage ivoire (UiTheme.IVORY, l'or est réservé aux récompenses) ; pendant l'étourdissement : blanc pur et « ÉTOURDI ! » (hud.etourdi).
- **`boss_bar/_doc`** : Barre de vie du boss (2026-12-03). Remplissage pendant l'entrée : fill_share × intro_time du boss. Traîne de dégâts : attend trail_hold s puis rejoint la vie à trail_speed (part de barre / s). Couleurs : vie, traîne claire, fond.
