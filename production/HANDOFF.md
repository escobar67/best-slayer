# Journal de passation — Claude ↔ Codex

> À lire au début de chaque session, à mettre à jour à la fin. Règles : `AGENTS.md`.

## Version de référence
- `main` = la version la plus avancée (4 héros, modèles/animations, forge, augments, arène La Fonderie).
  Depuis 2026-11-11 : la fusion Claude/Codex est la base commune ; intégration gameplay Codex issue de `5d291cc`.
  L'ancien `main` est gardé dans `backup/main-avant-fusion` (f33f8ad) : ne pas l'utiliser pour travailler.
- **État du dépôt distant** : intégration Codex fusionnée et poussée sur `origin/main` à `052a143` le 2026-11-11 ; ce journal accompagne la publication, sans réécriture d'historique.
- Ne plus travailler sur `claude/dev-2026-11-10*`, `claude/dev-2026-11-11`, `claude/reprise-2026-11-09` :
  anciennes lignes, déjà intégrées ou abandonnées.

## Fait

- 2026-11-18 (Claude, même branche `claude/2026-11-18-modeles-boss`, PR #44) : **refonte complète des quatre boss**
  à la demande de Juan David (« Les boss sont encore trop simplistes, redesign-les complètement, attaques etc. »).
  Ses réponses : rester sur la direction visuelle du jeu (pas de panthéon ni d'histoire imposée), tout réinventer
  côté attaques, les quatre d'un coup. Les identifiants et les noms sont conservés. Cette entrée **remplace** les
  modèles, les attaques et les sons décrits dans l'entrée suivante (même PR) ; `boss_model.gd`, l'outil de capture et
  le correctif de `finish()` restent valables.
  - Modèles : `tools/blender/build_bosses.py` appelle `boss_contremaitre.py`, `boss_mere_crachat.py`,
    `boss_grand_recycleur.py`, `boss_astrarique.py` (+ `boss_astrarique_base.py`) ; formes dans `boss_forge.py`,
    accessoires dans `boss_props.py`. Sortie : `assets/models/bosses/bos_<id>_rig.glb` (Contremaître 15 348
    triangles, Mère-Crachat 12 706, Grand Recycleur 14 816, Astrarique 11 174) et
    `assets/models/bosses/props/bos_prop_{hook,egg,cube,saw,weight}.glb`. Boss 3 à 5 fois plus grands qu'un héros
    (`model.scale`), collisions des scènes `.tscn` agrandies.
  - Attaques (toutes nouvelles, anciennes supprimées) : Contremaître `hook`, `pilon`, `chain`, `furnace` ;
    Mère-Crachat `mortar`, `jet`, `brood`, `gulp` ; Grand Recycleur `claws`, `press`, `cubes`, `saws`, `magnet`,
    `meltdown` ; Astrarique `orbits`, `pendulum`, `alignment`, `dial`. Scripts réécrits dans
    `src/gameplay/bosses/<id>.gd` ; nouveaux `boss_zones.gd` (géométrie des zones, marques au sol) et `boss_egg.gd`
    (œufs et cubes destructibles, jamais comptés comme éliminations) ; `boss_base.gd` > `add_stagger()`.
    Valeurs dans `bosses.json`, `data_version` 20 → 21. Les PV et les durées de combat ne changent pas.
  - Sons : `tools/audio/gen_boss_sfx.py` régénéré, 60 WAV et 60 événements `bos_*` (anciens sons retirés).
    **Toujours non écoutés.**
  - Tests : `tests/unit/bosses/boss_zones_test.gd`, `tests/integration/bosses/boss_new_attacks_test.gd` (26) ; tests des
    anciennes attaques (orbe géant renvoyé, marteau, morsure) retirés ou portés.
  - GDD : `design/gdd/boss-scriptes.md` (tableaux des 4 boss, CA-06 à CA-08, § Modèles). Brief :
    `design/quick-specs/boss-refonte-2026-11-18.md`.
  - À valider par Juan David : difficulté des nouvelles attaques manette en main (valeurs posées par calcul), sons,
    Astrarique dans sa propre arène, taille des cubes du Recycleur près de la caméra.
  - Relecture indépendante (`lead-programmer`, lecture seule) : aucun bloquant ; corrigés ensuite : impacts de
    mortier annulés si elle est interrompue pendant la préparation, bond interrompu qui la laissait en l'air, cubes
    et flaques bornés à l'arène, dernier balayage du Pendule visible, Pendule qui se termine sans cible, œuf brisé qui
    retarde la baisse de la jauge (`boss_stagger.gd` > `add_amount()`), reculs passés dans `bosses.json`. Ajouts après
    capture en jeu : flaques plus petites, sombres et translucides (`hazard.gd` > `active_alpha`), Contremaître 2,2
    fois plus rapide au-delà de 15 m (aucune de ses attaques ne porte plus loin). Non traités, laissés tels quels :
    renforts de phase 3 du Recycleur sans plafond (comportement d'avant la refonte), scies qui continuent de tourner
    pendant un étourdissement (voulu), gain `reflect_giant` resté dans les données sans usage.
  - L'agent `ai-programmer` a refusé d'écrire sans l'accord direct de Juan David : Claude a tout écrit seul.

- 2026-11-18 (Claude, branche `claude/2026-11-18-modeles-boss`, PR #44) : **modèles 3D riggés, animés et sonorisés
  des quatre boss** à la demande de Juan David (« retravaille les modèles 3D des boss […] avec des animations, sfx et
  sound design » : la règle « Ne pas toucher » sur `assets/models/` est levée pour le nouveau dossier
  `assets/models/bosses/`, aucun modèle existant n'est modifié).
  - Modèles : `tools/blender/build_bosses.py` (réutilise l'atelier de `build_enemies.py`, module `bpy` 5.3 installé
    par `pip`) → `assets/models/bosses/bos_<id>_rig.glb` (Contremaître 8 990 triangles, Mère-Crachat 8 400,
    Astrarique 7 322, Grand Recycleur 12 564 ; texture peinte 2048 + matériau lumineux). 12 à 20 clips par boss :
    `idle`, `move`, `intro`, `windup_<attaque>` et `attack_<attaque>` pour chaque attaque de `bosses.json`, `phase`,
    `stunned`, `hit`, `death` (+ `recover` pour l'Astrarique ouverte).
  - En jeu : `src/gameplay/bosses/boss_model.gd` (présentation seule, lit l'état du boss) branché par
    `boss_base.gd` > `_attach_model()` quand `bosses.json` > `<boss>` > `model` existe. Les formes simples des scènes
    restent pour le code de jeu mais ne sont plus dessinées (`layers = 0`). Préparation étirée sur la durée réelle,
    éclat des yeux, de la gueule ou du cœur qui monte (`model.glow`, `glow_boost`), liseré à la couleur du boss,
    dépouille qui reste 3 s puis s'enfonce. Seul changement de comportement : le boss fait face au héros pendant son
    entrée en scène (avant, il pouvait la jouer de dos).
  - Correctif d'atelier au passage : `build_enemies.py` > `finish()` perdait le matériau « lueur » à l'export
    (`materials.clear()` remet l'indice des faces à 0 sous bpy 5.x). Corrigé pour les boss ; les GLB des ennemis déjà
    livrés n'ont que le matériau peint (lueur cuite dans la texture, sans émission) tant qu'ils ne sont pas reconstruits.
  - Sons : `tools/audio/gen_boss_sfx.py` (synthèse numpy/scipy, aucun échantillon tiers) → 52 WAV
    `assets/audio/sfx/bos_<id>_<clip>_1.wav` et 52 événements `bos_*` dans `audio.json` (le script les écrit).
    **Non écoutés** (pas de sortie audio dans le cloud) : niveaux et caractère à valider à l'oreille par Juan David.
  - Données : `data_version` 19 → 20. GDD : `design/gdd/boss-scriptes.md` § Modèles, animations et sons.
  - Tests : `tests/unit/bosses/boss_model_clip_test.gd`, `tests/integration/bosses/boss_models_test.gd` (clip et son
    pour chaque attaque, budget de triangles, modèle porté, dépouille) ; `boss_fight_test.gd` mis à jour.
  - Captures : `production/qa/evidence/boss-modele-<id>-{avant-apres,poses,combat}-2026-11-18.png` (planches) ; outil
    `tools/qa/capture_boss_modeles.gd -- apres` (poses) ou `-- combat` (combat réel, états et clips dans la sortie).
  - Prochaine étape possible : thème musical par boss (`boss_<id>`), effets de particules propres à chaque attaque
    (vapeur du Contremaître, bave de la Mère-Crachat), et réglage des sons après écoute.

- 2026-11-16 (Claude, branche `claude/2026-11-16-alpha-b2`) : **alpha build 2** à la demande de Juan David.
  Icône refaite en monogramme « BS » tiré du logo (`tools/art/make_icon.py`) ; écran de démarrage = logo sur fond
  sombre au lieu de l'écran gris « Godot » (`assets/ui/splash/boot_splash.png`, `tools/art/make_splash.py`,
  `project.godot` > `boot_splash/*`) ; `alpha.json` > `build` 2. Zip `build/alpha-0.1.0-b2.zip` envoyé à Juan David.
  Captures `production/qa/evidence/alpha-icone-bs-2026-11-16.png`, `alpha-demarrage-b2-2026-11-16.png`.

- 2026-11-16 nuit (Claude, branche `claude/dev-2026-11-16-alpha`, PR #38) : **build alpha Windows pour testeurs**
  (alpha 0.1.0 · build 1 · données v19). Icône tirée du logo (anneau, croissant, « S ») : `assets/ui/icon/`,
  `tools/art/make_icon.py`, branchée dans `project.godot` et `export_presets.cfg` ; version en bas à gauche du titre
  et bouton « Signaler un bug » (titre + pause, masqué si `assets/data/alpha.json` > `bug_report_url` est vide) :
  `src/core/build_info.gd`, `main_menu.gd`, `pause_menu.gd` ; « Retour à l'accueil » aussi en partie dans la pause
  (confirmation, défaite). Export : `tools/release/build_alpha.sh` → `build/alpha-0.1.0-b1.zip` (non commité) avec
  `README-testeurs.txt`. Tests 1301/1301, parcours `tools/qa/capture_alpha.gd` 15/15 en 1920×1080 et 1600×900
  (`production/qa/evidence/alpha-*`). Rapport : `production/daily-reports/2026-11-16.md`. Commits poussés.
  Reste (Juan David) : tester l'exe sur un PC Windows vierge, mettre le lien du formulaire dans `alpha.json`,
  déposer le zip sur Drive, valider le picto.

- 2026-11-15 nuit (Claude, branche `claude/2026-11-15-visuels-combat`, PR #36) : **visuels du
  combat** (demande de Juan David : « améliore les visuels », choix « combat en général »). Liseré lumineux des
  ennemis à la place de l'aplat de couleur (préparation d'attaque à la couleur du télégraphe, coup reçu en blanc) :
  `src/vfx/rim_flash.gd`, `assets/shaders/rim_flash.gdshader`, `enemy_base.gd` (`set_glow`, `_flash`, `_die`) ;
  entaille d'impact et éclat de mort dans `src/core/feedback_service.gd` ; réglages `feedback.json` > `rim`, `slash`,
  `death_burst` (`data_version` 19). GDD `feedback-et-juice.md` (section « Visuels du combat »). Captures
  `production/qa/evidence/combat-*-2026-11-15.png`. Reste : boss non concernés (leur flash reste l'ancien), ressenti à
  valider sur le PC de Juan David.

- 2026-11-15 soir (Claude, branche `claude/2026-11-15-objets-transformations-faille`, PR #35 fusionnée dans `main`
  le 2026-11-15) : **objets ressentis, objets par héros, transformations de build, La Faille** (demande de Juan David :
  « on ne ressent pas du tout les objets en jeu », points 1 et 2 de l'avis extérieur ; le point 3 — ralenti sur
  esquive parfaite — est écarté à cause du multijoueur).
  - Prise d'objet : anneau, colonne et texte flottant à la couleur de la rareté, son (`src/vfx/item_pickup_fx.gd`,
    `loot_items.json` > `pickup_fx`) ; rien ne met en pause.
  - Offres par héros : `hero_affinity` (poids par famille dans une rareté, `LootOffer._pick_by_affinity`) : Brèche
    armure/vitalité, Sévère canalisation/recharge, Demain-9 cadence/puissance, Fantassin presque neutre (équilibrage).
  - Transformations : 3 objets d'une famille → Bourreau, Orage, Colosse, Bastion (nouvel effet `bulwark_pulse`),
    Arcaniste, Horloger ; 3 augments de kit différents → Éveil du héros (`src/gameplay/items/transformations.gd`,
    `player.gd` > `_check_transformations`, aura `src/vfx/transformation_aura.gd` + `assets/shaders/transfo_ring.gdshader`,
    bannière colorée `hud.gd`, ligne « Puissance 2/3 → Bourreau » sur les cartes `levelup_card.gd`).
  - Rééquilibrage : objets génériques épiques/légendaires remontés vers leur budget ; familles données à 7 objets à
    effet ; PV des boss 20:00 et final 22 000 / 60 000 (le modèle `boss_ttk_test.gd` compte les transformations).
  - La Faille : portail violet en pause (dès la vague 2, 35 %, garantie après 3 pauses, jamais avant un boss), vague
    renforcée (budget ×1,4, PV ×1,25, dégâts ×1,15), récompense 40 or + 1 poussière + offre épique
    (`src/gameplay/events/rift_rules.gd`, `rift_director.gd`, `wave_manager.gd`, `arena_waves.json` > `rift`, flux `rift`).
  - GDD : `objets-et-raretes.md` (R12-R15, F5, F6), `evenements-aleatoires.md` (La Faille), `boss-scriptes.md`,
    `hasard-a-graine.md`. `data_version` 18. Captures `production/qa/evidence/objets-*` et `faille-*` (2026-11-15,
    outil `tools/qa/capture_objets_faille.gd`). Reste : offre de Faille seulement pour l'emplacement 1 (coop), portail
    côté serveur seulement (comme l'autel), à valider en jeu par Juan David.

- 2026-11-15 soir (Claude, branche `claude/2026-11-15-bras`) : **bras et pieds des héros** (retour de Juan David avec
  3 captures du hub : « il y a un pb avec les bras », « les pieds s'enfoncent dans le sol »).
  - Sévère : main levée refaite (avant-bras à l'horizontale vers l'avant, paume vers le haut, torsion partagée coude /
    poignet) dans `tools/blender/severe_motion.py` (nouvel argument `turn`), appliquée au GLB par `--apply`.
  - Fantassin : l'épaulière de pierre suit le bras gauche (`tools/blender/reweight_fantassin_epauliere.py`, poids
    seulement) au lieu de rester à l'horizontale quand le bras descend (plaque blanche étirée, peau déchirée).
  - Demain-9 : repos `Idle_Loop` (bras le long du corps) au lieu des bras croisés qui se traversaient
    (`bake_demain_9_motion.gd`, `roster_animator.gd`, `chr_demain_9.tscn`).
  - Pieds : nouvel outil `tools/art/ancrer_pieds.gd` qui pose les **semelles** (sommets déformés, pas les os) sur le
    sol à chaque clé du bassin ; mesure `tools/qa/mesure_pieds.gd` : Demain-9 au repos −9 cm → 0, Brèche en marche
    −8,5 / −2 cm → 0, Fantassin et Sévère inchangés (Sévère lévite volontairement à 25 cm).
  - Captures : `production/qa/evidence/heros-face-{avant,apres}-2026-11-15.png` (outil `tools/qa/capture_heros_face.gd`),
    planches `heros-fantassin-planche{1,2}-epaule-*.png`. Reste : main droite du Fantassin peu refermée sur la
    poignée (doigts du maillage), épaule gauche de Demain-9 claire (texture).

- 2026-11-15 (Claude, branche `claude/2026-11-15-plein-ecran`) : **jeu en plein écran Full HD pour les testeurs**.
  Démarre en plein écran (`project.godot` > `window/size/mode=4` et défaut des options ; ancien réglage fenêtré migré,
  `SETTINGS_VERSION` 3) ; F11 / Alt+Entrée basculent plein écran ⇄ fenêtre ; « Sans bordure » devient « Plein écran
  fenêtré » ; 3D plafonnée à 1920×1080 sur les grands écrans (FSR). Vérifié sous écran virtuel 1920×1080 (fenêtre =
  écran, rendu natif) et 2560×1440 (fenêtre = écran, échelle 3D 0,75). Captures `plein-ecran-{menu,hub}-1920x1080.png` ;
  outil `tools/qa/capture_plein_ecran.gd`. GDD `menus-et-hub.md` règle 1d.

- 2026-11-15 (Claude, branche `claude/2026-11-15-hub`) : **hub refait en « Parvis des Astres »** (demande de Juan
  David : plus d'espace en briques). D'après `design/art/PNG/hub_concept.png` : parvis gothique de nuit (ciel, brume,
  lune et ambiance de la Cour), dalles mouillées et fêlures froides, cercle gravé, galeries à arcades est/ouest/sud,
  grand escalier vers un **portail circulaire brisé** (claveaux, voile qui tourne : `assets/shaders/hub_portal.gdshader`),
  coin d'entraînement sous auvent rouge (mannequins de paille, cibles, râtelier, lutrin du guide), armoire du
  vestiaire, stèle des records, établi, lanternes. `src/levels/hub/hub_decor.gd` étend le kit `arena_cour.gd` ;
  `hub.gd` garde l'aire de jeu (30 × 20 m, murs invisibles), les stations et le mannequin aux mêmes places ; les
  stations montrent un cercle au sol au lieu du cube (`hub_station.gd` > `show_post`). 310 appels de dessin.
  **Bug trouvé au passage** : `static_batch.gd` perdait les pièces faites au SurfaceTool fusionnées avec une boîte →
  arcs, balustres et îles de la Cour invisibles depuis le 2026-11-14 ; corrigé (ils apparaissent dans l'arène).
  GDD `menus-et-hub.md` (direction visuelle du hub) mis à jour. Captures : `production/qa/evidence/hub-*-avant/apres-2026-11-15.png`,
  `arene-*-lots{avant,apres}-2026-11-15.png` ; outil `tools/qa/capture_hub.gd`.

- 2026-11-15 (Claude, branche `claude/2026-11-15-audit`) : **audit avant publication** (demande de Juan David :
  bugs, plantages, failles de sécurité). Rapport : `production/qa/audit-2026-11-15.md`. Parcours automatique du jeu
  `tools/qa/audit_parcours.gd` (titre, hub, tutoriel, Cour, une partie de 11 min par héros, suspension, reprise,
  défaite, retour au hub) : plus aucune erreur de script. Corrigés : erreur à chaque retour au titre par Échap depuis
  le hub ; options abîmées (mauvais types, NaN) ; **profil bloqué en lecture seule après un plantage** (verrou avec
  battement de cœur, repris après 3 min) ; `settings.cfg` piégé (formes `Object(`/`Resource(` refusées) ; dossiers
  de développement exclus de l'export. Restent : chiffrement du `.pck` (à décider), 3 objets non libérés à la sortie.

- 2026-11-15 (Claude, branche `claude/2026-11-15-severe-posture`) : **Sévère se tient en monarque** (demande de Juan
  David : plus de pose en A ; une main levée, l'autre non). Repos : menton haut, main droite levée devant la poitrine,
  main gauche basse le long de la robe ; déplacement et lévitation avec la même asymétrie ; fin du dash et respiration
  accordées. Poses extraites de `build_severe.py` dans `tools/blender/severe_motion.py`, qui recalcule les clips et ne
  remplace que les animations de `chr_severe_rig.glb` (`--apply` ; `--check` compare au GLB : écart 0,035 sur les
  anciens clips, la chaîne reproduit fidèlement l'export Blender). `build_severe.py` lit désormais ses clips là. Captures :
  `production/qa/evidence/heros-severe-planche*-posture-*`, `selection-severe-posture-*`, `tete-severe-posture.png`.

- 2026-11-15 (Claude, branche `claude/2026-11-15-selection-heros`) : **écran de sélection des héros refait** (demande
  de Juan David : voir les nouveaux modèles 3D en grand, avec une description du combattant). Écran « Lancer une
  partie » (`src/ui/main_menu.gd`) en trois zones : héros puis mode, difficulté et graine à gauche ; **modèle 3D en pied,
  en grand** au centre (pose de repos du jeu tirée de `roster_animator.gd` > PROFILES, épée d'énergie du Fantassin
  comme en jeu, socle et liseré à la couleur du héros, glisser pour tourner, planche 2D en option) ; **fiche** à droite :
  nom, rôle, style de combat, prise en main (`selection.difficulty` 1-3 dans `assets/data/heroes/*.json`,
  `data_version` 17), présentation, barres PV / vitesse / armure relatives au roster, kit en une phrase par pièce
  (`src/ui/hero_sheet_model.gd`, textes `hero.<id>.*` dans `assets/i18n/fr.po`). Colonnes qui défilent et textes à la
  ligne à grande taille d'interface (`UiTheme.compact_button`). Passif de Sévère affiché « À venir » (Braise royale n'a
  pas encore d'effet en jeu). Tests : `tests/unit/ui/hero_sheet_model_test.gd`,
  `tests/integration/menus/hero_selection_test.gd` ; captures `production/qa/evidence/selection-*-{avant,apres}-*.png`
  (`tools/qa/capture_selection_heros.gd -- <étiquette> [scale=1.6] [héros…]`).

- 2026-11-15 nuit (Claude, branche `claude/dev-2026-11-15-accueil-tutoriel`, mission 2, PR #28) : **accueil, tutoriel,
  menu Échap, bandeau de forge**. Accueil (`src/ui/main_menu.gd`) : Reprendre (si suspendue), Tutoriel, Lancer une
  partie, Options, Quitter ; hub et Cour en ligne secondaire. Tutoriel `src/levels/tutorial/` (hérite de `hub.gd`) :
  4 mannequins, panneau de touches, checklist commune de 7 actions (`tutorial_model.gd`, `assets/data/tutorial.json`,
  `data_version` 16), Vestiaire (changer de héros recharge la scène et la checklist), Enclume (explication de la forge),
  « Échap : menu ». `pause_menu.gd` > `tutorial_mode` : Reprendre, Retour à l'accueil (confirmation), Options. Échap
  ferme un panneau ouvert même en pause (`hub.gd` > `EscapeCatcher`, corrige aussi le hub). Forge en partie : bandeau
  doré « Forge ouverte entre les vagues » (`forge_shop.gd` > `_build_notice`). Textes dans `assets/i18n/fr.po`.
  Captures `production/qa/evidence/m2-*-{avant,apres}-{1920x1080,1600x900}.png`
  (`tools/qa/capture_accueil_tutoriel.gd -- <étiquette>`). Suite complète 1 232 / 1 232. Rapport :
  `production/daily-reports/2026-11-15.md`. Prochaine étape : retours de Juan David (capitales des titres, textes du
  tutoriel), puis réussite du tutoriel stockée au profil et proposée au premier lancement.

- 2026-11-15 nuit (Claude, branche `claude/dev-2026-11-15-typographie`, mission 1) : **typographie « occulte futuriste »**.
  Pirata One (titres, noms de boss, annonces), Oxanium (boutons, onglets, libellés courts, chiffres de dégâts, ressources,
  chronomètre, compteurs), Inter (descriptions, statistiques ; chiffres tabulaires). Polices : `src/core/ui_fonts.gd`,
  réparties par `src/ui/ui_theme.gd` (`title_font()`, `tech_font()`, `number_font()`, variations `TechLabel`,
  `NumberLabel`) ; `display_font()` supprimé. Cinzel et Bebas Neue retirées (plus aucune référence). Licences OFL dans
  `assets/ui/fonts/*-OFL.txt`, crédits `assets/ui/fonts/CREDITS.md`, art bible mise à jour. Écrans touchés : accueil,
  sélection des héros, augments, forge, pause, options, fins, HUD (barre de boss, chronomètre, compteurs), chiffres de
  dégâts 3D. Captures `production/qa/evidence/typo-*-{avant,apres}-{1920x1080,1600x900}.png`
  (`tools/qa/capture_typographie.gd -- <étiquette>`). Test `tests/unit/ui/ui_theme_fonts_test.gd`. Suite 1 212 / 1 212.
  Prochaine étape : avis de Juan David sur Pirata One en majuscules (titres « NOUVELLE PARTIE », « PAUSE »).

- 2026-11-15 (Claude, branche `claude/2026-11-15-tete-breche`) : **têtes de Brèche, Sévère et Demain-9 refaites**
  comme celle du Fantassin (tête MakeHuman CC0, visage de la planche `design/art/trellis/<héros>_tpose_face.png` recalé
  trait par trait, globes oculaires), réglages `tools/blender/reproject/hero_heads/{breche,severe,demain_9}.json`.
  **Brèche** : homme âgé (cibles `african-male-old` + `caucasian-male-old`, copiées de MPFB2 avec deux cibles
  féminines dans `tools/blender/makehuman/targets/macrodetails/`), crâne tassé (`crown_squash`), **coupe courte en
  touffes peintes** : `hair_locks.paint_tufts` sème des touffes effilées sur le cuir chevelu dans le sens du peignage
  (vers l'arrière) et les peint dans la texture de la tête ; une calotte décollée (subdivisée, légèrement bosselée)
  reprend cette texture (`hair.cap_uv` = "head", `tufts`). **Sévère** : crâne rasé, femme jeune et mince, arrière du
  crâne d'une seule teinte de peau (`smooth_fill`) et **oreilles dans leurs propres cases UV** (`ear_islands` : en UV
  sphériques elles recouvraient l'arrière du crâne, qui prenait leurs couleurs), cou raccourci sous le haut col
  (`cut_below_neck` 0,2 : sinon une bavette rose sortait du col). Si `build_severe.py` est relancé, relancer ensuite
  `build_hero_head.py severe`. **Demain-9** : jeune femme, cheveux noirs en mèches (réglages du Fantassin en miroir,
  côtés plus longs, mèches avant et mèche sur le front), cheveux du dessin effacés des tempes (`drop_dark`).
  Corrigé pour tous : couture UV de la nuque (les triangles à cheval étaient écrasés contre le bord : bande étirée).
  Aperçu sans le jeu aussi pour une tête sans cheveux (`preview_hair.py severe <dossier>`). Captures :
  `production/qa/evidence/tete-{breche-coiffure,severe-tete,demain_9-tete}.png`, planches
  `heros-breche-planche*-coiffure-*`, `heros-{severe,demain_9}-planche*-tete-*`. Suite GdUnit4 verte (voir PR).
  **Reste à voir** : crâne de Sévère un peu clair en jeu face au visage (`smooth_fill.tone`), petite tache sombre sous
  l'oreille droite de Demain-9, coiffure de Demain-9 plus hirsute que le dessin ; ensuite le corps du Fantassin
  (épaulière, cape).

- 2026-11-14 soir (Claude, branche `claude/2026-11-14-tetes-blender`, PR #25 fusionnée) : têtes des héros refaites dans Blender
  d'après les splash arts, sans IA payante. **Fantassin fait** (fusionné dans `main`) : tête MakeHuman (CC0, données dans
  `tools/blender/makehuman/`, exclues de l'import Godot par `.gdignore`), visage de `chr_fantassin_face_trellis.png`
  recalé trait par trait (validé par Juan David), globes oculaires, et **nouvelle coiffure** en grosses mèches peignées
  (`tools/blender/hair_locks.py`) : frange balayée vers sa droite, couronne, côtés relevés, nuque, épis, sur un volume
  de chevelure continu, d'après `design/art/f4-le-deserteur-v3-corruption.png` et les planches de dos et de profil
  (l'essai précédent, ~280 petites mèches plantées au hasard, donnait un hérisson). Réglages :
  `tools/blender/reproject/hero_heads/fantassin.json` (`hair.groups`). Aperçu des cheveux en 3 s sans le jeu :
  `python3 tools/blender/preview_hair.py fantassin <dossier>` (après une construction ; rendu `gl_preview.py`, moderngl).
  Reconstruire : `python3 tools/blender/build_hero_head.py fantassin <dossier> --source <GLB de main> --apply`
  (partir du GLB de `main` d'avant la nouvelle tête, sinon la tête est ajoutée deux fois ; modèles de repères LBF et
  Haar à télécharger dans `/tmp/sp/`, voir `align_faces.py`). Captures : `tools/qa/capture_tete.gd` →
  `production/qa/evidence/tete-fantassin-coiffure.png`, planches d'animations `heros-fantassin-planche*-coiffure-*`.
  **Reste à faire** : Brèche (cheveux blancs courts plaqués en arrière), Sévère (crâne rasé : visage seulement),
  Demain-9 (carré noir court en désordre, marques blanches sur les joues) ; il faudra copier des cibles MakeHuman
  féminines et âgées depuis MPFB2 (voir `tools/blender/makehuman/README.md`). Ensuite le corps du Fantassin (épaulière,
  cape). `tools/blender/rebuild_head.py` est l'essai précédent, gardé car `build_hero_head.py` réutilise ses fonctions.

- 2026-11-14 soir (Claude, branche `claude/2026-11-14-visages-jambes`, demande de Juan David avant l'alpha entre amis) :
  **visages recalés sur le relief** des 4 héros (les nez, yeux et bouches peints tombaient à côté du relief).
  `tools/blender/align_faces.py` (nouveau, + `glb_mesh.py`, réglages `tools/blender/reproject/faces/<héros>.json`) :
  68 repères OpenCV LBF sur un rendu « argile » de la tête et sur la planche, déformation par triangles de la planche,
  texels du visage repeints en fondu ; maillage, UV, os et clips intacts. **Sévère** : sens du tangage inversé dans
  `build_severe.py` > `pose()` (`PITCH = -1` : la robe et les jambes traînent derrière elle en déplacement et en dash
  au lieu de partir devant) ; plis du maillage retirés (la couche intérieure d'un pli ressortait en triangle sombre sur
  le front, le matériau étant double face : 6 547 faces, la couche qui reste se voit des deux côtés). Modèle reconstruit
  par la chaîne en tête de `build_severe.py`. **Rallonge d'énergie** du Fantassin refaite : lumière fine qui prolonge
  la silhouette de la lame (même largeur là où la pointe commence, effilée jusqu'au nouveau bout) au lieu d'une
  pyramide plus large que la pointe (`player.gd` > `_update_sword_extension`, `assets/shaders/energy_blade.gdshader`,
  `fantassin.json` > `weapon.extension_from` / `extension_width_ratio`, `data_version` 15). Captures :
  `production/qa/evidence/visages-{avant,apres}-2026-11-14.png`, `visages-severe-apres-*`,
  `heros-severe-planche*-profil-{avant,apres}-*` et `-visages-jambes-*` (trois quarts), `rallonge-apres-*` (`tools/qa/capture_visages.gd`, `capture_rallonge.gd`,
  `capture_heros_anim.gd -- <tag> planche profil severe`). Taches brunes près du nez de Demain-9 (ancien dessin sur
  les flancs du visage) bouchées par l'étape `despeckle` d'`align_faces.py`. Recul de `Hit_Chest` de Sévère vérifié
  (vers l'arrière). Traînée rouge orangé sous la mâchoire de Demain-9 (texture d'origine) ramenée à la teinte de la
  peau par l'étape `side_tone` d'`align_faces.py` (PR suivante, après la #23).
  Suite complète 1 202 / 1 202 ; relu par un agent indépendant (3 points mineurs corrigés : `extension_from` borné,
  largeur gardée dans un champ, lecture des sommets protégée). `assets/models/` touché à la demande explicite de
  Juan David (« retravaille les modèles 3D »).

- 2026-11-14 matin (Claude, branche `claude/2026-11-14-combos`, demande de Juan David) : **combos avancés des 4 héros**
  (GDD Héros & compétences > « Combos avancés »). Clic maintenu (charge) : Estoc chargé (Fantassin), Mur d'acier puis
  Poussée des remparts (Brèche, garde frontale pendant la charge), Éventail d'éclats (Sévère), Élan et son écho
  (Demain-9). Clic puis saut : Lame montante, Bond du bélier, Envol de braise. Finisher « pause » (clic, clic, pause,
  clic) : Moulinet, Talon à retardement. Saut-clic propre à chacun : Plongée (Fantassin, inchangée), Chute du rempart
  avec faille en ligne (Brèche), Frappe céleste 3,2 m devant Sévère, Piqué qui rebondit (Demain-9, remplace sa plongée).
  Code : `src/gameplay/player/hero_moves.gd` (nouveau), `player.gd`, `roster_kit.gd`, animateurs ; entrées :
  `InputFrame.held` (état tenu du clic, sérialisé). Données : bloc `combos` des fiches héros, `data_version` 14.
  Hub : guide et atelier de combos à jour (textes dans `assets/i18n/fr.po`). Relu par un agent indépendant (10 points
  corrigés, tests de régression vus en échec). Suite 1 202 / 1 202. Captures : `production/qa/evidence/combos-*-apres-*`,
  `guide-combos-*` (`tools/qa/capture_combos.gd`, `capture_guide_combos.gd`). À régler en jeu : seuils de charge
  (0,27 s avant la charge), fenêtre de la pause, dégâts des coups chargés, angle et rebond du Piqué.

- 2026-11-14 nuit (Claude, tâche de nuit, PR #19, #20, #21 fusionnées dans `main`, PR #18 = rapport) : mission de Juan
  David du 2026-11-13. Juan David a levé pour cette mission la règle « Ne pas toucher » sur `assets/models/`,
  `assets/animations/`, `design/art/animation-workshop/`. **Arène** (#20) : Cour des Astres Morts (`src/levels/arena/`
  `arena_cour.gd`, `arena_terrain.gd`, `arena_layout.gd`, `assets/data/arena_layout.json`, textures
  `tools/textures/gen_arena_textures.py`, shaders `assets/shaders/arena_*`), relief à graine (estrades, bassins, socles,
  fûts, terrasses), astrolabe, ciel, brouillard, bougies ; apparitions sur sol plat (`arena_waves.json` >
  `spawn_ground_*`) ; contournement des obstacles bas en déplacement seulement (`enemy_base.gd` > `_skirt_obstacles`) ;
  `data_version` 13 ; `arena_set.gd` remplacé. **Monstres** (#19) : `tools/blender/build_enemies.py` →
  `assets/models/enemies/enm_<id>_rig.glb` (6 clips), `src/gameplay/enemies/enemy_animator.gd` (présentation seule,
  dépouilles dans `WaveManager/Depouilles`) ; anciens `enm_<id>.glb` et `enemy_motion.gd` gardés en repli.
  **Héros** (#21) : Sévère bras baissés (`build_severe.py --texture-from`), Brèche (`reweight_breche.py`,
  `tools/art/fix_breche_motion.gd`), Demain-9 (`tools/art/fix_demain_motion.gd`). Comptes rendus :
  `production/qa/{arene,monstres-3d,heros}-2026-11-14.md` ; rapport `production/daily-reports/2026-11-14.md`.
  Suite 1 177 / 1 177 (Godot 4.7.2 Linux, cloud). Relu par un agent indépendant (correctifs appliqués : bond dévié par
  le contournement, dépouilles mêlées aux ennemis).

- 2026-11-13 soir (Claude, branche `claude/2026-11-13-rendu-heros`, PR #17) : **rendu des personnages façon League of
  Legends** (décision de Juan David : il ne veut pas de rendu toon). `src/core/toon.gd` : Lambert enveloppé, reflets
  discrets, léger liseré ; plus d'aplats toon ni de contour (l'option `outline` est ignorée, une passe héritée est retirée).
  Les grosses zones noires des héros venaient de la coque de contour qui traversait les maillages générés. S'applique aussi
  aux ennemis et au décor (même module). Fantassin `brightness` 1,35 → 1,15 ; `data_version` 12. Art bible §Matériaux à
  jour. Captures avant / après : `production/qa/evidence/rendu-<héros>-{avant,apres}.png`
  (`tools/qa/capture_rendu_heros.gd`). Suite 1143 / 1143 (Godot 4.7.2 Linux, cloud).

- 2026-11-13 après-midi (Claude, branche `claude/2026-11-13-skills-savoir`) : **skills `bs-*` du dépôt alignés
  sur ceux du compte** (`.claude/skills/bs-avance`, `bs-livraison`, `bs-studio`, `bs-team-arene`, `bs-team-asset`,
  `bs-team-ennemi`, `bs-team-narratif`) : fusion faite par Claude seulement si la suite est verte, pauses non
  bloquantes sous `bs-avance`, sections Pièges, porte G9 dans le tableau. **Références visuelles** (décision de
  Juan David) : les PNG validés de `design/art/PNG/` font foi pour ce qu'ils montrent (arène de combat =
  `Image ChatGPT 11 nov. 2026, 17_21_47.png`, hub, écrans, interface) ; le `moodboard/` reste la direction
  artistique générale pour toute nouvelle création. Les 23 skills de savoir Godot (`awesome-gamedev-agent-skills`)
  ne sont **pas encore installés** dans `.claude/skills/` : en attente de l'accord de Juan David.

- 2026-11-13 après-midi (Claude, branche `claude/2026-11-13-modeles-heros`, PR #15, à la demande de Juan David, qui a levé
  « ne pas toucher » pour `assets/models/characters/`) : **modèles 3D des quatre héros rendus fidèles aux planches**.
  Textures repeintes depuis les références (`tools/blender/reproject_reference.py`, réglages dans
  `tools/blender/reproject/heroes/*.json`) sans toucher maillage, UV, squelette ni animations ; GLB retouchés par
  `tools/blender/glb_edit.py` (pas d'export Blender). Fantassin : cuir rouillé, cape bleu-vert fissurée, fissures cyan
  lumineuses (texture d'émission), croix de lames du dos reconstruite (`build_fantassin_lames.py`, sert aussi à la lame
  boomerang). Brèche : combinaison bleu denim à passepoil, visage. Sévère : visage, broderies d'or, épines noires de
  l'épaule (`build_severe_epines.py`). Demain-9 : jaune olive, sangles du dos, voile irisé. `Toon.stylize` gère les
  textures d'émission (`glow`) ; bloc `look` dans les données des héros ; `data_version` 11. Captures avant / après :
  `production/qa/evidence/modeles-*.png`. Limites connues : flancs et dessus (aucune planche de profil sauf Fantassin)
  gardent l'ancien dessin recoloré ; les formes des maillages (carrure de Demain-9, drapé de Sévère) ne changent pas.
- 2026-11-13 journée (Claude, branche `claude/2026-11-13-audit`, PR #14) : **audit du projet**
  (`production/qa/audit-2026-11-13/README.md`). Décor de l'arène regroupé (`src/core/static_batch.gd` : 1 115 objets
  → 60, appels de dessin 2 166 → 514 avec 60 ennemis) ; saccades de chargement supprimées (modèles d'ennemis gardés,
  boss chargés en tâche de fond, lames du Fantassin préchargées, trace d'épée en cache, émission préactivée) ;
  plafond d'effets (`feedback.json` > `readability.fx_max_alive`, `projectile_lights_max`) ; dash de Sévère et
  Demain-9 dans les données ; plongée remise à zéro à la mort ; vies selon la difficulté seulement ; marques de
  rouille au tick. Bancs : `tools/qa/bench_arena.gd`, `bench_hitch.gd`. 1 136 tests verts.
  Décisions pour Juan David : série de kills à la mort (GDD R8), événement perdu quand le boss coupe une vague.

- 2026-11-13 matin (Claude) : la CI GitHub dépassait sa limite de 30 min sans aucun test en échec (suite ≈ 30 min
  sur les machines GitHub, 4 min en local) ; même un commit de documentation échouait. Limite portée à 50 min
  (`.github/workflows/tests.yml` > `timeout`). À terme : découper la suite ou accélérer les tests d'intégration lents
  (`wave_flow_test.gd`, ~1 min par cas).

- 2026-11-13 nuit (Claude, branche `claude/dev-2026-11-13`, PR #12 fusionnée dans `main`, contient la PR #1) :
  **augments des 4 héros revus** (`design/audits/augments-2026-11-13/` : `revue.md`, `equilibrage.md`) : 9 cartes
  retirées, 8 refaites, nouvelles cartes par kit (Tranche rouillée, Tempête de rouille L, Parade parfaite, Citadelle
  chargée L, Braise contenue, Soufflet ardent, Chute ardente, Premier pas, Boucle temporelle, Temps rendu, Trois temps L) ;
  **Cape du Dernier Souffle = Second souffle** (`special_params.last_breath`, recharge 30 kills) ; Sablier sous le
  plancher de Demain-9 corrigé ; Dague Phase max 3. Code : `player.gd`, `roster_kit.gd`, `hero_kit.gd`, `boomerang.gd`.
  **Écran du Forgeron refait** (`src/ui/forge_shop.gd`, `forge_shop_model.gd`, captures `forge-ecran-avant/apres-*`).
  Modèle de durée des boss : rouille du Fantassin comptée. `data_version` 10. 1 131 tests verts.
  À valider en jeu : Boucle temporelle L (forte), légendaires d'ultime (faibles ?), lisibilité du Second souffle,
  textes de combo seulement dans le hub.

- 2026-11-12 nuit, fin (Claude, branche `claude/2026-11-12-camera-et-volees`, PR #9, commits poussés) : **Sévère : un
  clic gauche = un croissant** (`severe_crescents.gd` > `next_step`, `cast`, `throw_side` ; finisher quand tous sont
  partis). **Base d'écran 1920×1080** (`project.godot`, fenêtre 1600×900) et réglage **Taille de l'interface**
  (`Settings.apply_ui_scale`, `content_scale_factor`, défaut 1,25, bornes `hud.json`). **Caméra** : `hero_controller.json`
  > `camera` (6,2 m, pivot 1,75 m) ; le champ de vision des Options est enfin appliqué au héros (80° par défaut, migration
  des anciens fichiers à 75°, `settings.cfg` > `meta/version` 2). `data_version` 9. Captures avant / après en 1920×1080 :
  `production/qa/evidence/camera-ui-*` (`tools/qa/capture_camera_ui.gd`). À regarder : lisibilité des petits textes du
  HUD en 1600×900, ressenti de la caméra en combat.

- 2026-11-12 nuit, suite (Claude, branche `claude/2026-11-12-difficulte-et-lancement`, PR #8, partie de la PR #7 qui
  contient la #6, commits poussés) : **éclats d'obsidienne de Sévère** (maillage procédural fin et facetté,
  `src/vfx/obsidian_shard.gd`, `severe.json` > `crescent_shape` ; lueur de braise `WeaponAura.OBSIDIAN` ; plus de fumée :
  traînes en filets `Fx.streak`). **Fantassin** : carte épique « Lame de renfort » (`blade_count_add`, sans limite),
  éventail borné à ±75° (`HeroKit.blade_fan_*`). **Autel du Pacte sans limite de nombre** : plancher jugé sur les PV max
  actuels face aux PV max de base (`EventRules.pact_allowed_hp`). **Difficulté** : montée de fin de partie F1b (budget et
  PV quadratiques dès la vague 6) et F8 (dégâts des ennemis +4 %/vague, boss exclus) ; niveaux Normal / Difficile /
  Cauchemar (`arena_waves.json` > `difficulties`, `difficulty_rules.gd`, Cauchemar = une seule vie, ×2 ennemis).
  **Lancement** : « Lancer une partie » ouvre un écran héros + mode + difficulté + graine (`main_menu.gd`) ; la Porte de
  l'Arène du hub propose aussi la difficulté. `data_version` 8. Captures `production/qa/evidence/lancement-*`
  (`tools/qa/capture_difficulte_lancement.gd`). À regarder en jeu : ressenti des vagues 12-20 et du Cauchemar, lisibilité
  des éclats depuis la caméra de jeu.

- 2026-11-12 nuit (Claude, branche `claude/2026-11-12-forge-et-armes`, PR #7, contient la PR #6, commits poussés) :
  **Sévère sans limite de projectiles** (croissants, flammèches, tessons) ; croissants en orbite autour d'elle en chaîne
  façon Irelia (`severe_crescents.gd` > `orbit_point`, `severe.json` > `orbit`), combo en deux volées + finisher quel
  que soit leur nombre. **Épée du Fantassin** plus fine (`fantassin.json` > `weapon`), lame qui brille (liseré + reflet,
  `weapon_aura.gdshader` : `swell`, `glint`), **rallonge d'énergie** visible liée à `sword_reach_mult` (carte renommée
  « Rallonge d'énergie », voie de forge). **Forge refaite** : `assets/data/forge.json`, 3 voies par héros, effet
  « avant → après » affiché, plus de % de dégâts génériques (`run_forge.gd`, `forge_shop.gd`, `match_server.gd` >
  `forge_offer`). `data_version` 7. Captures `production/qa/evidence/forge-armes-*` (`tools/qa/capture_forge_armes.gd`).
  À regarder en jeu : lisibilité avec 10+ croissants au milieu d'une vague, coût en fps, prix de la forge.

- 2026-11-12 soir (Claude, branche `claude/2026-11-12-augments-par-kit`, PR #6, commits poussés) : **audit des 4 héros** et
  **augments par kit**. Audit par trois agents (jeu, visuels, sons) + relectures cohérence et équilibrage :
  `design/audits/heros-2026-11-12/` (lire `README.md`). Augments : 15 cartes (`loot_items.json`), 8 stats (`stats.json`),
  projectiles de Sévère (`src/gameplay/player/kit_bolts.gd` : flammèches du sceau, tessons du finisher, Double couronne),
  Brèche (Acier vivant, Blindage réactif, gain d'armure affiché sur la fiche Tab et les cartes ; taux d'Acier résonant
  0,005 → 0,0034), Fantassin (Allonge, Rouille profonde), Demain-9 (Mesure d'avance, plancher de recharge 1 s).
  Offres : carte de kit (`LootOffer.ensure_kit_card`, `progression.json` > `kit_offer_chance` 0,3), augment au plafond
  plus proposé, étiquette de pièce de kit sur la carte. `data_version` 6. Captures `production/qa/evidence/augment-*`.
  Décisions notées dans les GDD Héros (« Augments par kit ») et Objets (F2 bis).
  Reste (PR séparées, ordre du README de l'audit) : combos (signaler en arène les 6 combos existants, un combo par
  héros, mémoire d'entrée 0,12 s), sons (5 correctifs du service + 20 câblages avec la banque), effets (impact des
  coups à distance, arrêt sur image, couleurs propres aux héros). Arbitrages en attente : dégâts de base de Brèche,
  finisher du Fantassin (34 ou 22), passif de Sévère.

- 2026-11-11 (Codex) : modules de composition, rythme et placement des vagues branchés dans `wave_manager.gd`, annonces déclenchées en ticks, survivants et plafonds suivis par vague, état d'ancrage conservé à la suspension.
- 2026-11-11 (Codex) : IA commune à phases, ciblage par menace, séparation, interruptions, Élites et affixes intégrés dans `enemy_base.gd` et les quatre types ; identifiants Bastion/Pétard corrigés dans leurs scènes.
- 2026-11-11 (Codex) : sélection d'attaques, transitions et déséquilibre des boss raccordés aux modèles dans `boss_base.gd`, tirage intermédiaire stabilisé, silhouette et arme des boss préservées dès l'initialisation.
- 2026-11-11 (Codex) : HUD de compétence en vol et durée de vague raccordés, flashs du joueur et des ennemis reliés aux réglages, options de photosensibilité et taille des chiffres exposées, affichage des critiques corrigé.
- 2026-11-11 (Codex) : générateur d'Uniques commun utilisé par `item_database.gd`, noms et compteur sauvegardés via `rng.gd`, bonus multiplicatif de vie corrigé dans le budget de `loot_items.json`.
- 2026-11-11 (Codex) : tous les tests de `production/port-pending/tests/` réactivés ; 610 tests / 98 suites verts (rapport local 73), captures OpenGL inspectées dans `production/qa/evidence/integration-2026-11-11-*.png`, détails dans `production/qa/integration-gameplay-2026-11-11.md`.
- 2026-11-11 (Codex) : commits d'intégration fusionnés et poussés sur `main` à `052a143`, branche de travail intégrée ; prochaine étape : parties complètes pour le ressenti et l'équilibrage.

- 2026-11-11 (Claude) : HUD de combat (bas centre, icônes, haut/coins, alerte de vie basse), chiffres de dégâts
  colorés, Tableau des records avec historique et graines, confirmation avant d'écraser une partie suspendue,
  profil v2 (migrations, verrou, secours, suspension atomique).

- 2026-11-11 (Claude) : DA du héros sur dash/ultime/boomerang (`src/vfx/dash_trail.gd`, `hero_ghost.gdshader`), arc d'épée
  (`sword_arc.gd`), attaque de dash « percée » (`fantassin.json` > `dash_attack`), hitbox cylindre du joueur,
  nouvelle épée (`tools/blender/build_fantassin.py`), arène La Fonderie d'après le moodboard (`src/levels/arena/`),
  4 modèles 3D d'ennemis TRELLIS décimés (`assets/models/enemies/enm_*.glb`, `enemy_shapes.gd`, `enemy_motion.gd`),
  musique locale de test (`music_service.gd`, fichier ignoré par git, ne jamais publier).
  Reste à valider en jeu par Juan David.
- 2026-11-11 (Claude, branche `claude/2026-11-11-impacts`, **commits locaux non poussés**) :
  étincelles d'impact (`src/vfx/impact_sparks.gd`, `feedback.json` > `sparks`) ;
  thème d'interface « métal peint » (autoload `UiTheme` = `src/ui/ui_theme.gd`, plaques générées par
  `tools/ui/gen_ui_plates.py`, polices OFL dans `assets/ui/fonts/`) appliqué au HUD, menu principal, pause, options,
  forge et cartes d'objet ; ennemis renommés partout : Rouillard → Faucheur, Cracheur → Tireur, Bastion → Tank
  (`bastion.*` → `tank.*`, anciens identifiants acceptés à la reprise via `wave_manager.LEGACY_TYPES`).
  613 tests verts. Prochaine étape : Juan David pousse la branche et la fusionne dans `main` ; écrans restants à habiller
  (hub 3D, sélection de héros, tableau de bord Tab, boîte de confirmation).

- 2026-11-11 (Claude, branche `claude/2026-11-11-ui-astrale`, **commits locaux non poussés**) : nouvelle direction
  visuelle décidée par Juan David = `design/art/PNG/` (« Cour des Astres Morts »). Interface refaite avec ces visuels :
  thème `src/ui/ui_theme.gd` (éclats de verre sombre, Cinzel), textures préparées par `tools/ui/import_astral_ui.py`
  dans `assets/ui/astral/`, logo et fond sur le menu, HUD selon la maquette (kills, vague, ressources en icônes, vie/XP),
  fonds sur montée de niveau, forge, victoire, défaite, choix du héros. L'ancien thème « métal peint » est retiré.
  613 tests verts. Reste : décor 3D de l'arène et du hub, héros et ennemis à rapprocher de cette direction ; réécrire
  l'art bible (note ajoutée en section 7) ; icônes de compétences du HUD.

- 2026-11-11 (Claude, branche `claude/2026-11-11-vfx-heros`, **commits locaux non poussés**, issue de
  `claude/2026-11-11-ui-astrale`) : effets des héros dans la direction « Cour des Astres Morts ». `src/core/fx.gd` :
  éclairs brisés (`beam`, paramètre `jag`), éclat d'impact au sol avec fissures lumineuses (`impact`, appelé par les
  anneaux brefs, soumis au budget de lisibilité), colonne de lumière (`pillar`, shader `assets/shaders/fx_pillar.gdshader`),
  éclairs rayonnants (`nova`). Ultimes des 4 héros (colonne + éclairs), charge d'ultime, montée de niveau, réapparition,
  dernier souffle, étincelles au dash. Marques de Rouille en losanges compacts (◆◇◇) au lieu de « ROUILLE III ».
  613 tests verts. Reste : effets propres à Brèche, Sévère et Demain-9 (seules les couleurs suivent la direction).

- 2026-11-11 (Claude, branche `claude/2026-11-11-vfx-heros`, **commits locaux non poussés**) : sound design refait.
  Les 27 événements sont montés par `tools/audio/build_sfx.py` (recettes : couches, filtres, transposition, réverbération
  de cour) à partir des banques Sonniss GDC 2026 et Flame Sound (zips dans Téléchargements, jamais dans le dépôt) ;
  50 variantes dans `assets/audio/sfx/<événement>_<n>.wav`, `audio.json` > `files`, AudioService tire une variante sans
  répétition. Niveaux réglés au calcul (RMS) : à valider à l'oreille par Juan David. Dépôt à garder privé (licence Flame
  Sound). Correctif : `levelup_ui._prewarm` ne plante plus si la scène est quittée pendant le préchauffage.

- 2026-11-11 (Claude, branche `claude/2026-11-11-habillage-ui`, **commit local + branche poussée, non fusionnée**) : plaque du thème (« métal peint » à l'époque, reprise par le thème « Cour des Astres Morts » à la fusion)
  sur les panneaux du hub (`_shell` de `hub.gd` : records, vestiaire, porte, combos), la carte d'atelier (`PlatePanel`) et la boîte de
  confirmation (`confirm_dialog.gd`) ; titres en `HeaderLabel`. 617 tests verts (Godot 4.7.2 Linux), captures
  `production/qa/evidence/*-habillage-2026-11-11.png`. Index des epics remis à jour d'après les statuts réels des stories.
- 2026-11-11 (Claude, même branche) : story `hud-de-combat/story-005` terminée — tableau de bord Tab avec en-têtes par rareté, graine fixe
  en bas (`src/ui/hud_sheet.gd`, `hud_model.gd` > `rarity_sections`, `seed_line`), tableau dessiné par-dessus le HUD (`z_index`).
  622 tests verts, capture `production/qa/evidence/hud-dashboard-2026-11-11.png`. Prochaine étape : fusionner dans `main` ;
  puis `hud-de-combat/story-006` (écrans de fin) et `story-007` (échelle et opacité du HUD).

- 2026-11-11 (Claude, branche `claude/2026-11-11-severe-vol`, partie de `claude/2026-11-11-habillage-ui`, **poussée, non fusionnée**) :
  nouveau modèle 3D de Sévère à la demande de Juan David (`assets/models/characters/chr_severe_rig.glb` + `chr_severe.tscn`,
  construit par `tools/blender/build_severe.py` depuis `source/severe_raw.glb` : décimation 131 000 → 30 000 triangles, matériau
  non métallique double face, squelette 13 os, 15 animations). Sévère lévite (`heroes/severe.json` > `levitation`) : élévation à la
  place du saut, chute plafonnée, attaque aérienne suspendue avec onde de choc au sol (`player.gd` > `_start_air_cast`,
  `roster_kit.gd` > `severe_plunge`, `severe_crescents.gd` > `slam`), animateur (`roster_animator.gd`), 5 sons
  (`tools/audio/gen_severe_sfx.py`). 624 tests verts, captures `production/qa/evidence/severe-*-2026-11-11.png`
  (outil `tools/qa/capture_severe.gd`). L'ancien `chr_severe_prototype.glb` reste dans le dépôt mais n'est plus utilisé en jeu.
  À valider en jeu par Juan David : ressenti de l'élévation, lisibilité de l'onde, sons.

- 2026-11-12 (Claude, branche `claude/2026-11-12-severe-astrale` = `claude/2026-11-11-vfx-heros` + `claude/2026-11-11-severe-vol`,
  **poussée, non fusionnée**) : réunit la nouvelle DA (interface, effets, sound design) et le travail sur Sévère. Conflits résolus en
  faveur de la nouvelle DA (`confirm_dialog.gd`, `hud_sheet.gd` garde les en-têtes de rareté et la graine) ; les 5 sons de Sévère
  passent au format des variantes (`severe_<événement>_1.wav`, `audio.json` > `files`, niveaux calés au RMS sur `build_sfx.py`).
  Effets de Sévère refaits dans la direction « Cour des Astres Morts » : zone annoncée pendant qu'elle arme, impact avec fissures
  de braise, éclairs rasants et colonne reliant Sévère au sol ; lueur discrète quand elle s'élève et se pose
  (`roster_kit.gd` > `severe_air_cast_begin`, `severe_plunge`, `severe_lift_fx`). Robe moins éclaircie (×1,1).
  627 tests verts, captures `production/qa/evidence/severe-arene-*-2026-11-12.png`.

- 2026-11-12 (Claude, branche `claude/2026-11-12-workflow-bs-skills`) : workflow multi-agents « bs-* » ajouté dans `.claude/skills/`
  (`bs-avance` = point d'entrée « avance », `bs-livraison` = branche/commits/PR, `bs-studio` + 15 équipes `bs-team-*`) ;
  autorisations git/gh non destructives ajoutées dans `.claude/settings.json`. Livraison par PR (pas de push direct sur `main`).
  `bs-avance` pose une seule question si la cible n'est pas claire ou si des priorités se valent, et termine par un résumé « En jeu / Sous le capot ». Commande `/claude-code-game-studios` ajoutée (porte d'entrée : charge `bs-avance` ou oriente vers une équipe). Aucun code de jeu modifié. Prochaine étape : fusionner la PR, puis dire « avance ».

## En cours
- À reprendre plus tard (hors périmètre du build alpha du 2026-11-16) : **typographie** et **tutoriel**.
- CI GitHub (constat du 2026-11-16) : le job « Run GdUnit4 Tests » échoue en 1 à 2 s sans runner attribué, sur `main`
  comme sur les PR ; cause non établie (onglet Actions, Settings > Billing). La PR #38 a été fusionnée sur la base des
  tests locaux. Tant que la CI ne tourne pas, lancer la suite en local avant chaque fusion.
- Têtes des héros (Claude) : les quatre sont faites (voir « Fait », 2026-11-14 soir et 2026-11-15). Méthode pour
  reconstruire une tête : `python3 tools/blender/build_hero_head.py <héros> <dossier> --source <GLB de main> --apply`
  (partir du GLB de `main` d'avant la nouvelle tête, sinon la tête est ajoutée deux fois ; modèles de repères LBF et
  Haar à télécharger dans `/tmp/sp/`, voir `align_faces.py`) ; aperçu en 3 s : `python3 tools/blender/preview_hair.py
  <héros> <dossier>` ; capture en jeu : `tools/qa/capture_tete.gd -- <suffixe> <héros>`. Prochaine étape : le corps du
  Fantassin (épaulière, cape). `tools/blender/rebuild_head.py` est l'essai précédent, gardé car `build_hero_head.py`
  réutilise ses fonctions.
- 2026-11-12 nuit (Claude, branche `claude/dev-2026-11-12`, partie de `claude/2026-11-12-severe-astrale`) : fin des epics MVP
  (Héros & compétences, Écran d'amélioration, Sons & musique, Profil, Menus & hub, HUD 006-007) puis systèmes Vertical Slice
  (mutateurs, événements, monnaies/méta, boss adaptatifs, tutoriel, arène procédurale).

- 2026-11-12 nuit, 2e session (Claude, branche `claude/dev-2026-11-12`, repartie de `main` à `3d8202b`) : tous les epics MVP sont
  clos ; systèmes Vertical Slice en cours par agents parallèles : mutateurs de partie, monnaies & matériaux, méta-progression,
  puis événements aléatoires, boss adaptatifs, tutoriel, artisanat, arène procédurale, PNJ du hub.

- 2026-11-12 matin (Claude, branche `claude/2026-11-12-ecrans-de-fin`, PR #2) : intégration du dev quotidien. La story
  `hud-006` avait été faite deux fois en parallèle ; la version de `main` est gardée, avec les corrections de la branche :
  raccourcis Entrée / Échap du HUD retirés (ils relançaient la partie par-dessus l'écran de fin, y compris sur un saut),
  verrou des boutons (`hud.json` > `end_screen_lock*`, `data_version` 3), une seule fin par partie, plus d'offre
  d'amélioration après la fin, focus visible. `end_screen_test.gd` isole le profil (sinon les fins de partie des tests
  ajoutent de la Maîtrise au profil). Suite complète 982 / 982 (Godot 4.7.2 Linux, session cloud) ; `main` seul : 972 / 972.

- 2026-11-12 après-midi (Claude, branche `claude/2026-11-12-evenements`, PR #3 qui contient aussi la PR #2, non fusionnée) :
  **Événements aléatoires**, premier lot jouable. `src/gameplay/events/` (règles pures, directeur serveur, autel),
  `assets/data/events.json` (`data_version` 4). Après les vagues 3, 6, 9, 12, 15, 18 : un Autel du Pacte (−10 / 20 / 30 %
  PV max contre une offre épique, plancher 50 %) ou une Anomalie de 60 s (Apesanteur, Rage du Sang). Jamais avec un boss.
  Bandeau d'annonce (seulement pour l'événement encore actif). Décisions notées dans le GDD (section Implémentation).
  Test GitHub : limite portée à 30 min (la suite dépassait 10 min). Suite complète 1 000 / 1 000 ; captures
  `production/qa/evidence/evenement-*-2026-11-12.png` (`tools/qa/capture_events.gd`).
  Reste : Marchand Louche, Faille Instable, Convoi Écrasé, flèche d'intérêt, son d'apparition.

- 2026-11-12 fin d'après-midi (Claude, branche `claude/2026-11-12-marchand-louche`, PR #4 qui contient aussi les PR #2 et #3,
  non fusionnée) : **Marchand Louche** (3e événement). `event_poi.gd` (ex-`event_altar.gd`, point d'intérêt paramétrable),
  règles F1 dans `event_rules.gd`, étal et achats validés par `EventDirector` (`request_buy`), écran
  `src/ui/merchant_shop.gd`, données `events.json` > `marchand_louche` (`data_version` 5). Correctif : Interagir près d'un
  autel ou du marchand ne ouvre plus le Forgeron (`forge_shop.gd` > `_hero_at_event`). Suite complète 1 010 / 1 010 ;
  capture `production/qa/evidence/evenement-marchand-etal-2026-11-12.png`. Reste : Faille Instable, Convoi Écrasé,
  flèche d'intérêt, son d'apparition, équilibrage des prix en jeu.

- 2026-11-12 soir (Claude, branche `claude/2026-11-12-armes-heros`, PR #5, partie de `main` à `cfe5fec` après fusion de la PR #4) :
  **armes des héros** d'après le GLB fourni par Juan David (`assets/models/weapons/source/armes_raw.glb` : un seul maillage de
  290 000 triangles). `tools/blender/build_weapons.py` sépare les quatre objets, recolore la texture par zone (cyan du croissant →
  flamme, gemmes des remparts → violet, épée inchangée), calcule une carte d'émission, décime et recuit une texture 1024 par arme :
  `wpn_epee_fantassin.glb` (7 000 triangles), `wpn_remparts_breche.glb` (2 × 8 000), `wpn_croissant_severe.glb` (3 200).
  Intégration : `player.gd` > `_fit_sword` (remplace la lame procédurale, `fantassin_sword.gd` supprimé), `chr_breche.tscn`,
  `chr_severe.tscn`. Effets : `src/vfx/weapon_aura.gd` + `assets/shaders/weapon_aura.gdshader` (aura bleue de la lame, violette des
  remparts, flammes des croissants, flambée à chaque coup), `src/vfx/sword_arc.gd` + `assets/shaders/slash_arc.gdshader` (trace
  bleue striée avec aileron vertical), `fx.gd` > `flame` (traînée des croissants). Aucune donnée d'équilibrage modifiée.
  Captures `production/qa/evidence/arme-*-2026-11-12.png` (`tools/qa/capture_weapons.gd`). Les sons n'ont pas été touchés
  (les banques Sonniss ne sont pas dans le dépôt). Les prototypes `wpn_*_prototype.glb` restent mais ne sont plus utilisés.
  À valider par Juan David : taille de l'épée et des remparts, intensité des auras, sens des gemmes (visibles de dos).

## Prochaine étape
- **Après la nuit du 2026-11-15** : voir `production/daily-reports/2026-11-15.md` > Points à valider. La mission 3D
  (modèles des héros, arène, monstres) reste suspendue par Juan David ; ne pas la reprendre sans contre-ordre.
- **Après la nuit du 2026-11-14** (voir `production/daily-reports/2026-11-14.md` > Prochaine étape) : marque des joues de
  Sévère (gros plan), dosage du rouge d'alerte sur les modèles d'ennemis, arène à vérifier en Forward+ et FPS sur GPU avec
  60 ennemis, quelques poses de Brèche / Demain-9, ultime du Fantassin figé ; seuils codés en dur de `_skirt_obstacles`
  à passer dans `enemies.json` ; `arena_cour.gd` duplique `terraces.height` et `half_size` (à lire dans
  `arena_layout.json`). Quand Juan David valide les monstres en jeu : retirer `enm_<id>.glb` TRELLIS et `enemy_motion.gd`.
- 2026-11-13 (Claude, tâche de nuit) : le focus ci-dessous a été livré (voir « Fait » et
  `production/daily-reports/2026-11-13.md`). Il reste en vigueur jusqu'au retour de Juan David en jeu.
- **CONSIGNE DE JUAN DAVID POUR LA PROCHAINE TÂCHE QUOTIDIENNE (2026-11-13) — FOCUS UNIQUE, rien d'autre sauf contre-ordre :**
  1. **Augments de tous les héros** : revoir chaque augment existant (`loot_items.json`, cartes `hero` / `kit`), évaluer son
     utilité réelle en jeu, retirer ou refaire les faibles (ex. « Cape du Dernier Souffle », légendaire jugée « pas ouf »),
     créer de nouveaux augments qui ont du sens pour le kit et le style de chaque héros (Fantassin, Brèche, Sévère, Demain-9).
  2. **Forge (écran de Vulcain 2.0, le Forgeron)** : la refaire visuellement et en clarté. Retour de Juan David : « pas très
     belle », « on comprend rien, saturé d'informations », textes devenus illisibles car trop petits, le nom « Vulcain 2.0 »
     n'est pas expliqué. Attendus : vrai travail de design graphique (hiérarchie, lisibilité, aération, gros textes lisibles
     en 1080p, moins d'infos à la fois, explication simple de comment l'utiliser), en GARDANT les PNG actuels de l'interface
     (`assets/ui/`, cadres et fonds). Présenter le Forgeron (qui il est, ce qu'il fait) en une phrase.
  Captures obligatoires avant / après depuis le jeu en 1600×900 et 1920×1080.
- **Fait le 2026-11-13 (Second souffle)** — ancienne demande : retravailler l'objet légendaire
  « Cape du Dernier Souffle » (`loot_items.json`, effet `last_breath` : une fois par partie, un coup mortel laisse à 1 PV
  avec 3 s d'invulnérabilité). Jugée « pas ouf » pour un légendaire : la rendre plus forte ou plus intéressante en jeu
  (ex. plusieurs déclenchements, onde de choc ou soin au déclenchement), en restant dans le budget légendaire (8 points).
- Tester une partie complète avec chacun des quatre héros pour ajuster le rythme, les ressources de forge et la difficulté des boss après cette intégration.
- Les anciens tests en attente sont tous réactivés dans `tests/` ; détails et captures dans `production/qa/integration-gameplay-2026-11-11.md`.

## Ne pas toucher sans en parler
- `assets/models/`, `assets/animations/`, `design/art/animation-workshop/` (travail visuel et d'animation de Codex).
  Levée ponctuellement par Juan David pour la tâche de nuit du 2026-11-14 (modèles des héros et des ennemis).
