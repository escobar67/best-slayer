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
- 2027-01-01, soir (Claude, PR 595) : **relecture neuve des ennemis en film : 6,7/10, défauts corrigés au cloud, à revoir sur le PC.**
  Mère-Crachat étourdie en plein bond : elle sautait d'une image à l'autre à l'arrivée du bond ; elle retombe maintenant de sa place, à côté du héros (`ABSCrapaud::DropFromHop`, `BSCrapaudMath::FallSpot`). Change un peu le jeu : on peut la punir sur place. Obstacle dessous : elle finit son bond.
  Morts des ennemis : fondu 0,05 → 0,16 s (`animation.json > death_blend_s`), la matière part à 55 % de la chute au lieu de 30 % (`presentation.json > dissolve.start_frac`), fissures d'Emprise coupées sur un mort (chevrons blancs qui flottaient).
  Pétard : sa coque disparaît 0,045 s après l'explosion. Coque de l'Astrarique : 60 % de son éclat au repos, 35 % quand elle attaque.
  Vérifié : crapaud 12/12, aaa 23/23, ennemis 47/47, bestiaire 21/21, boss_gestes 4/4, animation 33/33, vfx 52/52, boss 15/15, check-engine sans erreur. Non vérifié en jeu. À filmer image par image : contact du Pilon du Contremaître.
- 2027-01-01, 18 h (Claude, PR 595) : **Astrarique, écran bouché pendant les Orbites.** Les lunes se retiraient devant l'objectif mais pas leur traînée, un ruban plein de 1 m : chaque traînée s'affine maintenant avec la distance (`ShapeMoonTails`, `LensRoom`). La coque fermée ne reçoit plus que 35 % de l'éclat à chaque coup, pour laisser voir les gestes ; l'ouverture garde le sien. À revoir en film.
- 2027-01-01, fin d'après-midi (Claude, PR 595) : **un boss tué à genoux ne se redresse plus d'un coup.** `BSBodyPose::Posture` coupait la tenue « rompu » à la première image de la mort (le haut du Contremaître sautait de 3,9 m, 30 cm au plus maintenant). Elle se défait en 0,8 s (`PostureShare`) et les pieds restent tenus tant qu'elle abaisse le corps. Test : `Body.BossEtourdis`. Rouge connu et étranger à ce lot : `Bestiary.WavesKeepTheirWeight` (budget des vagues).
- 2027-01-01, fin d'après-midi (Claude, PR 595) : **les films des héros montraient les valeurs de Godot**, car `filmer_heros.ps1` lançait le jeu avec `-BSSansReglages`. Retiré. Le saut de caméra de l'ultime de Sévère venait de là. En plus : pincement et coup de lentille adoucis (`reglages/heroes/severe.json > ult_camera`), recul pendant l'ultime 210 → 150 cm. À revoir en film avec les vrais réglages.
- 2027-01-01, après-midi (Claude, PR 595) : **défauts vus dans les films des héros corrigés.** Pendant l'arrêt sur image, le héros qui file reste à 40 cm au plus de sa capsule (`BSHitstopReturn::Held`, charge de Demain-9 qui sortait de l'image). La caméra de mort vise le bassin (`FBSHeroShotInput::PelvisOffsetM`), car les nouvelles morts tombent en arrière.
  Coup 2 de Sévère : flamme née de la vraie main gauche. Bélier de Brèche : deux fois moins de débris, dalles sous la hanche. Aiguilles d'Élan de Demain-9 plus courtes et plus écartées (`vfx.json > demain_9 > charge`). Ultimes : recul de caméra en 0,28 s (Sévère) et 0,22 s (Demain-9) au lieu de 0,08.
  Cloud : 12 modules verts. Restent à voir en jeu sur le PC. Connu : pose de plongée de Brèche visible deux images seulement quand elle plonge de bas ; pieds qui glissent (Sévère après sa compétence, Fantassin à l'atterrissage).
- 2027-01-01, nuit (Claude, PR 595) : **gestes des quatre héros refaits** avec les packs gratuits d'Epic : Fantassin 25, Sévère 22, Brèche 16, Demain-9 7. Fichiers sur le PC seulement ; sans eux, chaque héros garde ses anciens gestes.
  Outils : `unreal/tools/heros/gestes_severe.py`, `gestes_breche.py`, `gestes_demain9.py`. Calage d'un relâché propre au pack : `presentation.json > clip_pack > charge_pose`. Arrêt sur image : un clip lancé sans fondu prend sa pose tout de suite (`BSModelPresenter`).
  **Gel corrigé** : une montée de niveau pendant la mort du héros mettait la partie en pause en pleine chute ; les cartes attendent son retour (`UBSProgressionSubsystem::SendQueued`).
  PC : compilé, 259 tests ciblés sur 259 (toujours avec `-BSSansReglages`, comme `build-and-test.ps1`), courtes scènes filmées, aucune vague entière. Images : `production/qa/evidence/animations-*/jeu-*.jpg`. Attend l'essai de Juan David.
- 2026-12-31, nuit (Claude, PR 595) : **gestes du Fantassin refaits en entier** avec deux packs gratuits d'Epic (Greystone, Kwang), sur le PC seulement (`Content/BestSlayer/AnimationsParagon/`, ignoré par git : dépôt public).
  Traînées calées sur la lame (`presentation.json > clip_pack > slashes`, mesures `lames-impact.json`), vrille en phase avec la frappe (`spin.lead_s`), coup reçu presque sans fondu (`blend_s.hit`). Outils : `unreal/tools/heros/recibler_packs.py`, `controler_packs.py`, `filmer_heros.ps1`.
  PC : 161 tests ciblés, 0 rouge. Relectures AAA sur images du jeu : 6,5, 6 puis 6,9/10. Reste : ultime trop figé après l'impact, croix de charge à l'écart de la lame, arc de vrille un peu haut. `bs.Anim.Pack 0/1` compare avec les anciens gestes.
- 2026-12-31, soir (Claude, PR 595) : **le jeu Unreal accepte des gestes de packs sous licence** (demande de Juan David : refaire toutes les animations du Fantassin). Un clip placé dans
  `Content/BestSlayer/AnimationsParagon/fantassin/` sous le nom du geste du jeu passe devant celui du modèle (`presentation.json > clip_pack`, impacts dans `Data/clips_fantassin.json`),
  sans geste écrit par-dessus ; `bs.Anim.Pack 0` pour comparer. Ces fichiers restent sur le PC, jamais dans le dépôt (public). Sans eux, rien ne change. **Gestes eux-mêmes : en cours sur le PC.**
- 2026-12-31 (Claude, PR posée sur la 582) : **nouveau Fantassin sans cape dans Unreal** (modèle fourni par Juan David, Q-120). Préparé par `unreal/tools/heros/fantassin_sans_cape.py`
  (os remis au repère du jeu, 53 gestes recalés, poing fermé sur l'épée, lames contre le dos, lueur des fissures), masque de matières recuit, `etoffes.json > fantassin > waiting` : ni os
  ni simulation de cape, bras gauche libre. Preuves : `production/qa/evidence/unreal-fantassin-sans-cape-2026-12-31/`. **Jamais compilé MSVC ni vu en jeu : P120.**
  Reste : modeler la cape sur ce corps (mode d'emploi : `unreal/README.md`) ; la part Fantassin de la PR 588 (ancienne cape) devient caduque ; portraits et splash montrent encore la cape.
- 2027-01-01, après-midi (Claude, PR 602, même fil) : **la 602 a tourné une fois sur le PC (courte scène), relue 5,5/10 ; passe « combat de boss ».** Q-136, Q-137, à juger P135 et P136.
  Boss qui s'effaçait en entier : `FBSAaaHole` (à refaire sur le PC : `setup_aaa_materials.py`). Caméra d'un boss à genoux : `FBSBossFraming::Kneel`. Cassures du ciel : hachage entier dans `build_fonderie_kit.py > build_sky` (à refaire sur le PC ; les nuages changent de dessin). Cause probable, pas encore prouvée à l'image.
  Deuxième scène sur le PC : encore 5,5/10 (ciel réparé, sans cassure). Deuxième passe, Q-138, à juger P137 : pose « étourdi » du Contremaître refaite (`animation.json > contremaitre > postures, floor_bones`, aperçu `tools/body-motion/etourdi.sh`),
  trou franc et limité en profondeur (`HoleZ`, `setup_aaa_materials.py` à refaire), lame d'exécution du Fantassin réduite, jauge « Étourdi » qui se vide, perte de vie qui brille. Les éclairs cyan étaient `FantassinCracks`, posés sur la capsule du boss debout.
  Troisième scène sur le PC : 5,8/10. Troisième passe, Q-139, à juger P138. Boss invisible à la chaîne : `BSHeroLensComponent::HeroLensGapCm` comptait les os de la chaîne comme sa chair. Aussi : `BSAaaHeroLook` (profondeur du trou),
  `BSVfxSim::BuildParticles` (`BeforeHero` sur la poussière), `BSBossFraming::BetweenDeg` (pieds), `BSChainSim` (`bCalm`), sursaut étourdi réduit de moitié. Bande turquoise et ocre vue à gauche pendant l'exécution : un cerclage cassé des débris (`vfx.json > remains.contremaitre.ring`, mis à 0).
  Quatrième scène : 6/10. Quatrième passe, Q-140, à juger P139. **Refaire M_AaaFade** (`tools/setup_aaa_materials.py`, bord net du trou). Aussi : `BSVfxSim::SolidBeforeHero`, `FScene::bWholeHero`, `BSChainSim` (chute libre et lourde à terre), `PathHeat`.
  Cinquième scène, avec les nouveaux gestes : 5,8/10. Cinquième passe, Q-141, à juger P140. Lumière rouge au sol à la mort du boss : origine pas encore trouvée ; `bs.Lumieres 1` écrit dans le journal chaque lampe proche du héros. `Bestiary.WavesKeepTheirWeight` était rouge depuis Q-130 : il pèse maintenant les nouveaux types à budget de vague égal.
- 2027-01-01 (Claude, fil « plaisir et AAA », posé sur la PR 582, contient la PR 593) : **les cinq manques de l'audit plaisir, sauf les gestes des héros** (fil des animations). Décisions Q-130 à Q-135, à juger P130 à P134. **Rien compilé ni joué dans Unreal : tests cloud et aperçus seulement.**
  Rythme : `BSWaveTables`, `reglages/arena_waves.json > modes.*.rhythm` ; mesure `BestSlayer.CourbeVagues.Rapport` (`BS_SANS_RYTHME=1` donne l'avant). Temps à 3 ennemis ou moins : 54 à 20 % en complète, 61 à 27 % en rapide. Bornes de test changées exprès : complète 12 min au moins (13 avant), gain de temps des pièges 0,85 min (0,75 avant).
  Boss : `BSBossExecution` (règles), `BSBossExecutionStage` (bond, caméra, arrêt), `BSExecutionSign`, `BSVfxRecipes::BossExecution` (une forme par héros). **Reste : un vrai clip `kit__execution` par héros**, sinon repli ; portée des lames de Sévère, Demain-9 et Brèche supposée (`bosses.json > execution > heroes`).
  Builds : `BSBuildForms`, `BSFormMatter`, `UBSBuildFormComponent`, module `formes`, aperçu `unreal/tools/formes-preview`. Restent : les cinq transformations de famille sans forme, métal et cristal sans vrai reflet.
  Impact : `vfx.json > clear_view`, hiérarchie des coups dans `BSAaaExtra`. Restent violets : icônes, portraits et lueur des modèles de Brèche et de Demain-9.
  Protocole réseau 119 (118 pris par la PR 586). Relecteur neuf : 6,5/10. Sous AAA : impact de Brèche à l’exécution, coup léger petit, zones au sol dominantes en foule, aucune preuve dans Unreal.
- 2026-12-31, nuit (Claude, fil « Vulcain », PR posée sur la 582) : **Vulcain n'est plus un robot forgeron** (demande de Juan David, Q-121). Nouveau buste peint au hub, vieux demi-dieu déchu, dark fantasy ;
  `FBSMenuHubOverlay::PaintSmith` refait (buste ancré au bas de l'écran, une seule ombre, texte plus grand, lueur et éclats animés) ; phrases sans acier ni forge ; ancien robot retiré de `render_lieux.py`.
  Images refaites par `unreal/tools/vulcain_buste.py`. Relu 8/10. **Attend le PC** : ligne P121 de `a-juger-sur-pc.md`.
- 2026-12-31, soir (Claude, fil « Ajouter les réglages du menu Échap », PR posée sur la 582) : **options au complet, et qui agissent dans le Play de l'éditeur.**
  Sensibilité et luminosité existaient, mais l'image ne changeait pas en jouant depuis l'éditeur, et Échap y arrêtait la partie. Décisions S-34 à S-37.
  Nouveaux : textures, décor lointain, éclairage, reflets, netteté, flou, compteur d'images/s, témoins de luminosité, vitesse verticale, axe horizontal, zone morte, son en arrière-plan.
  En partie, le panneau se range à gauche et laisse voir le jeu. Deux relecteurs neufs : 6/10 puis 6,5/10 ; corrections de la seconde pas renotées.
  Images : `production/qa/evidence/unreal-options-2026-12-31/` (interface dessinée au cloud sur une vraie capture du jeu). Témoins refaits par `unreal/tools/temoins_luminosite.py`.
  Restent : DLSS/FSR, HDR, choix du moniteur, « Garder cet affichage ? » après un changement de fenêtre, libellés trop petits à 150 %.
  **Jamais compilé avec MSVC ni vu en jeu : P101 à P104.**
- 2026-12-31, 18 h (Claude, même fil, PR 582) : **6e relecture (6/10 sur `6c3c7e3f`), mort des boss, ultimes et fin de partie corrigés.** Passage PC : 1 233 tests, 0 rouge, 10 parties gagnées sur 11, 0 plantage.
  Mort d'un boss : le plan s'élargit quand un mur bloque la caméra (`FBSFallShot::Widened`, `Framed`, `end_stage.fall.fov_max_deg`) et le héros sort de la dépouille (`FBSEndShot::StepOut`, seul le décor l'arrête).
  Ultimes : la salle s'assombrit avant la frappe, pour les 4 héros (`Vfx/BSAaaUltHush`, `BSAaaUltStage`, `vfx_aaa.json > ult_stage`) ; images rémanentes de Demain-9, couronne de Sévère plus haute,
  citadelle de Brèche en porte fortifiée (`BSVfxRecipes`). Une pierre haute posée exprès porte `FBSVfxSpike::bMonument`, sinon elle est rabotée de loin.
  Un seul écran de victoire dans les captures du pilote ; éclair d'arrivée des boss moins laiteux ; chiffres de dégâts au-dessus des barres de vie ; le pilote n'est plus repoussé par un boss hors limites.
  Aussi : le rideau de lumière d'une porte s'affine et s'éteint près de l'objectif (`ABSMatchMarker::GateAway`), il barrait l'écran au sortir de la porte ; les blocs du Recycleur deviennent transparents contre la caméra ou devant le héros (`FBSAaaOcclusion::BlockNear`).
  Vu sur le PC le 31/12 à 21 h 30 (1 205 tests, 0 rouge, 10 parties sur 11, 0 plantage ; preuves `unreal-matin-2026-12-31-2004`) : mort des boss bien cadrée. Repris ensuite, à revoir : pénombre des ultimes trop forte (`dark` 0,4), traits de lumière des portes supprimés de près, grandes aiguilles de Demain-9 effacées près de l'objectif.
  **Consigne de Juan David (31/12) : plus de série de 11 parties à chaque correction ; filmer la courte scène concernée et montrer avant / après.** Restent : violet commun à la Faille et à deux héros, sol brillant de la Fonderie, Sévère qui flotte.
- 2026-12-31, soir (Claude, même fil, PR 582) : **5e relecture (5,5/10 sur `3a4dec1f`), caméra et dangers corrigés.** Passage PC : 1 230 tests, 0 rouge, 11 parties gagnées sur 11.
  Chute du boss final : plan large qui montre le géant en entier et le héros devant lui (`Presentation/BSFallShot`, `presentation.json > end_stage > fall`, option « Plans cinématiques » respectée) ;
  l'objectif ne descend plus sous 85 cm (`camera_arm.lens_floor_m`) ; un ennemi ou un boss qui bouche la vue du héros devient transparent, l'objectif dans son corps compris
  (`FBSAaaOcclusion::Blocks`, `UBSAaaHeroLook::StepVeils`, plaques portées comprises). Cadran et bandes des Orbites de l'Astrarique en dalles brisées communes (`FBSAaaZoneMark::Shape` 4 = quartier,
  `UBSAstrariqueVisuals::FeedDial`, aussi chez un invité) ; rouleaux du Recycleur en métal usé avec grain (`GrinderDrum`) ; flammes du héros moins blanches, déchirées, pâles devant lui
  (`FBSVfxSim::FlamePack`, `BeforeHero`). Le pilote ouvre maintenant le vrai écran de bilan : les anciennes captures `victoire_06s` ne montraient que le repli du HUD.
  À-coups de 220 à 295 ms à chaque vague : c’était l’écriture des captures du pilote, pas le jeu (0 chargement bloquant en partie) ; le rapport les met à part (`a_coups_hors_captures`).
  HUD : nom du boss jamais écrit deux fois à son arrivée, lignes de vague effacées sous une annonce, porte la plus proche mise en avant. **Attend le PC, puis note.** Restent : matières inégales (Contremaître, peau de Sévère).
- 2026-12-31, après-midi (Claude, même fil, PR 582) : **4e relecture (5,7/10 sur `89870032`), image refaite pour Unreal, sans copier Godot** (cadre fixé par Juan David à 11 h 21 UTC :
  seul le gameplay se porte, le rendu vise l'AAA). Caméra : elle s'écarte des murs et passe par-dessus les obstacles bas (`presentation.json > camera_arm.room`), ne filme plus le ciel face à un
  boss (`boss_close.head_screen`, `peak_share`). Robot de Sévère remis à portée (le Contremaître ne mourait pas) ; le pilote garde le boss à l'image et photographie enfin la frappe des ultimes
  (`ultime_N_frappe`, `_suite` : avant, seulement la préparation). Pierre des dangers et des débris en vraie roche (`Data/matieres_effets/pierre_brisee.png`, ambientCG Rock030, CC0 ; lueur dans
  les fentes, `setup_vfx_materials.py`) ; arrivée d'un ennemi = sol crevé (`BSVfxRecipes::GroundBreak`) au lieu de trois cônes ; orbe du Tireur en acide (`M_OrbAcid`, `setup_play_materials.py`) ;
  lambeaux plus petits, un tiers de restes en moins ; préparation de l'ultime de Demain-9 (`DemainWindup`) ; Radôme éclairci (`arena_render_radome.json`) ; vie des boss (Q-105).
  **Attend le PC : matières à refaire (matin.ps1 le fait), puis note.** Restent : portes gothiques au Radôme, ambiance de la Cour de jour, hub, écran de victoire, à-coups au premier Faucheur et Tireur.
- 2026-12-31, fin de nuit (Claude, même fil, PR 582) : **3e relecture (6/10 sur `63f1910b`), défauts d'image corrigés sans le PC.** Passage PC : 1 229 tests, 0 rouge, 8 parties filmées
  sur 8 gagnées, coupé avant les 3 dernières. Héros brûlés en blanc = lampes d'effets en carré inverse, sans limite de près : nouvelle chute douce (`Vfx/BSSoftLamp.h`, à prendre pour
  toute lampe d'effet proche d'un corps) ; montants de porte cachés contre la caméra (`ABSMatchMarker::ClearView`) ; caméra qui suit la chute du boss sans viser le ciel (`BSBossCamera`) ;
  plan de victoire qui fuit une dépouille au premier plan (`FBSEndShot::Foreground`) ; plus de chiffres sur un boss mort ; bandes des Orbites de l'Astrarique en dalles disjointes ;
  colonne sombre derrière le bilan ; consigne du convoi lisible, effacée sous une annonce ; vie des boss (Q-105). **Rien de cela n'a été vu en jeu : attend le PC.**
  Restent : antenne du Radôme en bas d'écran, héros mêlé aux ennemis au corps à corps, ultime de Demain-9 à juger à son sommet, éclats de pierre encore bruts.
- 2026-12-31, nuit (Claude, même fil, PR 582) : **2e relecture sur le PC (5,5/10, plus sévère que la 1re), défauts de combat corrigés.** Passage PC sur `573219ee` : 1 228 tests, 0 rouge,
  10 parties gagnées sur 11. Écran noir au Radôme = un éclat de pierre des effets, énorme près de la lentille : taille bornée selon la distance à l'œil (`BSVfxSim.cpp`, `StoneSpan`) ;
  mort d'un boss cadrée 4 s et héros écarté de la dépouille (`BossCameraFallS`, `FBSEndShot::StepOut`, `UBSEndStage::ClearCorpse`) ; vêtements blancs moins brûlés (`PALE_KNEE`,
  `setup_materials.py`, matières à refaire) ; Cadran de l'Astrarique en aiguilles et plaques disjointes au lieu de triangles crème ; caméra qui recule pendant l'ultime de Sévère
  (`MatchCrownArmCm`) ; voile et texte plus clair en haut du HUD (`BSHudGuides::PaintTopShade`) ; vie des boss en partie rapide (Q-105). **Attend le PC** : même passage, puis note.
  Restent : décor du parvis, ambiance du Radôme et de la Cour de jour, décor de premier plan devant la caméra.
- 2026-12-30, 23 h (Claude, même fil, PR 582) : **défauts de la relecture (6,5/10) corrigés, avant le dernier passage PC.**
  Porte des vagues en vrai modèle (`prp_porte_vague.glb`, `arena_traps.py > build_porte`) ; portail du parvis en tourbillon (`Vfx/BSHubPortal`) et lune sur l'arrivée ;
  l'objectif ne sort plus de la Cour (`FBSArmEase::Within`, `FBSArenaStage::ViewHalfM`, cause du passage à travers le mur non trouvée, positions écrites au journal
  des captures) ; entrée d'un boss sans contre-plongée (`boss_focus.max_up_deg`), éclat sous les bandes noires ; nom d'un lieu effacé sous une annonce, avis de la
  forge sur fond plein ; éclats, flammes et débris effacés entre l'œil et le héros (`EyeGlowCm`, `EyeSolidCm`, `flipbooks.near_fade_m`) ; grain et fentes sur les
  débris de pierre (`M_VfxSolid`, à refaire par `setup_vfx_materials.py`) ; messages du moteur coupés en jeu. **Attend le PC** : même passage, puis note finale.
- 2026-12-30, fin de soirée (Claude, même fil, PR 582) : **images du PC relues, puis corrigées.** 4 boss meurent en jeu, 0 test rouge sur 1 227. Bilan de fin
  directe affiché 1,9 s après la chute (il couvrait le plan de fin) et titre sorti des bandes noires (`BSMatchHud.cpp`) ; plan de fin qui contourne ou survole la dépouille
  (`BSEndStage::ChooseSide`, `FBSEndShot::BoneRadius` et `SetLift`) ; voile en haut du HUD pour les ciels clairs ; captures `mort_*` de la partie de contrôle ;
  `import_models.py` vide le dossier sur le disque quand l'éditeur refuse. PR 583 (relief du sol) fusionnée dans cette branche.
  Partie rapide : vie propre à chaque boss final (Q-105), Astrarique tombait en 13 s et le Recycleur tenait 7 minutes. **Attend le PC** : même passage.
- 2026-12-30, nuit (Claude, même fil, PR 582) : **sur le PC, aucun réglage propre à Unreal n'était lu.** `BSGamePaths::EditorAssets` rendait un chemin relatif
  (« ../../../Documents/… »), que `BSDataTuning::FileFor` compare à un chemin absolu : `Data/reglages` était ignoré en silence, en jeu comme dans les tests. Tout ce que
  la PR 567 règle par ces fichiers (combat, boss, objets, HUD, cartes) n'a donc jamais été vu en jeu. Corrigé, avec une ligne au journal au démarrage, une erreur si le dossier
  manque, et le test `BestSlayer.Data.ReglagesPoses`. Les notes et les captures du PC d'avant ce commit jugent le jeu SANS ces réglages.
- 2026-12-30, soir (Claude, même fil, PR 582) : **premier passage sur le PC, puis corrections.** Compile, se lance, aucun plantage en jeu, mais corps blancs.
  Cause : `Carte.Sample` dans la matière des pièces, interdit en lancer de rayons, le maître entier ne compilait plus (`matiere_noeuds.py`, garde ajoutée dans `check_matieres.py`).
  Aussi : clips absents recherchés sur le disque à chaque apparition (`BSModelPresenter::Clip`), test de musique qui plantait et coupait toute la série, tests qui
  mesuraient les textes à 0,45 cadratin (`BSTestPaint.h` lit les vraies polices), réglages rendus aux tests qui les vérifient (`BSDataTuning::FScopedOn`), empreinte du
  parvis comparée par sommes. Neuf : `BS_COMME_PC=1 bash run.sh menus interface` joue ici les tests comme le PC ; `-BSFinalWave=1 -BSAutoPlayPower=4` filme la mort
  d'un boss tout de suite (4 parties `-direct` dans `matin.ps1 -Retour`) ; une partie de contrôle mise en pause par le clavier repart seule. **Attend le PC** : même passage.
- 2026-12-30 (Claude, fil « Rendre Unreal aussi complet que Godot ») : **version jouable, corrections de l'audit et derniers manques réunis** sur
  `claude/project-thread-nyxdc1` (PR 580 + PR 567 + ce fil). Chaîne du Contremaître avec ses propres maillons (`BSChainSim`, `BSBossChain`) ; vraie chute du
  Contremaître, de la Mère-Crachat et du Recycleur (`BSBodyFall`), fracas au vrai point de choc ; décor qui perd ses couleurs au fil de la partie (`BSArenaFade`,
  `decor_saturation.py`, `MPC_BS_Decor`). Décisions Q-99 à Q-104, relecture AAA 7,5/10 puis ses 4 défauts corrigés. Preuves : `production/qa/evidence/unreal-parite-2026-12-30/` (aperçus hors moteur).
  **Attend le PC** : compiler, `matin.ps1 -Retour` (nouveau modèle `bos_contremaitre_maillon`, matières des arènes refaites), puis juger les trois morts, la chaîne
  sur le corps couché et les couleurs après 20 minutes. Le contrôle `horde` reste rouge (Q-98).
- 2026-12-30 (Claude, PC de Juan David, « dernière version jouable ») : **premier passage complet sous Unreal 5.9 réel** (bcb379c6, `claude/project-thread-z2gjur`).
  Corrigé : boss tous en signature rouge (`BSVfxConfig.cpp`, `EndsWith("")` est faux dans Unreal), vecteurs non initialisés, `WalkHeight` qui ignorait les
  bassins de la Cour, normales nulles de la Cour, `setup_materials.py` / `import_models.py` / `build_fonderie*.py` (fonctions absentes en 5.9).
  Tests : 996 passent, 2 échouent, propres aux tests : `Menus.Parvis` (empreinte de hub_decor.glb, arrondis MSVC) et `Menus.Roster` (portraits factices).
  Aussi : plan de victoire collé au héros par la boîte de la dépouille du boss final (`BSEndStage.cpp`), croix du Fantassin cachée pendant le lancer
  (`BSBladePresenter.cpp`), texte jaune des ombres retiré de l'écran (`DefaultEngine.ini`). Contrôle AAA avant ces trois reprises : 5,5/10.
  Prochaine étape : coût des ombres de la Cour (maillages sans Nanite), portails et débris trop lisses, ultime de Sévère brûlé, héros masqué dans le Radôme.
- 2026-12-30 (Claude, fil « Corriger la sensibilité souris Unreal ») : **souris Unreal doublée** (S-33). `presentation.json > camera.mouse_rad_per_px`
  passe de 0,0025 à 0,005, repli C++ aligné dans `BSPresentationData.h`, contrôle ajouté à `BestSlayer.Play.PresentationDataLoads`. Le curseur d'Options
  (10 à 300 %) existait déjà. **Attend le PC** : compiler, puis juger la vitesse en jeu.
- 2026-12-27 (Claude, fil « Corriger le jeu Unreal sans PC », PR 567) : **dernière passe d'image, après un audit neuf à 7,6/10.**
  Décisions Q-66 à Q-98. Gestes écrits par-dessus les clips (`Data/gestes.json`), dangers au sol en dalles levées (`Vfx/BSBrokenGround`), rangs de lumière en
  foule (`Enemies/BSCrowdRank`), pièges d'arène rééquilibrés (Q-85), Tank, Tireur et Pétard resculptés, Radôme et Cour rééclairés, équilibre des héros terminé.
  Reprise du 30 (Q-92 à Q-98) : bords des dangers en pierre cassée (juge 8,7), boss dégagé à 60 ennemis (juge 8,3). Image du jeu à 8,0/10 avant ces deux passes.
  **`run.sh horde` est ROUGE** : `verifier.py` relève 38 dépassements sur 56 vues et arrête le module avant ses 3 tests C++, verts quand on les lance à part. Aucun seuil baissé.
  Contrôles neufs : `check_couleurs.py`, `check_trio.py`, `arena/foule/verifier.py`. **Attend le PC** : `matin.ps1 -Retour`, puis P93 à P97. Jamais vu en jeu.
- 2026-12-26 (Claude, fil « Pousser le jeu plus loin, sans PC ») : **l'arène se transforme après chaque boss** (Unreal seulement, choix de Juan David, Q-65).
  Règles pures `Match/BSArenaShift`, mise en scène `Match/BSArenaShiftStage`, réglages `unreal/BestSlayer/Data/arena_mue.json`. Posé par `ABSMatchDirector::TickShift`
  une fois la dépouille à terre, avant les cartes ; remis en place à la reprise ; coop : événement `mue`, protocole 117. Les apparitions évitent les pièges.
  Modèles : `unreal/tools/blender/arena_traps.py` vers `unreal/tools/props/prp_mue_*.glb`. Tests : `run.sh arene_mue net`. **Attend le PC** : jamais compilé par MSVC,
  jamais vu en jeu ; `prepare-models.ps1`, `import_models.py`, puis ligne P92 de `production/qa/a-juger-sur-pc.md`.
- 2026-12-26 (Claude, fil « Corriger le jeu Unreal sans PC », PR 567) : **une vingtaine de lots assemblés sans jamais compiler sur le PC.**
  Décisions Q-01 à Q-64 dans `unreal/DECISIONS.md`, section 11. Rien n'a été vu en jeu.
  **Réglages superposés** : `unreal/BestSlayer/Data/reglages/<même chemin>.json` se pose sur `assets/data/`, qui ne bouge pas. Une clé retirée rend la
  valeur de Godot. `-BSSansReglages` coupe tout : c'est ainsi que tournent les tests du PC, pour comparer avec Godot. Mode d'emploi : `reglages/README.md`.
  **Lots, jeu** : héros, caméra, animation, capes, ennemis, bestiaire (Arpenteur, Bourdon, Glaneur), boss, économie, Foyer, partie, joueurs (codes, duel).
  **Lots, image et son** : matières, horde (contour, sols, Élites), cartes, écrans, HUD (deux passes), textes français et anglais, son, musique, mixage.
  **Lots, livraison** : jeu empaqueté (`unreal/tools/livrer.ps1`), profils d'image selon le PC. Équilibre des héros : fini le 27.
  Protocole réseau 116. La musique se refait avec `unreal/tools/music/` (`derive_music_layers.py` n'existe plus).
  **« Ton tueur »** reste refusé, voir l'entrée du 25.
  **Attend le PC**, une seule commande, tous programmes Unreal fermés : `unreal\tools\matin.ps1 -Retour` (voir `unreal/README.md`, « Sur le PC »).
  Elle compile, teste, réimporte modèles, matières, sons et décors, met de côté les anciens sons sans source (`Saved\anciens-sons`), joue une partie par
  héros et par boss, puis empaquette le jeu. Essayée à blanc sur le cloud, étape par étape et panne par panne, avec de faux programmes ; jamais
  encore avec le vrai Unreal. Elle finit par un bilan : tout est vert, ou les lignes ROUGE et ORANGE. La même commande reprend tout. Ensuite : `production/qa/a-juger-sur-pc.md`, lignes P62 à P91.
  Plus gros risques : `USpringArmComponent::BlendLocations`, `UInputDeviceSubsystem`, matières qui compilent, coût de 60 ennemis et des quatre lampes.
  **Tranché** : la partie courte donne ses gains et ses statistiques, avec un record de temps à elle ; il ne bat jamais celui d'une partie complète (S-10).
  **Relancer les contrôles du cloud**, depuis la racine :
  `bash unreal/tools/cloud-tests/run.sh [module...]` (logique, un module ou tous) ; `bash unreal/tools/cloud-tests/check-engine.sh` (syntaxe sans moteur) ;
  `python3 unreal/tools/cloud-tests/tuned_data.py . --check` (réglages) ; puis `check_textes.py`, `check_sounds.py`, `check_melee_mix.py`,
  `check_matieres.py`, `check_models.py` et `check_embarque.py`, tous dans `unreal/tools/`.
- 2026-12-25 (Claude, fil « Pousser le jeu plus loin, sans PC ») : **« Ton tueur » retiré de la version Unreal**, à la demande de Juan David (idée jugée peu
  claire et peu amusante). PR 570, 571 et 572 annulées ; ne pas la reproposer. Gardé : la réparation des modules de test `economie` et `equilibre`.
- 2026-12-30 (Claude, fil « Améliorer le ressenti du combat ») : **relief du sol de la Fonderie sous Unreal** (idée tirée
  d'un réel de Juan David, déjà en place sous Godot). `build_fonderie_kit.py > RELIEF` : parallaxe du grain (carte de
  hauteur `pierre_grain/height.jpg`, trois lectures) sur le dessus des dalles, creux ombrés, et fissures devenues de vraies
  entailles (calcul direct, sans relire la texture). Même chose pour la grande cour du PvP. Les éclats arrachés par le
  Fissureur gardent des creux ombrés, sans parallaxe. Réglages : `fonderie_look.py > FLOOR > relief, crack_deep, relief_steep, hollow`.
  `hlsl_view.py … sol` montre le vrai HLSL vu par la caméra de jeu, avec et sans relief → `production/qa/evidence/
  unreal-sol-relief-2026-12-30/`. `check_fonderie.py` : 41 nœuds HLSL compilés, 0 erreur. Rien vu dans Unreal : relancer
  `build_fonderie.py` sur le PC pour reconstruire les matières, puis P100.
- 2026-12-24 (Claude, fil « Porter les modèles 3D vers Unreal ») : **Rempart de Brèche en blocs de grès sculptés** (R83 à R85, seconde PR après la 566).
  `unreal/tools/blender/rempart_profile.py` relève le contour de la vitrine (creusé côté héros, recouvrement 0,86, silhouette validée par le contrôle AAA
  avant texture) dans `rempart_profile.json` ; `hero_weapons.py breche` bâtit voussoirs biseautés, noyau plein derrière les joints, bloc de gemme, bandeau,
  deux arcades percées dans l'axe de la caméra du jeu (pièces gauche et droite distinctes, deux cuissons), doublure de fer foncé à traverses et rivets.
  `models.json > breche_arme` repasse en `unreal_props`, look « aucun ». Planche : `rempart_silhouettes.py` (`BS_SHEET_FINAL=1`),
  `production/qa/evidence/unreal-armes-vitrine-2026-12-24/R83_rempart_planche.png`. Relecteur neuf et contrôle AAA : 6,5/10.
  Fichier ramené de 21 à 5 Mo (R86) par `unreal/tools/glb_lighten.py`, appelé par la construction ; restent R87 et R88, mineurs. **Attend le PC** :
  `prepare-models.ps1`, `setup_materials`, capture en combat.
- 2026-12-24 (Claude, fil « Porter les modèles 3D vers Unreal ») : **éclats de combat de Sévère = vitrine de la forge** (R80, PR 566).
  `unreal/tools/blender/hero_weapons.py severe` régénère `unreal/tools/props/wpn_severe_eclats.glb` (croissant d'obsidienne de la vitrine, 2 556
  triangles, cartes cuites ; mêmes nœuds Fragment et Fragment2, axe et longueur) ; `models.json > severe_eclats` passe en `unreal_props`.
  **Brèche reste sur le Rempart Tripo et l'ivoire** : le volume tiré du concept (`hero_weapons.py breche`, `hero_weapons_breche.py`) a été refusé au
  contrôle AAA (5/10 : R83 volume, R84 doublure bleue, R85 gemme) et sera repris dans une PR à part ; la rangée Brèche « après » de la planche
  `production/qa/evidence/unreal-armes-vitrine-2026-12-24/` montre cette version refusée. **Attend le PC** : `prepare-models.ps1`, `setup_materials`,
  capture en combat.
- 2026-12-24 (Claude, fil « Porter le réseau et la coop vers Unreal ») : **Débordement en ligne** (protocole 107, décisions N-64 à N-78, U108). Hôte : `Net/BSNetHostDuel.cpp`
  sous `ABSNetPvpHostGameMode`. Invité : `ABSNetPvpGuestGameMode`, `ABSNetPvpGuestDirector`, `BSNetGuestDuel.cpp`, comptoir des cartes et de la forge `FBSNetPvpDesk`.
  Règles suivies : `PvP/BSPvpMirror` et `Net/BSNetPvpMirror`. **Fichiers communs touchés**, neutres hors ligne : `PvP/BSPvpDirector` (témoin, relève, attente, membres
  protégés), `PvP/BSPvpGameMode` (`BSPvpHumans`, `BSPvpSlot`), `PvP/BSPvpKeyTaker.h` (sorti du contrôleur), `PvP/BSPvpDesk.h` (le HUD lit le comptoir),
  `PvP/BSPvpHeroes`, `UI/BSOfferModels` (`Retitle`), `UI/Menus/BSMenu{Catalog,Online,Loading}` (mode au salon).
  **Attend le PC** : MSVC ; vraie partie à deux postes, à 0, 80 et 150 ms (`-BSNetLag=`), coupure (`-BSNetCut=20:8`), bilan des deux côtés.
  Reproduire : `<jeu> -BSNet=host -BSNetExpect=1 -BSMode=debordement` et `<jeu> -BSNet=join:127.0.0.1` ; au cloud, `run.sh pvp net net_debordement menus hud` et `check-engine.sh`.
- 2026-12-24 (Claude, fil « Porter le hub, la forge et l'enchantement vers Unreal ») : **retours du contrôle sur la PR 560** (E104, E105, R77, R78, R79, U109, U110).
  Braises peintes (`unreal/tools/blender/hub_embers.py`, appelé par `hub_props.py`), alertes de `matin.ps1` fiables, `bare_slots` dans `models.json` (tout accessoire
  `unreal_props` sans texture doit y être déclaré), collisions des candélabres et du bouclier, tour du hub (`-BSHubTour`, lancé par `matin.ps1 -Retour`).
  Décisions HF-36 à HF-39. Tests : `run.sh menus hub_forge modeles pvp`. **Attend le PC** : MSVC, puis lire `hub/` et la ligne « tour du hub » du résumé.
- 2026-12-24 (Claude, fil « Porter la fin du PvP vers Unreal ») : **Débordement, dix écarts du contrôle AAA** (E100 à E102, H64, V97, R76, S46, U105 à U107 ;
  V-67 à V-72, suites U111, H65, U112 et E106 comprises). `ABSEnemyBase::SparesFromBlast` (vide hors PvP) épargne l'équipe de l'envoyeur ; XP divisée par 1,6 à deux au lieu de 2 ; la fosse n'est plus
  dans la vue des monstres d'une moitié (`BSDebordementRules::Sees`) ; `FBSDebordementLayout::Quiets` dit quels modules retirer près des Fanaux.
  Tests : `run.sh pvp` (touches lues par `BSSettingsModel::Resolve`), et sur PC `BestSlayer.PvP.World.ExplosionEpargneEnvoyeur`. Relancer `build_fonderie.py` : nouvelle matière `TubeCalme`. Aperçu : `preview.py <dossier> fanal envois --debordement`. **Attend le PC** : MSVC ; un Pétard envoyé qui explose entre un héros rouge et un bleu ; couleur des repères d'arrivée ; les deux Fanaux sans fumée.
- 2026-12-24 (Claude, fil « Porter le hub, la forge et l'enchantement vers Unreal ») : **suite du contrôle AAA du hub et de la forge** (U45 à U53,
  E48 à E50), après la PR 492. Vingt meubles modelés (`unreal/tools/blender/hub_props.py` → `unreal/tools/props/hub_*.glb`),
  flammes peintes (`unreal/tools/hub_flames.py`, importées par `setup_aaa_materials.py`), éclair
  du mannequin, ombres sur trois lampes, décor en maillage importé (`unreal/tools/hub_decor.py` : **à relancer si `BSMenuHubLayout` change**, le test
  `BestSlayer.Menus.Parvis` le dit), armes de la vitrine refaites (`render_forge_weapons.py`, `forge_weapon_breche.py`), achat de forge encaissé avant d'être posé
  (`FBSForgeSession::Ask` et `IBSForgeTill`, chez l'hôte comme en solo).
  Décisions HF-26 à HF-35. Aperçus : `BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus`, puis `unreal/tools/hub_preview.py`.
  **Attend le PC** : compilation MSVC, `matin.ps1` (import des modèles), puis `stat gpu` au hub.
- 2026-12-24 (Claude, fil « Finir les effets AAA restants ») : **violet séparé du bleu au soleil, chiffres près de leur cible** (V98, V99 ; FX-113 et FX-114
  complétées). `M_DangerZone` : le violet de la Faille perd son vert de jour. `BSNumberLayout::Place` reçoit les ancres voisines : 90 px au plus, côté de sa cible.
  Tests : `run.sh scene`. **Attend le PC** : MSVC ; relancer `unreal/tools/setup_play_materials.py`. V96 : appel chez l'invité à poser par le fil réseau.
- 2026-12-24 (Claude, fil « Porter la fin du PvP vers Unreal ») : **forge dans les moitiés du Débordement et sol de l'arène** (V-61 à V-66, V-48 remplacée ;
  U77, V80, R53). Règles pures `BSPvpForgeRules`, places `BSPvpForgeSeat`, forges des quatre combattants `FBSPvpForge` (`ABSPvpDirector::Forges()`), réglages
  `Data/pvp_forge.json`. L'écran est un étal étroit à droite (`BSPvpForgeBand`), héros et HUD visibles. Butin par équipe : `FBSRunProgression::LootParty`,
  `UBSProgressionSubsystem::DropLoot` ; prime de vague : `ABSPvpDirector::EndWave`. Sol : module `sol_debordement` du kit de la Fonderie (`FBSFonderieKit::FloorOf`),
  matières `DalleCour` et `JointCour`. Tests : `run.sh pvp menus hub_forge progression fonderie`. Aperçu du sol : `tools/arena/fonderie/preview.py <dossier> --debordement`.
  **Attend le PC** : MSVC ; relancer `unreal/tools/arena/build_fonderie.py` (sans lui, tout le Débordement retombe sur l'ancien décor) ; étal en plein combat
  (souris, manette), rythme de l'or. Reste : l'invité en ligne lit `StateOf`, `AccessOf`, `StampOf` et demande par `Ask` (fil réseau).
- 2026-12-24 (Claude, fil « Porter le réseau et la coop vers Unreal ») : **HUD de l'invité au niveau de la PR 550** (U85, U87, U88, U92, U93, plus relances, offres de
  boss, jauge du convoi et flèche du coffre, absentes aussi). Puis E96, E98, E103, U99, U100, U101, R75 et V96. Protocole 106, décisions N-59 à N-63.
  **Fichiers communs touchés**, neutres en solo : `Match/BSMatchDirector` (`OnWaveFinale`, `FFinale` public), `Match/BSMatchHeroRig` (`FBSMatchHit::bEmpowered`),
  `Match/BSMatchMarker` (`IsLeaving`), `Match/BSMatchHud` (vies en solo seulement), `Combat/BSHittable.h` (`FBSHitPacket::bEmpowered`, posé à l'annonce du coup).
  **Attend le PC** : lire ces lignes à deux, vague spéciale, convoi, Faille Instable ouverte, étal, héros à terre. Reproduire : `run.sh net` et `check-engine.sh`.
- 2026-12-24 (Claude, fil « Porter le réseau et la coop vers Unreal ») : **coop Unreal, suite du contrôle AAA et comparaison à Godot** (E90 à E94,
  V89, V90, R72 ; PR 546). Chez l'invité : ultimes, coups et objets des alliés joués au bon moment, Nuit Néon, partie comptée dans son profil
  (`Net/BSNetCareer`) ; l'hôte compte la sienne de la même façon, hors statistiques solo. Offre de boss séparée des autels, convois et Failles, brûlure sans effet sur
  la relève, butin divisé entre les joueurs de la vague. Décisions N-25 et HF-13 corrigées, N-53 à N-58. Protocole 105. **Fichiers communs touchés**, neutres
  en solo : `Match/BSMatch{Director,HeroRig,Night,Run}`, `Waves/BSWaveFlow` (lecture), `Progression/BS{RunProgression,ProgressionSubsystem}`, `Core/BS{CoreWorldLink,ProfileStore,ProfileSubsystem}`, `Items/BS{ItemEffects,ItemFeed,ItemHurtHook,HeroItemsComponent}`.
  **Attend le PC** : compilation MSVC, vraie partie à deux avec `-BSMutators=nuit_neon`, écran de fin et points gagnés des deux côtés.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh net net_allies net_carriere net_garde core match_deroule progression` et `check-engine.sh`.
- 2026-12-24 (Claude, fil « Améliorer le décor de la Fonderie ») : **mur sud et ciel de la Fonderie sous Unreal** (R44, décisions F-29 et F-30) :
  module `grande_roue` (`build_kit.py`, posé par `FBSFonderieKit`), nuages de `M_FonderieKit_Ciel` refaits, aperçu avec le Fantassin actuel (`preview.py`).
  Sur le PC : `powershell -ExecutionPolicy Bypass -File unreal\tools\arena\validate-fonderie.ps1` (réimporte le kit et les matières). Jamais vu dans Unreal ; coût du ciel (6 octaves) à mesurer avec R45.
- 2026-12-24 (Claude, fil « Améliorer le décor de la Fonderie ») : **Fonderie sous Unreal, écarts avec Godot** (R66, R67, R44, R47, tubes morts) :
  départ du héros à 9 m au sud (`FBSArenaLayout::HeroStart`), dalles gravées aux 8 portes du bord (`dalle_porte`), poche de coulée géante à l'est
  (`poche`), feux plus ambre (`fire_color`), tubes éteints en verre noirci. Décisions F-26 à F-28. **Attend le PC** : compilation MSVC, import du kit
  (51 modules, matières `TubeMort` et `Bronze`), `BestSlayer.Arena.CirculationRules` avec le nouveau départ, sonde de navigation, caméra sous la poche.
  Reproduire : `powershell -ExecutionPolicy Bypass -File unreal\tools\arena\validate-fonderie.ps1` ; au cloud, `run.sh fonderie` et `check_fonderie.py`.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **réécriture Unreal écrite en entier** sur `claude/project-thread-4xk2a2-cloud`, comparée à Godot bloc par bloc (contrôle AAA : 6 à 7/10, 7 = plafond sans Unreal).
  Cloud : 974 tests, 516 .cpp à 0 erreur ; **rien compilé par MSVC depuis 657336bf, ni vu, ni écouté**. Au retour du PC : `unreal/tools/matin.ps1 -Retour`, puis la liste `production/qa/a-juger-sur-pc.md`.
  Si Unreal signale une échelle nulle au lancement (`BSShaderWarmup`), remonter ensemble `distance_cm` et `size_cm` dans `presentation.json > warmup`. PR 457 : brouillon, ne pas fusionner dans `main`.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **musique en couches, matières préparées, barre de Maîtrise** sur `-cloud` (S08, R05, U98 ; G-11, G-12). Musique : `unreal/tools/derive_music_layers.py` (numpy, scipy, ffmpeg)
  → `unreal/BestSlayer/Audio/music/`, importée par `import_audio.py` ; dosage dans `audio_cues.json > audio_overlay > music_score` (la batterie monte avec la foule, S48 à S51). Matières : `Presentation/BSShaderWarmup`, liste dans `presentation.json > warmup`. **Attend le PC** : MSVC ; relancer `import_audio.py` ; écouter la couche calme
  seule (traces de batterie, reprise de boucle) et le passage de vague calme à pleine ; première attaque du boss sans grille grise, cache de shaders vidé ; aucun point visible au centre de l'écran pendant les premières secondes.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **sons manquants** sur `-cloud` : bourdonnement de la Faille (S11), trois sons de cartes distincts (S14), battement de vie basse (S16), curseur « Voix » retiré tant qu'aucune réplique n'existe (U11). ATTEND LE PC : relancer `import_audio.py` (4 nouveaux `ue_*.wav`), puis écouter.
- 2026-12-24 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **treize manques de l'interface face à Godot** (écarts U84 à U96 ; D-49 à D-54).
  Pause par-dessus les cartes, étal du marchand en écran (`UI/Hud/BSMerchantScreen`, `BSMerchantStage`), temps restant et nom de la vague, portes au bord
  de l'écran, aide des touches aux trois premières parties, relances et offres de boss, plafond et usage des ressources, barre de compétences effacée au K.O.,
  crédits Unreal et licences de polices, « Signaler un bug », données abîmées nommées. Tests : `run.sh menus interface hud match`.
  **Attend le PC** : MSVC, touche Interagir tenue à la fermeture de l'étal, pause sur les cartes à la manette. **Avant toute diffusion** : relire la page
  actuelle de l'EULA d'Unreal (mentions prises dans les PDF officiels d'Epic, la page web n'a pas pu être lue) et joindre les notices tierces du dossier
  `Engine/Source/ThirdParty/Licenses`. Reste : l'invité en ligne (`BSNetGuestHud.cpp`) n'a ni temps de vague, ni portes, ni aide des touches ; U23 et T05 (images).
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : PR 551 (effets), 552 (corps des ennemis) et 553 (Fonderie) fusionnées dans `-cloud`. S45 : le bourdonnement d'une Faille s'éteint avec son image (`EndHum` dans `ABSMatchMarker::Leave`). R75 : les ennemis ordinaires de l'invité retrouvent leurs variantes et leur recul. À écouter sur PC : Faille fermée, silence en une demi-seconde, sans claquement.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **Cour des Astres Morts, R73 et R74** sur `-cloud`. De jour, l'usure du sol change la teinte et presque plus la valeur : l'ombre du héros reste la tache la plus sombre. Observatoire : corps bas des tours lointaines en gradins, créneaux, toits en croupe et tourelle, plus de boîte nue. ATTEND LE PC : relancer `tools/arena/cour/build_cour.py`.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **caméra, pilon et retombée des boss** sur `-cloud` (C56, B37, B38, V91). La capsule des ennemis, des boss et des héros ignore la caméra (test Unreal `BestSlayer.Camera.World`) ; le dernier pilon et la chute du Contremaître touchent derrière un pilier, étiquette « pilon » comme dans Godot ; plus aucun héros éjecté sous un boss qui retombe ; poussière de mort continue et or plus haut. PR 550 fusionnée. À voir sur PC : héros au centre d'un Tank puis sous le Contremaître, la caméra ne bouge pas ; un mur l'avance toujours.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **mort des boss** sur `-cloud` (B33, B35) : poussière à chaque choc, vague au sol au dernier, gerbe dorée avec le carillon, Faille qui se referme pour l'Astrarique ; partie, Entraînement et invité de la coop (`ABSVfxWorld::BossCorpse`). PR 547, 548 et 549 fusionnées. À voir sur PC : force de la poussière à la mort du Contremaître.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **écarts avec Godot corrigés** sur `-cloud` (E73 à E89, B29, B31, B32, B34, B36,
  C50 à C55, H62, H63, S43, S44, U79, R68 ; choix G-01 à G-10 de `unreal/DECISIONS.md`). Nouveau : `Enemies/BSTargetSelector` (cible par menace, ennemis,
  Élites et boss), `Enemies/BSSeparation` (file au lieu de poussée). Tests : `run.sh ennemis match hud items breche`. Reste : B33 et B35 (poussière et éclat
  doré à la mort des boss). **Attend le PC** : MSVC ; à regarder en jeu : foule qui fait la file, second boss qui sort de terre, barre voilée de l'Astrarique, vibrations.
- 2026-12-24 (Claude, fil « Porter le tutoriel et l'entraînement vers Unreal ») : **quatre écarts de la comparaison finale avec Godot** (T11, S42, T12,
  T13 ; brouillon vers `-cloud`). Entraînement : bord des boss lu dans la carte (24 m Fonderie, 20 m Radôme, 30 m Cour), épaves du Recycleur posées
  dès l'ouverture et gardées après « vider ». Tutoriel : ni ambiance ni écho de l'arène chargée dessous (`Audio/BSAudioSubsystem`, demandé par le
  contrôle qualité), enchaînements nommés sur les mannequins comme au hub. Décisions T-31 à T-33. Tests : `run.sh tutoriel`. **Attend le PC** :
  compilation MSVC ; épaves visibles à l'ouverture, retombée après « vider » ; silence d'arène au tutoriel ; noms sur les mannequins.
- 2026-12-24 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **treize manques de l'interface face à Godot** (écarts U84 à U96 ; D-49 à D-54).
  Pause par-dessus les cartes, étal du marchand en écran (`UI/Hud/BSMerchantScreen`, `BSMerchantStage`), temps restant et nom de la vague, portes au bord
  de l'écran, aide des touches aux trois premières parties, relances et offres de boss, plafond et usage des ressources, barre de compétences effacée au K.O.,
  crédits Unreal et licences de polices, « Signaler un bug », données abîmées nommées. Tests : `run.sh menus interface hud match`.
  **Attend le PC** : MSVC, touche Interagir tenue à la fermeture de l'étal, pause sur les cartes à la manette. **Avant toute diffusion** : relire la page
  actuelle de l'EULA d'Unreal (mentions prises dans les PDF officiels d'Epic, la page web n'a pas pu être lue) et joindre les notices tierces du dossier
  `Engine/Source/ThirdParty/Licenses`. Suite (U97, U100, U102 à U104 ; D-55) : vague de Faille nommée, usage des ressources toujours écrit, barres d'ennemis
  effacées sur le héros, portes au-dessus des objets ramassés, carte visée de l'étal nette. Reste : l'invité en ligne (`BSNetGuestHud.cpp`) n'a ni temps de vague, ni portes, ni aide des touches ; U23 et T05 (images).
- 2026-12-24 (Claude, fil « Porter la sauvegarde et les réglages vers Unreal ») : **Records et signal d'équipe** (quatre écarts avec Godot). La stèle montre les
  objectifs en cours du profil, le titre porté (qui se change), les déblocages, puis dans un second onglet tous les totaux et le tableau par héros ;
  date et niveau dans l'historique ; le signal d'équipe a sa ligne dans Commandes. HF-13 réécrite. **Attend le PC** : compilation MSVC ; accomplir un
  objectif puis rouvrir Records ; changer de titre puis relancer ; remapper le signal en coop. Reproduire : `bash unreal/tools/cloud-tests/run.sh core menus`.
- 2026-12-24 (Claude, fil « Porter l'arène Astres morts et les portes de vagues ») : **suites du contrôle AAA de la Cour** (E70, R60 à R65 ; `unreal/DECISIONS.md` A-01, A-31 à A-34) :
  observatoire et Astrarique dans l'accueil, rosace à l'ouest et astronome colossal au sud, sol de jour usé, croissant de jour clair, horizon au sud de l'observatoire, braseros sans ombre,
  contre-lumière des personnages à 7 lux la nuit, Entraînement borné à la taille de l'arène. 872/872 tests au cloud, `check-engine.sh` sans erreur. Relecteur neuf : 7/10 avant ses corrections.
  **ATTEND LE PC** : relancer `unreal/tools/arena/cour/build_cour.py` (matières changées), contraste des ennemis la nuit, zones de danger sur le sol de jour, coût du décor.
- 2026-12-24 (Claude, fil « Porter la fin du PvP vers Unreal ») : **lisibilité du Débordement et écran de fin en scène** (V-55 à V-60 ; écarts U62, U64,
  U65, E60, H61, V60). Contour d'équipe (`BSPvpTeamOutline`, matériau `M_AaaTeamOutline` de `setup_aaa_materials.py`), auteur réel des mises à terre,
  duel à toute portée, vouvoiement, flèche du Fanal attaqué, arrivée du mini-boss à la couleur de l'envoyeur, scène de fin (`BSPvpEndShow` pur, `BSPvpEndStage`,
  `Data/pvp_fin.json`). Tests : `run.sh pvp` (dont `FinDecor`, `DuelAuteur`). Aperçus : `tools/pvp-preview/preview.sh <dossier> fin_`. **Attend le
  PC** : MSVC, compilation du matériau, luminosité et couleur réelles du contour (et sa part sous la Brume),
  exposition des lumières de fin, gestes de victoire et de chute des quatre héros, sens de leur chute. Reste : réseau.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **Cour des Astres Morts intégrée** (PR 522) sur `-cloud`. Corrigé à la fusion : l'invité
  en ligne et la partie reprise bâtissent la Cour avec la graine de la partie (même relief que l'hôte, ou qu'avant la suspension) ; une relance garde
  l'observatoire ; broche de `DepthFade` essayée sous ses deux noms dans `build_cour.py`. Relu contre MSVC, rien compilé.
- 2026-12-23 (Claude, fil « Porter l'arène Astres morts et les portes de vagues ») : **Cour des Astres Morts (nuit, jour) et observatoire
  portés en C++ Unreal** (`Arena/Cour/`, `ABSCourArenaActor`) : relief par graine, collisions et points de porte identiques à Godot
  (cas écrits par Godot), décor enrichi, matières HLSL, choix dans les menus. Choix consignés : `unreal/DECISIONS.md` A-01 à A-30.
  Hors dossier : distance de sortie du boss donnée par l'arène (`Presentation/`, `ExitM`, 0 = valeur de la fiche), accord de l'intégration le 2026-12-23.
  857/857 tests au cloud, `check-engine.sh` sans erreur. Relecteurs neufs : 6,8, 7, 7,2, 7, 6,8, puis 7/10 (au-delà de 8 : il faut le PC) ; remarques corrigées à chaque tour. Corrigé aussi au Radôme : le décor construit ne s'enregistre plus dans la carte (il aurait été en double au chargement). **Jamais compilé avec MSVC ni vu en jeu** ; images hors moteur : bibliothèque du projet, `unreal/cour/`.
  **Attend le PC**, dans l'ordre : `unreal/tools/arena/build_fonderie.py` (pièces de la porte de forge), `unreal/tools/arena/cour/build_cour.py`
  (textures, matières, cartes ; rapport `Saved/cour-build.json`), tests `BestSlayer.Arena.Cour`, conversion du décor en Static Mesh Nanite (sauf « Relief ») AVANT de régler la lumière, puis une partie `-BSMap=cour`,
  `cour_jour` et `astres_morts` : coût (600 000 triangles), exposition, brume, éblouissement du croissant, arrivée des boss.
  Reproduire au cloud : `bash unreal/tools/cloud-tests/run.sh cour`, `python3 unreal/tools/arena/cour/check_cour.py`.
- 2026-12-24 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **U73** : les deux Cours des Astres se nomment « · jour » et
  « · nuit » partout dans les menus (`UI/Menus/BSMenuCatalog`, heure lue dans `arena_maps.json`). **ATTEND LE PC** : compilation MSVC.
- 2026-12-24 (Claude, fil « Porter le réseau et la coop vers Unreal ») : **coop Unreal, écarts du contrôle AAA corrigés** (E62 à E72, S38 à S41,
  U66 à U72, U74 à U76, V72, V73 ; brouillon vers `-cloud`). Chez l'invité : flèches, temps restant, sons, portes qui s'ouvrent, nom des alliés au-dessus
  d'eux, esquive tardive comptée. IPv6 de secours sous Windows. Coups des alliés visibles et sonores
  (`Net/BSNetMateFx`). Allié à terre : faisceau, nom, flèche. Zones fixes
  (`Net/BSNetFixedZone`, une ligne autour de chaque coup de zone des boss et ennemis) et garde parfaite jugées sur ce que voit l'invité ; module de test
  `net_garde`. Décisions N-41 à N-52. À voir sur PC : faisceau sur le sol clair de la Cour, allié à terre retrouvé à 30 m dos tourné, quatre ultimes à 60 images/s. Dessin des flèches et de la série sorti de `BSMatchHud`
  vers `UI/BSHudGuides`, commun aux deux HUD. Réglages de la coop : `unreal/BestSlayer/Data/coop.json` (à embarquer avec les autres `Data/`). **Fichiers communs touchés**, neutres en solo : `Match/BSMatch{Director,Heroes,HeroRig,Hud,Marker}`,
  `Audio/BSAudioSubsystem`, `UI/Hud/BSRunHud{Board,Signals,Widget}`, `UI/Menus/BSMenu{End,Online,Subsystem}`, `Vfx/BSAaaHeroLook`, `Vfx/BSVfxWorld` (un compagnon s'en va avec son héros).
  **Attend le PC** : compilation MSVC ; un hôte Windows avec IPv6 publique, IPv4 et IPv6 joignables en même temps (chercher l'avertissement IPv6 au
  journal) ; datagramme trop gros reçu sans bloquer la lecture ; noms des alliés lisibles dans les trois arènes ; piqué du Volant chez l'invité.
  Hors périmètre : `fr.po` (« vous » à l'écran de chute et au bilan, contourné dans le code).
  Reproduire : `bash unreal/tools/cloud-tests/run.sh net match menus hud` et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-24 (Claude, fil « Réécrire Best Slayer sous Unreal ») : **PvP, hub et forge, décor de la Fonderie, écrans de coop, effets AAA (suite)
  intégrés** (PR 492, 497, 529 à 534) sur `-cloud`, puis relecture contre MSVC de tout ce qui a changé depuis 240329bd. Corrigé : type incomplet dans
  `BSPvpDirector.h`, module `SignalProcessing`, os lus par `GetSocketTransform`, matières retenues sous le voile des ennemis. `matin.ps1` n'écarte
  plus de dossiers (ils dépendent tous les uns des autres) : compilation rouge = journal et erreurs triées par fichier poussés sur la branche des
  preuves, attente d'une correction sur `-cloud`, recompilation incrémentale (8 tours avec `-Retour`), puis repli compilé sur `4xk2a2` ; les erreurs des matériaux AAA
  sont comptées et affichées. **Attend le PC** : si `ConsoleActive` manque (`BSPvpPlayerController.cpp`), lire `ConsoleState != NAME_None` ;
  si `MaterialTypes.h` manque (`BSMatchNight.cpp`), inclure `Materials/MaterialInterface.h`. Reproduire : `run.sh` et `check-engine.sh`.
- 2026-12-23 (Claude, fil « Porter la fin du PvP vers Unreal ») : **« Débordement » ouvert depuis l'accueil Unreal** (V-54), sous « Jouer » :
  `BSMenuHome` (entrée `versus`), `UBSMenuSubsystem::OpenVersus`, retour par `GoHome(FocusId, Notice)`. Test `BestSlayer.Menus.Debordement`
  (clavier, manette, souris, trois largeurs, retour). **Attend le PC** : compilation MSVC, fondu entre l'accueil et le salon.
- 2026-12-23 (Claude, fil « Porter le réseau et la coop vers Unreal ») : **réseau et coop à 2-4 joueurs portés en C++ Unreal** (`Net/`, PR 520,
  brouillon vers `claude/project-thread-4xk2a2-cloud`). Liaison UDP fiable, salon, hôte seul décideur, prédiction du héros de l'invité, copies
  interpolées des ennemis, boss et objets, chutes et relèves, cartes, marchand, autel, portail, départs, reconnexion (60 s), signaux d'équipe,
  ouverture du port (UPnP), HUD d'invité. Décisions : `unreal/DECISIONS.md` N-01 à N-40.
  **Fichiers communs touchés**, neutres en solo (`BestSlayer.MatchRun.EquipeEtSolo`, `BestSlayer.Match.PlayTeam`) : `BSMatchDirector` et `BSMatchPlay`
  (entrées par joueur), `BSBossBase`, `BSBossLogic` et `BSEnemyBase` (PV selon l'équipe, auteur du coup de grâce), `BSMatchGameMode`,
  `BSEnemySpecials`, `BSGameData*`, `BestSlayer.Build.cs` (`Sockets`, `Networking`), `mini_uht.py` (`Sockets`), faux en-têtes de `check-engine`.
  `UBSMenuSubsystem::Restart` demande d'abord au réseau (`UBSNetSubsystem::HandleMenuRestart`), qui répond non hors ligne ; « Lancer la partie »
  aussi (`HandleMenuLaunch`, avant d'effacer la partie suspendue) ; « Suspendre »
  n'existe pas en équipe (`ABSMatchDirector::IsSuspendable`) ; la partie d'un invité entre dans son profil.
  Écrans du salon, de la reconnexion et signaux d'équipe reliés (`BSNetMenuView`, `HandleOnlineRequest`, `PublishView`), **entrée ouverte à l'accueil**.
  Noms, retrait d'un invité, « Rejouer ensemble », protection au retour d'une coupure et **forge des invités** reliés.
  **ATTEND LE PC** : compilation MSVC, puis une partie à deux machines : `-BSNet=host -BSNetExpect=1` et `-BSNet=join:<adresse>`.
  Reste : Débordement en ligne (le miroir de `ABSPvpDirector`), dans une PR à part.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh net match match_deroule boss` et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-23 (Claude, fil « Porter la fin du PvP vers Unreal ») : **PvP Débordement complet dans Unreal** (PR 497), à la suite des règles de la PR 483.
  Salon, partie à deux moitiés, Fanaux, Brèches, envois et malédictions, boss commun, duel entre héros, bots, cartes en bande, HUD, bilan, musique
  et sons, dans `PvP/`. Points d'accroche ajoutés hors du dossier : `IBSHittable` (qui peut frapper, où, pierre), `FBSMatchFeedDuel`,
  `ABSVfxWorld::Accompany`, `UBSProgressionSubsystem::bXpOnly`, `ABSBossBase::DropDanger`. Décisions V-01 à V-53 (`unreal/DECISIONS.md`, section 8).
  Relecteur neuf : 8/10 au dixième tour, sur le code et les aperçus. **Jamais compilé avec MSVC ni vu en jeu.**
  **Attend le PC** : compilation, puis `L_Fonderie?game=/Script/BestSlayer.BSPvpGameMode`, clavier puis manette ; regarder un duel contre chaque
  héros, la caméra du boss dans la fosse, les cartes au stick droit en plein combat, le mixage à quatre héros, l'ambre adverse à côté de l'or.
  Reproduire sans PC : `bash unreal/tools/cloud-tests/run.sh pvp` ; écrans : `BS_PVP_DUMP=<dossier>` puis `unreal/tools/pvp_previews.py` ;
  formes : `unreal/tools/pvp-preview/preview.sh <dossier>`.
  Reste : réseau, forge dans les moitiés, sons provisoires, flèche mal placée dans `prp_fanal.glb`.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **fin de U40** : note de la porte de la coop à 22 px ; en 21:9, le héros
  se tient au milieu de la place libre au salon et à la préparation de partie (`UI/Menus/BSMenuHeroStage`). **ATTEND LE PC** : compilation MSVC.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **coop en ligne corrigée avant son ouverture** (U34 à U44, E42 à E44,
  C48, C49 du contrôle AAA). Adresse publique masquée, adresse tirée d'un texte collé (`UI/Menus/BSMenuAddress`), noms, retrait d'un joueur,
  pause et fin en ligne, hôte parti en pleine partie, « Reconnecté », signaux hors de la barre de boss et du viseur. Décisions D-37 (révisée),
  D-43 à D-48. Relié au réseau dans la PR 520. **ATTEND LE PC** : compilation
  MSVC, AltGr sur AZERTY, pavé à la manette, deux vraies machines.
- 2026-12-24 (Claude, fil « Améliorer le décor de la Fonderie ») : **suite du décor de la Fonderie sous Unreal** (écarts R38 à R48) :
  porte du boss forgée, mur ouest crevé, grue à l'est, sol assombri face à la lune, lampes ambrées, valeurs de lumière séparées
  avec et sans le décor modélisé. Décisions F-18 à F-25 dans `unreal/DECISIONS.md`. Puis écarts R49 à R53 : bonne lune dans
  l'aperçu, sol à la taille de la cour en Débordement, ennemis détachés vers l'ouest, verrières en losanges. **Attend le PC** : même commande que
  ci-dessous, puis coût du sol au profileur GPU (F-22).
- 2026-12-23 (Claude, fil « Améliorer le décor de la Fonderie ») : **décor de la Fonderie refait sous Unreal**
  (`design/art/art-bible.md`, `moodboard/arene-industrielle.png`, `unreal/DECISIONS.md` F-01 à F-17). Kit de 40 modules
  (`unreal/tools/arena/fonderie/build_kit.py` → `SourceAssets/Fonderie/kit_fonderie.glb.gz`) : cinq machines, herses, haut-fourneau,
  murs, tours, forges, îlots, château, ciel peint, sol en grandes dalles ; matières et import par
  `build_fonderie_kit.py`, pose par `BSFonderieKit`, sonde de navigation corrigée. Si le kit n'est pas importé, l'ancien
  décor revient. **Jamais compilé avec MSVC ni vu dans le moteur** : les images viennent de `preview.py` (Blender).
  Reproduire : `bash unreal/tools/cloud-tests/run.sh fonderie`, `python3 unreal/tools/arena/fonderie/check_fonderie.py`,
  `python3 unreal/tools/arena/fonderie/preview.py <dossier>`.
  **Attend le PC** : `powershell -ExecutionPolicy Bypass -File unreal\tools\arena\validate-fonderie.ps1` (compilation, import,
  carte, sonde, captures), puis luminance, grain MegaLights, images par seconde avec une vague.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **coop en ligne, côté écran** : porte (ouvrir, rejoindre), salon
  (héros, puis équipe, réglages et adresses), reconnexion (`UI/Menus/BSMenuOnline`), dessin des signaux (`UI/Hud/BSRunHudSignals`), entrée
  « Coop en ligne » à l'accueil (cachée tant que le réseau n'est pas lié). Décisions D-37 à D-41. Tests `BestSlayer.Menus.Salon*`,
  `BestSlayer.Interface.TeamSignals`. Relié au réseau dans la PR 520. **ATTEND LE PC** : compilation MSVC (module ApplicationCore), saisie et
  collage de l'adresse sur AZERTY, pavé à la manette, deux vraies machines.
- 2026-12-23 (Claude, fil « Porter les modèles 3D vers Unreal ») : **Autel du Pacte, Marchand Louche et Coffre de la Faille modélisés**
  (demande du contrôle AAA). `unreal/tools/blender/event_props.py` les construit en géométrie procédurale avec les matières CC0
  de la Fonderie (`unreal/tools/props/prp_*.glb`) ; `render_prop.py` fait les images de relecture
  (`production/qa/evidence/unreal-props-2026-12-23/`). `unreal/BestSlayer/Data/match_models.json` relie les repères
  aux modèles (`FBSMatchModels`, chargés dans `TryStart` avant `ResumeMatch`), formes simples en repli. Les lueurs restent
  des formes du repère (`BSMatchMarker`) : sceau froid de l'autel, lanternes et yeux du Marchand, joint et fissures violets du coffre.
  `models.json` : source `unreal_props`. Test `BestSlayer.Match.Events.UnrealModels`. La Faille reste au fil des effets.
  **Attend le PC** : compilation MSVC ; `prepare-models.ps1`, import, puis vérifier en jeu l'échelle, le sol et les lueurs.
- 2026-12-23 (Claude, fil « Porter la sauvegarde et les réglages vers Unreal ») : **retouches de la reprise** (U32, U33, E40, E41, C47), après la PR 525.
  La pause dit que la partie est gardée et sépare les sorties qui la perdent ; événement, portail ou Faille en cours annoncés avant de suspendre ;
  partie d'une ancienne version ou fichier abîmé expliqués dès l'accueil ; souris bousculée sans effet dans les menus ; niveau, arène et difficulté
  à l'accueil. Décisions S-30 à S-32. **Attend le PC** : compilation MSVC ; souris bousculée puis clic, manette en main.
  Reste : la PR 492 branche la forge sur `OnRunSuspending` et `OnRunResuming` (`Core/BSProfileSubsystem.h`).
- 2026-12-23 (Claude, fil « Porter la sauvegarde et les réglages vers Unreal ») : **reprise du contrôle AAA de la sauvegarde et des réglages**
  (C43, C44, C45, U12, U28 à U31, E31 à E35), après la PR 516. Suspendre une partie entre deux vagues et la reprendre depuis l'accueil
  (`Match/BSMatchDirectorSuspend.cpp`) ; maîtrise gagnée sur l'écran de fin ; viseur, arrêt sur image et taille des chiffres réglables ; stick
  progressif même remappé en partie ; case de touche à vider ; boutons A ou Entrée justes dès l'ouverture d'un menu. Décisions S-21 à S-29.
  **Attend le PC** : compilation MSVC ; suspendre puis reprendre avec chaque héros ; stick partiellement remappé.
  Reste : la forge en partie doit remplir `FBSRunSave::Forge` quand la PR 492 arrive.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh` et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-23 (Claude, fil « Porter les modèles 3D vers Unreal ») : **matières, tour 2 et reprise du contrôle AAA** (R18 à R33)
  et **épave du convoi** (E19). Liseré teinté par la matière (RimAlbedo), reflet Godot converti (2 × s²), luminosité
  avant le passage en linéaire, rugosité des cartes cuites remappée (Contremaître, Recycleur, Fissureur), ennemis et héros
  en maillage plein (lods 1), Fissureur et épave `prp_convoi_epave` dans `models.json`. Le Convoi Écrasé pose l'épave
  (`events.json > convoi_ecrase > model`, chargée en début de partie, formes simples en repli). Contrôles :
  `check_materials.py`, `check_models.py`, test `BestSlayer.Match.Events.ConvoyModel`.
  **Attend le PC** : compilation MSVC ; `prepare-models.ps1`, `import_models.py`, `setup_materials.py` ; `r.ForceLOD 0`
  sans différence sur héros et ennemis ; épave du convoi à l'échelle, posée au sol, timon vers sa destination ; coût de
  60 ennemis en maillage plein. Valeurs de liseré à poser dans `presentation.json > readability` (fil d'intégration).
- 2026-12-23 (Claude, fil « Porter le tutoriel et l'entraînement vers Unreal ») : relecture du branchement. Consignes et
  interaction suivent les touches réglées par le joueur (elles restaient sur F et ZQSD) ; la dépouille des boss
  d'Entraînement garde sa dissolution au lieu de s'enfoncer avant. Contrôle AAA (T01 à T04, T06 à T10) :
  l'étape « combo » passe avec Sévère, leçon des cartes juste, ambiance réglée une seule fois. Jamais vu en moteur. `DECISIONS.md` T-25, T-27 à T-30.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **écran de réaffectation des touches** dans l'onglet Commandes des options
  (`UI/Menus/BSMenuKeys`, `BSMenuOptions`, `BSMenuWidget`), au-dessus de `FBSRebindSession`. Capture, échange annoncé, touche perdue en rouge, remise
  d'une case ou de toutes (D-36). Test `BestSlayer.Menus.Touches` sur trois largeurs. Relecteurs neufs : 7,5/10 deux fois, remarques corrigées depuis, pas renoté.
  **ATTEND LE PC** : compilation MSVC, puis à la manette : stick choisi comme touche, L3 sans prendre le stick, B et Menu pour annuler.
  Reste : passer un seul sens de stick sur un bouton retire l'analogique aux trois autres (`Core/BSSettingsModel`, `BSInputBinder`) ; vider une case.
- 2026-12-23 (Claude, fil « Porter les élites et vagues complètes vers Unreal ») : **ennemis Unreal, reprise du tour 5 du contrôle
  AAA** (E05, E24, E25, E26, E28, E29). L'orbe renvoyé garde son type de dégât ; un Fissureur tué en plongeant remonte à la surface ;
  sa fissure soulève les dalles du sol, sans rameau lumineux, et son couloir rougeoie sur toute sa largeur tant qu'il brûle ; le cône
  du Tank et la fissure suivent rampes et estrades, coupés net au bord des marches ; le nom de l'Élite Volant passe au-dessus des ailes ;
  aperçus tirés de `enemies.json`, avec une foule de 20 ennemis dont 3 Tanks.
  Relecteur neuf : code 6,5/10, visuel 5,5/10 avant ses corrections (faites, pas renotées).
  **Attend le PC** : compilation MSVC, sens des faces des dalles, matière du sol sur les dalles, coût avec 60 ennemis (E30).
  Reste : trois cônes de Tank superposés se confondent un peu.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh ennemis`, `bash unreal/tools/enemy-fx-preview/preview.sh <dossier> relief`.
  Images : `production/qa/evidence/unreal-ennemis-2026-12-23/`.
- 2026-12-23 (Claude, fil « Finir les effets AAA restants ») : **effets AAA restants portés en C++ Unreal** (`Vfx/BSAaa*`,
  acteur `ABSAaaWorld`) : planches animées, déformation de l'air, laser et bile de la Mère-Crachat, crochet et cœur ouvert du
  Recycleur, zones de danger, coups et morts par matière, choc au mur, silhouette du héros derrière un obstacle, contour, auras,
  coup de lentille d'ultime, arrivées des héros. Réglages : `unreal/BestSlayer/Data/vfx_aaa.json`. Matériaux :
  `unreal/tools/setup_aaa_materials.py` (lancé par `matin.ps1`). Décisions FX-01 à FX-118 : `unreal/DECISIONS.md`, section 7.
  Relecteurs neufs : 6, 6,5, 6,7, 6, 7, 7,1, puis quatre fois 7,4/10 (plafond des aperçus hors moteur), remarques corrigées après chaque tour ; retours du contrôle qualité (V04 à V39) repris.
  Faille de partie (E19) : vraie déchirure violette (`Vfx/BSAaaRift`) à la place des deux sphères.
  **Jamais compilé avec MSVC ni vu en jeu.** **Attend le PC** : sens des décalques de zone, mode de réfraction, place du
  coup de lentille dans la chaîne d'image, intensité des lueurs, coût avec 60 ennemis.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh aaa`, `bash unreal/tools/cloud-tests/check-engine.sh`,
  `bash unreal/tools/aaa-preview/preview.sh <dossier> [filtre]` et `python3 unreal/tools/aaa-preview/check_materials.py`.
- 2026-12-23 (Claude, fil « Réécrire Best Slayer sous Unreal », intégration) : **lots 498 à 516 réunis et branchés** sur
  `claude/project-thread-4xk2a2-cloud` : caméra, visée, arrivées et plans des héros, clavier du joueur, interface de partie, sept ennemis,
  Radôme, sons, sauvegarde et réglages, tutoriel et entraînement (ouverts depuis l'accueil, retour à l'accueil, porte réparée à chaque appel).
  Boss : ceux que rien n'amène percent le sol (B18, B22), dalles au lieu de fissures en zigzag, vraies pièces projetées à la mort
  (B19, B21 ; `Data/depouilles.json`, produit par `unreal/tools/glb_piece_boxes.py`). Reprises du contrôle AAA C35 à C42 : remparts de Brèche
  collés au corps, retour du héros sans trait superposé, corps face au coup même à 30 images par seconde, « mouvements réduits » suivi par
  les plans du héros, entrée de boss prioritaire, pilote, partie courte, effets du Fantassin moins blancs.
  661/661 tests au cloud, 333 .cpp à 0 erreur. **Rien compilé avec MSVC depuis 657336bf, rien vu en jeu.**
  **ATTEND LE PC**, dans l'ordre : (1) compilation, nouveaux modules `MoviePlayer` et `ImageCore` ; (2) `prepare-models.ps1`, import des modèles (dont
  `fantassin_lames`), `setup_vfx_materials.py`, `setup_play_materials.py`, `setup_materials.py`, `build_radome.py`, `import_audio.py` ; (3) tests, dont
  la pause (`BestSlayer.Menus.World`) ; (4) à regarder : pièces de boss sur les vrais squelettes (avertissement « boîte » du journal, chaîne au
  sol, dissolution), boss qui percent le sol, plans et poses des quatre héros, Sévère au repos, lames du dos (attache `lames`), touches AZERTY, zone rouge
  du tutoriel, cartes et pause pendant une charge ou un ultime ; plus les listes « Attend le PC » de chaque fil ci-dessous.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh` et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **reprise du contrôle AAA de l'interface** (U21, U22,
  U24 à U27), après la PR 507. « Rappeler la lame » du Fantassin s'affiche au-dessus de la case ; la pause montre transformations et
  mutateurs, écrit les stats comme la fiche, et devient une liste à parcourir en longue partie (D-34, D-35) ; la rangée d'objets
  s'arrête avant les capacités à toute largeur et toute taille de HUD. **Reste** : U23, emblèmes partagés par plusieurs objets
  (il faut des images peintes dans `assets/ui`, communes avec Godot). **Attend le PC** : compilation MSVC, écrans vus en jeu.
- 2026-12-23 (Claude, fil « Porter le tutoriel et l'entraînement vers Unreal ») : **tutoriel et mode Entraînement portés en
  C++ Unreal** (`src/levels/tutorial`, `src/ui/practice_panel.gd`), dans `Tutorial/` seulement : liste de dix actions, zone
  rouge à esquiver, autel, Faille, forge, vestiaire ; quatre boss à la demande, relances, réglages, cartes de niveau,
  alertes de danger, entrée et mort des boss. 592/592 au cloud (9 tests `BestSlayer.Tutorial` et `BestSlayer.Practice`),
  `check-engine.sh` sans erreur. **Jamais compilé avec MSVC ni vu dans le moteur.** Choix : `unreal/DECISIONS.md` § 6.
  Aperçus : `/mnt/project-files/unreal/tutoriel-apercus/`.
  Branché le même jour par l'intégration ; restent les textes de T-21 à ajouter à `fr.po`.
  **Attend le PC** : compilation, contraste de la zone rouge au sol, mort face à chaque boss, tutoriel avec les quatre héros.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh tutoriel` ; en jeu, `open
  L_Fonderie?game=/Script/BestSlayer.BSTutorialGameMode?BSHero=severe` et
  `open L_Fonderie?game=/Script/BestSlayer.BSPracticeGameMode?BSHero=severe?BSBoss=crapaud`.
- 2026-12-23 (Claude, fil « Porter la sauvegarde et les réglages vers Unreal ») : **`src/core` porté en C++ Unreal** dans `Core/` : profil,
  secours, verrou, maîtrise, réglages, remappage, import du profil Godot, indicateur de sauvegarde. Branché le même jour
  (options en cinq onglets, touches du joueur
  au hub, en partie et dans le HUD). Décisions S-01 à S-20 dans `unreal/DECISIONS.md`. **Jamais compilé avec MSVC ni lancé.** Reste : écran de
  remappage, partie suspendue côté `Match/`. **Attend le PC** : liste en bas de `Private/Core/README.md`.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh core` (66 tests) et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-23 (Claude, fil « Finir le héros vers Unreal ») : **reste du héros porté en C++ Unreal** (`src/gameplay/player`,
  `camera`), dans `Hero/Control/` : regard et épaule, recul dans la foule, visée corrigée de la parallaxe, aide au stick,
  commandes en trames (joueur, bot, réseau), arrivées, morts, réapparitions et relèves des 4 héros avec leurs plans de
  caméra, penché du corps, bras et cape. Corrige C03, C09, C11, C14, C15, C18, H07, H12 et H16 du contrôle AAA ; C17 en partie (le
  modèle du Fantassin n'a pas d'os de cape). Décisions H-01 à H-10 : `unreal/DECISIONS.md`, section 5.
  **Pas encore branché** : un appel `BSHeroControl::Seat(*Hero)` pose tout ; le reste du branchement est dans la PR.
  **Attend le PC** : compilation MSVC, plans de caméra dans les vraies arènes, poses sur les vrais squelettes, manette.
  Contrôle AAA : 6/10 à `bfc5dc1a` ; corrigés ensuite : garde des murs après la secousse des boss (C14), tampon muet s'il n'est
  pas rempli (C26), touches oubliées à la perte de focus (C29). Suite du branchement : liste en 10 étapes de la PR 506.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh heros_controle` et `bash unreal/tools/cloud-tests/check-engine.sh`.
- 2026-12-23 (Claude, fil « Porter le reste de l'interface vers Unreal ») : **HUD de partie, cartes et fiche du héros portés**
  (`UI/Hud/`) : niveau, XP, ressources, objets, coéquipiers, barres d'ennemis, cartes avec relance (R / Y) et gain réel avant → après,
  fiche tenue (Tab / Vue), offres en réserve (D-06 : C, Souris 4, LB). Écarts AAA codés : E01, E10, E12, U01 à U09, U14, U19, U20, H05,
  H09, H14 ; U21 pour la fiche seulement. Relecteurs neufs successifs : 7, 7, 7,6, 7,5, 7,7, 7,6, 7,5 et 7,7/10 (sous le seuil de 8) hors illustrations d'objets.
  544/544 tests au cloud, `check-engine.sh` 267 .cpp à 0 erreur. **Jamais compilé avec MSVC ni vu en jeu.**
  **Attend le PC** : compilation (nouveau module `ImageCore` dans `BestSlayer.Build.cs`), place des barres d'ennemis à l'écran, clavier AZERTY.
  Reste : réaffectation des touches et résolution, U12, illustrations d'objets schématiques ou en double.
  Reproduire : `BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus interface hud`, puis `unreal/tools/menu_previews.py <dossier> <sortie>`.
- 2026-12-23 (Claude, fil « Porter Demain-9 vers Unreal ») : **touche de la percée et de l'Élan de Demain-9, troisième tour AAA
  (H41 à H45)** : étoile à hauteur du pied, là où la lance entre dans le corps, visible de dos comme de profil ; une seule étoile
  et une seule lumière par touche (`ABSMatchFx::ShowHit` laisse la place pour `dash_attack` et `elan`, chiffres gardés) ;
  éclats de l'écho sur la cible ; lance de l'Élan effilée au contact ; corps mesuré avant les dégâts (œuf ou cube détruit) ;
  l'éclair d'une touche passe même au plafond de particules. 523/523 tests au cloud, `check-engine.sh` sans erreur. Relecteur
  neuf : 7,5/10, ses remarques corrigées ensuite, pas renotées. **Jamais compilé avec MSVC ni vu en jeu.**
  Preuve : `production/qa/evidence/unreal-demain9-aaa-2026-12-22/tour3-touche-boss-echo.png` (aperçu hors moteur).
  Attend le PC : étoile sur les vrais maillages de boss, halo réel, critique assez distinct.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh vfx` et `bash unreal/tools/vfx-preview/preview.sh <dossier> demain_ 17`.
- 2026-12-23 (Claude, fil « Porter les élites et vagues complètes vers Unreal ») : **les sept types d'ennemis existent sous Unreal**
  (écarts E03, E04, E05, E06, E13, E14, E20 du contrôle AAA). Fissureur, Soigneur et Volant, plus leurs Élites, règles comparées au
  jeu Godot ; cône du Tank égal à la zone touchée ; choc au mur (1 s, Élite 0,5 s ; événement `BSEnemyCues::OnCue`, effet à dessiner) ;
  résistances par type ; contournement des obstacles bas ; retrait en 2 s hors de l'arène.
  Soigneur et Volant sculptés par script : `unreal/tools/export_enemy_shapes_glb.gd` (`prepare-models.ps1` les exporte).
  Le Volant au sol et la dépouille qui tombe passent par `UBSEnemyBody`, après `UBSModelPresenter` (ajout : `HoldClips`).
  Preuves en rendu logiciel : `production/qa/evidence/unreal-ennemis-2026-12-23/`. Jamais compilé avec MSVC ni vu en jeu.
- 2026-12-23 (Claude, fil « Porter Demain-9 vers Unreal ») : **percée et Élan de Demain-9, second tour AAA (H28 à H32)** : la lance
  part de côté et finit au bout du pied, dans l'axe du coup ; l'étoile éclate sur la cible au contact (`OnDemain9HitBP`), rien
  si le coup rate ; deux lances de bord au rayon frappé, lu dans le kit ; l'écho de l'Élan rejoue la même lance, plus pâle ;
  sablier de secours de l'ancre sans matériau lumineux. `DemainThrust` retiré. 523/523 tests au cloud, `check-engine.sh`
  sans erreur. Relecteur neuf : 7,5/10, ses remarques corrigées ensuite, pas renotées. **Jamais compilé avec MSVC ni vu en jeu.**
  Preuve : `production/qa/evidence/unreal-demain9-aaa-2026-12-22/tour2-percee-sur-ennemi.png` (aperçu hors moteur).
  Attend le PC : accord de la pointe avec la jambe animée, halo réel, lecture en mêlée.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh vfx` et `bash unreal/tools/vfx-preview/preview.sh <dossier> demain_ 16`.
- 2026-12-23 (Claude, fil « Porter Demain-9 vers Unreal ») : **effets de Demain-9 refaits après le contrôle AAA (H08, H10, H11, H13)**,
  dans `Vfx/BSDemainFx` : lances de temps et traîne argentée du dash ; lance qui part avec la percée et la suit, du côté opposé
  à la caméra d'épaule ; charge entretenue, qui suit le corps ; ancre = cadran de sept éclats qui se vide (les deux cônes de
  `BSMatchBody.cpp` ne restent qu'en secours). Réglages : `unreal/BestSlayer/Data/vfx.json > demain_9`. 504/504 tests au
  cloud, `check-engine.sh` sans erreur. Relecteur neuf : 7,5/10, ses deux points majeurs corrigés ensuite, pas renotés.
  **Jamais compilé avec MSVC ni vu en jeu.** Preuve : `production/qa/evidence/unreal-demain9-aaa-2026-12-22/`.
  **Attend le PC** : compilation, éblouissement réel, lecture en mêlée et sur sol clair, vrai modèle, murs et pentes.
  Limite : après un Retour lancé vers l'avant, l'ancre est derrière la caméra ; le décompte du HUD (H09) reste nécessaire.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh vfx` et `bash unreal/tools/vfx-preview/preview.sh <dossier> demain_ 14`.
- 2026-12-24 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 16, comparaison avec Godot**, code contre code, tous les
  blocs, Débordement compris. Règles et valeurs presque partout fidèles. Fusions conseillées : PR 544 à 565.
  Tête assemblée 3a4e0538 relue : rien ne bloque avant le PC. Restent ouverts : R80 (modèles), T05 et U23 (images de cartes, emblèmes). Le reste se juge en jeu. Corrigés depuis (e021979f) : C56, B37, B38, V91, S45. Rapports : `production/qa/unreal-aaa-2026-12-24-tour16/`. Rien vu en jeu.
- 2026-12-24 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 15** : Fonderie (PR 539) 6,5 à 7, Cour des Astres Morts
  (PR 522) 7, jour et observatoire 6, coop (PR 541) 6 à 7, effets (PR 540, eea1b265) 7, boss 6,5, Débordement (PR 543) 7, bots 6. Fusions
  conseillées. À reprendre d'abord : E69, U75 (coop), R53 (sol du Débordement). Rien vu en jeu.
- 2026-12-24 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 14** : coop en ligne (PR 520) règles 7, sensations de
  l'invité 6,5, ce qu'il voit et entend 5,5, HUD et alliés 5,5 ; effets (PR 537) foule 6,5, objets 7. Fusions conseillées. À reprendre d'abord :
  E62, S38, S39, U66 (coop), V69 et V74 (effets). Rien vu en jeu.
- 2026-12-24 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 13** : entrée du Débordement à l'accueil 7 (PR 535) ; effets
  (PR 536) : foule 6, le reste 6,5. Fusions conseillées, V68 et V69 à reprendre ensuite. Rien vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 12** : Fonderie (PR 529), modèles (PR 530, puis abed6dbd) et
  PvP (PR 497) tenus, fusion conseillée ; effets (PR 531, 8379d02c) de 5,5 à 6,5, fusion conseillée.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 11** : autel 7, coffre 6,5, Marchand 6 (PR 530) ; forge 7,
  enchantement 6,5, hub 6 (PR 492) ; Fonderie : décor 7, lumière et lisibilité 6 (PR 529, R36 et R37 avant fusion) ; PvP 6 à 7 (PR 497, H60 avant
  fusion) ; coop reprise 6,5 à 7 (PR 532, fusion conseillée). Rien vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 10** : écrans de coop en ligne (PR 528) entre 5,5 et 6,5 ;
  U34, U35, E42, E43 à corriger avant que la PR 520 ouvre la coop.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 9** : PR 525 tenue avec sa suite 527 (reprise de partie,
  sauvegarde, réglages 7 ; reste E38, forge) ; PR 526 à 366f2ed3 : Faille de partie 7, boss 6,5, V40 tenu, fusion conseillée.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 8** : cônes des Tanks et Tempête tenus (7) ; sons de la PR 518 :
  boss 7, ennemis 6,5, interface 7 ; tutoriel 6,5, entraînement 7, morts de boss 7 ; effets repris (PR 523) de 6 à 6,5, le Fantassin a ses
  nouveaux impacts en partie. Rien écouté ni vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 7** : arrivées de boss 6,5, morts de boss 5,5, tutoriel 5,5,
  entraînement 6,5, annonces des ennemis 6,5, écran des touches 7 ; effets de combat 5,
  zones, effets des boss et des objets 6. Le plus grave : le Fantassin n'a pas ses nouveaux impacts en partie (V26). Caméra figée (C46) et chaîne du Contremaître (B25) corrigées puis relues.
  Pour le retour du PC, suivre dans l'ordre `production/qa/a-juger-sur-pc.md`. Preuves : dossier `-tour7/`. Rien vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 6** : caméra branchée 7, Fantassin 7, interface 7,
  sons 6 (interface sonore 7), sauvegarde 6,5, réglages 6. Ne pas appliquer `branchement.patch` (PR 516) avant la correction de C43
  et U28. Les plus graves : touches non modifiables (C13), pas de reprise de partie (E33). Preuves : `-tour6/`. Rien vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tours 4 et 5** : Sévère, Demain-9, Brèche, matières et
  écran des cartes à 7 (maximum sans Unreal) ; Radôme 6,5, HUD 6,5, pause et fiche 6, caméra et commandes 6,5, ennemis 7 (annonces 6, sons 5). À savoir avant de brancher
  la caméra (PR 506) : le héros reste commandé par le contrôleur (Source = None, C26) ; étapes et risques dans `2-camera.md`. Rappel de lame du Fantassin
  jamais affiché (U24). Liste : `production/qa/ecarts-aaa-unreal.md` ; preuves : dossiers `-tour4/` et `-tour5/`. Rien vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 3, six lots relus** : Sévère 7, combat du
  Fantassin 7, Demain-9 6,5, Brèche 6,5, partie complète 6,5, matières 6,5. 33 nouveaux écarts ; les plus graves : coup chargé
  lancé tout seul après les cartes (H23), Fissureur absent (E20), héros en maillage réduit (R28), trios cachés sur les cartes (U19).
  Liste : `production/qa/ecarts-aaa-unreal.md` ; preuves : `production/qa/unreal-aaa-2026-12-23-tour3/`. Rien compilé ni vu en jeu.
- 2026-12-23 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **tour 2, trois lots relus avant fusion** : Sévère 6/10
  (PR 495), matières 5/10 (PR 499), sons 5 à 6/10 (PR 496). 8 corrections tenues dans le code, 11 rouvertes, 15 nouveaux écarts.
  À savoir au retour du PC : `matin.ps1` allume les animateurs, le jeu normal les éteint (C16), donc il masque les sons de boss muets (S01).
  Liste à jour : `production/qa/ecarts-aaa-unreal.md` ; preuves : `production/qa/unreal-aaa-2026-12-23/`.
- 2026-12-22 (Claude, fil « Contrôler la qualité AAA de la version Unreal ») : **premier tour du contrôle AAA de la version Unreal** à
  `c84fbae5` : 8 relecteurs neufs, 149 écarts numérotés avec fil propriétaire, notes de 3 à 6,5/10, rien compilé ni lancé.
  Liste : `production/qa/ecarts-aaa-unreal.md` ; preuves : `production/qa/unreal-aaa-2026-12-22/`. Citer le numéro (ex. B10) dans le commit
  qui corrige. Prochaine étape : revérifier chaque bloc corrigé, puis nouveau tour sur images au retour du PC.
- 2026-12-22 (Claude, fil « Porter le son vers Unreal », contrôle AAA n° 1) : **sons corrigés après le contrôle AAA**
  (`design/gdd/sons-et-musique.md`, `production/qa/unreal-aaa-2026-12-22/7-sons.md`) : S01 sons d'animation des boss,
  S02 chocs des boss, S03 boucles de présence, S04, S05, S06, S09, S10, S12 compresseur et limiteur de sortie, S13,
  S15, S17, réverbération d'arène. Lignes minimales hors `Audio/` : `BSModelPresenter.cpp`, `BSVfxWorld.cpp`,
  `BSMatchHeroRig.cpp`, `BSMenuSubsystem.cpp`, `Build.cs` (AudioMixer), `DefaultEngine.ini`. 467/467 au cloud,
  `check-engine.sh` sans erreur (faux en-têtes audio ajoutés). **Jamais compilé avec MSVC ni écouté.** Reste : S07, S08,
  S11, S14, S16 (voir `Private/Audio/README.md`). Reproduire : `bash unreal/tools/cloud-tests/run.sh audio`.
- 2026-12-22 (Claude, fil « Porter les effets visuels et paramètres vers Unreal ») : **effets visuels portés en C++ Unreal**
  (`src/vfx`, `src/core/feedback` de Godot), dans `Vfx/` seulement : ondes, impacts, crochets et fournaise des boss,
  Pétard, Tank, orbe du Tireur, zones de sol des Élites, Fantassin, Sévère, Demain-9, Brèche ; réglages lus dans
  `assets/data/` et `unreal/BestSlayer/Data/vfx.json`. 14 tests `BestSlayer.Vfx`, 415/415 au cloud, `check-engine.sh`
  sans erreur. **Jamais compilé avec MSVC ni vu dans le moteur.** Aperçus : `/mnt/project-files/unreal/vfx-apercus/`.
  Branché sur les boss, le Pétard, le Tank et le mode de jeu par la mini-version (`bs.Vfx.World 0` pour couper) ; héros,
  orbes et zones d'Élite s'abonnent seuls. Reste : option photosensible et vibrations de manette.
  **Attend le PC** : compilation, `unreal/tools/setup_vfx_materials.py` (rapport `Saved/vfx_materials.json`), force de
  la lueur (gain, bloom) et des lumières, coût par image, lecture à plusieurs ennemis.
  Reproduire : `bash unreal/tools/cloud-tests/run.sh vfx` et `bash unreal/tools/vfx-preview/preview.sh <dossier>`.
- 2026-12-22 (Claude, fil « Porter le boss Astrarique vers Unreal ») : **boss Astrarique porté en C++ Unreal**
  (`design/gdd/boss-scriptes.md`), dans `Bosses/Astrarique/` seulement : garde ×0,1, Orbites, Pendule, Alignement (son
  laser), Cadran, coque, effets et sons. 14 tests `BestSlayer.Bosses.Astrarique`, 173/173 au cloud. **Jamais compilé
  sur PC ni vu à l'écran.** À brancher hors du dossier : `astrarique` dans `FBSGameDataLoader::SliceBosses()`, modèle
  dans `presentation.json`, `UBSDangerZoneDecals`, choix du boss dans `BSGameMode`, secousses (`OnShake`), HUD de garde.
  L'œuf et `laser_lock.gd` sont au Crapaud, déjà portés. Reproduire : `bash unreal/tools/cloud-tests/run.sh astrarique`.
- 2026-12-22 (Claude, fil « Porter les élites et vagues complètes vers Unreal ») : **vagues complètes et Élites en C++
  Unreal** (branche `claude/project-thread-bawizb`, PR brouillon vers `claude/project-thread-4xk2a2`). `Waves/BSWave{Tables,
  Compose,Schedule,Placer,Portals,Flow}` = logique pure (difficultés, vagues spéciales, portes, portails, Faille, embuscades,
  boss, coop, reprise) ; `Waves/BSWaveWorld` = apparition dans le monde ; `Enemies/Elites/` = 4 Élites, affixes et zones.
  Consommé par le directeur du fil Match (`FBSWaveFlow::Step` → événements), pas de second directeur. Tests :
  `bash unreal/tools/cloud-tests/run.sh vagues_elites` (24, dont 7 comparés à des sorties du vrai jeu Godot, régénérables par
  `modules/vagues_elites.golden.gd`). Code moteur contrôlé avec les faux en-têtes du fil Demain-9 seulement : **attend le PC**
  (compilation MSVC, taille et étiquette des Élites, zones au sol). Relecture extérieure 6,5/10, corrigée ensuite (embuscades, boss
  final devant la caméra, sol libre, zones éteintes en fin de partie). Reste : effets de feu et de foudre en volume
  (`ABSEliteZone::OnAnyZone`), liseré, barre de vie et étiquette à travers le décor (matériau de texte), ciblage par menace
  en coop, fissureur, soigneur, volant ; déroulé `FBSWaveFlow` pas encore comparé à une trace de `wave_manager.gd`.
- 2026-12-20 (Claude, même fil, 2e retour) : **portes aussi à l'intérieur de l'arène** (« un peu partout », pas
  seulement au bord). 5 à 8 points de porte intérieurs par carte (Cour 8, Radôme 6, Fonderie 5), choisis par
  `tools/qa/probe_gate_points.gd` (sol libre, hors îlots, socles et départ du héros). Tirage (`WaveGates.pick`) : pas à
  moins de `gates.pick_hero_clearance` m d'un héros, refait jusqu'à `pick_attempts` fois si toutes les portes sont d'un
  même côté (`max_gap_deg`), `min_separation` 16. Dalles gravées au bord seulement (`gate_slabs.min_radius`). État
  réseau des portes sur 16 + 16 bits (`WaveManager.GATE_BITS`). data_version 287.
- 2026-12-20 (Claude, fil « Répartir les portes de vagues sur l'arène ») : **plus de vague par une seule porte**. Juan
  David voyait en solo un seul portail qui sortait tous les monstres (on les aligne, la vague tombe vite). Cause : le
  réglage `arena_waves.json > gates.count` valait 1 jusqu'à la vague 3. Désormais 3 portes dès la vague 1 (solo et
  coop), 4 dès la vague 8 (`late_from_wave`), Faille 4 ; plafond `max_count` 4 inchangé. Cour (et Cour de jour) et
  Radôme passent à 8 points de porte (côtés + diagonales, vérifiés libres) comme la Fonderie : avec `min_separation`
  30, les portes d'une vague encerclent l'arène et changent de jeu à chaque vague. Code inchangé (les groupes
  tournaient déjà de porte en porte). Test de régression `wave_gates_test.gd > test_solo_waves_come_from_three_gates_
  surrounding_the_centre`, flux `wave_gates_flow_test.gd` (chaque porte sort au moins un groupe), référence du test
  d'or réécrite. Captures `tools/qa/capture_portes_reparties.gd` → `production/qa/evidence/portes-reparties-2026-12-20/`.
  data_version 286. Non traité : `gates.hero_clearance` / dégâts réduits à la sortie (proposition du 2026-12-17).
- 2026-12-19 (Claude, fil « Appliquer les textures PBR au décor ») : **sol et murs vieillis** (« pousser le réalisme »).
  Sol (`pbr_floor.gdshader`, `arena_fonderie.json > floor`) : relief en parallaxe (`parallax_depth` 4,5 cm, 3 pas sans
  boucle), crasse des joints (`crevice_*`), dalles inégales chaud/froid (`tone_variation`), sommets polis
  (`wear_polish`) ; jamais sur les plaques de métal. Murs (`fonderie_stone.gdshader`, `relief > stone > scan`) :
  coulures sous la corniche (`streak_*`) et remontée d'humidité au pied (`damp_*`). Défauts à 0 : les autres sols et
  pierres ne changent pas. Tests `pbr_floor_test.gd`, `fonderie_weathering_test.gd`. data_version 282.
- 2026-12-18 (Claude, fil « Refaire le salon PvP ») : **salon du Débordement refait, « Veillée d'armes »** (option A
  choisie par Juan David sur carte, `design/ux/salon-pvp.md`). La vraie cour de nuit en 3D derrière l'interface
  (`src/ui/pvp/pvp_lobby_stage.gd`, SubViewport, ni règle ni monstre) : caméra basse au pied de mon Fanal, Fanal adverse
  au loin derrière la herse de la fosse (halo cuivre), mes héros en grand au premier plan, bots « aléatoires » en ombre
  au bord coloré. Plaques sans cadre, touches dessinées clavier/manette (`pvp_keycap.gd`), lancement en maintenant
  Entrée/Start/clic : une mèche court entre les deux Fanaux (`pvp_fuse.gd`), puis cor, herses qui s'enfoncent, caméra
  qui fonce. Musique CC0 `music/pvp_lobby.ogg` (thème `pvp_lobby`) et sons `pvp_lobby_swap/fuse/horn` (CC0, crédits).
  `HeroStage.make_model` extrait (salon et écran de héros). API et tests du salon inchangés. Réglages
  `hud.json > pvp_menus > lobby` (`plates`, `stage`). Captures `tools/qa/capture_salon_pvp.gd` (≈ 15 min) →
  `production/qa/evidence/salon-pvp/`. data_version 277. Reste : écoute de la musique par Juan David ; plan de lancement non capturé.
- 2026-12-18 (Claude, fil « Finir le PvP Débordement ») : **vagues du PvP au rythme de chaque équipe** (retour de partie
  de Juan David : « le temps d'attente est monstrueusement long » ; il a choisi « vague suivante dès le ménage » sur
  carte). `src/gameplay/pvp/pvp_wave_pacer.gd` : moitié vidée → vague suivante 6 s plus tard
  (`arena_waves.json > modes > debordement > team_paced`, `early_break_s`), sinon à 71 s ; vague tirée une fois et
  rejouée pour l'autre équipe ; envois et Cadeau à la vague de la moitié visée (`wave_manager.zone_wave`), bonus de
  vague propre par moitié (`zone_done_spawning`). GDD multijoueur-pvp.md D2 R2b. data_version 276. Tests :
  `tests/unit/pvp/pvp_wave_pacer_test.gd`, `tests/integration/pvp/debordement_team_pace_test.gd`. Reste : l'invité
  réseau voit la bannière de la vague la plus avancée (pas celle de son équipe) ; reprise de partie sans l'état du
  rythme ; portes des vagues non utilisées dans ce mode (anneau F6 replié dans la moitié).
- 2026-12-18 (Claude, fil « Finir le PvP Débordement ») : **barres de vie des monstres sans rouge dans le Débordement**
  (DA : rouge réservé au corps à corps ; juge visuel PvP du 2026-12-16). `pvp.json > modes > debordement > enemy_bar` :
  monstre des vagues = ivoire éteint `#A89F92`, envoi = couleur relative de l'équipe qui l'envoie (cuivre = l'adversaire),
  traînée `#EDE4D3`, fond `#15131A`. `HealthBar3D.set_colors`, `DebordementDirector.enemy_bar_colors`, posé par
  `WaveManager._tag_versus_enemy`. Solo inchangé (barres rouges). Corps des ennemis : déjà en fer froid désaturé depuis
  `enemies.json > look` (captures du HUD PvP du 2026-12-17). data_version 275. Test
  `tests/integration/pvp/debordement_enemy_bar_test.gd` (vu rouge sans le branchement, puis vert). Reste : invité réseau
  (barres répliquées sans ces couleurs), capture en jeu ; décider si le solo garde le rouge.
- 2026-12-18 (Claude, fil « Finir le PvP Débordement ») : **explosion du Pétard sans arc orange plat au sol** (juge visuel
  PvP du 2026-12-16 : « arc orange plat au sol, croissants plats »). `feedback.json > flipbooks > effects > explosion` :
  la couche `shockwave` posée à plat (billboard 2, 6 m) est remplacée par des langues de flammes projetées
  (`flame_tongue`) et une gerbe de poussière face caméra (`dust_burst`). Commun au jeu (Pétard, cadeau empoisonné,
  tirs explosifs). data_version 274. Test `fx_flipbooks_test.gd > test_explosion_has_no_flat_layer_on_the_ground` ;
  `tests/unit/vfx` vert. Captures `tools/qa/capture_petard_explosion.gd` → `production/qa/evidence/petard-explosion/`
  (`planche-avant-haut-apres-bas.jpg`). Reste : boule de feu encore lisse (planche `fire_burst`).
- 2026-12-18 (Claude, `/bs-avance`, branche `claude/debordement-80m-*`, au-dessus de la PR 435) : **cour du Débordement
  agrandie de 60 à 80 m** (choix de Juan David sur carte : « Agrandir de 33 % » ; avant, chaque moitié, 2 héros et
  jusqu'à 30 monstres, était plus petite que La Fonderie solo). `arena_debordement.json` : half 40, Fanal à 32 m,
  départs à 25, Brèches à ±25, socles, îlots et sol mouillé à l'échelle ; fosse du boss inchangée (r 11).
  `pvp.json` : cadeau `drop_x` 19 et couloirs ±11, retrait du mini-boss 13 m. Le décor suit `half`. Piège trouvé :
  les murs de collision de l'arène héritée (`arena.tscn`, 30,5 m) restaient actifs et coupaient chaque moitié d'une
  ligne invisible → `fonderie_terrain.gd > _hide_inherited_bounds` les désactive quand la cour les dépasse (test
  `debordement_lot4_test > test_court_has_no_invisible_wall…` vu rouge sur WallW puis vert). Tests
  `tests/unit/pvp/debordement_size_test.gd` ; points de caméra du test lot 4 et vues de `capture_pvp_arene.gd` recalés.
  930 tests (pvp, data, levels, vfx, integration pvp/levels/net, fonderie_layout) verts. data_version 273. Captures :
  `production/qa/evidence/pvp-arene-80m/`. À juger en jeu : temps de marche jusqu'au Fanal, plafond de 30 monstres
  par moitié (plus clairsemés), images/s sur PC (décor plus long), fosse peut-être à grossir (r 13).
- 2026-12-18 (Claude, `/bs-avance`, branche `claude/project-thread-g25eos`, PR 435) : **les envois du Débordement ne
  naissent plus derrière le Fanal** (reste noté au lot 8). Cause : le couloir 0 (z = 0) de `send_arrival` posait le
  centre à x = ±26, derrière le Fanal (x = ±24, étriers jusqu'à 4,3 m) : la Meute naissait à 0,5 m de son axe, dans
  sa collision, côté muret. Correction commune à tous les envois de monstres : `DebordementRules.clear_of_fanal`
  (appelée par `send_arrival_for`) repousse vers le mur central, z gardé, tout centre dont l'anneau (`sends.spread`)
  passerait à moins de `sends.fanal_clear_m` (1,5 m, `pvp.json`) de la collision (`fanal_reach` : cylindre ou
  étriers). Couloir 0 : x = ±26 → ±15,7 ; autres couloirs et mini-boss inchangés. data_version 272. Test de régression
  `debordement_lot8_rules_test.gd > test_no_sent_monster_spawns_behind_or_inside_the_fanal` (tous envois × 5 couloirs ×
  8 places de l'anneau), vu rouge sur l'ancien code (90 échecs, 0,5 m) puis vert ; `tests/unit/pvp`,
  `tests/integration/pvp`, `tests/unit/data` : 363 verts. Capture : scène `meute_couloir0` de
  `tools/qa/capture_pvp_lot8.gd` → `production/qa/evidence/pvp-envois-fanal/avant|apres/`. Skill `bs-avance` : audit
  extérieur seulement sur demande (questionnaire du 13).
- 2026-12-18 (Claude, fil « Refaire le HUD et les menus ») : docs mises à jour : `art-bible.md` § 7 réécrite (style sobre, polices, fiche v3, icônes peintes) et `direction-artistique.md` § 8 (choix D validé et appliqué).
- 2026-12-18 (Claude, fil « Refaire le HUD et les menus ») : **image des Talons temporels (Demain-9) enfin visible dans la forge** :
  `forge_sheet.gd > show_weapon` montre `assets/ui/v3/weapon_<héros>.png` quand elle existe, au lieu d'un modèle 3D illisible.
- 2026-12-17 (Claude, fil « HUD PvP v2 », branche locale `hudpvp-work`, commits NON poussés) : **HUD du Débordement
  allégé** d'après la critique de l'agent extérieur (`/mnt/project-files/hud-pvp-v2/critique.md`, GDD
  `multijoueur-pvp.md` D2, D5, D6). Foreuses sans titres ni « PRESSION x / SEUIL y », serrées contre l'horloge (la
  « SÉRIE » n'est plus touchée, boss compris) ; centre = horloge + herse sans mots (« 45 s » en Brèche, « BOSS » quand
  la prochaine Brèche le fait sortir) ; débordement = ligne courte 2 s, non répétée quand la pression oscille
  (`overflow_rearm_s`), crémaillère rouge + « +n » ; plus de bandeau central ni de bord rouge. Colonne des joueurs
  remplacée par une pastille par joueur sous la jauge de son équipe (vie de l'allié, « À TERRE ») ; vie de l'adversaire
  sur son repère pendant la Brèche ; repères jamais coupés au bord ni sous les pastilles. Rancune collée à gauche des
  capacités (icône au biseau v3, montant, « +n », touche B allumée quand un envoi est payable, secteur d'attente) ;
  malédictions subies en pastille à droite de la vie. Menu des envois en rangée basse (numéro, icône, prix, ×n,
  étiquette du refus sur chaque case, une ligne de détail). Accord d'un allié : une seule plaque avec barre de temps.
  Fil d'événements petit en haut à droite (2 lignes, 4 s). Style du HUD de combat v3 (plus de laiton ni d'ogives).
  Les lignes du centre passent sous une annonce du HUD de combat (« VAGUE 1 »). Fichiers : `src/ui/pvp/*.gd`,
  `src/ui/debordement_hud.gd`, `assets/data/hud.json > pvp_hud`, `.po`, `tools/qa/capture_pvp_hud.gd`, tests
  `tests/unit/ui/pvp_hud_model_test.gd`. Captures : `production/qa/evidence/pvp-hud-v2/` (avant :
  `production/qa/evidence/pvp-hud/`). Outil de capture : la scène boss part de 11:20 (à 11:29, le boss sorti avant la
  remise de l'horloge se retirait aussitôt). Régression du débordement vue rouge sur l'ancien code (10 lignes au lieu
  d'une). Reste : essai à quatre humains ; « VAGUE n » du HUD de combat s'affiche toujours sous l'horloge en PvP.
- 2026-12-17 (Claude, fil « Finir le mode PvP en qualité AAA », lots 4 et 3c, suite, branche locale `lot4-work`,
  commits `6f33083` et `1907ee5` NON poussés) : **reprise et fin des lots 4 et 3c** (Story PVP-LOT4, PVP-LOT3C).
  Cause du « fer noir sans matière » : `pvp_mobilier.gdshader` centrait la texture sur un gris fixe de 0,4 (fer forgé
  ≈ 0,12 → 30 % de sa teinte). Gris moyen mesuré sur l'albédo (`PvpFurniture.mean_luminance`, uniforme `lum_mid`),
  faces du haut éclaircies (`top_wear`), fer #5F646C métal 0,15. Même défaut sur la carotte de la Foreuse
  (`foreuse_carotte.gdshader > tex_mid`, `pvp.json > foreuse_look > materials > roche > tone_base`) : elle se lit
  enfin en strates à 50 %. Caméra : la sonde de l'épaule est une sphère (l'origine du bras tombait à moins de
  `probe_radius` du muret et le bras passait derrière) et le garde-fou s'applique après le bras à ressort (appel
  différé, `hero_camera.gd > _settle_lens`). Cadeau : fer du mobilier, crâne modelé tourné vers l'équipe visée,
  `pvp.json > gift > look > scale`. Sol : flaques du bord moins miroirs. Chair lourde : rainure sourde. Tests de
  régression vus rouges puis verts : `pvp_furniture_test` (gris moyen), `foreuse_look_test` (carotte),
  `poisoned_gift_look_test`, `debordement_lot4_test` (angle sud-ouest, épaule posée). Captures :
  `production/qa/evidence/pvp-arene/apres/`, `production/qa/evidence/pvp-foreuse/apres/` (avant : dossiers parents).
  Reste : explosion du Pétard (arcs plats de `Fx.explosion`, commun au jeu), ennemis rouges sur tout le corps, héros
  invisible quand la caméra se colle à sa tête dos au mur, voile blanchâtre sur le héros dans la capture Chair lourde
  (cause non trouvée), GLB de la Foreuse non retouché, essai à deux humains.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lots 4 et 3c, branche locale `lot4-work`, commits NON
  poussés) : **arène du Débordement et Foreuse portées au rendu AAA** (Story PVP-LOT4, PVP-LOT3C ; juge :
  `/mnt/project-files/audits/pvp-final-2026-12-16/juge-visuel.md`). Arène : mobilier en textures CC0 désaturées
  (`assets/shaders/pvp_mobilier.gdshader`, `src/levels/pvp/pvp_furniture.gd`, réglages
  `arena_debordement.json > layout > materials`), parapet de la fosse en pierre à piles coiffées de fer, filets des
  Brèches en acier pâle `#9DB2C6` (plus de blanc pur), flammes de la fosse moins poussées (`pit_fire`), sol mat au
  centre de chaque moitié (`floor`, lu par `fonderie_terrain.gd > overlaid`). Équipes doublées d'une forme : étendards
  près des Foreuses et plaques sur les Brèches, écusson = la mienne, losange = l'adverse
  (`debordement_layout.gd > set_team_view`, appelé par `apply_team_colors`). Malédictions : Brouillard = bancs de brume
  autour du joueur (`src/vfx/fog_curse_fx.gd`), Chair lourde = joug, vraies chaînes et lingots traînés
  (`src/vfx/heavy_curse_fx.gd`). Caméra : sonde sphérique du bras et secousse bornée devant un mur
  (`hero_camera.gd > clear_offset`, `hero_controller.json > camera > probe_radius`, tous modes). Foreuse
  (`foreuse_look.gd`, `pvp.json > foreuse_look`) : lueur du puits dès la pression 0, suie noire (couleurs de particules
  lues en sRGB, hors brouillard), carotte plus claire, liseré `#8094A8`, jets en bouffées, pose d'effondrement (carotte
  retombée, flèches à terre, pylônes ouverts). data_version 264. Tests `tests/unit/pvp/pvp_furniture_test.gd`,
  `tests/unit/vfx/pvp_curse_fx_test.gd`, `tests/integration/pvp/debordement_lot4_test.gd`, `foreuse_look_test.gd`.
  Captures `tools/qa/capture_pvp_arene.gd` → `production/qa/evidence/pvp-arene/avant/` et `apres/`. Prochaine étape :
  explosion du cadeau (arcs plats du Pétard), crâne du cadeau, ennemis désaturés, GLB de la Foreuse non retouché
  (`build_foreuse.py`), essai à deux humains.
- 2026-12-17 (Claude, fil « Finir le mode PvP en qualité AAA », lot 8, branche locale `lot8-work`, commits NON poussés) :
  **mini-boss envoyable, sons et musique du Débordement, première partie guidée** (Story PVP-LOT8 ; juge
  gameplay-réseau, chantiers 13 « Tutoriel » et 14 « Son, musique »). Repris d'un WIP (02c7301) puis fini et relu.
  Mini-boss : envoi `miniboss` du menu (9e touche), Fissureur Élite déjà existant, affixes fixes Blindé + Instable,
  PV ×2 et taille ×1,3 (`pvp.json > modes.debordement > sends.miniboss`), prix 40 (2 Champions, suit s(w)), ouvert à
  6:00, recharge propre 120 s (`Rules.send_ready_in`), pèse 4 crans ; au-delà de 30 Rancune il attend l'accord d'un
  allié (`request_send` / `confirm_send`). Il sort de terre 10 m devant la Foreuse visée, jamais derrière
  (`arrive_inset_m`, `Rules.send_arrival_for`). Glyphe propre (crâne cornu fendu, `pvp_forge_draw.gd`). Annonce sans marque
  au sol : faisceau vertical à la couleur de l'envoyeur, lumière, gerbes de roche et poussière qui se resserrent,
  secousses, 2,5 s (`src/vfx/pvp_miniboss_arrival.gd`, `fx_pvp_arrival_shaft.gdshader`), bandeau à compte à rebours
  vivant qui tombe à la sortie. Bots : `bots.send` le met dans la rotation, l'utilisent pour achever une moitié qui
  déborde (`finish_kinds`) et épargnent pour lui (`save`, 45 s au plus). Sons : Brèche qui s'ouvre et se ferme, envoi
  reçu, Foreuse en danger (débordement, PV sous 25 %) et détruite, défaite, égalité, annonce et sortie du mini-boss
  (`audio.json`, `hud.json > pvp_hud > sounds`, `pvp_menus.end.sounds`) ; victoire = `victory` existant. **Les neuf
  `pvp_*.wav` sont PROVISOIRES** (montés par `tools/audio/build_pvp_sfx.py` à partir de sons du jeu dont certains de
  synthèse ; crédités dans `assets/audio/CREDITS.md`). Musique : `MusicModel.pvp_intensity` / `pvp_layers` (pression
  des moitiés, Brèche, PV perdus, mort subite ≥ 0,75), thème du boss à pleines couches pendant le boss commun ;
  l'égalité ne joue plus la musique de défaite (`audio.json > music > pvp`). Guide : 7 consignes courtes
  (`hud.json > pvp_hud > guide`, `src/ui/pvp/pvp_guide_model.gd`), une à la fois, une seule fois par profil
  (`ProfileService.guides_seen` / `mark_guide_seen`, drapeaux `pvp.debordement.<id>`), toutes via tr() (fr.po, en.po).
  data_version 265. Tests : `tests/unit/pvp/debordement_lot8_rules_test.gd`, `tests/unit/ui/pvp_guide_model_test.gd`,
  `tests/unit/audio/pvp_sounds_test.gd`, `music_model_test.gd`, `tests/integration/pvp/debordement_lot8_test.gd`.
  Captures : `production/qa/evidence/pvp-lot8/` (`tools/qa/capture_pvp_lot8.gd`). Reste : écouter et remplacer les sons
  provisoires ; réplication réseau du faisceau, du bandeau et des sons chez l'invité (lot 10) ; prix, PV et recharge
  du mini-boss à valider en essai ; les autres envois du couloir 0 sortent encore 2 m derrière la Foreuse
  (`send_arrival` : x = demi-largeur − arrive_edge = 26, Foreuse à 24), à corriger de la même façon.
- 2026-12-16 (Claude, lot 10 v2, branche locale `lot10-work`, commits NON poussés, data_version 263) :
  **Corrections après l'avis du juge réseau (5/10)**, Story PVP-LOT10. Rembobinage : seuls les coups directs d'un
  héros invité (`HitQuery.direct(hero)` dans `hero_attack`, `hero_moves`, `hero_plunge`, `hero_rush`), jamais les
  projectiles ni les effets différés ; recul = RTT + interpolation + tampon, plafond 150 ms inchangé (atteint dès
  17 ms de RTT) ; positions de fin de tick (150 ms exacts) ; fermeture de Brèche jugée au tick rembobiné
  (`PvpHeroCombat.judge_at`). Brèches datées par tick (`E_PVP_EVT "breach"`, `net.json > pvp_breach_notice_ticks`),
  appliquées au tick prédit chez l'invité (`debordement_mirror.gd`). Interpolation d'au moins 2 périodes
  d'instantané (100 ms à 20 Hz). Retour local de touche chez l'invité (`pvp.json > combat > predicted_hit`).
  Invité coupé en PvP : un bot tient son héros (`net_tick.gd > _relief_frame`). Pings numérotés, motif de menu
  inconnu = refus, formes des événements PvP vérifiées. Outil : appariement par identifiant, justesse de visée,
  `--no-fallback`. ADR-0015 corrigé (section « Précisions du 2026-12-16 »). Chiffres :
  `production/qa/net/mesure-pvp-2026-12-16.md`. **Reste** : 17 à 38 % des coups prédits sont refusés par l'hôte
  (causes non séparées) ; ENet voit 3 à 8 % de fausse perte en local et déclenche le repli à 15 Hz (réglage coop,
  ADR-0016, non touché) ; tirs de Brèche et Sévère non rembobinés ; pas d'horodatage `render_tick` côté client ;
  gigue, 3 invités et Windows non mesurés ; fichiers `.gd.uid` des nouveaux scripts à générer par l'éditeur.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 10, branche locale `lot10-work`, commits NON poussés) :
  **Débordement en ligne : profil réseau, compensation de latence, mesure chiffrée** (Story PVP-LOT10 ; juge :
  « branché au PvP : rien »). Prototype 2v2 en ligne, pas une livraison réseau complète.
  Profil : mode `debordement` accepté par le salon (`net_lobby.gd` : `PVP_MODE`, `with_bots`) et par `--mode`
  (`net_launch.gd`) ; carte du mode, `team_mode` pvp, places libres tenues par des bots de l'hôte
  (`net.json > pvp_bot_heroes`). État du mode encodé par `src/net/pvp_state_codec.gd` (pur), envoyé 5 fois par seconde
  s'il change (`EventBatch.E_PVP`, `host_replicator.gd > _watch_pvp`) ; envois, malédictions, cadeaux, boss commun en
  événements ponctuels (`E_PVP_EVT`). Chez l'invité : `src/gameplay/pvp/debordement_mirror.gd`, même API de lecture
  que le directeur, le HUD s'y branche tel quel (`wave_manager.gd > _setup_versus_mirror`). Envoi d'un invité :
  demande `pvp_send`, décidée par l'hôte pour l'équipe de SON héros. Fin : l'hôte envoie l'équipe gagnante, chaque
  invité en tire son résultat (`NetSession.pvp_result`). Protocole 6.
  Compensation : `src/net/pvp_rewind.gd` + `HitQuery.rewind` ; l'hôte note les héros à chaque tick ; un coup d'un héros
  piloté par un invité juge les héros adverses à leur position passée (RTT/2 + `pvp_interp_delay_ms` 66 + tampon,
  plafond `pvp_rewind_max_ms` 150 : deux valeurs PROVISOIRES, question posée à Juan David), forme du coup décalée,
  aucun corps déplacé ; hôte, bots, monstres, projectiles : inchangés. RTT mesuré par l'application
  (`_rpc_ping` / `_rpc_pong`, `net_tick.gd`). data_version 261.
  Mesure : `tools/net/mesure_pvp.gd` (+ `mesure_pvp_probe.gd`, `mesure_pvp.sh`, `mesure_pvp.bat`) ; chiffres et
  commande Windows dans `production/qa/net/mesure-pvp-2026-12-16.md`.
  Tests : `tests/unit/net/pvp_state_codec_test.gd`, `pvp_rewind_test.gd`, `mesure_pvp_test.gd`,
  `tests/integration/net/pvp_replication_test.gd` ; unit/net + unit/pvp + unit/data 407 verts, integration/net +
  integration/pvp 225 verts. Aucune capture.
  **Reste** : entrée du mode dans le menu (salon : choix « Débordement ») ; Chair lourde non prédite chez l'invité
  (saut et dash ralentis par l'hôte seul → corrections) ; reconnexion en PvP non essayée ; rembobinage par décalage de
  la requête (pas un test géométrique pur) ; coups fantômes mesurés mais leurs causes non séparées (réseau, garde,
  invulnérabilité, Brèche qui ferme) ; mesure à refaire sur Windows à 4 postes (`--clients=3`) ; fichiers `.uid` des
  nouveaux scripts à créer par l'éditeur ; GDD `multijoueur-pvp.md` et ADR-0015 à aligner après la décision 66 / 150.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 6, branche locale `lot6-work`, commits NON poussés) :
  **entrée dans le jeu, salon 2v2 et écran de fin du Débordement** (Story PVP-LOT6 ; juge : « aucune entrée dans le
  jeu : F6 éditeur seulement », « résultat par équipe », « écran de fin PvP »). Accueil : entrée « Débordement (2v2) »
  après « Lancer une partie » (`main_menu.gd`, clavier et manette). Salon `src/ui/pvp_lobby_screen.gd` (règles pures
  `pvp_lobby_model.gd`) : deux équipes de deux emplacements, joueur en 1 (héros débloqués), trois bots au héros choisi
  ou « aléatoire » tiré d'après la graine ; « valider » sur une carte = héros suivant, chevrons à la souris, Lancer,
  Retour (Échap / B). Les choix passent par `MatchSettings.pvp_roster` : `debordement_arena.gd` les recopie dans
  `players` à son entrée et les rend à sa sortie ; lancée seule (F6, tests), elle garde ses valeurs d'essai. Écran de
  fin `src/ui/pvp_end_screen.gd` (modèle `pvp_end_model.gd`), monté par `hud.gd > _show_pvp_end` à la place du bilan
  solo : résultat du poste, raison (Foreuse détruite, temps écoulé, égalité, mort subite), par équipe Foreuse restante,
  Rancune dépensée et envois, par joueur dégâts aux héros et monstres tués ; Rejouer / Salon / Menu derrière le verrou
  de fin. Bilan tenu par le directeur (`src/gameplay/pvp/pvp_match_stats.gd`, `end_reason`). Style v3 « fer forgé »
  (`pvp_menu_parts.gd`, couleurs de `forge_sheet.gd`), voile sombre, aucune illustration. Réglages
  `hud.json > pvp_menus`, data_version 258. Tests : `tests/unit/ui/pvp_lobby_model_test.gd`, `pvp_end_model_test.gd`,
  `tests/integration/pvp/pvp_menus_flow_test.gd` ; `tutorial_test.gd` attend la nouvelle entrée de l'accueil.
  Non fait : aucune capture ni essai à l'œil (VM chargée) : lancer `tools/qa/capture_pvp_menus.gd` (accueil, salon,
  trois fins, 1600×900) puis valider le rendu ; Rancune et envois sont par équipe (un envoi n'a pas d'auteur dans
  `request_send`) ; pas de moment 3D ni de son propre à la fin PvP ; la carte de héros du salon reste la carte Céleste
  (arrondie, focus ivoire) ; héros verrouillés interdits au joueur seulement ; `design/ux/style-interface.md` et le GDD
  ne décrivent pas encore ces écrans ; pas de graine saisissable au salon.
  **Passe 2 (même jour, juge extérieur 5,5/10 : `/mnt/project-files/audits/pvp-final-2026-12-16/juge-lot6-menus.md`)**,
  `main` (lot 9) fusionné dans la branche, data_version 262. P0 : `MatchSettings.pvp_choices` garde les choix bruts du
  salon (« Changer d'équipes » le rouvre tel quel, bots « aléatoires » et héros du joueur compris) ; graine de partie
  à 0 (celle du salon ne tire que les héros) ; « Rejouer » passe par `hud.gd > _replay_pvp` et l'écran de chargement
  du mode avec ses quatre joueurs (`PvpLobbyModel.loading_info`). P1 : bilan par joueur étendu
  (`pvp_match_stats.gd` : héros mis à terre, K.O. subis, dégâts à la Foreuse, dégâts aux héros bornés à la vie
  retirée ; boss communs par équipe), meilleure valeur de chaque colonne en or clair, Foreuse en libellé 22 px et
  jauge de 8 px, son de victoire, titre qui monte, panneaux décalés, `delay_s` 2,0, pastilles de touches, voile 0,9,
  noms et barres de vie 3D masqués ; salon : carte de héros « fer forgé » (`hero_card.gd > forged`), carte
  « Aléatoire » en vignettes, gauche / droite = héros précédent / suivant, focus d'ouverture sur « Lancer », Start
  lance, un seul lancement, voile 0,86 et plus d'illustration derrière ; Foreuses : une décimale si les entiers sont
  égaux, jamais « 0 % » tant qu'il reste des PV ; difficulté « normal » forcée dans l'arène puis rendue ; abandon du
  menu pause → `debordement_director.gd > abandon_local` → écran de fin « Partie abandonnée » sans « Rejouer »,
  `pvp_roster` vidé. P2 : vocabulaire (« Vous / Allié (bot) / Adversaire (bot) », « Changer d'équipes », « Retour à
  l'accueil », « Victorieuse »), règle du mode en sous-titre du salon et sous l'entrée de l'accueil, règle d'équipe
  unique (`PvpHeroCombat.team_for_slot`), liste oubliée à la fermeture du salon. Tests : « Rejouer » charge vraiment
  une deuxième arène (scène courante, sans remplaçant), vrais coups par `Combat.hit`, vrai envoi, abandon.
  Captures `production/qa/evidence/pvp-menus/` (accueil, salon, victoire, défaite, égalité, abandon), une vue par
  processus : sous rendu logiciel une arène prend environ 3 min 30, la suite de trois arènes du premier script
  dépassait le temps imparti ; sans écran, trois arènes de suite se chargent sans erreur. Non fait : caméra tenue sur
  la Foreuse qui tombe, son de défaite et d'égalité (aucun son dédié dans `audio.json`), GDD et
  `design/ux/style-interface.md`, essai manette en main.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 5, branche locale `lot5-work`, commits NON
  poussés) : **HUD PvP du Débordement au style v3 fer forgé** (Story PVP-LOT5), deux passes (la 2e après un juge
  extérieur : `/mnt/project-files/audits/pvp-final-2026-12-16/juge-lot5-hud.md`). `src/ui/debordement_hud.gd` assemble
  trois vues dessinées en vecteurs (`src/ui/pvp/pvp_top_bar.gd`, `pvp_overlay.gd`, `pvp_sends_menu.gd`, trousse
  `pvp_forge_draw.gd`, modèles purs `pvp_hud_model.gd` et `pvp_message_feed.gd`). Horloge petite, temps des Brèches
  grand quand elles sont ouvertes ; Foreuses en deux lectures (PV + crémaillère de pression, rouge dès 75 % du seuil
  en vigueur) ; bandeau compact pendant le boss commun (≤ 200 px) ; files de messages par zone ; Rancune sur plaque ;
  équipes par la forme (écusson froid `#BCD0E6` / losange cuivre `#E8A25A`, plus de rose) ; menu d'envois en arcade
  d'ogives avec affixe du Champion. **Règle codée : confirmation d'un allié au-delà de 30 Rancune** (CA-P17, 8 s,
  `pvp.json > confirm`, GDD D5 à jour). Réglages `hud.json > pvp_hud`, data_version 257. Tests
  `tests/unit/pvp/debordement_lot5_rules_test.gd`, `tests/unit/ui/pvp_hud_model_test.gd`,
  `tests/integration/pvp/debordement_lot5_test.gd`. Captures `tools/qa/capture_pvp_hud.gd` →
  `production/qa/evidence/pvp-hud/`. En PvP, le HUD de combat masque vague, chrono de vague, panneau des touches et
  fiches coop ; `hud_danger.gd` gagne `pvp_arrow_color`. Prochaine étape : icônes peintes des envois, sons
  d'interface, essai manette à deux humains (la confirmation n'a été jouée qu'avec un bot), teinte du cuivre adverse à
  trancher côté art (proche de l'or des récompenses).
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 9, branche locale `lot9-work`, commits NON poussés) :
  **règles de combat entre héros manquantes** (Story PVP-LOT9 ; GDD `multijoueur-pvp.md` D3, F-P4 à F-P8 ; audit
  d'équilibrage du 2026-12-13 §5 ; juge : « règles D3 codées à ~20 % »). Héros contre héros adverse seulement, PvE inchangé.
  Règles pures dans `pvp_combat_rules.gd` (`tenacity_*`, `interrupts`, `knockback`, `dash_invulnerable`,
  `ult_invuln_ticks`), état par victime dans `pvp_hero_combat.gd` (`hit_control`, `take_control`, méta `pvp_controls`).
  Ténacité : étourdissement 15, 8 puis 0 tick dans 3 s, coup < 4 % des PV max sans annulation d'attaque ; un nouvel
  épisode de ralentissement d'objet et la poussée de Garde brisée comptent (`pvp_item_behaviors.gd`). Recul des coups
  ×0,6 plafonné à 17. Invulnérabilité face aux héros séparée de celle des monstres (`player.gd` :
  `_duel_invuln_ticks`, `is_invulnerable_to_heroes`, lue par `Combat.apply` via `invulnerable_duel`) : dash 6 ticks,
  attaque en dash vulnérable, ultime 0,3 s de préparation et 0,4 s au total, Second souffle 0,75 s, réapparition 2 s
  rompue dès que le héros attaque (`break_spawn_guard` ; le clignotement existant s'arrête, aucun effet ajouté). Plus
  d'invulnérabilité de coup entre héros (`i_frames_global` 0) ; celle d'un monstre ne protège plus d'un héros.
  Tests : `tests/unit/pvp/pvp_control_rules_test.gd` (12), `tests/integration/pvp/pvp_hero_control_test.gd` (10).
  **Passe v2 (juge du lot 9, 6/10 → points P1 à P10, commits NON poussés)** : un coup sous 4 % des PV max (cumul de
  l'action, flottant) ne fait que des dégâts, sans cran de Ténacité ; « étourdi » = « interrompu » (l'invité suit) ; recul
  plafonné toujours appliqué ; un contrôle par salve ; ralentissements d'objets jamais refusés (durée ×0,5 au pire) ;
  réapparition rompue seulement par combo, compétence qui part, départ d'ultime, attaque en dash ; ultime d'un seul
  tenant ; clignotement et drapeaux réseau lus sur `is_invulnerable_to_heroes` en PvP ; étincelles grises quand le
  plafond avale un coup (`combat.capped_feedback`, hôte seulement) ; horloge = `MatchServer.tick`
  (`PvpHeroCombat.match_tick`) ; `is_duel` seulement entre héros (la Foreuse reçoit les coups sans échelle ×0,17).
  Clés branchées : Puissance PvP (`duel_damage_stat`, `DamagePacket.cadenced`), `crit_chance_max`, jauge d'ultime par
  part de PV et `ult_monster_gain_mult`, `ult_keep_on_death`, `heal_wound_*` (`player.pvp_heal_mult`, 7 soins),
  Second souffle par vie (`last_breath_per_life` / `_recharge_s`), `fractional_health`
  (`CombatMath.resolve_damage_exact`), `guard_damage_mult` PvP, `guard_stock_uses_unscaled`, `dash_cooldown_floor_mult`.
  Clés retirées : `i_frames_per_attacker`, `dash_cooldown_floor_after_dash_s`, `dash_cooldown_floor_min_s`,
  `read_dodge_refill_respects_floor`. data_version 260. Tests : `tests/unit/pvp/pvp_control_rules_test.gd`,
  `pvp_power_rules_test.gd`, `pvp_hero_combat_test.gd` (Foreuse), `tests/integration/pvp/pvp_hero_control_test.gd`,
  `pvp_rules_stay_out_of_coop_test.gd` (vraie partie coop). Aucune capture.
  **Reste** : clés prévues non lues (`ult_telegraph_min_s`, `armor_nonphysical_ratio`, `item_health_soft_cap_k`,
  `rust_mark_duration_on_hero_s` ; armure PvP `armor_k` / `armor_cap` appelée avec 0) ; Puissance PvP sans
  `skill_damage_mult` ni hâte des compétences ; retour de plafond non répliqué chez les invités ; GDD
  `multijoueur-pvp.md` (Tuning Knobs) à aligner sur les clés retirées ; essai en jeu du rythme des duels par Juan David.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 7, branche locale `lot7-work`, commits NON poussés) :
  **vrais bots du Débordement** (Story PVP-LOT7 ; juge : « tournent en rond ; ne visent, n'envahissent, ne défendent
  pas »). Cerveau pur `src/gameplay/pvp/pvp_bot_brain.gd` (utilités défendre / envahir / boss / repli, cible de monstre,
  envois raisonnés, points de passage par les Brèches et la fosse, contournement d'obstacles ronds) ; pilote
  `src/gameplay/pvp/pvp_bot_pilot.gd` (relève la partie, fabrique les trames : orientation, marche, attaque,
  compétence, ultime, dash ; aucun dégât direct). `bot_driver.gd` l'utilise dès qu'il y a un directeur de Débordement
  (coop et harnais réseau : motif scripté inchangé). `debordement_director.gd > _auto_send` passe par
  `PvpBotBrain.plan_send` (pression adverse haute → monstres, duel en Brèche → Chair lourde, réserve, cadence) ;
  nouveau `heroes_dueling()`. Sentinelle = bot du plus petit emplacement d'une équipe de deux bots ; un bot allié d'un
  humain ne sort que si l'humain tient la maison. Aucun hasard (décisions = fonctions de l'état). Réglages
  `pvp.json > modes.debordement > bots`, data_version 256. Tests `tests/unit/pvp/pvp_bot_brain_test.gd`,
  `tests/integration/pvp/debordement_bots_test.gd`. Non fait : essai en jeu à l'œil (aucune capture, VM chargée),
  paragraphe « Bots » du GDD, esquive des Pétards et des télégraphes du boss, bot allié d'un humain qui dépense la
  Rancune commune (volontairement non : anti-sabotage), choix des cartes d'offre (toujours la première).
  Attention : le `.godot` d'un worktree copié de `main` n'a pas l'import de la Foreuse → `BS_FORCE_IMPORT=1` une fois.
  **Passe 2 (même jour, juge extérieur 6/10 : `/mnt/project-files/audits/pvp-final-2026-12-16/juge-lot7-bots.md`)** :
  portée comptée jusqu'au bord de la cible (`PvpBotPilot.body_radius`, Contremaître 2,55 m) et bot au contact jamais
  « bloqué » ; mort → but remis à « défendre » ; repli plus tôt quand on est loin (`retreat.hp_per_m`, `hp_max`),
  invasion abandonnée si le rapport de PV s'inverse (`invade.abort_hp_ratio`), `min_time_left_s` 20 ; envois en suite
  tournante pondérée (`send.rotation`, `Brain.rotation_sequence`), dépense régulière au-dessus de la réserve, une Chair
  lourde par Brèche ; cible la plus proche du bot, prime au poids de débordement, partage avec l'allié ; le bot allié
  d'un humain le suit au boss si la moitié est presque vide (`boss.escort_*`), `ally_home` temporisé 1,5 s ; ultime
  réservé (boss, héros, ≥ 3 monstres), riposte de 4 s puis 8 s de repos au héros qui le frappe au boss ; réflexion à
  sa cadence sans cible, `steer` corrigé, arrêt en fin de partie, `boss.leave_pressure` 0,85. data_version 257.
  Tests : `pvp_bot_brain_test.gd` 44 cas (marches simulées dans l'arène), `debordement_bots_test.gd` 9 cas (traversée
  de Brèche + dégât + retour, repli, mort → réapparition, boss en mêlée, fin de partie, cadence). Constaté en essai :
  un héros traverse le Contremaître (aucune collision héros ↔ boss), le bot frappait donc depuis l'intérieur du modèle,
  pas « jamais » comme le disait le juge. Non fait : l'envahisseur ignore toujours les monstres adverses, pas d'esquive
  ni de ligne de vue, pas d'envois groupés avant une Brèche, mini-boss hors menu, essai en jeu à l'œil.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 3 v2, branche locale `lot3b-work`, commits NON poussés) :
  **Foreuse v2 après revue de direction artistique** (Story PVP-LOT3). Carotte en roche cassée (contour irrégulier,
  tronçons désaxés, fissures en creux), lumière de Faille qui monte avec elle ; pylônes en jauge (cerclages de cuivre à
  25/50/75/100 % allumés en ambre, `gauge_at`) ; débordement distinct (pulsation, panache violet, éclats) ; PV sur la
  silhouette (`silhouette_at` : deux flèches brisées puis un pylône tordu, colonne de fumée noire) ; fissures ambre,
  braises rondes, gravats en amas sombres. GLB : `etrier_N`, `fleche_N`, `jauge_N_M` séparés. data_version 255.
  Captures refaites dans `production/qa/evidence/pvp-foreuse/`. Reste : essai en mouvement, sons, vraie texture de cuivre.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 3, branche `claude/project-thread-8rvoyg`) :
  **Foreuse refaite en carottier gothique « La Remontée »** (Story PVP-LOT3). Modèle Blender procédural
  `tools/blender/pvp/build_foreuse.py` → `assets/models/pvp/prp_foreuse_carottier.glb` (≈ 52 600 triangles, pièces
  séparées : couronne, 24 plaques de cuivre, étriers, dalles, 8 tronçons de carotte, faille). Présentation
  `src/gameplay/pvp/foreuse_look.gd` (shaders `assets/shaders/foreuse_*.gdshader`) : la carotte monte par crans de 1 m
  (pression 0) à 6 m (débordement), la coque s'abîme avec les PV (plaques arrachées, fissures chaudes, fumée, braises),
  effondrement à 0. `foreuse.gd` : règles et signaux inchangés, `set_pressure` poussé par le directeur
  (`Rules.pressure`, 5 Hz, tous postes), plus d'anneau de couleur d'équipe ; collision = cylindre + 3 boîtes d'étrier
  (`arena_debordement.json > layout`). Réglages `pvp.json > modes.debordement.foreuse_look`, data_version 254.
  Tests `tests/unit/pvp/foreuse_look_test.gd`, `tests/integration/pvp/debordement_foreuse_pressure_test.gd` ; le test de
  Brèche de `debordement_arena_test.gd` attend la fin d'une esquive de bot. Captures `tools/qa/capture_foreuse.gd` →
  `production/qa/evidence/pvp-foreuse/`. Prochaine étape : distinction d'équipe (HUD), sons de la Foreuse, essai manette
  en main ; les dalles du puits et les étriers gagneraient à être sculptés plus finement.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 2 version 2 après relecture extérieure, branche
  locale `lot2b-work`, commits NON poussés) : **fin de partie du Débordement refaite**. Mort subite : seuil 22 qui
  baisse de 3 par minute jusqu'à un plancher de 12, ×2, perte plafonnée à 35 % par minute, et **usure commune de 25 %
  par minute (règle nouvelle `foreuse.sudden_drain_per_min`, à valider par le créateur)**. Nul seulement dans la
  fenêtre `end.draw_window_s` (1 s). `hero_hit_loss` revient à 1, `boss_hp_per_h` à 1750. File retenue bornée à une
  vague de retard (PV de la vague d'origine), cadeau ouvert dans une moitié pleine qui explose, menu d'envois qui
  affiche le refus « cap ». Simulateur aligné sur les pauses de vague du jeu, stratégies « ignorer le boss ».
  data_version 253. Essais du simulateur déplacés dans `tests/balance/pvp_debordement_sim_test.gd`. CI : erreur
  « Lambda capture was freed » corrigée dans `src/gameplay/camera/victory_stage.gd` (minuterie de la variante de
  victoire, présente depuis avant le lot 1). Réserves dans `tools/balance/pvp/RESULTATS.md` (fin en horloge vers
  18:30, peu de retournement en mort subite, équipes faibles hors cible).
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 2, branche locale `lot2-work`, commits NON poussés) :
  **équilibrage du Débordement par simulation**. Simulateur de règles `tools/balance/pvp/debordement_sim.gd` +
  `lancer_sim.gd` + `modele_equipes.json`, rapport `tools/balance/pvp/RESULTATS.md` (modèle, pas mesure en jeu).
  `pvp.json` : mort subite 15:00, fin 20:00, seuil 22 qui baisse en mort subite (règle nouvelle
  `sudden_threshold_drop_per_min`), coup de héros 2 PV, boss commun 2500 × H, envois 8 par minute / 20 vivants ;
  règles nouvelles : réapparition ×0,5 en Brèche, Rancune partielle du boss retiré, deux Foreuses à 0 = nul, envoi
  refusé si la moitié adverse est pleine (CA-P17, motif « full »), file retenue gardée d'une vague à l'autre, vague
  propre malgré un Pétard qui explose seul. data_version 252. Tests `tests/unit/pvp/debordement_sim_test.gd`,
  `debordement_lot2_rules_test.gd`, `tests/integration/pvp/debordement_lot2_test.gd`. Prochaine étape : mesurer en jeu
  le nettoyage d'une vague à 2 (CA-P19) pour recaler `clear_eff`, puis relancer le simulateur.
- 2026-12-16 (Claude, fil « Finir le mode PvP en qualité AAA », lot 1, branche `claude/project-thread-8rvoyg`) : **règles
  fiables du Débordement** d'après un audit extérieur (`/mnt/project-files/audits/pvp-final-2026-12-16/`). Envoyés vivants
  rendus à toute sortie d'arbre (fuite après ~12 Pétards auto-explosés) ; Pétards envoyés/du cadeau qui épargnent
  l'équipe qui envoie (`enemy_base.gd > blast`) ; plafond de 30 vivants PAR MOITIÉ (`wave_manager.gd > versus_room`,
  boss du centre exclu) ; XP ÷ M(taille d'équipe) ; fin par `MatchServer.end_pvp(gagnant)` + `pvp_decided`, résultat et
  Brouillard lus pour le joueur local du poste (plus de `win()`) ; Foreuse intouchable hors Brèche ; statiques PvP remis
  à zéro ; clés mortes de `pvp.json` retirées, data_version 251. Tests `tests/integration/pvp/debordement_lot1_test.gd`
  + unitaires pvp. Reste : bonus de vague propre (même fuite pour les Pétards de vague), refus d'envoi si moitié à 30
  (CA-P17), réplication du résultat et des malédictions chez l'invité. Plan des 10 lots :
  https://claude.ai/artifact/E8WxZ7qt9p3Mfz5UuseAQg
- 2026-12-15 (Claude, fil « Refaire le HUD et les menus ») : **icônes peintes des mutations** (Tranchant, Résonance :
  `assets/ui/v3/forge_mut_*.png`, branchées dans `_apply_row_art`) et **des monnaies** (cendre, sève, poussière :
  `assets/ui/astral/res_*.png`, `currencies.json`), data_version 250.
- 2026-12-15 (Claude, fil « Refaire le HUD et les menus ») : **onglet Objets de la forge refait dans le style de la fiche v3**
  (`forge_sheet.gd` : emblème de la famille, flèches ◀ ▶ entre les objets, lignes d'enchantement, détail + coût en sève ;
  l'ancienne plaque n'est plus jamais affichée quand la fiche existe) et **« vieux rond » du menu pause supprimé** (la
  plaque du centre, vide depuis que le menu vit dans la fiche, restait visible : `_centre_plate` cachée sur l'écran
  principal). Tests : `forge_enchant_test` réécrit sur la fiche, `pause_sheet_click_test` (vu échouer sans le correctif).
  Captures : `production/qa/evidence/forge-ecran-v3-objets-*.png`, `pause-v3-1600x900-2026-12-15.png`.
- 2026-12-15 (Claude, fil « Corriger les boutons du menu pause ») : **les entrées du menu pause v3 ne répondaient plus
  au clic**. Cause : le CenterContainer plein écran des sous-écrans (options, combos, confirmation) est dessiné
  au-dessus de la fiche (`pause_sheet.gd`) et, en MOUSE_FILTER_PASS (défaut des Container), gardait la souris. Il passe
  en IGNORE avec sa plaque (`pause_menu.gd > _build_sheet`). Test `pause_sheet_click_test.gd` (recherche du contrôle
  sous la souris comme Godot ; la souris simulée ne bouge pas en --headless). Vérif en jeu sous xvfb :
  `tools/qa/verif_clics_pause.gd` (9 / 9 clics reçus, 0 / 9 sans le correctif). Captures `pause-clics-*`.
- 2026-12-15 (Claude, fil « HUD et menus », Juan David : icônes peintes via Gemini) : icônes de compétence/ultime des 4 héros (`hud.json > forged_hud > icons`), icônes des voies de forge (`assets/ui/v3/forge_<héros>_<voie>.png`, chargées par `ForgeSheet._apply_row_art`), 6 emblèmes de familles d'augments (`assets/ui/cards/emblem_*.png`), image d'arme Demain-9 (`weapon_demain_9.png`). Reste : mutations et monnaies. data_version 249.
- 2026-12-15 (Claude, fil « Refaire le HUD et les menus ») : la vitrine de la forge lit `assets/ui/v3/weapon_<héros>.png`
  quand le héros n'a pas de pièce d'arme 3D (Demain-9 : talons). Prompts Gemini des 84 icônes à peindre (HUD, forge,
  monnaies, cartes) : page `/mnt/project-files/gemini/prompts-icones.html` (générée depuis un script de scratchpad, non gardé).
  Juan David les génère dans le chat Gemini et renvoie les images avec leur nom de fichier ; à intégrer ensuite.
- 2026-12-14 (Claude, fil « graphismes », Juan David : « pousse vraiment à fond comme un vrai jeu AAA ») : lots 5-6,
  **atmosphère**. Fumée éclairée autour des feux (`arena_look.gd > _set_haze`, FogVolume par brasero, qualité haute,
  `lighting_peint > haze`), particules d'ambiance (`src/levels/arena/arena_atmosphere.gd`, `fx_mote.gdshader` :
  cendres, escarbilles des braseros, poussière dorée au Radôme ; `lighting_peint > atmosphere`, `look_dusk >
  atmosphere`). Fonderie : fentes de ciel aux bouts des alcôves bouchées, néons verticaux retirés, fer noirci sans
  liseré (rugosité 0,74). Test `arena_atmosphere_test.gd`. Preuve `production/qa/evidence/graphismes-aaa-2026-12-14/`.
- 2026-12-14 (Claude, fil « Refaire le HUD et les menus », 3e lot) : **forge refaite d'après une critique extérieure**
  (4/10 → visée 7,5) : jeu flouté et désaturé derrière (`assets/shaders/canvas_ui_menu_backdrop.gdshader`), viseur
  masqué sous tout menu `ui_modal`, fiche sur plaque de fer à équerres, lignes en plaques avec encoches de rang,
  arme du héros en 3D qui tourne au centre (`forge_sheet.gd > WeaponShowcase` ; Demain-9 sans pièce reconnue),
  écart « +0,28 m » (`forge_shop_model.delta_text`), coût « 56 / 400 ». Level-up : nom sur une ligne, carte Unique
  sans doublon ; noms d'Uniques sobres (`loot_items.json > unique_generator`). Captures `forge-ecran-v3-*`.
- 2026-12-14 (Claude, fil « Refaire le HUD et les menus », 2e lot) : **pause, level-up, forge (onglet Arme) et F1 en
  v3**. Pause : fiche du héros (`pause_sheet.gd`, logique `pause_sheet_model.gd` ; portrait `hud.json > pause_sheet`),
  le menu de pause est déplacé dans sa colonne de gauche ; `MatchServer.player_stats` compte aussi les dégâts subis
  (`taken`). Level-up : cadres fer / argent / or (`assets/ui/v3/card_*_1x.png`) et texte centré. Forge : onglet Arme
  refait (`forge_sheet.gd`, liste des voies + fiche, sans schéma ni image de fond, coût « Tu as N », bouton FORGER), l'onglet
  Enchanter garde l'ancienne plaque. F1 : panneau sombre à droite, compteur DPS sur 5 s, Ctrl+1 à 4 invoquent les
  boss. Tout suit `hud.json > forged_hud > enabled`. Captures `pause-v3-*`, `levelup-rarities-2026-12-14`,
  `forge-ecran-hud3-v3-*`, `practice-v3-v3`.
- 2026-12-14 (Claude, fil « Refaire le HUD et les menus ») : **HUD de combat v3 « fer forgé »** d'après la maquette
  validée par Juan David (`hud_forge_skin.gd`, réglages `hud.json > forged_hud`, `enabled: false` = ancien HUD) : vie
  et XP en bas à gauche dans un cadre de fer, série « ×N · +N % dégâts » avec jauge en haut à gauche
  (`hud_streak.gd`, remplace le compteur d'éliminations à l'écran), vague sans plaque, capacités en biseaux de fer
  (`hud_ability_icon.gd`, mode `forged`, glyphes provisoires `assets/ui/v3/`, à remplacer par des icônes peintes).
  Polices Cormorant + Source Sans 3 reprises de la PR 403 (non fusionnée). Captures `aaa-hud-*-v3.png`. Reste :
  pause, level-up, forge (onglet Arme), F1 ; onglet Enchanter attend la refonte de l'enchantement.
- 2026-12-14 (Claude, fil « Revoir le système d'enchantement des objets ») : **enchantement → « Renforcer un pouvoir »**
  (option A choisie par Juan David). Chaque pouvoir propose les 3 bonus de sa famille (`forge.json > enchant >
  families` ; kit et sans famille : tirage dans `fallback`), même force à toute rareté (`rarity_power` retiré), 1 Sève
  sans or, libellés = effet en clair (traduits en/fr). `enchantments.gd > draw(rng, cfg, family)`,
  `run_forge.enchant_choices(..., family)`. GDD `artisanat-d-objets.md` § Révision du 2026-12-14. Tests
  `enchantments_test.gd`, `forge_enchant_test.gd`. Reste : écran (fil HUD et menus, maquette
  `/mnt/project-files/enchantement/maquette-renforcer-pouvoir-v2.png`), relance non branchée, équilibrage en jeu.
- 2026-12-14 (Claude, fil DA) : **lot boss** de la DA globale — matière commune des machines sur les 4 boss
  (`bosses.json > <boss> > model` : saturation 0,45 à 0,65, teinte quasi neutre ; doré et orange vif des corps retirés,
  lueurs gardées). Test `tests/unit/bosses/boss_look_test.gd` ; capture `tools/qa/capture_da_boss.gd`, planche
  `production/qa/evidence/da-globale-2026-12-14/planche-boss-matiere.jpg`. Reste : lot interface (filets).
- 2026-12-14 (Claude, fil « graphismes ») : lot 4, **lumière de La Fonderie selon la DA validée** (§ 3 et § 6) et
  **ombres réalistes**. Barres blanches retirées : lampes et lumières des alcôves cuivre ambré (`alcoves > neon_color,
  light_color` #E8A25A), lune blanc lunaire #D8E4F0 (clé froide). Ombre de la lune (Juan David : « comme dans la vraie
  vie », « par ciel nuageux légèrement diffuse ») : `arena_look.gd > moon_shadow_for_cover` règle pénombre PCSS, flou
  et opacité selon la couverture du ciel (Fonderie `sky.cover`, Cour de jour `sky.coverage`), portée des cascades
  `moon_shadow_distance`. Tests `arena_shadow_cover_test.gd`, `fonderie_sun_shadow_test.gd`, `fonderie_look_test.gd`.
  Preuve `production/qa/evidence/graphismes-2026-12-14/lumiere/`.
- 2026-12-14 (Claude, fil « graphismes ») : lot 3, **Radôme au crépuscule doré** (choix de Juan David sur carte :
  ni nuit, ni plein jour). `arena_radome.json > time_of_day` (day, dusk, night) : hors jour, `look_<heure>` recouvre
  `look_aaa` et l'étalonnage vient de `grade_profile_<heure>` (`radome_crepuscule`) ; ciel peint réglable
  (`radome_sky.gdshader` : light_tint, halo, disque, étoiles). Étiquette « crépuscule » (`map.time.dusk`,
  `MapCatalog.time_of_day` accepte « dusk »). Tests `radome_dusk_test.gd`, `radome_islands_test.gd`,
  `map_catalog_test.gd`. Preuve `production/qa/evidence/graphismes-2026-12-14/radome/`.
- 2026-12-14 (Claude, même fil « graphismes ») : lot 2, **dalles du sol plus variées** (Cour et hub ; audit du
  2026-12-12 : « grand damier vide ») : `tools/textures/gen_arena_textures.py > gen_dalles` ajoute un grain propre à
  chaque pierre, des piqûres, une crasse le long des joints et des tons plus francs d'une pierre à l'autre (tirages
  après les anciens : disposition inchangée ; luminance moyenne gardée, centre toujours sombre). Néons de La Fonderie
  en vrais luminaires (`fonderie_decor.gd > _neon_tube` : tube rond, culots, réflecteur ; `alcoves > neon_radius`).
  Essai écarté : plaques de mousse hors du centre dans `arena_floor.gdshader` (invisibles sous la lune). Preuves
  `production/qa/evidence/graphismes-2026-12-14/{cour,hub,neons}/`.
- 2026-12-14 (Claude, fil « Améliorer les graphismes de tout le jeu », Juan David : « améliorer les graphismes du jeu
  dans son entièreté ») : lot 1, **haut-fourneau de La Fonderie en métal en fusion** (audit du 2026-12-12 : « la forge
  est un rectangle émissif plat »). Gueule et coulée habillées par `assets/shaders/fonderie_molten.gdshader` (bain
  blanc-jaune au fond, langues de chaleur qui montent, fissures ; coulée à croûte sombre qui se fend), lueur
  « LueurFocale » qui respire avec le four. Hors de « Generated » (la fusion par matériau cassait les coordonnées
  locales). Réglages : `arena_fonderie.json > forges > furnace > molten_*, breathe, crust`. Test
  `tests/unit/levels/fonderie_molten_test.gd`. Preuve `production/qa/evidence/graphismes-2026-12-14/fourneau/`
  (`capture_fonderie_decor.gd -- <suffixe> vues=8`).
- 2026-12-14 (Claude, fil « Améliorer la direction artistique du jeu ») : **DA globale VALIDÉE** par Juan David (4
  recommandations A-D) ; art bible réécrite (§ 0, 1, 2, 6, 9). Ombres au sol : une tache de contact (Decal) a été
  essayée puis REFUSÉE par Juan David (« pas digne d'un jeu AAA ») ; les vraies ombres portées passent par la lumière
  principale des arènes (fil « graphismes »). Variantes d'aspect des ennemis moins dorées (`crowd_variety > looks`, l'or est réservé aux récompenses). data_version 237. 
  Lot lumière (paire chaude/froide, barres
  blanches) : fil « graphismes ». Reste : boss (matière commune), interface (filets à la couleur de l'arène).
- 2026-12-14 (Claude, fil « Améliorer la direction artistique du jeu », Juan David : « améliorer la DA globale ») :
  **proposition de DA globale** `design/art/direction-artistique.md` (3 couches monde / lueurs / jeu, paire de lumière
  chaude-froide par arène, matières, formes, ennemis « machines de la Fonderie », règles de lisibilité chiffrées,
  choix A-D à trancher). Essai sur les ennemis : `enemies.json > look` (saturation, teinte fer froid, liseré neutre ;
  `enemy_shapes.gd > look_options`, test `tests/unit/enemies/enemy_look_test.gd`), data_version 236. Planche
  `production/qa/evidence/da-globale-2026-12-14/planche-da-globale.jpg` (`tools/qa/capture_da_horde.gd`,
  `tools/art/planche_da_globale.py`). PR brouillon : en attente de validation de Juan David, ne pas fusionner avant.
  Partage avec le fil « graphismes » : lui tient éclairage, post-traitement, shaders ; ce fil tient design/art/ et la
  matière des ennemis.
- 2026-12-13 nuit (Claude, fil « Finir le mode PvP à fond », Juan David : « continue et améliore », « j'attends un rendu
  de jeu AAA ») : **boss commun du centre** (`src/gameplay/pvp/centre_boss.gd`, audit pvp-equilibrage §3.6) : le
  Contremaître sort dans la fosse aux Brèches de 11:30 et 17:30 (PV = 1 750 × H(w)), ne vise que les héros dans la
  fosse et n'en sort pas (couche 32, y compris pendant sa charge) ; l'équipe qui lui fait le plus de dégâts gagne
  35 × s(w) Rancune (rattrapage), une offre de boss par héros et +6 % de Foreuse ; il se retire à la fermeture.
  HUD : part des dégâts « nous / eux », annonces, « Brèches + BOSS dans … ». **Rendu** : Foreuse refaite (vis sans fin
  qui fore, cœur et voyants de PV à la couleur relative de l'équipe, pistons, poussière, lumière), herses de fer des
  Brèches qui s'enfoncent dans le sol à l'ouverture (montants, linteau, lumière), parapet de la fosse, 4 braseros,
  douche de lumière sur le boss. Fosse r 11 m. Réglages `pvp.json > modes.debordement > centre_boss`. data_version 235.
  Tests : `debordement_rules_test.gd` (+4), `debordement_arena_test.gd` (+2 : boss battu et récompensé, boss retiré).
- 2026-12-13 soir (Claude, fil « Finir le mode PvP à fond », Juan David : « on focalise le PvP ») : **Débordement
  jouable en 2v2 contre des robots** (étape 1 : arène, Foreuses, Brèches, envois). Scène
  `src/levels/pvp/debordement_arena.tscn` (F6 ; hérite de La Fonderie, `arena_debordement.json` : moitiés de 30 m,
  mur bas central, fosse r 8, Foreuses à x = ±24). Vagues tirées une fois et posées en miroir dans les deux moitiés,
  à l'horloge, sans Faille ni Autel. Foreuses (`src/gameplay/pvp/foreuse.gd`) : F-P9 débordement au-delà de 18
  monstres, F-P10 1 PV par coup ennemi (½ si défendue, 3 coups/s max). Brèches (`debordement_rules.gd`) : 2:30 puis
  toutes les 3 min, 45 s, seule fenêtre de duel (`PvpHeroCombat.duels_open`) ; mort subite 20:00, fin 25:00.
  Envois de Rancune (menu B / R3, 1-5, flèches, Entrée/A) : Meute, Barrage, Pétards, Mur, Champion, arrivée au bord
  adverse ; l'équipe sans humain envoie seule (`auto_send_teams`). Directeur `debordement_director.gd`, HUD
  `src/ui/debordement_hud.gd` (tr(), fr/en). Valeurs : `pvp.json > modes > debordement > foreuse|breaches|end|sends`.
  Tests `tests/unit/pvp/debordement_rules_test.gd`, `tests/integration/pvp/debordement_arena_test.gd`. Captures
  `tools/qa/capture_debordement.gd` → `production/qa/evidence/pvp-debordement/`. data_version 234.
  Reste : boss commun au centre, malédictions/cadeau/mini-boss, effets des 19 objets PvP, entrée par le menu, réseau.
- 2026-12-13 (Claude, fil « Refaire la mort des boss avec une vraie physique », Juan David : « toujours buggé, les
  doigts du crapaud buggent, la mort n'est toujours pas naturelle ») : **pantin physique en jeu pour le Crapaud et le
  Grand Recycleur** (même système que le Contremaître, `boss_ragdoll.gd`) : `bosses.json > mere_crachat|grand_recycleur
  > model > ragdoll` (corps, tête, pattes et pieds en capsules articulées). Le corps s'affaisse sur le vrai sol de
  l'arène, pieds (doigts) couchés. Test `tests/integration/bosses/boss_pantin_mort_test.gd` (bassin du Crapaud à
  0,90 m, Recycleur 1,18 m, pieds à moins de 5 cm du sol, immobiles). Preuves `production/qa/evidence/mort-pantin-2026-12-13/`.
- 2026-12-13 nuit (Claude, suite du fil « ondes de choc des boss », Juan David : « continue ») : décisions de nuit P1-20
  (zone du Pilon inchangée, coup de talon visible au pied du boss qui lance l'onde) et P2-24 (disques d'alerte gardés),
  notées dans `production/audits/2026-12-13-ondes-boss.md`. Fait aussi : fin des zones d'alerte en grain fin (plus de
  « taches de léopard »), chute du Contremaître (sommet tenu, chute qui accélère, sifflement ; même instant d'impact),
  boss translucide quand la caméra entre dans son volume (`hero_occlusion.gd`), Mortier (éclaboussure au rayon exact,
  sons égrenés, bulles en relief sans contour), cratères sombres 8 s après les gros impacts. data_version 231.
- 2026-12-13 (Claude, fil « Revoir les ondes de choc des boss, niveau AAA », Juan David : agent extérieur expert en
  boss AAA, « trouver les failles, les corriger ») : audit extérieur `production/audits/2026-12-13-ondes-boss.md`
  (4/10, 28 constats). Corrigé : **impacts à la taille exacte de leur zone** (`src/vfx/boss_impact_fx.gd` : disque,
  secteur, rectangle, mur ; plus de flaque `Fx.ring` 2,5 × trop large sur les attaques), **Cadran** par secteur actif
  seulement, **Presse** avec un vrai impact, **onde à sauter** (`shockwave_fx.gd`) collée à la bande qui frappe,
  pleine tant qu'elle frappe puis retombée (`retire`), ruban ≈ 3 k triangles, fissures cellulaires, émetteurs du front
  par vague, **signature de matière par boss** (forge, ferraille, fonte, astral, bile ; `feedback.json >
  boss_impacts`), **son d'impact propre à chaque boss** (3 couches, 3 variantes, `tools/audio/build_boss_impact_sfx.py`),
  **secousse atténuée par la distance et sans cumul** (`HeroCamera.raise_shake`), **coop** : impacts et ondes rejoués
  chez l'invité (`E_FX` à 3 éléments, méta `fx_event`), crash du Bélier contre le mur, vagues 2-3 de la Fonte,
  atterrissage du Crapaud, vague de mort sans crête. Dégâts, zones et autorité inchangés. data_version 224.
  Reste : chute du Contremaître (élan, sifflement), caméra dans le décor (Recycleur), Mortier, décalques de cratère.
- 2026-12-12 (Claude, fil « Refaire la mort des boss avec une vraie physique », Juan David : « il touche pas le sol,
  ses doigts sont buggés [...] une statue qui tombe ») : **mort physique des boss**. La fin du clip `death` est une
  simulation Bullet cuite dans Blender (`tools/blender/mort_physique.py`, réglages `PHYSICS` de
  `anime_boss_tripo.py`) : Crapaud, Grand Recycleur (le Contremaître a son pantin en jeu, `boss_ragdoll.gd`, PR 378). Cause des doigts et du ventre en l'air du Crapaud :
  142 sommets de doigts/orteils pondérés sur le buste et le bassin (Tripo) ; ils passaient sous le sol dès que le corps
  s'affaissait et `ground()` remontait toute la pose (`fix_leaked_weights`, `LEAK_FIX`). Crapaud : chute physique puis
  fondu vers la pose « torchon » (`settle`). Chocs `death_impacts` recalés (`bosses.json`). Test
  `tests/integration/bosses/boss_mort_physique_test.gd` (anciens GLB : 0,41/0,21 m, nouveaux 0,11/0,04 m).
  Preuves : `production/qa/evidence/mort-physique-2026-12-12/` (avant/après, caméra de jeu). 2026-12-13 (« carrément
  buggé ») : les morceaux arrachés de `boss_shatter.gd` (bras du Recycleur, Astrarique) sont de vrais RigidBody3D
  (Jolt, calque `DEBRIS_LAYER` seul, sol invisible) au lieu d'une chute simulée à la main qui les figeait sur une pointe ;
  test `boss_debris_rigides_test.gd`, mesure `tools/qa/mesure_debris_boss.gd -- <boss>`.
- 2026-12-12 (Claude, fil « Intégrer le Contremaître au décor », 2e retour de Juan David : « encore cette teinte
  blanchâtre », « il court comme un Golmon », « un vrai lancer », « il flotte, c'est une statue ») : **voile, course,
  lancer, mort physique du Contremaître**. Voile : la couche de lueur additive des boss Tripo (`boss_model.gd >
  _add_glow_overlay`) recevait le brouillard une 2e fois (lavande `#A3A3D6` dans la Cour) → `disable_fog` ; le
  brouillard léger du décor reste (choix de Juan David). Clips refaits dans le GLB (`anime_boss_tripo.py > robot`,
  `--recuire robot`) : `windup_ram`/`attack_ram` (course de sprinteur, plus de clip prêté), `windup_hook`/`attack_hook`
  (armé derrière l'épaule, lancer par-dessus). Mort : pantin Jolt (`src/gameplay/bosses/boss_ragdoll.gd`, données
  `bosses.json > contremaitre > model > ragdoll`) : bascule avant (`topple_mps`), affaissement s'il reste à genoux
  (`slump_*`), endormi une fois posé (une main coincée tremblait). data_version 224. Tests
  `tests/integration/bosses/contremaitre_physique_test.gd` (vus en échec sans le correctif). Captures
  `tools/qa/capture_contremaitre_gestes.gd -- <suffixe>`, `capture_mort_boss_jeu.gd -- contremaitre <dossier> <suffixe>`
  → `production/qa/evidence/contremaitre-2026-12-12/`. À juger sur PC : rythme de la course, lancer, chute (F1).
- 2026-12-12 (Claude, fil « Refaire l'assemblage du Grand Recycleur », 2e retour de Juan David : « qu'il se
  construise comme un Lego », scies en dernier, boss qui flotte) : **Recycleur construit pièce par pièce**. Nouveau
  shader `assets/shaders/boss_lego_build.gdshader` : chaque sommet est rattaché au segment d'os le plus proche, donc
  à une pièce (`bosses.json > grand_recycleur > arrival > lego > parts`, 16 pièces des pieds aux scies) ; une pièce
  absente est invisible, posée elle tombe en place (`drop_m`) et rougeoie (`hot_color`). GLB intact. Les scies
  (`RouagesVivants.power`) restent à l'arrêt jusqu'à la fin, puis gros plan caméra sur elles (`arrival > spin`),
  montée en vitesse + son `rec_scies_loop`, retour à la caméra de combat, cri, combat (`intro_time` 10,8 s).
  **Boss qui flotte** : les cubes de Compactage/aimant posés sur lui le soulevaient (Jolt) ; exception de collision
  boss/cube dans `grand_recycleur.gd > _drop_cube`, test `test_recycler_never_climbs_its_own_cubes`. data_version 222.
- 2026-12-12 (Claude, fil « Ajouter le son du laser de la Mère Crachat », v3, Juan David : « un truc ultra puissant,
  ultra impactant, où on sente que c'est un laser ») : charge et tir du laser du Crapaud refaits avec de VRAIS sons de
  laser, banques CC0 d'OpenGameArt (canon Doomsday, Laser Beam, électricité faxcorp, Kenney Sci-Fi Sounds, rubberduck
  60 Sci-Fi SFX), posés sur le grave de la v1 : `tools/audio/build_laser_crapaud_v3.py`. Charge = bourdonnement qui
  monte ×0,7 → ×2,2 + charge du canon calée sur le tir + aspiration inversée ; tir = double claquement Kenney + départ
  du canon + rayon continu vibrant 2 s qui descend d'une octave en s'éteignant. Mêmes durées, aucun code modifié.
  Banques complètes (31 Mo, licences) : /mnt/project-files/banques-sfx-cc0/opengameart/ (pistes pour d'autres boss).
- 2026-12-12 (Claude, fil « Refaire l'assemblage du Grand Recycleur », Juan David : « seuls 3-4 morceaux se
  rejoignent puis le boss apparaît d'un coup ») : **assemblage R1 refait**. Les morceaux partent un à un (tour de
  l'arène, `snap_every_s`, resserré pour finir avant `build_end_t`), chaque pose = choc + gerbe + secousse d'écran et
  vibration manette (`snap_shake`, `snap_shake_big`) ; le corps se forme des pieds à la tête (dissolution inversée
  d'`enemy_dissolve.gd`, bloc `arrival > build`), complet au dernier morceau (`src/vfx/boss_assemble_arrival.gd`).
  Morceaux partout (`recycler_scraps.gd`) : 3 épaves + débris au sol de l'aire (`scraps > floor`, visuels) + décor
  10-12, un par secteur angulaire (20-23 au total). `intro_time` 5 → 9 s. data_version 221. Captures
  `tools/qa/capture_assemblage.gd -- <carte> <suffixe>` → `production/qa/evidence/assemblage-recycleur-2026-12-12/`.
- 2026-12-12 (Claude, fil « Brancher la musique de combat, victoire et défaite », Juan David : « aucune musique pendant
  la game, ni victoire, ni défaite ») : **musique de fin de partie** + musique de combat plus audible. Sonde
  `tools/qa/probe_musique.gd` (menu → écran de chargement → arène → victoire, avec ou sans dossier local) : `arena.ogg`
  JOUE bien en partie (le `nordic_match.wav` du `match_theme` n'existe pas sur le PC, repli publié OK), mais trop bas :
  réglage musique du PC 0,45 + correction fixe −6 dB du bus Musique, couverte par le combat → +3 dB sur les musiques de combat, et l'accueil local (`home.wav`, « explose les
  oreilles » au lancement) −6 dB, par `audio.json > music > theme_gain_db` (le bus Musique garde −6 dB, le curseur
  Musique des Options reste la référence). Fin de partie : avant, silence ; maintenant `victory.ogg` / `defeat.ogg`
  (RandomMind, CC0, OpenGameArt), jouées une fois sans boucle (`audio.json > music > end_themes`,
  `MusicModel.end_theme_for`, `music_service.gd > _end_theme`). Tests `tests/integration/audio/match_end_music_test.gd`
  (vu échouer sans le correctif), `music_model_test.gd`. data_version 220. Reste : écoute par Juan David (volumes, choix
  des pistes ; style médiéval-orchestral, à remplacer si ça ne colle pas à la DA).
- 2026-12-12 (Claude, fil « Rouages du Grand Recycleur : vitesse et étincelles ») : **scies d'épaule** 720 tr/min
  (`bosses.json > grand_recycleur > model > rouages_vivants`), disques de flou de vitesse (`scie_flou.gdshader`, contre
  l'effet stroboscopique), jet d'étincelles permanent par scie + lumière qui vacille (`rouages_vivants.gd`).
  **Sons des 4 boss** : boucles de présence suivant la vitesse (`boss_soundscape.gd`, `audio.json > boss_soundscape`),
  pas lourds propres, préparation (`boss_telegraphs`, plus jamais le « telegraph » des monstres), voix, impacts reçus
  (`boss_impacts`). Montage `tools/audio/build_boss_sounds_sfx.py`. data_version 218. Captures
  `tools/qa/capture_rouages.gd`. Reste : écoute de Juan David ; l'Astrarique qui s'enfonce en chargeant (non traité).
- 2026-12-12 (Claude, fil « Intégrer le Contremaître au décor », Juan David : « quand le contremaître frappe la porte,
  ça passe à travers, on entend pas de bruits de coup de porte et il est un peu blanchâtre ») : **3 causes mesurées**
  (`tools/qa/diag_porte_boss.gd -- <carte>`). 1) Depuis le ×1,5, ses mains passaient 2 m (Fonderie) à 3,5 m (Cour,
  `inside_m` 1,5) devant la porte fermée : `arrival > inside_m` 6,5 m (override Cour retiré), sortie depuis
  `walk_from_m` 3 m (le dernier coup l'emporte vers la brèche, `BossDoorArrival.lunge_ease`), voûtes `vault_m` 10.
  2) Caméra à ~40 m de la porte : coups atténués à −18 dB (plancher P1) : `floor_db` −3 dans `audio.json` pour les
  sons `porte_*` (`AudioService.distance_floor_db`). 3) Carte de rugosité Tripo très lisse (0,3) + liseré blanc :
  `model > rim` 0,2, `rim_tint` 0,9, `specular` 0,3, `tint` #FFE9D4 (`BossModel.look_options`, `Toon` lit `specular`
  pour les cartes cuites). data_version 217. Captures `production/qa/evidence/contremaitre-teinte-2026-12-12/`
  (`tools/qa/capture_contremaitre_teinte.gd -- <carte> <suffixe>`, ≈ 5 min). Reste : bras plus larges que l'arche
  pendant la sortie (Cour), son et teinte à juger au PC.
- 2026-12-12 (Claude, fil « Éclairer héros, ennemis et boss comme l'arène ») : **physique de la lumière sur les
  personnages** (retour de Juan David : héros, ennemis, boss en aplats, sans ombre sur eux, pas en raccord avec
  l'ambiance ; « de la physique de lumière, pas une règle de code »). Mesuré : les matières n'émettent rien ; la cause
  est l'éclairage : feux et haut-fourneau sans ombre (leur lumière traversait les corps), lumières qui suivent la caméra
  ou le héros, ambiance d'une couleur uniforme, diffusion enveloppée. Fait : `arena_look.gd > _apply_physics`
  (`arena_fonderie.json > lighting_peint > physique` : ombres des lumières locales, SDFGI, ambiance du ciel, qualité
  haute), fill / rim / hero_light à 0, `hero_key_light` et `hero_accent` coupés, `Toon.diffuse_mode` Burley par défaut.
  Test `tests/unit/levels/lumiere_physique_test.gd` (vu échouer sur les anciennes données). Outils :
  `tools/qa/diag_eclat_ennemis.gd`, `tools/qa/diag_ambiance_persos.gd`. data_version 221. À juger au PC : coût de
  SDFGI et des ombres (34 lumières), autres arènes pas encore passées en `physique`.
- 2026-12-12 (Claude, fil « Corriger l'Astrarique qui s'enfonce au sol », Juan David : « quand il charge ses attaques,
  l'Astrarix s'enfonce dans le sol », puis « le Crapaud aussi ») : **cause commune aux 4 boss Tripo** dans
  `tools/blender/anime_boss_tripo.py` : pendant la cuisson d'un clip, les pistes NLA des clips déjà cuits restaient
  actives, et la première clé héritait de la pose du clip précédent (corps jusqu'à 3,3 m sous le sol au début des
  charges, qui remontait pendant la préparation). Corrigé : pistes coupées pendant la cuisson, et garde-fou qui relit
  chaque image et remonte l'os racine si le maillage passe sous le sol (`SINK_TOLERANCE`, `unsink`). Clips recuits
  depuis les GLB livrés (`--recuire`, maillage/os/lueur gardés, textures d'origine remises par
  `tools/blender/garder_textures_glb.py`) : Astrarique, Mère-Crachat, Grand Recycleur, Contremaître robot. Test
  `tests/integration/bosses/boss_clips_sol_test.gd` (rouge avant, vert après) ; mesure
  `tools/qa/mesure_sol_boss.gd -- <boss>` ; captures `tools/qa/capture_boss_charges.gd -- <boss> <suffixe>` →
  `production/qa/evidence/boss-sol-2026-12-12/`. Blender : `pip install bpy==5.3.1` (Python 3.13) suffit.
- 2026-12-12 (Claude, fil « Ajouter le son du laser de la Mère Crachat », Juan David : « il n'y a du son ni sur le
  chargement du laser ni sur le laser lui-même ») : le code lançait bien `bos_mere_crachat_windup_jet` (charge),
  `_lock` et `_attack_jet` (tir) — vérifié en jeu, Godot 4.7.2. Cause : les deux fichiers mettaient 90 % et 98 % de
  leur énergie sous 250 Hz (infra-grave inaudible sur PC portable ou casque, masqué par la musique). Remixés par
  `tools/audio/build_laser_crapaud_presence.py` avec la même banque (`laser_src` s1..s10) : grave d'origine gardé
  + saturation, riser, sifflement, claquement et grésillement du rayon. Charge −28 → −17 dB(A), tir −33 → −20 dB(A),
  mêmes durées (3,0 s / 2,7 s), aucun code ni donnée modifiés. Preuve `production/qa/evidence/laser-crapaud-son/`.
- 2026-12-11 (Claude, fil « Refaire le laser du Crapaud », v7, Juan David : « il y a pas de petites particules du
  laser ? comme sur les vidéos ArtStation ») : **poussières d'énergie** (`Poussieres`, points lumineux) et **étincelles**
  (`Etincelles`, traits alignés sur leur vitesse, qui retombent) émises sur toute la longueur du rayon, en coordonnées
  monde, filant vers le mur (`laser_beam_fx.gd`, `bosses.json > jet > beam > dust_*, shed_*`). Aucun cercle au sol.
  data_version 216. Captures `production/qa/evidence/laser-crapaud/v7/`.
- 2026-12-11 (Claude, fil « Intégrer le Fissureur au jeu ») : **nouvel ennemi, le Fissureur** (contrôleur de zone,
  feu ; GLB Tripo « lava monster » envoyé par Juan David). Modèle : `tools/blender/rig_ennemis_tripo.py fissureur
  --src <brut>` (brut : /mnt/project-files/ennemis-squelettes/bruts/) → `assets/models/enemies/enm_fissureur_tripo_rig.glb`
  (1,2 m de haut, 2 m de long, 6 000 triangles, 14 os, poids souples lissés, 6 clips idle/move/attack_windup/attack/
  hit/death, textures 2K WEBP). Jeu : `src/gameplay/enemies/fissureur.gd/.tscn` (rôle validé par Juan David : garde 4,5-8 m,
  S'ENFONCE dans le sol 0,8 s, file sous terre caché et intouchable vers le héros, ouvre 3 fissures 4 × 1,6 m annoncées
  0,75 s là où il va frapper, éruption une fois par zone, brûlure douce 1,4 s, puis ressort vulnérable ; visuels `BossZones.mark_corridor` + `CouleeFx` + croûte en volume), `enemies.json > types/materials >
  fissureur` (veines de lave lumineuses par `warm_glow`), vagues dès la 5 (poids 1, 20 % max), réseau (fin de
  `EventBatch.SCENES`), `feedback.json` (télégraphe orange, poids, 3 matières basalte/cendre/obsidienne, secousse),
  sons PROVISOIRES dérivés de la banque (`assets/audio/sfx/*fissureur*`). Tests `tests/unit/enemies/fissureur_test.gd`,
  `tests/integration/enemies/fissureur_fissure_test.gd`. Capture `tools/qa/capture_fissureur.gd`. data_version 215.
  Branche partie de la PR 362 (variété des ennemis). Reste : avis de Juan David sur animations, sons et lisibilité.
- 2026-12-11 (Claude, fil « Rendre les boss plus imposants », audit AAA point 14) : **Contremaître ×1,5 + 2 attaques +
  caméra de combat de boss**. `bosses.json > contremaitre > model.scale` 3,15 (capsule de `contremaitre.tscn` 2,55 ×
  7,8 m), portées agrandies (pilon, moulinet, coulée, hauteur du grappin). Bélier (`ram`, phase 1+) : couloir jusqu'au
  mur, charge à travers l'arène, onde à sauter et coincé 1,4 s ; 2 charges en phase 2. Chute de la presse (`leap`,
  phase 2) : disque qui suit le héros puis se fige, saut de 7 m, impact + onde. Clips prêtés `model.clip_alias`
  (`boss_model.add_clip_aliases`), sons prêtés dans `audio.json`. Caméra : `feedback.json > boss_fight_camera` (recul
  2,6 m, +6° de champ, tous les boss, `HeroCamera.update_boss_fight`). Capture `tools/qa/capture_boss_imposant.gd --
  <carte> <suffixe>`. data_version 213. Reste : clips dédiés (accord de Juan David pour toucher au GLB), changement de
  décor par phase, mêmes ajouts pour les 3 autres boss.
- 2026-12-11 (Claude, fil « Refaire le laser du Crapaud », v6, Juan David : « pas fan de l'effet du ressort », référence
  ArtStation « Mining Laser VFX » de Conor McLean, méthode 1MAFX ; seul le texte de la page est lisible ici, la vidéo et
  les images sont bloquées par le réseau) : couche « Helices » retirée, remplacée par **des volutes d'énergie érodées**
  (`erosion`, `wisp_*` dans `laser_tube.gdshader`) qui naissent, s'étirent et se déchirent en filant. Quand la
  caméra est dans le tube (héros pris dans le tir), les couches s'effacent (`inside_floor`) : plus d'aplat vert à bords
  nets. data_version 212. Captures `production/qa/evidence/laser-crapaud/v6/`.
- 2026-12-11 (Claude, fil « Refaire le laser du Crapaud », v5, Juan David : « est-ce que tu trouves que le laser est
  bien ? » puis « oui » à la liste) : hélices **irrégulières** (brins qui ondulent et s'allument par paquets, tube qui
  respire), **brume de chaleur** autour du rayon (`assets/shaders/laser_heat.gdshader`, relit l'écran), **flux de
  traits** qui filent de la gueule à l'impact (CPUParticles3D `Flux`, effacés près de la caméra), **sol éclairé**
  sous tout le rayon (lueur `fx_light_pool` étirée + 5 lumières), impact au mur plus fourni. Réglages `heat_*`,
  `ground_*`, `flux_*` de `jet > beam`. Test `test_laser_tir_anime_chaleur_flux_et_sol`. data_version 211.
  Captures `production/qa/evidence/laser-crapaud/v5/`. Les lumières de sol ne se voient pas en Compatibilité
  (capture Linux) : à confirmer en Forward+ sur le PC.
- 2026-12-11 (Claude, fil « Refaire le laser du Crapaud », 4e retour : « tellement lumineux qu'on ne voit plus la
  tête », « un carré lumineux autour du rayon », « pas un laser travaillé ») : le faisceau n'est plus un ruban plat de
  6 m mais des **tubes en volume** (`assets/shaders/laser_tube.gdshader`, bords effacés selon l'angle de vue, donc
  aucun bord droit) : cœur fin, gaine verte striée avec anneaux de pression, **hélices** qui s'enroulent (fondues au
  loin contre le moiré). Couches réglables dans `bosses.json > mere_crachat > attacks > jet > beam > layers`. Éclat de
  bouche 5 → 1,3 m, lumières moins fortes : la tête reste visible. Test
  `test_laser_en_volume_sans_ruban_plat_ni_eclat_qui_cache_la_tete`. data_version 210. Captures
  `production/qa/evidence/laser-crapaud/v4/`.
- 2026-12-11 (Claude, fil « Refaire le laser du Crapaud », 3e retour) : **son de charge audible** (il était en
  priorité 2 à −8 dB, donc éteint par la distance : priorité 1, −1 dB, baisse la musique) ; **cible verticale** face
  caméra au buste du héros (`laser_reticle.gdshader`, plus aucun cercle au sol : lueur d'impact et brûlure au sol
  retirées) ; **rayon plus puissant** (plus épais, filaments électriques dans le shader, impact au mur continu avec
  éclairs, éclats et fumée, gerbe sur chaque héros touché : `LaserBeamFx.hit_fx`). data_version 209. Captures
  `production/qa/evidence/laser-crapaud/v3/`.
- 2026-12-11 (Claude, fil « Rendre les ennemis moins monotones », audit AAA constat 10) : **chaque ennemi a son
  aspect, sa réaction aux coups, sa manière de frapper et sa façon de mourir** (présentation seule, hachage de
  l'instance, jamais `Rng`). `src/vfx/enemy_variety.gd` + `feedback.json > crowd_variety > looks / flinch / strike /
  death_styles` : 3 matières par type (teinte désaturée, `bright` pour éclaircir une texture sombre, carrure, taille
  ±5 %, appliquées dans `enemy_shapes.gd > _apply_look`) ; le corps part dans le sens du coup (ressort amorti, coup
  lourd : chancelle et recule de 0,35 m, à 20 % pendant préparation et coup) ; droitier ou gaucher (buste enroulé à la
  préparation, déroulé au coup, durées inchangées) ; morts « chute », « avant », « projete » (coups lourds), « agonie »
  (`enemy_animator.gd > _stage_death`). Tests `tests/unit/vfx/enemy_variety_test.gd`. Capture :
  `tools/qa/capture_ennemis_variete.gd` (OpenGL, ≈ 1 min) → `production/qa/evidence/ennemis-variete-2026-12-11/`.
  Reste : vrai renversement au sol (demande un état « à terre » côté IA, donc gameplay), clips « touché » de côté
  dans les GLB, avis de Juan David en jeu.
- 2026-12-11 (Claude, fil « Revoir les animations et sons du Tireur », v3 du Tireur) : Juan David n'aimait toujours pas le tir ; il veut « qqch qui charge et qui libère la boule d'énergie ». 3 variantes montées depuis sa banque, il a choisi « B : bobine qui monte » : préparation = « Riser_Character_05 » relu en accélérant (-5 -> +7 demi-tons), tir = « HIT-SciFi 08 » + bulle de plasma (« Bubbling Filter Modulation 01 »). Seuls telegraph_tireur_1/2 et enemy_tireur_shot_1/3 changent (tools/audio/build_machines_sfx.py > tireur). Piège : relancer l'outil réécrit tous les .ogg avec d'autres octets (numéro de série Vorbis) ; ne garder que les fichiers voulus.
- 2026-12-11 (Claude, fil « Revoir les animations et sons du Tireur », v2 des sons) : retour de Juan David, sons du
  Tireur « clic stressant, insupportable en boucle », Pétard « trop autre chose ». `tools/audio/build_machines_sfx.py`
  v2 : Tireur grave et filtré (tir < 2,6 kHz, plus de marteau ni de tic-tac ; préparation = moteur qui démarre,
  « Downshifter - Slowdown » à l'envers), impacts en tôle sourde ; Pétard = mèche qui grésille + crépitements qui
  accélèrent + « pof » rond et court (plus d'éclats de tôle ni de souffle SF). Volumes revus dans `audio.json`.
- 2026-12-11 (Claude, fil « Refaire l'écran de victoire et couper le combat ») : **défaite mise en scène comme la
  victoire** (retour de Juan David : « trop brutal, je ne vois même pas mon personnage mourir »). `VictoryStage.start(...,
  "defeat_stage")` : le clip de mort continue, plongée lente sur le corps, ennemis figés autour (pas de dissolution),
  lumière froide, cendres, étalonnage désaturé (`feedback.json > defeat_stage`) ; écran « hero » après
  `hud.json > defeat_stage_beat_s` (2,4 s). Le plan avance en temps réel (le ralenti de mort le figeait). Capture :
  `tools/qa/capture_ecran_victoire.gd -- 1080 defaite`. data_version 209. Non vu en Vulkan ni manette en main.
- 2026-12-11 (Claude, fil « Refaire l'écran de victoire et couper le combat ») : **nouvelles polices du jeu entier +
  caméra de victoire qui avance vers le héros**. Juan David trouvait Cinzel/Inter « trop casual » et a choisi
  « Gravé + condensé » : Marcellus SC (titres, libellés courts) + Barlow Semi Condensed Medium/SemiBold/Bold (texte,
  boutons, chiffres tabulaires), tout passe par `src/core/ui_fonts.gd` ; Inter reste seulement en secours des symboles
  (→ ◆ ♥). Crédits et licences OFL : `assets/ui/credits.json`, `assets/ui/fonts/CREDITS.md`. Caméra :
  `feedback.json > victory_stage > shot` (recule puis avance jusqu'à 3,5 m de face). Écran « héros » : Maîtrise
  serrée (`MetaEndPanel.compact`) et colonne gauche bornée au-dessus des boutons (test
  `test_hero_layout_left_column_stays_above_the_buttons`). data_version 208.
- 2026-12-11 (Claude, fil « Éclairer et ombrer les héros », suite) : **les héros ne paraissent plus produire de la
  lumière** (retour de Juan David sur les captures). Mesuré (`tools/qa/mesure_eclat_heros.gd`, luminance des pixels du
  héros depuis la caméra de jeu) : la lumière principale propre au héros (3,5) et son liseré d'accent (5,0) le rendaient
  12 à 23 % plus clair que l'arène seule. `feedback.json > hero_key_light > energy` 0,6 et `hero_accent > energy` 2,0
  (garde-fou `heros_eclairage_test.gd > test_lumieres_propres_au_heros_restent_faibles`, vu échouer sur les anciennes
  valeurs). data_version 209. Reste : l'ivoire de Brèche reste plus clair que le sol, même sans ces lumières.
- 2026-12-11 (Claude, fil « Refaire l'écran de victoire et couper le combat ») : **moment héros 3D à la victoire**
  (retour de Juan David : « pas digne d'un jeu AAA »). `src/gameplay/camera/victory_stage.gd` (présentation seule) :
  ennemis restants dissous en vague depuis le héros (`enemy_dissolve.gd`), caméra de cinéma qui tourne autour du
  héros jusqu'à le cadrer de face (raccord en orbite, réglage « Plans cinématiques » respecté), contre-jour or,
  braises, étalonnage chaud ; le héros reste animé (variante `poses > victory_variant`). Réglages
  `feedback.json > victory_stage`, `hud.json > victory_stage_beat_s`. L'écran passe en mise en page `hero` (titre et
  bilan à gauche, objets en bas à droite, dégâts par source derrière « Détails » Y / TAB). Sans héros vivant :
  l'ancienne mise en page avec l'illustration. Test `end_screen_test.gd > test_victory_plays_the_hero_moment`.
- 2026-12-11 (Claude, fil « Éclairer et ombrer les héros comme dans l'arène ») : **les héros ont du relief et des
  ombres sur eux-mêmes ; la lame du Fantassin et les gemmes de Brèche éclairent un peu**. Mesuré avant (caméra de jeu,
  `tools/qa/capture_eclairage_heros.gd`, diagnostic lumière par lumière `tools/qa/diag_lumieres_heros.gd`) : à La
  Fonderie le soleil arrive de face, la caméra derrière le héros ne voit que son côté à l'ombre, éclairé par des
  appoints sans ombre, en Lambert enveloppé (`toon.gd`) : héros plats. 1) `look > diffuse` « burley » (nouvelle
  option `Toon.diffuse_mode`, défaut inchangé « wrap » pour les ennemis et le décor). 2) `hero_key_light.gd` : projecteur
  à ombre fine, couleur du soleil de l'arène, venu du côté caméra en trois quarts (50°, plongée 40°), qui n'éclaire et
  n'ombre QUE le héros (calque de `hero_accent`, `shadow_caster_mask`) : pas de double ombre au sol ; réglages
  `feedback.json > hero_key_light` (énergie 3,5), Brèche `look > key_energy` 0,7 (ivoire). 3) `hero_glow_light.gd` :
  petite OmniLight3D sans ombre, fixe, sur la lame (`Epee`, turquoise, 0,6, 2,2 m) et sur chaque rempart de Brèche
  (gemme, violet, 0,45, 2 m), `look > glow_lights` ; la règle « l'arme ne s'allume pas aux coups » (`hero_light.gd`)
  reste tenue. data_version 204. Tests `tests/unit/player/heros_eclairage_test.gd` (11). Planche
  `production/qa/evidence/eclairage-heros-2026-12-10/planche-avant-apres.jpg`. Reste : jugement en jeu par Juan
  (GPU) ; captures faites avant #346 (soleil de la Fonderie passé de 16° à 50°) ; gain faible sur le Fantassin (textures sombres et cape lumineuse) ; ivoire de Brèche plus clair ; Radôme et Cour
  non capturés.
- 2026-12-11 (Claude, fil « Animations de mort des 4 boss », PR 348) : retours de Juan David sur le Contremaître
  (« bras tendus en T-pose », « la chaîne passe à travers le sol », « il reste là toute la game ») et « ils restent
  tous là ». 1) Bras couchés le long du corps (`lie_arm()` dans `robot()` de `anime_boss_tripo.py`, GLB régénéré).
  2) Chaîne : corde de Verlet `src/vfx/chaine_au_sol.gd` (sol + frottement) qui remplace les ressorts à la mort
  (`bosses.json > contremaitre > model > shatter > chain_ground`) ; le plan de collision de SpringBoneSimulator3D ne
  la tenait pas. Mesure : `capture_boss_mort.gd` écrit `CHAIN y` (hauteurs des maillons). 3) Les 4 boss s'évaporent
  (`shatter.vanish`, 8 à 10 s après la mort, 5 s) : corps, débris, cicatrices, cratère et flaque. Tests
  `tests/unit/vfx/chaine_au_sol_test.gd`. data_version 203 (cicatrices retirées par la PR 341).
- 2026-12-10 (Claude, fil « Supprimer les cercles au sol des attaques ») : **plus aucun cercle plat ni éclair « en
  racine » au sol** (règle de Juan David pour tout le jeu). Retirés : anneaux des stations du hub et du tutoriel
  (`hub_station.gd` → lueur `fx_light_pool.gdshader` + OmniLight), anneau d'or de l'autel des cartes (→ lumière dorée),
  cercle de bronze gravé et fêlures lumineuses du parvis (`hub_decor.gd`), anneau des balises (`event_poi.gd`) et des
  plateaux de héros du menu (`main_menu.gd`, `hero_stage.gd`), anneau de runes et onde annulaire des portails, veines
  du sol des portails (`fx_portal_ground.gdshader`), anneau de l'aura de transformation (`transfo_ring.gdshader` →
  lueur diffuse), tore des apparitions (`wave_manager.gd`) et de la stèle de réanimation (`revive_marker.gd`), tore du
  sceau de Sévère hors rendu Peint (`roster_kit.gd`). `Fx.ring` ne dessine plus de tore (flaque de lumière + vraie
  lumière + onde d'air) ; `Fx.impact` ne dessine plus de fissures (braises) ; `Fx.nova` jaillit vers le haut au lieu
  de ramper au sol ; fentes du Fantassin (`FantassinFx.ground_gash`) → poussière, braises, onde et lumière
  (`fx_ground_gash.gdshader` supprimé). Télégraphes (`fx_telegraph_decal.gdshader`) : bord organique éteint par
  plaques, plus de ligne fantôme ni d'ondes concentriques, motif « fissures » → plaques de braise, motif « cercles
  gradués » → nappes d'énergie, rideau sans liseré au pied, jauge des disques et secteurs = montée par plaques (plus
  de front annulaire ; seuls les couloirs gardent la vague) ; zone de foudre (`fx_zone_ground.gdshader`) sans fissures
  en étoile ni anneau de runes. Réglages `feedback.json > telegraph > decal` (edge_wobble_m, edge_breakup,
  ghost_alpha 0, edge_alpha 0,35) ; data_version 202. Cicatrices de Faille sous les débris de l'Astrarique (`boss_shatter.gd`,
  `fx_rift_scar.gdshader` supprimé) → vraie lumière violette faible sous le corps (`residue_*` dans bosses.json).
  Test garde-fou `tests/unit/vfx/no_ground_rings_test.gd` (vu
  échouer sur main). Gardés : anneaux de pierre en volume du décor de la Cour, cerclages des cuves, grille du Radôme.
- 2026-12-11 (Claude, fil « Refaire l'écran de victoire et couper le combat ») : **écran de victoire refait au niveau
  AAA** (maquette `maquette-victoire-v1` validée telle quelle par Juan David). Temps fort de 0,9 s (`hud.json >
  victory_beat_s`, sans ralenti : ADR-0005) avec le son `victory` (cor + révélation, `tools/audio/build_victory_sfx.py`),
  HUD de combat effacé, puis entrée animée sur horloge réelle (`hud.json > end_screen_anim`, passable d'un appui, flash
  coupé en mode photosensible) : titre or qui s'abat, bilan en tuiles qui comptent, Maîtrise +PM avec objectifs et
  barre de rang, objets décisifs en cartes avec emblèmes, dégâts compacts, boutons A/Entrée et B/Échap. Modèle pur
  `src/ui/end_screen_model.gd` (test `tests/unit/ui/end_screen_model_test.gd`), pièces `end_screen_parts.gd`.
  Captures `production/qa/evidence/ecran-victoire-2026-12-10/` (`tools/qa/capture_ecran_victoire.gd`).
- 2026-12-10 (Claude, fil « Refaire l'écran de victoire et couper le combat ») : **le combat s'arrête net à la fin de
  la partie**. À la victoire, les ennemis restants frappaient encore le héros derrière l'écran de fin (on les
  entendait). `MatchServer.end_match > _freeze_combat` : `Combat.halt_for(server)` fait refuser tout coup tant que la
  partie finie est dans l'arbre (référence faible : une partie libérée ne fige plus rien), et les ennemis vivants,
  projectiles, zones et héros de la partie passent en `PROCESS_MODE_DISABLED` (un boss déjà mort finit sa mort). Test
  `tests/integration/match/victory_freeze_test.gd` (4 cas, dont un témoin sans fin de partie). Suite : refonte de
  l'écran de victoire (maquette soumise à Juan David).
- 2026-12-10 (Claude, animations du Contremaître + vraies morts des boss) : **Contremaître** : moulinet refait (bras
  gauche levé, jambes ancrées, la chaîne du modèle balaie bas autour de lui ; l'ancien tournait les hanches en roue),
  marche lourde, **Fonte** = bras levés au-dessus de la tête puis frappe au sol, et la lave jaillit en coulées orange
  (`src/vfx/coulee_fx.gd`, `bosses.json > contremaitre > furnace > molten_color/flow_time`), clip `spent` d'essoufflement.
  Chaîne qui restait tendue après un grappin : ressort réveillé 2 images plus tard (`grappin_chaine.gd`). **Morts des
  boss** : le corps ne s'enfonce plus, il reste au sol ; chocs de chute aux instants de `model.death_impacts` (son lourd,
  tremblement, poussière), au dernier choc vague de poussière, grondement puis son et éclat dorés de victoire
  (`boss_model.gd`, bloc `feedback.json > boss_death`). Astrarique : l'éclatement de #335 est gardé, ses morceaux restent au sol (plus de `sink`), choc final en `at_s`. Offre de boss et écran de fin attendent `offer_delay_s` (3,6 s)
  pour laisser voir la chute. Sons : fichiers existants retravaillés (pitch). Captures
  `production/qa/evidence/contremaitre-attaques-2026-12-10/`, `morts-boss-2026-12-10/`. data_version 200.
- 2026-12-10 (Claude, fil « Refaire le laser du Crapaud », 2e retour) : **le laser traverse toute l'arène** : charge
  de 3 s (gueule qui chauffe et vacille, grains d'énergie aspirés, étincelles, lueur verte, sol qui tremble), verrou à
  2,2 s avec couloir au sol sur toute la ligne, puis laser horizontal de 4,5 m jusqu'au premier mur (rayon couche 1 à
  2,2 m, ≤ 70 m) pendant 2 s : tous les héros dedans, un coup toutes les 0,25 s, éjectés sur le côté
  (`LaserLock.hits/can_hit/push_dir/beam_length`). Le faisceau s'efface près de la caméra (sinon écran blanc quand il
  vise le héros). Sons refaits depuis la banque (braaam, Earth Core Ripper, Stellar Overdrive…,
  `tools/audio/build_laser_crapaud_sfx.py`, extraits `laser_src2`). data_version 201. Captures
  `production/qa/evidence/laser-crapaud/v2/`.
- 2026-12-10 (Claude, fil « Revoir les animations et sons du Tireur ») : **le Tireur bouge et sonne comme une petite
  machine de métal, le Pétard comme une bombe en fer-blanc**. Animations du Tireur Tripo refaites
  (`tools/blender/rig_ennemis_tripo.py > tireur_clips_meca`, interpolation LINEAR, vanne en cliquet CONSTANT via le
  nouveau paramètre `interp` de `build_enemies.add_clips`) : poses par paliers, marche en trépied sur 6 pattes, canon
  (os `lip`) qui se rétracte à la préparation et claque au tir, recul de la cuve, coup reçu sec, mort par paires de
  pattes qui lâchent ; plus aucun gonflement (`enemies.json > tireur > windup_swell` = 0, `feedback.json > hit_common
  > squash > rigid`, réglages `enemy_weight > tireur` plus secs). Sons montés depuis la banque de Juan
  (`tools/audio/build_machines_sfx.py --banque <tools/audio/SFX>`) : nouveau tir `enemy_tireur_shot`
  (`audio.json > enemy_shots`, `Audio.play_enemy_shot` au départ de l'orbe), préparation cliquetis + verrou, servo,
  coque de fer, panne ; Pétard : tic de minuterie `telegraph_petard`, mèche qui grésille UNE fois (avant : couinement
  à chaque bip, `play_telegraph(..., with_vocal)`), explosion propre `petard_explosion` (l'« explosion » des objets et
  boss ne change pas), fer-blanc, mort qui s'éteint. data_version 199. Test `tests/unit/enemies/tireur_machine_test.gd`
  (4 tests d'animation vus échouer sur l'ancien GLB). Captures `production/qa/evidence/tireur-machine-2026-12-10/`
  (`tools/qa/capture_tireur_machine.gd`). Reste : écoute et jugement en jeu par Juan ; à 3,5 m/s les petites pattes
  glissent encore un peu (cycle 0,4 s).
- 2026-12-10 (Claude, fil « Corriger la lumière de Sévère et de la Brèche ») : Sévère trop claire = liseré du matériau,
  réglé par la PR 331. Brèche : remparts blanc-lavande à cause de l'aura additive `WeaponAura.RAMPART` (coque gonflée de
  0,03 à intensité 0,8 qui couvrait toute la pierre vue de biais) ; passée en fin liseré (largeur 0,012, intensité 0,3,
  `swell` 0,3), les coups la font toujours monter. Le contre-jour d'accent n'y était pour rien (testé à 0). Captures
  Vulkan caméra de jeu : `production/qa/evidence/lumiere-severe-breche-2026-12-10/`. Reste : avis de Juan David au PC.
- 2026-12-10 (Claude, fil « Caméra et apparition des boss ») : **la caméra se verrouille sur le boss pendant son
  apparition**, puis rend la main dès qu'il est apparu. Une seule règle pour les 4 boss et tous les modes (partie,
  Entraînement, Double Boss, réplique réseau ; le tutoriel n'a pas de boss aujourd'hui, il l'aura d'office) : elle lit le
  groupe « boss » et l'état INTRO (`src/gameplay/camera/boss_focus.gd`), au plus `intro_time` + 0,5 s. Pendant le
  verrou, `HeroCamera.turn` ignore souris et stick, la caméra tourne en douceur vers le boss (`HeroCamera.update_boss_focus`,
  héros local seulement). Réglages `feedback.json > boss_focus`. Tests `tests/unit/camera/boss_focus_test.gd`,
  `tests/integration/feedback/camera_boss_focus_test.gd`. Captures `production/qa/evidence/camera-boss-apparition-2026-12-10/`
  (`tools/qa/capture_boss_focus.gd -- <boss_id>`). data_version 199. Suite : Juan David choisit les nouvelles apparitions
  (`tools/qa/capture_boss_focus.gd -- <boss_id>`). data_version 201. Suite : Juan David choisit les nouvelles apparitions
  (3 propositions par boss dans le fil).
- 2026-12-10 (Claude, fil « Demain-9 blanc et sur la pointe des pieds ») : **Demain-9 n'est plus blanche** : le liseré
  du matériau (`look > rim` 1,0, `rim_tint` 0) ajoute dans Godot 4.7 toute la lumière de chaque lampe en blanc, sans
  tenir compte de son angle, sur tout un modèle rugueux (cheveux et combinaison noirs rendus blancs). Les 4 héros
  passent à rim 0,3, rim_tint 1 (liseré teinté par la matière). **Pieds à plat** : le pied de l'ancien modèle était
  pointé de 31° dans son Idle, reporté tel quel sur le Tripo ; `cuire_heros_tripo.gd > flat_feet` retire ce décalage
  de chaque image (clips de Demain-9 recuits). Mesure `tools/qa/mesure_pieds_heros.gd`. Test
  `tests/unit/player/heros_blanc_pointe_test.gd`. Captures `production/qa/evidence/demain-9-blanc-pieds-2026-12-10/`.
  data_version 198.
- 2026-12-10 (Claude, fil « Audit AAA : lot de constats 2 », effets de combat) : **la fumée des explosions et des morts
  ne fait plus de nappes grises**. Vue depuis la caméra de jeu (`tools/qa/capture_combat.gd`), la fumée des Pétards
  (planche `smoke_puff`, rendu sans éclairage) sortait gris moyen, plus claire que la Cour de nuit, sur 3 à 4,7 m et
  1,3 s : deux murs de coton couvraient la mêlée et le dash. `feedback.json > flipbooks > effects` : fumée d'explosion
  sombre (#2B2522, alpha 0,75, 1,9-2,5 m, 1,0 s) éclairée par le feu à sa naissance (nouvelles clés de couche
  `underglow`, `underglow_energy`, `underglow_until` ; uniformes du même nom dans `fx_flipbook.gdshaderinc`, réduites en
  mode photosensible), fumées de mort et de coups lourds assombries et plus transparentes, poussières d'explosion et de
  mort assombries. data_version 197. Tests : `fx_flipbooks_test.gd` (+3, les deux règles de données vues échouer sur
  l'ancien réglage). Planche `production/qa/evidence/fumee-combat-2026-12-10/planche-avant-apres.jpg`. Remesure de la
  couverture du héros par ses effets (`couverture-fantassin-lot2-avant.md`) : « attaque après dash » 18 %, le
  dépassement à 52 % noté le 2026-12-09 ne se reproduit plus. À juger en jeu (GPU) : fumée sur le Radôme de jour.
- 2026-12-11 (Claude, fil « Caméra et apparition des boss ») : **le Grand Recycleur s'assemble à partir de ses
  morceaux posés dans l'arène** (apparition R1 ; oui de Juan David pour tirer le boss final dès le début). Le boss
  final est connu au début de la partie (`wave_manager.final_boss_for`, flux dérivé « final_boss » de la graine, plus
  le flux « boss » au moment du boss). S'il s'agit du Recycleur (ou en Entraînement), `src/levels/recycler_scraps.gd`
  pose 3 épaves solides (StaticBody3D ≤ 1 m, on monte dessus, les ennemis projetés s'y étourdissent) entre 8 et 18 m du
  centre, à 3 m de passage du décor, et 6 à 8 petits morceaux sur les hauteurs hors de l'aire (rayon tombé du ciel) ;
  places tirées de la graine (flux dérivé « recycleur ») et des collisions : mêmes chez l'hôte et l'invité. À
  l'arrivée (`src/vfx/boss_assemble_arrival.gd`, style "assemble") : tremblement et grincement, envol aimanté en arcs,
  chocs d'emboîtement, vapeur, cri, carte. À sa mort, les gros retombent entre 6 et 18 m, à plus de 3 m d'un héros, et
  redeviennent solides ; les petits regagnent le décor. Modèles `tools/blender/boss_props.py scrap_four scrap_jaw
  scrap_claw scrap_roller`. Sons `tools/audio/build_recycler_sfx.py`. Données `bosses.json > grand_recycleur >
  arrival`, `scraps` (intro_time 5,0). **Scies d'épaule séparées** (retour de Juan David : « ça fait tourner toute
  l'épaule ») : `tools/blender/rouages_separes.py` réécrit le GLB (disque 100 % sur `saw_L`/`saw_R`, le reste au
  torse) ; `rouages_vivants.gd` tourne autour de l'axe vrai du disque (`axis_local`, `center_local`), le clip des Scies
  compte `clip_gain` fois, et de petites étincelles jaillissent du bord, de plus en plus avec la vitesse. Tests
  `tests/unit/vfx/boss_assemble_arrival_test.gd`, `tests/integration/bosses/recycleur_morceaux_test.gd`,
  `tests/unit/bosses/rouages_vivants_test.gd`. Captures `production/qa/evidence/assemblage-recycleur-2026-12-11/`
  (`tools/qa/capture_assemblage.gd -- fonderie|cour`). data_version 209.
- 2026-12-11 (Claude, fil « Caméra et apparition des boss ») : **l'Astrarique sort d'une très grande Faille**
  (apparition A2 choisie par Juan David : « une faille vraiment très grande »). La caméra se tourne vers un endroit
  vide, l'air craque, une fissure violette court à la verticale, puis la Faille s'ouvre en grand (vortex environ trois
  fois une Faille de vague) pendant que le sol tremble par à-coups ; l'Astrarique en sort en marchant, crie face au
  héros (secousse et coup de caméra), la Faille se résorbe, puis la carte-titre. Code `src/vfx/boss_rift_arrival.gd`
  (présentation seulement, ADR-0005 ; la Faille est posée face au héros local), branché dans `boss_model.gd` et
  `hud_extra.gd`. Données `bosses.json > astrarique > arrival` (style "rift", intro_time 5,4 ; `portal` surcharge
  `arena_waves.json > rift > look`). Sons `tools/audio/build_rift_sfx.py` (faille_fissure, faille_dechirure,
  faille_sortie, faille_fermeture). Tests `tests/unit/vfx/boss_rift_arrival_test.gd`,
  `tests/integration/bosses/faille_geante_test.gd`. Captures `production/qa/evidence/faille-geante-2026-12-11/`
  (`tools/qa/capture_faille_geante.gd -- cour`). data_version 207.
- 2026-12-11 (Claude, fil « Caméra et apparition des boss ») : **la Mère-Crachat arrive d'un saut géant** (apparition
  M2 choisie par Juan David : « que la vibration de l'atterrissage secoue l'écran »). Elle jaillit de derrière les murs
  côté opposé au héros, arc de 22 m, sifflement qui enfle, souffle qui chasse la poussière, contact avec secousse
  maximale et coup de caméra, répliques, onde d'air, débris, bile, éclair, corps écrasé qui se redresse, puis cri et
  carte-titre. Code `src/vfx/boss_leap_arrival.gd` (présentation seulement, ADR-0005 ; le côté du saut suit le héros
  local), branché dans `boss_model.gd` et `hud_extra.gd`. Données `bosses.json > mere_crachat > arrival` (style "leap",
  intro_time 4,6). Sons `tools/audio/build_leap_sfx.py` (crachat_saut, crachat_chute, crachat_atterrissage, à partir de
  sons du projet). Tests `tests/unit/vfx/boss_leap_arrival_test.gd`, `tests/integration/bosses/saut_geant_test.gd`.
  Captures `production/qa/evidence/saut-geant-2026-12-11/` (`tools/qa/capture_saut_geant.gd -- fonderie|cour`).
  data_version 206.
- 2026-12-11 (Claude, fil « Caméra et apparition des boss ») : **le Contremaître enfonce une porte de forge** (apparition
  C2 choisie par Juan David, mécanisme B). Grande porte gothique de fer à deux battants, barrée côté arène, modélisée
  dans Blender (`tools/blender/porte_forge.py` → `assets/models/environment/env_porte_forge.glb`, clés de forme
  `bombe1`/`bombe2` : le fer bombe vraiment), matières CC0 (`assets/textures/pbr/porte_*`, LICENCES.md). Trois coups
  de plus en plus forts (secousse et kick de caméra distincts, `HeroCamera.add_kick_m`), fente incandescente, la barre
  casse, un battant tombe à plat, l'autre pend, la forge inonde la brèche ; le boss sort, crie, puis la carte-titre.
  Caméra : gros plan sur la porte puis sur le boss qui sort (`feedback.json > boss_focus > frame_share`). Code :
  `src/levels/forge_door.gd`, `src/vfx/boss_door_arrival.gd` (présentation seulement, ADR-0005 ; le corps du boss est
  posé devant la porte dès l'apparition, `wave_manager._spawn_boss` tire quand même sa position de hasard). Données :
  `bosses.json > contremaitre > arrival` (intro_time 7,2), ancres `arena_fonderie.json > boss_door` (côté 2, travée 2,
  à côté du haut-fourneau) et `arena_layout.json > boss_door` (Cour, galerie est). Sons : `tools/audio/build_door_sfx.py`
  (prises CC0 OpenGameArt). Radôme : pas de porte (sortie de terre). L'Entraînement répare la porte à chaque invocation.
  Tests `tests/unit/vfx/boss_door_arrival_test.gd`, `tests/integration/bosses/porte_forge_test.gd`. Captures
  `production/qa/evidence/porte-forge-2026-12-10/` (`tools/qa/capture_porte_forge.gd -- fonderie|cour`, planches `*-vf`).
  Piège : un fond émissif texturé doit être en `EMISSION_OP_MULTIPLY` (en ajout, le blanc + le dégradé = brèche blanche) ;
  la fusion du décor de la Fonderie perd les UV (méta `no_merge` pour l'exclure). data_version 205.
- 2026-12-10 (Claude, fil « Audit AAA : lot de constats 1 », constat 21, suite) : **chaque objet à effet spécial a
  son propre emblème** sur les cartes d'amélioration. Avant, les 6 légendaires de famille (#283) portaient l'icône de
  l'objet de stats de leur famille (« Lame du Carnage » = épée de « Puissance brute ») et les objets d'une même pièce du
  kit partageaient le médaillon. 25 emblèmes `assets/ui/cards/emblem_item_<id>.png` (`tools/art/gen_card_art.py
  --items`, SDF numpy, code couleur de la bible : orange explosions, bleu foudre, rouge corps à corps) : 11 objets
  génériques, 8 objets de héros (emblème du héros + médaillon propre à l'objet) et, d'avance, les 6 épiques à effet du
  fil « lot de constats libres » (ids `*_epique`). `card_art.json > items`. Test `levelup_card_art_test.gd >
  test_special_items_never_share_their_emblem` (vu échouer 19 fois avant). Captures avant / après
  `production/qa/evidence/icones-objets-2026-12-10/` (`tools/qa/capture_icones_objets.gd`). Pas de data_version.
  Constat 20 revérifié sans changement : verrou périmé abandonné après 180 s (`profile_service.gd`), message au coin
  bas droit 5 s (`save_indicator.gd`).
- 2026-12-10 (Claude, fil « Refaire le laser du Crapaud ») : **le laser de la Mère-Crachat vise un héros** : plus de
  balayage ; une cible au sol suit un seul héros (tiré au hasard, `LaserLock.pick_index`) puis se fige après
  `lock_time` (son `bos_mere_crachat_lock`), 0,45 s pour sortir, puis gros laser jusqu'au point figé (un coup par héros,
  `src/gameplay/bosses/laser_lock.gd`). Rendu refait : ruban en coordonnées monde collé à la gueule à chaque image après
  l'animation (`src/vfx/fx_follow.gd`, écart mesuré 0 m), shaders `laser_beam`, `laser_flare`, `laser_reticle`,
  brûlure au sol. Sons montés depuis la banque de Juan (`tools/audio/build_laser_crapaud_sfx.py`). Données
  `bosses.json > mere_crachat > attacks > jet`, data_version 197. Tests `laser_lock_test.gd`,
  `boss_new_attacks_test.gd`, `boss_retours_jeu_test.gd`. Captures `production/qa/evidence/laser-crapaud/`
  (`tools/qa/capture_laser_crapaud.gd -- apres`). Reste : rendu chez l'invité en coop non vérifié.
- 2026-12-10 (Claude, fil « lot de constats libres », audit AAA constat 6, Cour de nuit) : **courbe en S de la Cour
  de nuit** (`arena_grade.json > profiles.night.s_stops`), comme la Fonderie et le Radôme, mais centrée sur les tons
  sombres de la scène : ombres plus noires à 0,08, pierre et personnages plus clairs à 0,3 ; noir, gris moyen et blanc
  inchangés. Mesure sur la vue « vague » (`tools/qa/capture_eclairage.gd cour`) : luminance moyenne 0,125 → 0,124,
  écart-type 0,073 → 0,085 (+16 %), 95e centile 0,26 → 0,31. Un premier essai à 0,22 / 0,75 assombrissait toute
  l'image (moyenne 0,095) : la scène vit sous 0,4. Test `arena_grade_test.gd > test_night_has_an_s_curve...`.
  Captures `production/qa/evidence/cour-courbe-s-2026-12-10/`. data_version 194.
- 2026-12-10 (Claude, fil « Audit AAA : lot de constats 3 ») : **constat 23 étendu à tous les écrans** : 46 tailles
  de texte sous 18 px relevées à 18 (accueil, lancement, chargement, salon coop, hub, marchand, méta, crédits,
  entraînement, `levelup_ui` hors bande, `arena.tscn` Items) ; garde-fou `text_size_floor_test.gd` sur tout `src/ui`
  et `hub.gd` (exempté : `net_debug_overlay.gd`). Cartes d'amélioration : la ligne de rareté ne se coupe plus au
  milieu du nom (« SUPER » / « RARE »), `LevelupCard.rarity_text` (espaces insécables), test
  `levelup_rarity_line_test.gd`. Revérifié sur main : 18 (hub, plus de chevauchement). Captures
  `production/qa/evidence/textes-18px-2026-12-10/`. Aucune donnée JSON touchée (pas de data_version).
- 2026-12-10 (Claude, retours en jeu sur les boss + Tireur) : **Mère-Crachat** : vrai laser depuis l'os `canon`
  (`src/vfx/laser_beam_fx.gd`, bloc `jet > beam` de `bosses.json`, `MereCrachat.beam_reach`), canon rigide qui rentre
  avant la fermeture de la bouche (`rig_boss_tripo.py`), pieds plantés par IK et clips de crapaud (saut « hop », écrasement
  à la mort) dans `crapaud()`. **Grand Recycleur** : fer sombre, seul le four brille (carte `*_lueur.webp` peinte par
  `emission_mask`, surcouche en `EMISSION_OP_MULTIPLY` dans `boss_model.gd` : l'ADD délavait les boss Tripo) ; onde de
  choc = vague de pierre et braises (`src/vfx/shockwave_fx.gd`, `boss_base.spawn_shockwave`). **Mort des boss** : plus
  de corps blanc (`rim_flash.gd clear()` remet l'émission à zéro). **Tireur Tripo** branché (`rig_tireur`, 10 os,
  `enm_tireur_tripo_rig.glb`). Test `tests/unit/bosses/boss_retours_jeu_test.gd`. Captures
  `production/qa/evidence/boss-retours-2026-12-10/`. **Grappin du Contremaître** : lancé avec la chaîne du modèle (os `chaine_1` → `crochet`
  de la main gauche), qui se démultiplie avec des copies d'un maillon du modèle (`src/gameplay/bosses/grappin_chaine.gd`,
  `bosses.json > contremaitre > grappin_chaine`, test `boss_grappin_chaine_test.gd`, captures
  `production/qa/evidence/grappin-chaine-2026-12-10/`, `tools/qa/capture_grappin_chaine.gd`). data_version 193.
  Reste : préparation de la Fonte encore en anneau plat.
- 2026-12-10 (Claude, fil « Corriger la vie de l'Arcanique ») : **l'Astrarique fermée n'est plus intouchable** : elle
  encaisse ×0,1 des dégâts hors récupération et Étourdi (`bosses.json > astrarique > guard`, `boss_guard.gd`). État
  fermé lisible : coque violette autour d'elle qui s'illumine à chaque coup (`boss_guard_shell.gd` + shader), barre de
  boss voilée de violet et hachurée, « PROTÉGÉE · DÉGÂTS ×0,1 » puis « OUVERTE ! FRAPPE » (`hud_boss_bar.gd`).
  GDD Boss scriptés mis à jour. Captures `production/qa/evidence/astrarique-garde-2026-12-10/`
  (`tools/qa/capture_astrarique_garde.gd`). data_version 191. Suite : Juan David juge en jeu (F1 > Astrarique).
- 2026-12-10 (Claude, Contremaître robot branché) : le robot Tripo (PR 286) remplace l'ancien Contremaître. 15 clips
  par images clés sur son squelette Mixamo (`tools/blender/anime_boss_tripo.py -- robot`, à relancer depuis le GLB
  sans clips de /mnt/project-files/robot-steampunk/) ; `scene_repli` = ancien rig ; chaîne simulée branchée
  (`boss_model.gd` installe `chaine_vivante.gd`) ; `glow_tint` sombre (#100402 : plus clair, le robot virait au rose).
  Tireur : aucun GLB Tripo sur le PC ni dans le compte Tripo connecté, Juan David doit le télécharger depuis tripo3d.ai.
  Captures `production/qa/evidence/boss-tripo-branches-2026-12-10/planche-contremaitre.jpg`. data_version 190.
- 2026-12-10 (Claude, fil « Refaire l'accueil au niveau AAA ») : **écran d'accueil refait** après critique d'un agent
  extérieur (`production/audits/2026-12-10-accueil-aaa.md`) : menu aligné à gauche, voile sombre, un seul état actif
  (survol = focus), bandeau acier pâle désaturé, appuyé écrasé, liens secondaires en grille à deux colonnes, cartouche
  « TEST » sur l'Entraînement, stats en pied de page, aide des touches clavier / manette, apparition en cascade
  (`main_menu.gd`, `ui_theme.gd` MenuItem, `celeste_box.gd` bandeau ancré à gauche, `fr.po` / `en.po`). Captures
  `production/qa/evidence/accueil-aaa/` (`tools/qa/capture_accueil_aaa.gd -- apres fr`). Reste : indicateur
  « Sauvegarde » au lancement (autoload `SaveIndicator`).
- 2026-12-10 (Claude, audit AAA constat 24, `net_session.gd`) : **`net_session.gd` passe de 2 712 à 1 505 lignes, sans
  changement de comportement** : six modules sans nœud dans `src/net/` (`net_auth.gd` poignée de main et connexions,
  `net_resume.gd` reconnexion, reprise et gains de méta, `net_lobby.gd` salon et démarrage, `net_tick.gd` tick fixe et
  réception, `net_requests.gd` demandes des invités et signaux, `net_stats.gd` journal et F3). L'état reste sur la
  session (lu et écrit par `_s`) ; les 24 `@rpc`, l'API publique et `_on_local_frame` restent sur le nœud et relaient.
  Test `tests/unit/net/net_session_split_test.gd`. Aucune donnée touchée (pas de data_version). Constat 24 terminé.
- 2026-12-10 (Claude, fil « lot de constats libres », audit AAA constat 8, lot 2) : **les 6 épiques de famille
  changent le combat** (GDD Objets R16, lot 2) : Éclats du bourreau (`kill_shards`), Danse des lames (`whirl_cleave`),
  Sang de la meute (`kill_pulse`), Plaques réactives (`guard_shock`), Résonance (`skill_nova`), Arrivée fracassante
  (`dash_landing`) ; chacun garde ≈ la moitié de sa stat. Code `item_behaviors.gd` (même branchements que le lot 1 ;
  `on_kill` protégé contre la récursion pour tous les effets d'élimination). `effect_points` 3,5 (hors pool des
  Uniques). Équilibrage : `boss_ttk_test` voit le Fantassin sortir de l'écart « final court » (118 s). Traductions
  fr/en. Captures `production/qa/evidence/objets-epiques-2026-12-10/` (`capture_objets_comportement.gd -- epiques`).
  data_version 196. Reste lot 3 : super rares génériques, synergies nommées. Non joué manette en main.
- 2026-12-10 (Claude, fil « Continuer l'audit AAA restant », constat 25, fin) : **`arena_grade.json` et blocs `lighting_*`**
  (`arena_layout.json`, `arena_fonderie.json`) ramenés à des notes d'une ligne ; ancien texte dans
  `design/gdd/arene-procedurale.md` (« Historique des réglages »). `doc_fields_test.gd` couvre `arena_grade` et ne saute
  plus les blocs `lighting_*`. Aucune valeur ne change. Constat 25 terminé.
- 2026-12-10 (Claude, nouveaux modèles 3D branchés) : **les 3 boss Tripo sont en jeu** (Mère-Crachat = Crapaud,
  Grand Recycleur = Rouages, Astrarique = Arcanique). Clips posés par images clés sur les squelettes de la PR 289
  (`tools/blender/anime_boss_tripo.py`, mêmes noms que les anciens clips, textures en WEBP : la couleur JPEG ne
  s'ouvrait pas dans Godot 4.7.2) ; `bosses.json > model > scene` = `*_tripo.glb`, `scene_repli` = ancien `*_rig.glb`
  (`BossModel.scene_path`) ; lueur de télégraphe par couche additive (`model.glow_tint`). Contremaître : robot sans
  clips, ancien modèle gardé. Tireur : aucun modèle Tripo dans le dépôt ni les fichiers du projet. Captures
  `production/qa/evidence/boss-tripo-branches-2026-12-10/`. data_version 188. Suite : Juan David juge les animations en jeu (premier jet).
- 2026-12-10 (Claude, retour de Juan David) : **plus de musique de boss « 8 bits »**. Les 9 boucles synthétiques
  `assets/audio/music/boss_<boss>_0..2.wav` et leur générateur `tools/gen_music_placeholders.py` sont supprimés (Juan
  ne veut plus jamais de musique faite par un agent). Combat de boss : `combat_final` / `combat_<boss>` / repli
  `combat_contremaitre.wav` du dossier local (`audio.json > music.boss_local_fallback`, `MusicModel.boss_local_themes`),
  sinon `arena.ogg` (CC0). Test garde-fou : toute piste de `assets/audio/music` doit être créditée dans `CREDITS.md`.
  Vérifié en jeu (Entraînement, Mère-Crachat et Grand Recycleur) ; capture `production/qa/evidence/musique-boss-sans-8bits-2026-12-10.jpg`.
  Le clone `best-slayer-neuf` du PC n'avait pas le dossier local de musique : copié depuis l'ancien `best-slayer`.
- 2026-12-10 (Claude, audit AAA levier 1 « impact », fil impacts et game feel) : **vibrations de la manette** (PR 312)
  : chaque secousse du héros local fait vibrer la manette qui joue (moteur léger pour les coups, lourd au-delà de
  `strong_from` : finisher, coup reçu, ultime), `src/core/feedback/haptics_model.gd`, `Feedback.rumble`, branché dans
  `hero_camera.gd > add_shake` ; option Jeu > Vibrations de la manette (`gameplay.vibration`) ; `feedback.json > haptics`.
  **Coup qui vide une vague ponctué** (PR 314) : `Feedback.wave_finale()` appelé par `wave_manager.gd > _end_wave` (et
  au passage en pause chez l'invité) : gel 150 ms, secousse 0,75, coup de caméra, onde au sol, éclatement ×2 ; rien
  au chronomètre ni pour un boss ; `feedback.json > last_kill`, data_version 186. Tests
  `tests/unit/feedback/haptics_model_test.gd`, `feedback_wave_finale_test.gd` ; captures
  `production/qa/evidence/vibrations-2026-12-10/`, `fin-de-vague-2026-12-10/`. Non testé manette en main.
- 2026-12-10 (Claude, audit AAA constat 16, 2e passe après la planche de la PR 304) : **zones au sol, deuxième
  passe**. Acide : liquide vivant (bord rongé `acid_bite`, bulles qui gonflent puis crèvent avec un éclair, veines et
  scintillements, ménisque et écume, anneau de sol attaqué), couche `gerbes` (projections continues), vapeur verte plus
  dense. Foudre après l'éclat : résidu sombre net, fissures fines en étoile (`crack_count`, `crack_width_m`) qui
  crépitent, arcs rares. Foudre en charge : l'effet naissait dans `_ready` de `hazard.gd`, avant que l'appelant pose la
  position, donc au centre de l'arène (l'« arc géant » vers la caméra) ; il naît maintenant à la première image
  physique, et les arcs restent dans l'anneau (`ring` 0,15-0,6). Feu : deux couches de flammes (cœur haut `tall` 1,9,
  langues du bord), hauteur tirée au hasard (`tall_jitter`) et balancement (`sway`) ; air qui tremble plus fort
  (`distortion` 0,02, `ripple`, `fog_disabled`). `fx_telegraph_decal.gdshader` passe en `fog_disabled` (utilisé
  seulement par `src/vfx/telegraph_decal.gd`, aucune scène). Pire cas 8 × 55 = 440 particules (budget 450).
  Régression testée (`test_lightning_charge_is_born_where_the_caller_places_the_zone`, vue rouge sur l'ancien code).
  Preuves : `production/qa/evidence/vfx-aaa-zones-v2-2026-12-10/`. data_version 182.
- 2026-12-10 (Claude, audit AAA constat 11, fin) : **objets ramassés dans un fil discret à gauche**, au-dessus des
  offres en réserve, au lieu des bandeaux du haut-centre (« PUISSANCE BRUTE », « ÉRUPTION ARDENTE » empilés en combat).
  Une ligne par objet (nom à la couleur de rareté, effet dessous, plaque sombre), 3 au plus, 3 s chacune ; le fil
  attend pendant une pause. Nouveau `src/ui/hud_pickup_feed.gd`, branché dans `hud.gd > _on_item_added` ; réglages
  `hud.json > pickup_feed` ; `data_version` 185. Les vagues, événements, boss et transformations restent dans le
  bandeau. Tests `tests/unit/ui/hud_pickup_feed_test.gd` (3 cas) et `hud_announce_test.gd` (ramassage hors bandeau, à
  gauche). Captures (`tools/qa/capture_texte_objet.gd`, Radôme) : `production/qa/evidence/fil-objets-2026-12-10/`
  (1600×900 avant/après, 1280×720). Constat 11 clos.
- 2026-12-10 (Claude, audit AAA constat 26, stabilité) : suite complète relue pour ses erreurs moteur (3 254 cas verts,
  19 min). Corrigé en partie : `hud_extra.gd` passe le boss à `_boss_died` par `weakref` (un boss libéré juste après sa
  mort faisait échouer l'appel différé, carte de mort jamais traitée) ; `hud_gates.gd` n'appelle plus
  `unproject_position` sur une porte derrière la caméra. Test : `tests/integration/ui/hud_stability_test.gd`. Restent,
  sans effet en partie : « material is null » (rendu factice du mode sans écran), get_node hors arbre dans
  `feedback_service.gd` (signalé au fil game feel) et `health_bar_3d.gd` hors arbre dans un test.
- 2026-12-10 (Claude, audit AAA constat 11, suite de #274) : **6 chiffres de dégâts au plus à l'écran, les plus gros
  gardés.** Un nouveau chiffre plus gros que le plus petit affiché le remplace (fondu 0,08 s), sinon il n'apparaît pas ;
  la cible garde son regroupement, donc ses coups suivants s'additionnent et peuvent reprendre une place.
  `DamageNumberModel.cap_slot`, `feedback_service.gd > _make_room_for_number`, réglages `feedback.json > numbers >
  max_on_screen` (6) et `evict_fade_s` ; `data_version` 184. Test `tests/unit/feedback/damage_number_count_cap_test.gd`
  (6 cas, vu échouer sans plafond). Capture du combo de l'audit (`tools/qa/capture_melee_heros.gd`) : 15 chiffres → 6,
  `production/qa/evidence/chiffres-6-max-2026-12-10/`. Reste du constat 11 : objets ramassés hors du bandeau du haut.
- 2026-12-10 (Claude, fil « Ajouter un accès test aux boss », demande de Juan David) : **mode Entraînement** façon
  Practice Tool, pour voir les boss sans jouer 20 manches. **Éditeur Godot seulement** (`OS.has_feature("editor")`,
  `src/gameplay/match/practice_rules.gd`) : jamais dans un export, debug ou release. Accueil → « Entraînement (test des
  boss) » (ligne à part sous Hub / Cour / Crédits) → arène de la carte choisie, sans vagues ni mutateurs, 999 vies.
  **F1** ouvre le panneau (`src/ui/practice_panel.gd`, le jeu continue derrière) : invoquer Contremaître, Mère-Crachat,
  Grand Recycleur ou Astrarique (PV et dégâts normaux, `wave_manager.gd > practice_spawn_boss`), retirer le boss,
  invincible (`hub_mode` : invulnérable + ultime rechargé), dégâts ×1/×3/×10 et recharges rapides (modificateurs du
  bloc de stats, source `practice`), +1 niveau (offre de niveau normale). Fin de partie non inscrite au profil
  (`MatchServer.practice`), pas de suspension. Aucune donnée ni règle de combat touchée. Tests
  `tests/unit/match/practice_rules_test.gd`, `tests/integration/match/practice_mode_test.gd` ; captures
  `tools/qa/capture_entrainement.gd` → `production/qa/evidence/entrainement-2026-12-10/`.
- 2026-12-10 (Claude, fil « Continuer l'audit AAA restant », constat 25, suite) : **`loot_items.json`** : 7 champs de doc
  ramenés à une ligne, ancien texte dans `design/gdd/objets-et-raretes.md` (« Historique des réglages ») ; aucune valeur
  ne change ; `doc_fields_test.gd` couvre le fichier. Reste : blocs `lighting_*` et `arena_grade.json` (après la PR 309).
- 2026-12-09 (Claude, audit AAA constat 8, lot 1) : **légendaires génériques qui changent le jeu** : les 6 légendaires
  de famille deviennent Lame du Carnage (victimes qui explosent), Lame-tempête (onde tranchante tous les 6 coups),
  Cœur de titan (onde qui soigne sous 35 % de PV), Carapace d'épines (renvoi + étourdissement au contact), Catalyseur
  (3 attaques qui explosent après la compétence), Pas de foudre (dash qui foudroie et étourdit). Stats réduites de
  moitié, effet de 4 points. Code `src/gameplay/items/item_behaviors.gd` (branché dans `player.gd`), valeurs
  `loot_items.json > special_params`, GDD Objets & raretés R16, data_version 183. Tests
  `tests/unit/items/item_behaviors_test.gd`, `tests/integration/items/item_behaviors_combat_test.gd`. Captures
  `tools/qa/capture_objets_comportement.gd` → `production/qa/evidence/objets-comportement-2026-12-09/`. Suite : lot 2
  (épiques génériques), lot 3 (super rares), synergies nommées. Non joué à la main.
- 2026-12-10 (Claude, audit AAA constat 16, portails AAA ; retour de Juan David « même le portail d'apparition est
  trop primaire ») : **déchirures de vague et portail de la Faille refaits en couches** (`src/vfx/aaa/fx_portal.gd`).
  Couches : distorsion de l'espace (relit l'écran, réfraction colorée), fente (fissure incandescente qui court dans
  l'air puis se déchire, bords irréguliers, filet blanc-chaud, langues de lumière, vide intérieur aspiré, éclairs
  internes ; vortex tournant pour la Faille), grande lueur, sol brûlé fendu de veines qui pulsent (cercle de runes
  tournant sous la Faille), traits aspirés, braises, lumière qui pulse et éclaire le sol. Chaque ennemi né à moins de
  `spawn_radius` m d'une porte (groupe `enemy`, donc aussi chez l'invité) : flash, gerbe éjectée vers l'arène, onde au
  sol, pic de lumière. Fermeture : la fente se résorbe puis implose ; le portail de la Faille se résorbe sur place
  quand son point d'intérêt disparaît (`FxPortal.release`, hôte et invité). Mode photosensible : pas d'éclairs, éclats
  réduits, un flash au plus toutes les 0,34 s. Shaders `fx_portal_{rift,distort,ground,sprite,mote}.gdshader`
  (l'ancien `fx_wave_tear.gdshader` est supprimé ; l'arche reste pour `look.style` = "arch"). Textures : Kenney
  Particle Pack (CC0, via OpenGameArt ; `assets/vfx/textures/kenney/LICENSE.txt`) et `fx_cracks.png`
  (`tools/vfx/gen_portal_textures.py`). Réglages : `arena_waves.json > gates > look > fx` et `> rift > look`
  (décisions gardées : 4 portes au plus, déchirures temporaires, Faille violette, un son par groupe).
  `data_version` 178. Tests : `tests/unit/vfx/fx_portal_test.gd` (8 cas), `wave_gates_flow_test` attend l'implosion.
  Preuves Vulkan (lavapipe) avant/après : `production/qa/evidence/vfx-aaa-portails-2026-12-10/` (`avant-*`, `apres-*`,
  planche `planche-avant-apres.jpg`), tutoriel (`tuto-*`) et invité en coop (`invite-*`, OpenGL) ; capture
  `tools/qa/capture_portails_aaa.gd` et `capture_portails_invite.gd`. Reste à juger en jeu : intensité de la
  distorsion en mouvement, lisibilité de 4 portes + Faille dans une grosse vague, vortex `rift_swirl` (réduit à 0,55).
- 2026-12-10 (Claude, audit AAA constat 16, retour de Juan David « la flaque feu n'est pas bien ») : **zones au sol
  et coups d'élément refaits en couches**. Nouveau module `src/vfx/aaa/fx_ground_zone.gd`, posé par `hazard.gd` à
  côté de la zone (nœud du groupe `fx`, marqué `fx_local`, jamais répliqué ; le genre vient de la couleur, donc
  l'invité joue le même effet) : (1) sol peint `fx_zone_ground.gdshader` — feu : sol carbonisé, veines de lave qui
  pulsent, bord qui brûle, brûlure étoilée qui déborde ; foudre : anneau de runes et arcs qui rampent pendant la
  charge, éclat, brûlure bleu-noir qui crépite puis s'éteint ; acide : bain sombre, bulles qui gonflent et crèvent,
  ménisque vert vif ; naissance (la zone s'étend, chauffée à blanc) et fin (refroidit, s'évapore, se dissout) ;
  (2) particules continues `fx_zone_particle.gdshader` (flammes peintes tordues par un bruit, braises étirées,
  arcs, bulles) et `fx_zone_smoke.gdshader` (fumée éclairée par dessous) ; (3) lumière qui vacille ; (4) air qui
  tremble au-dessus du feu (`fx_zone_haze.gdshader`, qualité haute). Le disque de télégraphe reste pendant
  l'avertissement et s'efface quand la flaque brûle (le bord qui brûle marque le danger). Flaques d'acide sombres de
  la Mère-Crachat reconnues par `zones > alias_colors`. Coups de foudre / feu / Faille : recettes en 4-5 couches
  (toile d'arcs, éclairs, étoile, anneau, étincelles ; éclat de feu, langues de flamme, braises, fumée ; vortex,
  étoile, volutes, onde au sol). Textures : **Particle Pack de Kenney, CC0** (OpenGameArt ; sources sous
  `assets/vfx/textures_cc0/kenney_particle_pack/`, ignorées par Godot, crédit `assets/vfx/CREDITS.md`) → atlas
  `assets/vfx/zones/` et planches `arc_web`, `flame_tongue` par `python3 tools/vfx/build_zone_textures.py`.
  `fx_flipbook_add.gdshader` passe en `fog_disabled` (le brouillard s'ajoutait aux mélanges additifs). Budget :
  `zones > max_rich` 8 zones avec particules (au plus 54 chacune, test ≤ 450), `max_lights` 4, réservoir des
  planches inchangé (682 ≤ 700) ; qualité basse : couches optionnelles et air qui tremble retirés ; mode
  photosensible : arcs adoucis, éclats ×0,4. Réglages : `feedback.json > zones` (nouveau), `flipbooks > sheets /
  effects` ; data_version 178. Test : `tests/unit/vfx/fx_ground_zone_test.gd` (11 cas) et `fx_flipbooks_elements_test`
  mis à jour. Preuves (Vulkan logiciel, caméra de jeu, 5 ennemis) : `production/qa/evidence/vfx-aaa-zones-2026-12-10/`
  (`tools/qa/capture_vfx_zones.gd`). **Attention captures** : le `settings.cfg` de la machine garde
  `colorblind_mode = tritanopia` (feu rose, foudre blanche : les preuves de la PR 303 en souffrent) ; le script de
  capture force « none » sans enregistrer. Reste à juger en jeu : densité des flammes avec 6-8 flaques, lumière des
  zones sur l'éclairage des arènes, lisibilité du bord de la flaque sous la mêlée ; le télégraphe partagé
  (`fx_telegraph_decal`) n'a pas été touché.
- 2026-12-10 (Claude, fil « Continuer l'audit AAA restant », constat 25, suite) : **`bosses.json` et `enemies.json`**
  ramenés à des notes d'une ligne (18,1 → 13,0 Ko et 8,6 → 5,7 Ko) ; ancien texte tel quel dans `design/gdd/boss-scriptes.md`
  et `design/gdd/ia-ennemie.md` (« Historique des réglages »). Aucune valeur ne change. `doc_fields_test.gd` couvre ces
  deux fichiers. Reste : `loot_items.json` (après la PR 283) et les blocs `lighting_*` (constat 6, en cours dans ce fil).
- 2026-12-09 (Claude, fil « Vérifier le squelette du robot », demande de Juan David) : **modèle Tripo « robot
  steampunk » corrigé pour le Contremaître** (le boss au grappin ; ses attaques seront revues ensuite).
  `assets/models/bosses/bos_contremaitre_robot.glb` (script `tools/blender/fix_contremaitre_robot.py`, brut dans
  /mnt/project-files/robot-steampunk/) : poids des doigts reportés sur les mains (le marteau et la chaîne ne se
  tordent plus), 5 os de chaîne `chaine_1`..`crochet` sous `mixamorig_LeftHand`, pièces de métal rigides, hauteur
  2,988 m = ancien GLB (×2,1 en jeu), textures 2K JPEG (31 → 4,7 Mo). Chaîne physique :
  `src/gameplay/bosses/chaine_vivante.gd` (SpringBoneSimulator3D, repère du monde, capsules de jambe), réglages
  `bosses.json > contremaitre > chaine_vivante`. **Pas encore branché** : `model.scene` reste
  `bos_contremaitre_rig.glb`, le robot n'a aucun clip (à recibler : idle, move, windup/attack hook, pilon, chain,
  furnace, death…). Test `tests/unit/bosses/chaine_vivante_test.gd` ; captures
  `tools/qa/capture_chaine_robot.gd` → `production/qa/evidence/chaine-robot-2026-12-09/`.
- 2026-12-10 (Claude, audit AAA constat 24, partie 2, partiel) : **`player.gd` encore allégé, sans changement de
  comportement**, de 3 199 à 2 589 lignes (−610). Six modules sans nœud (RefCounted, créés avec le héros : les relais
  marchent avant `_ready`, l'arbre du héros ne change pas ; l'état reste sur le héros, lu et écrit par `_h`) dans
  `src/gameplay/player/` : `hero_ultimate.gd` (charge par les coups, refus, départ, Tempête, Ressac d'acier),
  `hero_emprise.gd` (marques, arrachage, éclat, touches de lame), `hero_skill.gd` (lancer, rappel, Moulinet-Lame, Estoc
  chargé armé, rattrapage, invite et recharge du HUD, garde d'entraînement de Brèche), `hero_hurt.gd` (profil de
  Combat, multiplicateur, Mur d'acier, esquive lue, Second souffle, riposte, mort), `hero_items.gd` (prise d'objet,
  transformations, copie sur réplique, Bastion), `hero_sheet.gd` (réglages du contrôleur, fiche du héros, touches de
  secours). Code déplacé tel quel ; 31 relais d'une ligne gardés dans `player.gd` (mêmes noms, mêmes signatures, mêmes
  connexions aux signaux de Combat). Laissés en place pour ne pas entrer en conflit avec la PR 283 (objets) :
  attaque de base, ruées et dash, `on_damage`, `on_enemy_killed`, déclarations d'état (la PR 283 garde un seul conflit
  avec main, déjà présent avant, sur les `const` du haut du fichier : vérifié par `git merge-tree`). Aucune donnée
  touchée. Test `tests/unit/player/player_split_test.gd` (+6 cas) ; les tests qui lisent le source de `player.gd`
  (`ground_hit_test`, `enemy_sound_identity_test`, `end_recap_model_test`, `input_frame_test`) lisent aussi les
  nouveaux modules. Suite rapide : 2 103 cas verts ; intégration heroes, net, coop, combat, controller, roster_combat,
  match_server, hub, forge_shop : 586 cas verts. Aucune capture (refactor pur, rien de
  visible ne change). Reste pour une partie 3 (cible 1 500 lignes) : attaque de base et ruées (≈ 600 lignes, après la
  PR 283), `on_damage` et réactions aux kills, arrivée et réapparition (≈ 80), répliques réseau (≈ 70), XP.
- 2026-12-10 (Claude, audit AAA constat 16, suite de la PR 292) : **les 4 planches orphelines branchées** (`lightning_bolt`,
  `lightning_ring`, `flame_lick`, `rift_swirl`). (1) Coups du héros typés : `Feedback._impact` ajoute par-dessus l'impact
  l'effet de l'élément (`flipbooks > element_effects` : foudre → éclair + anneau bleus, feu → langues de flamme
  orange, Faille → vortex violet ; effets du héros, estompés devant lui). (2) Zones au sol (`hazard.gd`) : explosion de
  l'affixe Instable → anneau et arcs bleus ; flaque de l'Incendiaire → flammes relancées toutes les `zone_refresh_s` sur
  un anneau au sol. Choix par la COULEUR de la zone (`DangerPalette.role_of`, `flipbooks > zone_effects`) : elle est
  répliquée chez l'invité, le type de dégâts ne l'est pas ; flaques vertes de la Mère-Crachat : rien. (3) Portail de la
  Faille (`RiftDirector.portal_visual`, aussi tutoriel et invité) : vortex en boucle (`FxFlipbooks.attach_loop`,
  `flipbooks > loops > rift_portal`). Tout passe par `fx_flipbooks.gd` et `FxFreeze` (gel pendant l'arrêt sur image).
  Nouvelle clé de couche `ring` (naissance sur un anneau au sol). `rift_swirl > amount` 1 → 2. `data_version` 176.
  Test `tests/unit/vfx/fx_flipbooks_elements_test.gd` (8 cas, dont « aucune planche orpheline ») ; budget des
  particules compte les boucles. Capture `tools/qa/capture_flipbooks_elements.gd`, preuves
  `production/qa/evidence/flipbooks-elements-2026-12-10/` (OpenGL). Reste à juger en jeu : densité des flammes de
  Sévère (une flamme par coup), lisibilité des arcs de l'Instable dans une grosse vague, vortex du portail sous Vulkan.
  Non branché : la chaîne d'éclairs du héros passe déjà par l'impact de foudre (aucune retouche de `player.gd`).
- 2026-12-10 (Claude, audit AAA constat 25, suite) : **champs de doc des JSON restants ramenés à une note d'une ligne**
  (≤ 300 caractères), même méthode que les PR 297 et 300. Fichiers : `arena_maps`, `arena_layout`, `arena_radome`,
  `alpha`, `currencies`, `events`, `forge`, `hero_controller`, `meta`, `mutators`, `stats`, `tutorial`, `heroes/roles`
  (68,6 → 54,0 Ko). L'ancien texte est déplacé tel quel dans le GDD concerné, section « Historique des réglages de … »
  (arène procédurale, menus et hub, monnaies, événements, artisanat, contrôleur du héros, méta-progression, mutateurs,
  stats, tutoriel, héros et compétences). Aucune valeur de jeu ne change ; `data_version` +1. Test :
  `tests/unit/data/doc_fields_test.gd` étendu à ces fichiers. Laissés : les blocs `lighting_*` d'`arena_layout.json` et
  `arena_grade.json` (constat 6, autre fil), `bosses.json` et `enemies*.json` (en pause), `loot_items.json` (PR 283).
- 2026-12-10 (Claude, audit AAA constat 25, suite) : **même méthode pour huit fichiers de plus**. Champs `_doc` / `_<clé>`
  réduits à une ligne (ce que c'est, unité, sens) dans `assets/data/heroes/{fantassin,severe,breche,demain_9}.json`,
  `arena_waves.json`, `net.json`, `hud.json`, `arena_fonderie.json` ; ancien texte repris tel quel dans
  `design/gdd/heros-et-competences.md` (4 sections), `vagues-et-apparitions.md`, `multijoueur-pve.md`, `hud-de-combat.md`
  et `arene-procedurale.md`, section « Historique des réglages de `<fichier>.json` ». Tailles (octets) : fantassin
  29 254 -> 19 564, severe 29 239 -> 21 923, breche 25 467 -> 18 466, demain_9 19 101 -> 13 416, arena_waves 17 671 ->
  10 369, net 11 516 -> 6 560, hud 11 994 -> 8 011, arena_fonderie 10 731 -> 5 077 (total 154 973 -> 103 386). Aucune valeur
  de réglage changée (comparaison des clés sans `_` par script) ; aucun code ni test ne lit ces clés `_` (grep des 51 noms ;
  les `_doc` des tests sont synthétiques). `doc_fields_test.gd` étendu à ces fichiers. data_version 175. Non touchés :
  `arena_grade`, `loot_items`, `bosses`, `enemies`, et `arena_maps` / autres fichiers restants.
- 2026-12-10 (Claude, audit AAA constat 24, partiel : 3 extraits sur la cible) : **`player.gd` découpé, sans changement
  de comportement**, de 3 796 à 3 199 lignes (−597). Trois nœuds enfants créés avec le héros (les relais marchent avant
  `_ready`, nettoyés s'il est libéré hors de l'arbre) : `src/gameplay/player/hero_camera.gd` (« HeroCamera » : bras,
  épaule, champ de vision du dash et plan d'ultime, secousse et kick, aide de mêlée, visée au centre de l'écran),
  `hero_hit_present.gd` (« HeroHitPresent » : épée et rallonge d'énergie, auras des armes, arcs et entailles du coup),
  `hero_prediction.gd` (« HeroPrediction » : pas prédits, rejeu, accusés de l'hôte, correction douce, contact prédit).
  Code déplacé tel quel, mêmes appels aux mêmes endroits du pas, tweens et effets toujours créés sur le héros. Relais
  fins gardés dans `player.gd` pour les autres fichiers, tests, outils et PR ouvertes (`add_shake`, `add_kick`,
  `set_camera_assist`, `_rotate_camera`, `_update_camera`, `_pulse_sword`, `_show_sword_arc`, `enable_prediction`,
  `queue_net_ack`, `predicted_contact`, propriétés `_shake`, `_base_fov`, `camera_*`, `_sword_mesh`, `_tick_budget`…).
  Aucune donnée touchée. Test `tests/unit/player/player_split_test.gd` (5 cas). Intégration controller, coop,
  heroes, net, combat, match, aim_cursor, roster_combat : verte avant et après chaque extrait (le bruit « p.d == 0 » de `aim_cursor_test` existe aussi sans la découpe, 1 passage sur 3). Preuves
  `production/qa/evidence/player-decoupe-2026-12-09/` (`planche-avant-apres.jpg` : combat de l'audit
  rejoué par `tools/qa/capture_melee_heros.gd`, OpenGL ; même cadrage, mêmes dégâts et PV, mesures de visibilité
  identiques dans `avant/` et `apres/` ; seules les particules en temps réel diffèrent). Suite rapide après fusion de
  main : 2 094 cas verts ; intégration (+ arena_combat, fonderie_layout) 583 cas verts. Pour
  atteindre 1 500 lignes, il resterait à sortir : ultime (≈ 190 lignes), passif Emprise (≈ 110), compétence et lames
  (≈ 220), dégâts reçus et esquive lue (≈ 160), attaque et ruées (≈ 600, le cœur du combat, touché par la PR 283),
  objets et transformations (≈ 120), fiche du héros et touches (≈ 90).
- 2026-12-10 (Claude, audit AAA constat 25) : **données moins chargées de prose**. Les champs `_doc` / `_<clé>` de
  `assets/data/feedback.json` (55,9 Ko -> 30,2 Ko, notes 32,5 Ko -> 6,8 Ko) et `audio.json` (38,1 Ko -> 34,9 Ko : seules
  5 Ko de notes, le reste est de la donnée) tiennent en une ligne par réglage (ce que c'est, unité, sens). L'ancien texte
  (dates, audits, PR, « avant : … ») est repris tel quel dans `design/gdd/feedback-et-juice.md` et
  `design/gdd/sons-et-musique.md`, section « Historique des réglages » (une entrée par champ, chemin JSON puis texte).
  Aucune valeur de réglage changée (clés sans `_` comparées avant/après par script). Aucun code ne lit ces clés sauf
  `_doc_voix` (gardée, `audio_bus_mix_test`). Test `tests/unit/data/doc_fields_test.gd` : aucun champ `_…` > 300 caractères
  ni multi-lignes, total borné. data_version 174. Reste : autres gros fichiers (`arena_waves` 10 Ko de notes, `bosses`,
  `heroes/*`, `net`, `hud`) non traités ; `loot_items`, `arena_grade` et les héros sont aux mains d'autres fils.
- 2026-12-10 (Claude, audit AAA constat 9 : animations du héros, Sévère, Demain-9, Brèche) : **un clip dédié par
  pièce du kit, joué à vitesse 1**, pour les trois héros du roster (modèles Tripo, `roster_animator.gd`). Outil
  généralisé : `tools/art/fabriquer_kit_heros.gd` (remplace `fabriquer_kit_fantassin.gd` ; le kit du Fantassin sort
  identique octet pour octet) avec une table par héros (tranches, tenues, moment d'impact mesuré ou imposé, démarrage/
  arrêt). `recibler_ual_fantassin.gd --cible=` recible la UAL directement sur le squelette Mixamo (corrigé : héros à
  l'envers quand les axes avant étaient opposés). Kits : `assets/animations/{severe,demain_9,breche}_tripo_kit.res`.
  Avant : clips accélérés ×2,9 à ×6,6 (Brèche compétence ×6,58, Demain coup 1 ×4,62, Sévère compétence ×5,26), après :
  1,00 partout. Les coups de pied de Demain-9 (Mixamo étirés à 1 s) retrouvent leur vitesse d'origine. **Locomotion et
  réactions** comme le Fantassin : démarrage/arrêt de course, impulsion et réception (`landed`), coup reçu par
  direction (`hurt` + `hero_flinch.gd`), gros coup, mort à vitesse 1, fin de geste coupée au mouvement. Réglages :
  `{severe,demain_9,breche}.json > poses > kit` (data_version 173). Identités gardées : robe de Sévère portée par le
  tronc (aucun clip UAL pour elle), Demain-9 court au sol, Brèche bouclier (garde `Sword_Block`, marche bouclier
  levé). Fenêtres de dégâts et timings inchangés. Test : `tests/unit/player/roster_kit_clips_test.gd` (chaque moment a
  son clip, pas de doublon, vitesse 1, impact dans la fenêtre, coup reçu, pieds jamais sous le sol, héros debout à
  l'image 0 — vu échouer avec l'ancien reciblage) ; `roster_combat_test.gd` mis à jour. Outils de preuve généralisés :
  `tools/qa/capture_animations_heros.gd hero=<id>`, `tools/qa/capture_kit_heros_jeu.gd` (ex-`capture_kit_fantassin_jeu`).
  Preuves : `production/qa/evidence/animations-heros-2026-12-10/`. **À juger en jeu** : ultime de Brèche (estoc qui
  tord le buste), Poussée des remparts de Brèche (peu ample), coup 3 de Brèche faible, roulade de Demain-9 (coupée en
  plein tour), coups reçus de Sévère peu amples, course de Brèche bouclier levé. **Reste** : pas latéraux (non décidé).
- 2026-12-10 (Claude, audit AAA constats 3 et 16) : **outil de mesure de couverture fiabilisé**
  (`tools/qa/mesure_couverture_heros.gd`, `tools/qa/coverage_rules.gd`). Cause des « 50 à 62 % » de « attaque après dash » :
  le héros derrière un Tank translucide (PR 290) ; la différence avec/sans effets comptait la lumière/le liseré/le chiffre
  vus sur le Tank et les pixels qui bougent seuls (92 à 176 px instables). Correctif : temps figé (`Engine.time_scale`),
  second rendu `m0b` pour écarter les pixels instables, rendu `mf1` (sans ennemis, effets visibles) : un effet ne compte que
  s'il est peint sur le héros. Groupes mesurés dès 5 %, argument 3 = repasse d'une seule capture. Test :
  `tests/unit/qa/coverage_rules_test.gd` (+2, 7 verts). Mesure Fantassin (Vulkan logiciel, `main` sans la PR 292, non
  fusionnée) : pire image 13 % (dash, traîne), « attaque après dash » 7,6 / 6,3 / 6,0 % sur 3 passages (ancienne règle
  56 %) : **le héros n'est couvert à plus de 50 % sur aucune image**. Visible 53 % sur « attaque après dash ».
  Rapport : `production/qa/lisibilite/couverture-fantassin-2026-12-10.md`. Rien ne change en jeu. Reste : refaire la mesure
  après fusion de la PR 292 ; mesurer les 3 autres héros.
- 2026-12-10 (Claude, audit AAA constat 16) : **bibliothèque de planches animées pour les effets**. 17 planches 8×8
  (`assets/vfx/flipbooks/*.png` : fumées, feu, flamme en boucle, poussière, éclairs, étincelles, éclat, entaille,
  onde de choc, orbe et vortex de Faille en boucle, volutes, éclatement de corps, braises), toutes calculées par
  `python3 tools/vfx/gen_flipbooks.py` (aucune image tierce, donc pas de CREDITS ; graine fixe). Niveaux de gris
  (R chaleur, G ordre d'érosion, A densité) teintés par un shader commun à érosion de l'alpha
  (`assets/shaders/fx_flipbook.gdshaderinc`, variantes `_add` / `_mix`). Code `src/vfx/aaa/fx_flipbooks.gd` (réservoir
  d'émetteurs par planche), branché sur les six effets : coup et finisher (`hit_impact.gd`, l'éclat de planche remplace
  l'éclat fixe), mort d'ennemi (`feedback_service.gd > _on_killed`), dash de tous les héros (`dash_trail.gd`), orbe
  ennemie (`projectile.gd`, cœur en boucle + traînée), explosion du Pétard (`Fx.explosion`, une ligne dans
  `petard.gd`). Aucun modèle ni scène d'ennemi/boss touché. **Gel** : `src/vfx/aaa/fx_freeze.gd` met
  `speed_scale = 0` sur les particules vivantes (planches, gerbes FxBursts, orbes) pendant l'arrêt sur image ; l'effet
  du coup qui gèle joue quand même. Réglages `feedback.json > flipbooks` et `hitstop_freeze > particles`
  (`flipbooks > enabled: false` = ancien rendu), data_version 172. Budget : 2 à 12 particules par effet, 624 au pire
  (réservoirs pleins + 24 orbes), ≈ 8,7 Mio de mémoire vidéo (S3TC/BPTC avec mipmaps). Dash : couches sous 0,9 m
  (≤ 50 % du héros). Tests `tests/unit/vfx/fx_flipbooks_test.gd` (12 cas ; le gel vu en échec sans le branchement),
  `crit_flash_test.gd` adapté (plafonds du point 36 appliqués à l'éclat de planche). Preuves
  `production/qa/evidence/vfx-planches-2026-12-09/` (`tools/qa/capture_flipbooks.gd`, Vulkan logiciel ;
  `planche-avant-apres.jpg`, et `7-gel-a/b` : explosion figée pendant le gel). Couverture du Fantassin par ses propres
  effets (`tools/qa/mesure_couverture_heros.gd`, Vulkan) : les effets du héros (`flipbooks > hero_effects`)
  s'effacent entre la caméra et lui (`hero_cover > fade / radius_m`, `FxFlipbooks.set_hero`). Mesures après rebase
  sur la PR 290 : toutes les images ≤ 12,5 % sauf « attaque après dash », déjà à **50,6 % sans les planches**
  (`couverture-fantassin-sans-planches.md`) et 54 à 62 % avec (trois passages : le bruit d'un passage à l'autre est
  de ±5 points ; avec le fondu, le groupe des planches seul tombe de 67 % à 33 %). Sur cette image, un seul
  `Label3D` affiché seul donne déjà 71 à 78 % : la mesure n'y est pas fiable (héros dans un Tank estompé).
  Avant la PR 290 : 17,5 %. Note : `amount_ratio` d'un GPUParticles3D tire les
  particules au hasard (une gerbe de 3 sur 6 en donnait de 0 à 6) ; FxFlipbooks fixe donc `amount` par émetteur,
  FxBursts garde l'ancien procédé (nombre d'étincelles variable). Reste à juger
  en jeu : tailles et durées (fumées de mort, explosion), lisibilité dans une grosse mêlée ; planches prêtes mais pas
  encore branchées : éclairs (`lightning_*`), flamme (`flame_lick`), vortex (`rift_swirl`) pour les kits.
- 2026-12-10 (Claude, audit AAA constat 5, partie héros et planche ; ennemis, boss et arènes hors champ) :
  **planche de direction artistique** en une page (`design/art/planche-direction.md`, image
  `production/qa/evidence/direction-artistique-2026-12-09/planche-direction.jpg`, `tools/art/planche_direction.py`) :
  palette (monde désaturé, lueurs en bordure, réservées), matières, réalisme / peinture 70 / 30, proportions, accent
  par héros, silhouette sur fond sombre ; art bible § 0 et § 5 à jour. **Liseré d'accent** : contre-jour à la couleur
  du héros qui n'éclaire que son modèle (calque de rendu 12, `light_cull_mask`, pas de brouillard), `src/vfx/hero_accent.gd`,
  posé dans `player.gd > _ready` ; réglages `feedback.json > hero_accent` (énergie 5, recul 2,5 m, hauteur 1,8 m) et
  `heroes/<id>.json > look > accent / accent_energy` : Fantassin turquoise `#40F2D9`, Brèche lilas pâle `#B9A0F0`,
  Sévère cuivre rosé `#EDAA8A`, Demain-9 argent froid `#DCE6F5` (aucun n'a la teinte ET la saturation d'une couleur
  réservée). **Matières des 4 héros Tripo harmonisées** (`toon.gd` : `tint`, `saturation` de l'albédo relue et
  resaturée une fois par texture, `roughness_scale` / `metallic_scale` des cartes cuites ; `look` de chaque héros).
  **Plus d'« ESSAI »** : `tripo_swap.gd` documente la version retenue, interrupteur `USE_TRIPO_MODEL` ; `hero_roster.gd`
  idem. data_version 171. Test `tests/unit/vfx/hero_accent_test.gd` (15 cas), `toon_glow_test.gd` étendu ; suite rapide
  2 034 cas verts. Preuves (Vulkan logiciel, la Cour) : `planche-heros-avant-apres.jpg`, mesure
  `mesure-reperage.md` (`tools/qa/mesure_reperage_heros.py` : contraste du bord monte sur 7 captures sur 8, Fantassin
  +0,3 à +0,5). À juger en jeu : force du liseré sur le PC (énergie, Fonderie et Radôme), Sévère moins rouge et
  Demain-9 moins vert acide (saturation 0,75 / 0,6), les héros des menus (`hero_stage.gd`) ne passent pas par `Toon`.
- 2026-12-10 (Claude, audit AAA constat 9 : animations du héros, Fantassin) : **un clip dédié par pièce du kit, joué à
  vitesse 1**, sur le modèle Tripo (en jeu). Coup 1/2/finisher, Estoc chargé (tenue + fente), Lame montante, Moulinet,
  attaque en dash, Lame boomerang, dash : tranches de la Universal Animation Library 1 et 2 de Quaternius (CC0,
  téléchargées sur opengameart.org), reciblées (`tools/art/recibler_ual_fantassin.gd`, rendues sur place : la racine
  qui avance est retirée), tranchées à la durée du coup en jeu et mesurées (moment d'impact = pointe d'épée la plus
  rapide, méta `impact`) par `tools/art/fabriquer_kit_fantassin.gd`, cuites par `cuire_animations_tripo.gd -- kit`
  (`assets/animations/fantassin{,_tripo}_kit.res`). Avant : clips Mixamo accélérés ×2,6 à ×6,2, estoc chargé = coup 1
  figé, Lame montante = coup 2, dash-attaque = coup 1. **Locomotion** : démarrage et arrêt de course (composés : garde ↔
  course, buste penché, genoux fléchis ; la course reprend au même instant du cycle), impulsion et réception de saut
  (`landed`, seulement si la chute dépasse `land_min_fall_speed`, brève si le héros court). **Coup reçu** : nouveau
  signal `player.hurt(origin, knockback)` ; coup de face (`Hit_Chest`) + `src/gameplay/player/hero_flinch.gd`
  (SkeletonModifier3D, « additif » sans AnimationTree : buste, poitrine et cou penchent à l'opposé de l'attaquant, de
  face, de dos ou de côté) ; gros recul (≥ `heavy_knockback`) → garde brisée. La fin d'un geste au-delà de la durée du
  coup s'efface dès que le héros bouge (`tail_cancel`). Réglages : `fantassin.json > poses > kit` (data_version 170).
  Gel sur coup : `Feedback.hitstop` fige déjà tous les `AnimationMixer` du corps ; la réaction au coup lit ce gel et
  s'arrête aussi (testé). Fenêtres de dégâts et timings inchangés (présentation seulement ; l'impact du clip est calé
  sur le premier tick actif comme avant). Plongée : poses fabriquées `proc/plunge_*` déjà dédiées (le ralenti
  d'`attack_3` ne sert plus qu'à l'ancien modèle). Ultime : clip UAL déjà dédié, joué à 1 (au lieu de 0,89).
  Test : `tests/unit/player/fantassin_kit_clips_test.gd` (13 cas : chaque pièce a son clip, pas deux pièces sur le même,
  vitesse dans [0,9 ; 1,15], impact présent, réaction par direction, gel) ; vus échouer avec une vitesse 2 et avec
  l'ancien axe vertical. Preuves : `production/qa/evidence/animations-heros-2026-12-09/` (planches avant/après image par
  image, caméra de jeu avant/après). Outils : `tools/qa/capture_animations_heros.gd`, `capture_kit_heros_jeu.gd`,
  `legender_planche.py`. Crédits : `assets/animations/CREDITS-fantassin-posture.md`. **À juger en jeu** : poids des
  nouveaux coups (UAL plus « mannequin » que Mixamo), épée qui passe parfois derrière le corps (coups 1-2), réaction au
  coup (16°, peut-être à monter), démarrage/arrêt (glissement léger des pieds au démarrage). **Reste** : pas latéraux
  et virage (aucun clip CC0 de pas latéral avec épée ; le héros fait face à sa course, `hero_lean.gd` penche déjà dans
  les virages), Sévère / Demain-9 / Brèche (`roster_animator.gd`) pas encore traités.
- 2026-12-09 (Claude, squelettes des ennemis Tripo, option « mixte » choisie par Juan David) : **Faucheur, Tank au
  bouclier et Pétard Tripo riggés et branchés**. Script unique `tools/blender/rig_ennemis_tripo.py <id> --src <brut>`
  (bruts : `/mnt/project-files/ennemis-squelettes/bruts/`). Pétard (7 os) et Tank (13 os) : mêmes noms d'os que
  `build_enemies.py`, leurs clips sont repris tels quels ; pièces dures (une île = un os) ; bras droit du Tank baissé
  dans le repos. Faucheur : humanoïde Tripo gardé (65 os Mixamo + os `faux`), faux/épaulettes décollées du cou,
  haillons reportés sur le buste (repérés à la couleur), pagne surtout au bassin ; ses 6 clips sont reportés depuis
  `build_enemies.py` en rotations monde (bras en T abaissés de 72°). Tailles des anciens (2,0 / 2,13 / 1,09 m),
  6 000 triangles chacun (budget du test), textures 2K WEBP (le JPEG sRGB de Blender, avec profil ICC, n'est pas lu
  par Godot 4.7.2). Interrupteur `enemies.json > modeles_tripo > actif` (false = anciens modèles) ;
  `enemy_shapes.gd > TRIPO_MODELS / model_path`. PV, types et IA inchangés. data_version non relevé (l’empreinte de contenu change ; évite un conflit à chaque fusion). Preuves :
  `production/qa/evidence/ennemis-tripo-2026-12-09/` (`tools/qa/capture_ennemis_tripo.gd`). À valider au PC par
  Juan David : déformations en mouvement, matière du Faucheur (rose pâle sous le rendu peint), bouclier du Tank tenu
  sur le côté alors que le jeu le traite de face (`shield_half_angle`).
- 2026-12-09 (Claude, audit AAA constat 17 « texte en français seulement ») : **jeu jouable en anglais**.
  Nouveau `assets/i18n/en.po` (1356 entrées, mêmes clés que `fr.po` + textes de contenu), ajouté à
  `locale/translations`, `fallback` = en. Convention : les textes de contenu (JSON, modèles) ont le français pour
  msgid (fr.po msgstr identique). `src/core/loc.gd` : langue (auto = langue système, fr sinon en ; variable
  `BEST_SLAYER_LANG` ; les tests restent en français), traduction des champs texte des JSON au chargement
  (`GameData`, hors français = no-op ; `content_hash` inchangé), formats de nombres (virgule/point, « 12,0 % »/« 12.0% »).
  Réglage « Langue » (Auto/Français/English) dans Options > Jeu, sauvé dans `user://settings.cfg` (pas le profil) ;
  changer de langue recharge le menu/hub. Chaînes en dur routées par tr() : launch_model, hud_model, hud_sheet,
  levelup_*, wallet, transformations, item_database, training_dummy, etc. Noms propres français gardés (héros, lieux).
  Test : `tests/unit/i18n/i18n_catalog_test.gd` (parité des clés, aucune traduction vide, placeholders, JSON, littéraux
  de src/ui). Baseline `string_lint_baseline.json` abaissée. Preuves : `production/qa/evidence/anglais-2026-12-09/`.
  Reste à juger en jeu : qualité des traductions, textes d'arena.tscn/scènes de dev (Cour des Astres Morts) encore en
  français, en réseau les textes construits par l'hôte sont dans sa langue.
- 2026-12-09 (Claude, audit AAA constat 3, parties b, c, d ; la (a), distance de base et tangage, attend Juan David) :
  **le héros reste visible dans la mêlée**. (b) Recul en foule plus réactif : `feedback.json > hero_readability >
  camera_crowd` `start` 1.5 → 1.0, `rise_k` 2.5 → 6, `shoulder_center` 0.8 → 1.0, et `hold_s` 0.5 nouveau : la caméra
  attend 0,5 s avant de revenir (`HeroReadability.crowd_step`), une foule qui bat ne fait plus pomper le bras (sans
  maintien : ~15 cm de yo-yo à 2 Hz). (c) Fondu des ennemis devant le héros (`hero_occlusion.gd`, existait déjà) :
  « devant » se juge sur la face avant de l'ennemi (coin le plus proche de sa boîte, `is_occluder`,
  `occlusion.enemy_center_behind_m` 0.5) et plus sur son centre, un Tank large collé au héros ne s'effaçait jamais ;
  le scan est relancé dès que le héros a bougé de plus de `hero_readability.rescan_move_m` (0.75 m, `needs_scan`) au
  lieu d'attendre le prochain dixième de seconde (après un dash, le Tank restait opaque) ; `fade_in_k` 12 → 18 ; un
  ennemi en préparation d'attaque s'efface au plus de `windup_max_transparency` 0.45 (son liseré, passe additive
  `rim_flash`, n'est jamais touché ; les télégraphes au sol ne sont pas sous `Body`, jamais effacés). Coût : un ennemi
  dont le centre est derrière le héros est écarté sur une projection. Coop : seul le héros local de chaque client est
  dégagé (le scan ne vit que sur lui). (d) Barre de compétences au coin bas-droit (`hud.gd > ABILITY_BAR_*`, au-dessus
  des vies, nom de compétence et croissants de Sévère au-dessus, alignés à droite), plus sur les pieds du héros ; le
  message de sauvegarde (constat 20) remonte au-dessus (`save_indicator.gd`, -216 px). data_version 169.
  Mesure (`mesure_couverture_heros.gd`, Forward+ logiciel, 30 ennemis) : « attaque après dash » (Fantassin derrière un
  Tank) visible 28 % → 56 %, les autres 74 à 100 % (`production/qa/lisibilite/couverture-fantassin-c03-avant|apres.md`).
  Mais sur cette image, la couverture par ses propres effets passe 24 % → 52 % (seuil M1 : 50 %) : le héros, désormais
  visible, est recouvert par sa traîne de dash et ses gerbes, que le Tank cachait avant. Nouveau
  `tools/qa/capture_melee_heros.gd` (combat de l'audit rejoué, 9 images + mesure par points) ; planches dans
  `production/qa/evidence/heros-visible-melee-2026-12-09/`. Tests : `hero_occlusion_test.gd` (+9, dont le scan en
  scène vu échouer sur l'ancien test du centre), `hero_readability_test.gd` (+7, battement vu échouer sans maintien).
  À juger en jeu : sensation du recul plus vif (rise_k 6) et du héros recentré en mêlée ; fondu d'un Tank devant le
  héros (0,65) ; lecture à la manette de la barre au coin bas-droit.
- 2026-12-09 (Claude, audit AAA constat 15) : **sons propres des ennemis, ambiance par arène, voix branchées**.
  Prises CC0 d'OpenGameArt (licence vérifiée page par page ; rubberduck, JaggedStone, IgnasD, SketchMan3, StarNinjas,
  PagDev ; crédits `assets/audio/CREDITS.md`), montées par `tools/audio/build_enemy_ambience_sfx.py` (archives brutes hors
  dépôt). Par type (Faucheur, Tireur, Tank, Pétard) : 3 « claques » `enemy_<type>_hit_N`, 3 « masses »
  `enemy_<type>_body_N` (événements `imp_<type>_claque/masse`, plus aucun `blade_catch`/`shield_block`/`reflect`/
  `boss_slam`/`explosion` transposé), 2 morts `enemy_<type>_death_N` (`audio.json > enemy_deaths`, `enemy_die` reste le
  repli) et 3 vocalisations `enemy_<type>_voc_N` jouées avec la préparation (`enemy_vocals`, P3). Ambiances stéréo de
  60 s sans clic : `amb_cour` (vent bas, gouttes, rafales, foule lointaine ; Cour nuit et jour), `amb_radome` (vent de
  montagne, appareils), `amb_fonderie` (four, machines, marteaux) ; `arena_maps.json > maps.<id>.ambience`, lancées
  par `Audio.play_ambience` (wave_manager.gd), fondu `ambience_fade_s`. **Nouveau bus « Ambiance »**
  (`default_bus_layout.tres`, `make_bus_layout.gd`) envoyé vers Effets : le curseur Effets le règle. Voix : aucune
  réplique CC0 au ton du jeu (seulement des annonceurs anglais de Kenney) ; branchement prêt : `audio.json >
  voice_events` (vide), `Audio.play_voice` à l'ultime, à la mort et à la montée de niveau du héros (`player.gd`), à
  l'entrée et aux phases des boss (`boss_model.gd`), « <clé>_<id> » pour un héros ou un boss précis, 8 s mini entre
  deux, jamais juste après un télégraphe P1. data_version 168. Taille ajoutée : 2,6 Mo d'OGG. Test
  `tests/unit/audio/enemy_sound_identity_test.gd` (vu en échec sur l'ancien audio.json : 8 sons empruntés) ; suite
  rapide 1999/1999. Vérif en jeu `tools/qa/verif_sons_ennemis.gd` → `production/qa/evidence/sons-ennemis-2026-12-09/`
  (ambiance qui boucle sur les 3 arènes, 13 sons d'ennemis joués, 0 emprunté). **Non écouté** (pas de sortie son dans le
  cloud) : à juger à l'oreille, surtout le volume des ambiances (−14/−15 dB), le couinement du Pétard et la foule de la
  Cour.
- 2026-12-09 (Claude, audit AAA constat 6, première passe : éclairage de la Cour de nuit) : **plan d'éclairage en
  couches**. 8 braseros en bord de piste, hors des murs de collision (`arena_cour.gd > _braziers` : 2 par galerie est,
  ouest, sud, 2 sur le rebord nord), flamme émissive qui vacille, lumière chaude réglée par `arena_layout.json >
  lighting_peint > brazier_*`. Lueur froide au cœur de l'astrolabe (`focal_*`), qui sert de point focal au nord. Lune
  plus basse (`moon_rotation_deg` -40°) et plus faible (0,85), ambiante 0,36 → 0,18 : le centre reste sombre et mat,
  les bords sont chauds. **Bug corrigé** : `_refresh_candles` passait avant l'ajout différé de la Cour, donc les
  bougies ne recevaient jamais l'énergie du profil peint. Nuit Néon : `visibility_floor` 0,3 → 0,15 (même rapport à la
  base). data_version 167. Mesure (capture de départ, sans HUD) : médiane de luminance 0,150 → 0,104, p99 0,325 →
  0,362, écart type +15 %, pixels chauds 0,3 % → 2,4 %. Preuves : `production/qa/evidence/eclairage-cour-2026-12-09/`.
  Restent pour le constat 6 : îlots de props à mi-distance (à arbitrer avec la règle « centre dégagé »), la Fonderie et
  le Radôme.
- 2026-12-09 (Claude, audit AAA constat 1, choix de Juan David « pistes CC0 ») : **musique de combat publiée**.
  `assets/audio/music/arena.ogg` = « Determined Pursuit (Epic Orchestra Loop) » d'emmama (OpenGameArt, CC0, boucle
  108 s), en mode piste unique (`music_model.gd > resolve_files`). Les couches provisoires `arena_1/2.wav` (sans
  `arena_0`) sont retirées et `gen_music_placeholders.py` ne les recrée plus. Tempo `audio.json > music.tempo.arena`
  96 → 80 BPM (36 mesures pile sur la boucle), data_version 166. Crédit dans `assets/audio/CREDITS.md`. Dans
  l'éditeur de Juan David, `match_theme` (nordic_match.wav local) reste prioritaire ; arena.ogg joue partout ailleurs.
  Vérif : `tools/qa/verif_musique_combat.gd`.
- 2026-12-08 (Claude, fil « Casser la monotonie : effets et mouvements ») : retour de Juan David après l'audit :
  ce qui gêne, c'est la monotonie. Constat depuis la caméra de jeu : une vague qui charge **marche au pas** (le clip
  `move` repartait de 0 pour tous au même instant), **tous les ennemis meurent du même geste**, et le héros **glisse
  sans pencher** (ni élan, ni freinage, ni virage). Lot appliqué, présentation seule (dégâts, collisions, réseau et
  hasard de partie intouchés ; variété tirée d'un hachage de l'instance) : `src/vfx/crowd_variety.gd` (logique pure),
  `enemy_animator.gd` (phase de boucle propre à chaque ennemi, allure ± 9 % sur idle/move/hit/death, jamais sur la
  préparation ni le coup ; dépouille qui fait face au coup, glisse dans son sens, plus loin sur un coup lourd, et
  bascule d'un angle propre), `enemy_base.gd` (`last_hit_origin`, `last_hit_heavy`, lus seulement par la mise en
  scène), `src/gameplay/player/hero_lean.gd` (penché du `Model` dans l'accélération, tous les héros, coop comprise).
  Réglages `feedback.json > crowd_variety` (`enabled: false` = ancien comportement). Test
  `tests/unit/vfx/crowd_variety_test.gd` (marche au pas vue en échec sur l'ancien code : écart 0,000 s). Planche
  `production/qa/evidence/monotonie-2026-12-08/` (`tools/qa/capture_monotonie.gd`). Reste : juger en jeu (amplitude
  du penché, glissade des morts près des murs), puis lot suivant possible : chiffres de dégâts tous pareils, réactions
  aux coups variées, posture d'attente du Fantassin.
- 2026-12-09 (Claude, audit AAA constat 26) : **suite de tests rapide** : `tools/run_tests.sh --rapide` (et
  `tools\run_tests.bat --rapide`) = `res://tests/unit`, ~2 min pour ~2 000 cas (125 s mesurées en cloud), contre ~20 min
  pour la suite complète que garde la CI. `tests/README.md`.
- 2026-12-09 (Claude, audit AAA constat 22) : **dash du héros : non reproduit**. 5 images consécutives d'un dash au
  milieu d'un groupe (`tools/qa/capture_dash_heros.gd`, repris du script de l'audit) : le Fantassin garde ses
  matériaux et reste reconnaissable ; la silhouette beige de l'audit venait d'un éclat de corps (`player.gd > _flash`,
  coup reçu ou esquive lue) pris au pic. Preuves `production/qa/evidence/dash-heros-2026-12-09/`. Quand il est caché,
  c'est par un ennemi (constat 3).
- 2026-12-09 (Claude, audit AAA constat 21) : **une icône par pièce du kit sur les cartes** : emblème du héros + médaillon
  de la pièce (attaque : entailles, compétence : losange, ultime : étoile, passif : anneau), 16 emblèmes
  `assets/ui/cards/emblem_<héros>_<pièce>.png` (`python3 tools/art/gen_card_art.py --kits`), `card_art.json > hero_kits`,
  `levelup_card_art.gd > art_key`. Tests `tests/unit/ui/levelup_card_art_test.gd`. Capture
  `tools/qa/capture_icones_cartes.gd` → `production/qa/evidence/icones-cartes-2026-12-09/`.
- 2026-12-09 (Claude, audit AAA constat 23) : **textes du HUD plus grands** : plancher secondaire
  `UiTheme.TEXT_SECONDARY_MIN` 16 → 18 px, chiffres de vie `UiTheme.HUD_HEALTH_TEXT` = 22 px (avant 16) ; série,
  chrono, fiche du héros, tutoriel et écran d'amélioration (file d'offres, comparaison : 14 → 18) suivent. Test
  `tests/unit/ui/text_size_floor_test.gd`. Capture 1080p `production/qa/evidence/textes-hud-2026-12-09/`. Les menus
  (accueil, salon) gardent des tailles plus petites : à revoir avec le constat 19.
- 2026-12-09 (Claude, audit AAA constat 20) : **message de profil (« lecture seule », sauvegarde abîmée) dans le coin
  bas droit** au lieu du haut de l'écran au centre, par-dessus la partie ; sa durée (5 s) compte en temps réel.
  `src/ui/save_indicator.gd`. Le verrou d'un processus mort était déjà libéré (`ProfileService.pid_alive`). Capture
  `tools/qa/capture_message_profil.gd` → `production/qa/evidence/message-lecture-seule-2026-12-09/`.
- 2026-12-09 (Claude, audit AAA constat 18) : **étiquettes du hub qui ne se chevauchent plus** : le texte du mannequin
  monte à l'écran juste au-dessus du nom d'une station qu'il touchait (« Guide du Fantassin »), et le nom d'une station
  hors champ est masqué (plus de « T » coupé au bord). `hub_station.gd > lift_to_clear / label_screen_rect`,
  `training_dummy.gd > _clear_station_labels`. Test `tests/unit/levels/hub_label_declutter_test.gd`. Planches
  `production/qa/evidence/hub-etiquettes-2026-12-09/`.
- 2026-12-09 (Claude, audit AAA constat 13) : **télégraphes de boss moins saturés** : le remplissage rouge des zones
  (`feedback.json > decal.filled_alpha` 0,2 → 0,12, `pattern_alpha` 0,32 → 0,2) ; le liseré et la zone sûre restent nets.
  Rouge mesuré sur la chaîne du Contremaître dans la Cour à 92 % : 22,7 % → 13,1 % de l'écran. Données v165.
  `tools/qa/capture_zones_boss.gd` accepte `BS_ZONES_ARENA`. Planche
  `production/qa/evidence/telegraphes-boss-2026-12-09/planche-avant-apres.jpg`.
- 2026-12-09 (Claude, audit AAA constat 12) : **orbes des tirs ennemis en sphère d'énergie** au lieu de disques vert
  pâle unis : shader `assets/shaders/fx_enemy_orb.gdshader` (cœur clair, corps vert acide qui s'éteint vers le bord,
  liseré, additif, fondu à moins de 1,8 m de la caméra), doré une fois renvoyé. Réglages `feedback.json > enemy_orb`.
  Test `tests/unit/enemies/enemy_orb_look_test.gd`. Capture `tools/qa/capture_orbes.gd`, planche
  `production/qa/evidence/orbes-2026-12-09/planche-avant-apres.jpg`. Vaut aussi pour l'orbe géant de la Mère-Crachat.
- 2026-12-09 (Claude, audit AAA constats 3 et 11, en partie) : **chiffres de dégâts et losanges de marques plafonnés à
  l'écran**. Un ennemi au premier plan faisait naître des « 20 » de ≈ 200 px et des losanges géants devant le héros.
  Hauteur maximale à 1080p : `feedback.json > numbers > max_height_px` (56, proportionnelle à la police : un critique
  reste plus grand) et `hero_readability > marks_max_height_px` (26) ; `Feedback.capped_pixel_size`, appliqué chaque
  image (`_cap_number_sizes`, `rust_marks.gd > _process`). Test `tests/unit/feedback/damage_number_screen_cap_test.gd`.
  Mesure `mesure_couverture_heros.gd` (Fantassin, 30 ennemis) : pire visibilité 32 % → 38 %, avant/après dans
  `production/qa/lisibilite/couverture-fantassin-aaa1209-*` et `production/qa/evidence/chiffres-plafonnes-2026-12-09/`.
  Essayé sans effet et retiré : `camera_crowd` plus réactif (start 1, rise_k 6, recentrage complet) : 32 % → 31 %.
  Reste du constat 3 : le héros derrière un Tank ; la vraie correction (caméra plus haute et plus loin) touche la vue
  à l'épaule décidée par Juan David le 2026-11-23, à trancher avec lui.
- 2026-12-09 (Claude, audit AAA constat 2) : **l'arrêt sur image fige aussi l'animation**. `Feedback.hitstop` passe
  les `AnimationMixer` des corps figés en mode manuel (ils n'avancent plus, quel que soit le `speed_scale` réécrit par
  les animateurs) et rend leur mode à la libération ; la cible (jamais le héros) tremble de 2,5 cm à 30 Hz.
  Réglages : `feedback.json > hitstop_freeze`. Test `tests/unit/feedback/hitstop_freezes_animation_test.gd` (vu
  échouer avant le correctif). Preuve en jeu : `tools/qa/capture_hitstop.gd`, planche
  `production/qa/evidence/hitstop-anim-2026-12-09/planche-hitstop.jpg` (clip du héros : +0,54 s pendant le gel avant,
  0 après). À ressentir à la main : durée des gels inchangée (50 à 110 ms).
- 2026-12-09 (Claude, demande de Juan David) : **audit « niveau AAA » par un agent extérieur** sans contexte projet
  (audits précédents non lus), `production/audits/2026-12-09-aaa.md` (26 captures, scripts de capture en `.gd.txt` et
  résumé des tests dans `production/audits/2026-12-09-aaa/`). 26 constats (7 P0, 14 P1, 5 P2) : 1) pas de musique de
  combat (couche `arena_0` absente) ; 2) hit-stop qui ne fige pas l'animation ; 3) héros perdu dans la mêlée (rejoint le
  chantier 1 du 2026-12-08) ; 4) pas de jetons d'attaque ; 5) DA éclatée ; 6) éclairage plat ; 7) 4 types d'ennemis,
  PV ×15 à la vague 20. Notes de 1,5 (audio) à 3,5 (code). Tests : 454 suites, 3 053 cas verts. Correction 2 par 2 dans
  l'ordre, une PR par constat.
- 2026-12-09 (Claude, `bs-avance` nuit, chantier 2 de l'audit extérieur du 2026-12-08) : **outils de preuve réparés**.
  `tools/qa/mesure_couverture_heros.gd` : la silhouette se trouve en comparant des rendus entre eux (règle séparée et
  testée, `tools/qa/coverage_rules.gd`, `tests/unit/qa/coverage_rules_test.gd`) ; le masque magenta sortait rose de
  l'étalonnage AgX, d'où les 0 px. Vue figée (TAA, MSAA, mise à l'échelle coupés), cadre du héros à l'écran, ombre du
  héros exclue, reflets/SSIL/SSAO/lueur coupés pendant les masques, silhouette bornée par la même paire sans ennemis
  (les shaders au TIME des ennemis bougent même en pause). Nouvelle colonne « Visible » (part de la silhouette que la
  mêlée laisse voir, chantier 1) ; capture invalide (< 200 px) = erreur et code de sortie 1. Fantassin (Forward+
  logiciel, 30 ennemis) : couverture max 36 % (tenu), visible 28 % sur « attaque après dash » (héros derrière un Tank),
  72 à 100 % ailleurs : `production/qa/lisibilite/couverture-fantassin-nuit1209.md`. `capture_alpha.gd` attend la fin
  de `LoadingScreen` (15/15) ; `capture_combat.gd` ferme l'écran de niveau et ramasse les gemmes (images 5 à 8 en
  combat) ; `capture_boss_epique.gd` garde le héros en vie et vérifie le boss final à l'écran (BOSS OK). Planches dans
  `production/qa/evidence/outils-preuve-2026-12-09/`. Rien ne change en jeu. Reste : bandeau « Prépare-toi » sur les
  captures de combat, mesurer les 3 autres héros.
- 2026-12-08 (Claude, `bs-avance`, PR #269) : **audit extérieur du jeu** par un relecteur à contexte neuf,
  `production/audits/2026-12-08.md` (captures et journaux moteur dans `production/audits/2026-12-08/`, `main` 78d988bf).
  Notes : combat 2, lisibilité 2, personnages 3, décor 2,5, ennemis et boss 3, interface 3, équilibrage 2, contenu 3,5,
  stabilité 3. Parcours headless des 4 héros : aucune erreur de script (21 « material null » du serveur factice, à
  confirmer sur PC). Outils de preuve cassés : `mesure_couverture_heros.gd` mesure 0 px de silhouette pour les 4 héros
  (critère M1 des 50 % aveugle), `capture_alpha.gd` n'attend pas `LoadingScreen`, `capture_combat.gd` reste sur
  l'écran « Niveau 2 ! ». Rien ne change en jeu.
- 2026-12-08 (Claude, fil « Corriger la lumière des attaques ») : **la lumière vient de l'attaque, plus du héros ni de
  son arme** (règle de Juan David : impact, zone, trajectoire). Recensement de toutes les lumières d'attaque (≈ 45) :
  gardées = impacts (`HitImpact`), impacts au sol, ondes, éruptions, Sceau, lame en vol, projectiles ennemis, failles,
  lueur des yeux de boss et liseré d'ennemi en préparation (télégraphe). Corrigées : épée et aura d'arme qui flambaient
  à chaque coup (`HeroLight.weapon_emission` / `aura_peak`, `feedback.json > hero_light`), corps du héros allumé au
  lancement de l'ultime et au rattrapage de la lame (`body_flash_on_ultimate` / `_on_catch` : false), lumières sur
  l'épée ou le buste quand la charge est pleine (Fantassin, Brèche), au rattrapage de la lame, pendant la préparation
  des ultimes du Fantassin et de Brèche, à la main de Sévère (remplacée par une petite lumière portée par chaque éclat
  de feu en vol, `hero_light > bolt_light`), lumière de l'Éventail et de la rupture de la Couronne déplacée de son
  buste vers les flammes devant elle. Dégâts intouchés. Nouveau `src/vfx/hero_light.gd`, test
  `tests/unit/vfx/hero_attack_light_test.gd` (vu en échec sur l'ancien code). Captures
  `production/qa/evidence/lumiere-heros-2026-12-08/` (`tools/qa/capture_lumiere_heros.gd`). Gardé, à trancher : éclat du
  corps quand la jauge d'ultime est pleine, couronne de feu de Sévère au-dessus de sa tête (vraie flamme, éclaire d'en
  haut), flash du corps quand le héros est touché.
- 2026-12-08 (Claude, fil « Refaire les zones de dégâts des boss ») : **zones de dégâts des boss AAA** (rendu seul,
  dégâts et durées intouchés) : shader `assets/shaders/fx_telegraph_decal.gdshader` refait (matière de l'élément selon
  la teinte : sol qui se fend en rouge/orange, bulles d'acide en vert, cercles gradués en violet ; ondes qui montrent
  où va le coup ; double bord qui grésille ; front irrégulier), **rideau de lumière** vertical sur le pourtour
  (`TelegraphDecal.attach_curtain`, aussi chez l'invité), **zone qui flambe puis se consume** quand le coup tombe
  (`TelegraphDecal.burn_out`, copie locale jamais répliquée ; attaque interrompue = effacement net). Flaques (`hazard.gd`)
  et disques d'entraînement en profitent. Réglages `feedback.json > telegraph > decal` (`_doc_aaa`). **Lumière tenue du
  Sceau de braise** de Sévère (`src/vfx/seal_light.gd`, `severe.json > vfx > seal_light`) : jaillit à la pose, vacille,
  claque à chaque pulsation, chauffe avec elles. Tests `tests/unit/vfx/telegraph_zones_aaa_test.gd`,
  `severe_seal_light_test.gd` ; captures `production/qa/evidence/zones-boss-2026-12-08/`
  (`tools/qa/capture_zones_boss.gd`). Reste : jugé en jeu par Juan David (mouvement, plusieurs boss/flaques), réglage
  fin des intensités au PC (GPU réel).
- 2026-12-08 nuit (Claude, fil « Avancer le jeu chaque nuit ») : **banc d'essai des héros refait** (point 23 de l'audit
  complet, décision de Juan David du 2026-12-04 : « corriger le banc, kit inchangé » ; point 6 de l'audit des héros).
  `tools/balance/banc_mannequins.gd` : essais « meute » (8 Faucheurs qui convergent, héros intouchable) et
  « nettoyage » (vraie vague 10 Faucheurs + 2 Tanks chronométrée), tactiques du bot (charge, rappel, plongeon, Bélier,
  plus près), Sceau visé au pied de la cible, Tank contourné. Trouvé : depuis la « garde payante » (49727e9d) le bot de
  Brèche restait 1,35 s en garde sans frapper (cible 68 → 58) ; il relance maintenant les remparts. Mesures recalées
  (elles dataient du 2026-12-02) avec `clear_s_l1` et `expert_*`. Axe « wave » du profil par rôle = vitesse de
  nettoyage (`roles.json > damage_profile > wave_metric` = `clear`, **proposé, à trancher par Juan David**) : Sévère
  1,28 (dans sa bande), Demain-9 0,80 (dans sa bande), Brèche 1,71 (bande 0,9-1,0 : nettoie trop vite) ; sur boss
  Sévère 0,79 pour 0,80. Écarts connus du test : Brèche « wave », Sévère « boss ». Aucun kit changé. data_version 160.
- 2026-12-08 (Claude, fil « Ajouter lumières et reflets des attaques ») : **lumières des attaques** plus fortes et
  plus longues (toutes les lumières brèves des héros passent par `HitImpact._flash_light` : `feedback.json > impact >
  light_boost`, plafond `lights_max` 4 → 8) et **lumière des impacts au sol** (pilons et ondes des boss, Tank, Pétard,
  plongeon : `Fx.ring` → `HitImpact.ground_light`, `impact > ground_light`), seulement à la résolution du coup, jamais
  pendant le télégraphe ; coupée en qualité basse et en mode photosensible. Planche
  `production/qa/evidence/lumieres-attaques-2026-12-08/` (`tools/qa/capture_lumieres_attaques.gd`). Reste : réglage des
  reflets (SSR) et lumières propres aux attaques des boss pendant leur geste, à juger en jeu.
- 2026-12-08 (Claude, fil « Créer un sol AAA avec vraies textures ») : **sol PBR de La Fonderie** en vraies textures
  CC0 (ambientCG Tiles130 « dalles de château » ; plaques encastrées MetalPlates013 + grille MetalWalkway013 sur fosse
  sombre, jamais au centre). Nouveau shader `assets/shaders/pbr_floor.gdshader` (anti-répétition par 2 lectures mêlées à
  la hauteur, contraste des fissures réduit au centre, eau et flaques en bordure seulement, AO de la texture) et
  `src/levels/arena/pbr_floor.gd` ; réglages `arena_fonderie.json > floor` (`enabled: false` = ancien sol). Textures
  `assets/textures/pbr/` (licences `LICENCES.md`). Bibliothèque complète (36 matières CC0, 618 Mo) sur le PC dans
  `.scratch/textures-cc0/` pour murs, piliers, cape, épée, projectiles. Test `tests/unit/levels/pbr_floor_test.gd`.
  Captures `production/qa/evidence/sol-aaa-2026-12-07/`. Reste : Cour et Radôme, puis les autres surfaces.
- 2026-12-07 (Claude, fil « Unifier l'ambiance visuelle des arènes », plan graphique étape 1) : **une seule ambiance
  pour toutes les arènes** : `assets/data/arena_grade.json > ambiance` (lueur, SSAO, SSIL, brouillard volumétrique léger,
  contraste) posée par `ArenaGrade.apply` (`apply_ambiance`, `ambiance(id)`, surcharge possible par profil) dans la Cour,
  la Fonderie et le Radôme, rendu peint seulement ; les cases d'options vidéo et la saturation ne sont pas touchées.
  Valeurs de base = celles de la Fonderie (inchangée) ; le Radôme passe de lueur 0,35 / brouillard 0,004 à 0,75 / 0,0012.
  Les clés glow/ssao/ssil/vol_fog (hors albedo) de `lighting_peint*` et `look_aaa` sont désormais recouvertes. Tests
  `tests/unit/levels/arena_grade_test.gd`. Captures `production/qa/evidence/ambiance-arenes-2026-12-07/`. À juger en jeu.
- 2026-12-07 (Claude, fil « Générer le décor de La Fonderie avec Tripo ») : **ambiance du jeu entier** (décision de
  Juan David). Section 0 de `design/art/art-bible.md` : 4 piliers Dark Fantasy, Magie, Cyberpunk, style League of
  Legends ; une ambiance à comprendre, pas des éléments à copier (le moodboard mélange volontairement). Références dans
  `design/art/da-jeu/`. 4 modèles Tripo de décor générés (caisse, arche, presse, socle) avec l'ancienne consigne, non
  intégrés. Aucune génération Tripo sans coût annoncé et accord de Juan David.
- 2026-12-07 (Claude, fil « Intégrer l'épée du Fantassin ») : **cape du Fantassin Tripo décollée de l'avant-bras**
  (retour de Juan David : « la cape est collée au bras, elle se déforme au coude »). `patch_fantassin_tripo_glb.py` :
  le tissu de cape (reconnu à sa couleur de texture) n'est plus pesé sur l'avant-bras ni la main gauches ; il passe au
  buste, et au bras (épaule) près du coude, comme une manche. Les triangles qui soudaient l'ourlet au poignet sont
  aplatis (60). `--loose-arms` rend l'ancien comportement. GLB régénéré (sommets inchangés, seuls les poids). Test
  `tests/unit/player/fantassin_tripo_cape_bras_test.gd` (échoue sur l'ancien GLB : 7 162 sommets sur l'avant-bras).
  Captures `tools/qa/capture_cape_coude.gd` (clips) et `capture_cape_bras.gd` (poses de bras) :
  `production/qa/evidence/fantassin-cape-coude-2026-12-07/`. Reste : la cape suit encore le haut du bras (pas de
  bras modélisé dessous), à juger en jeu.
- 2026-12-07 (Claude, fil « Intégrer les 3 nouveaux modèles de héros », retour de Juan David en jeu) : **robe de
  Sévère et course de Demain-9**. Robe : l'auto-rig Tripo avait peint la jupe sur les cuisses et les grandes manches
  sur les bras (robe ouverte sur les jambes, manche en voile du bras levé au sol) ; `patch_tripo_glb.py` (réglage
  `cloth`) reporte au bassin et au rachis les sommets loin de l'os (`fix_cape_weights` du Fantassin), clips recuits.
  Demain-9 : son sprint flottait jusqu'à 16 cm (déjà sur l'ancien modèle) ; `cuire_heros_tripo.gd` pose le pied le
  plus bas au sol à chaque image (`planted`). Outils `tools/qa/mesure_sol_heros.gd` (contact au sol par clip) ;
  `capture_heros_tripo_jeu.gd` affiche le contact au sol à chaque capture. Tests `heroes_tripo_models_test.gd`.
  Captures `production/qa/evidence/capes-sol-2026-12-07/`. Cape du Fantassin non touchée (rien de cassé vu en capture).
- 2026-12-07 (Claude, fil « Intégrer les 3 nouveaux modèles de héros ») : **Brèche passe sur son modèle Tripo**
  (« breche modele.glb », Mixamo 65 os). `patch_tripo_glb.py --hero breche`, import ×2,089933 (1,914 m comme l'ancien),
  clips cuits par `cuire_heros_tripo.gd -- breche`. Scène `chr_breche_tripo.tscn` (remparts gardés), branchée par
  `MODELS` : les 3 héros du roster sont sur Tripo. Captures `production/qa/evidence/breche-tripo-2026-12-07/`.
- 2026-12-07 (Claude, fil « Intégrer les 3 nouveaux modèles de héros ») : **Demain-9 passe sur son modèle Tripo**
  (« demain 9 modele.glb », Mixamo 65 os). `patch_tripo_glb.py --hero demain_9` (pas de lueur), import ×1,969529
  (1,969 m comme l'ancien), clips cuits par `cuire_heros_tripo.gd -- demain_9` (point le plus bas du maillage calé sur
  l'ancien, aucun clip sous le sol). Scène `chr_demain_9_tripo.tscn`, branchée par `MODELS`. `roster_animator` cherche
  l'os du sort par `PoseBuilder.bone()`. Captures `production/qa/evidence/demain_9-tripo-2026-12-07/`.
  À juger : costume vert citron (la bible réserve le vert acide aux tirs).
- 2026-12-07 (Claude, fil « Intégrer les 3 nouveaux modèles de héros ») : **Sévère passe sur son modèle Tripo**
  (GLB de Juan David, squelette Mixamo 65 os, T-pose ; brut gardé dans les fichiers du projet, « severe modele.glb »).
  Retouche `tools/art/patch_tripo_glb.py --hero severe` (textures 2K en JPEG, double face, broderies or en lueur
  braise 0,9) ; échelle d'import ×1,981227 (même hauteur que l'ancien, 1,98 m, toutes surfaces mesurées par la cuisson). Clips cuits par
  `tools/art/cuire_heros_tripo.gd -- severe` depuis TOUS les anciens clips (bibliothèque du modèle + banque), reciblés
  par `rig_retarget.gd` (nouveau : préfixe retiré, petit-enfant visé quand Spine1 manque) ; jambes posées en lévitation
  (l'ancien modèle n'en avait pas), morts reprises du Death01 UAL du Fantassin Tripo (vraie chute ; la robe passe sous
  le sol, le dos le touche). Scène `chr_severe_tripo.tscn` (Rig + RosterMotion + croissants) branchée par
  `hero_roster.gd > MODELS` (repli : `LEGACY_MODELS`). `PoseBuilder.bone()` accepte les anciens noms d'os (séquences
  d'arrivée), `HeroSequence` garde la hauteur selon le haut du modèle (squelette Tripo couché). Tests
  `heroes_tripo_models_test.gd` ; tests des anciens modèles sur `LEGACY_MODELS`. Captures
  `production/qa/evidence/severe-tripo-2026-12-07/`. Reste : la robe ne flotte plus (plus d'os de robe), à juger en jeu.
  Suivants : Demain-9 puis Brèche, même outil.
- 2026-12-07 (Claude, fil « Afficher les combos dans le menu pause ») : les 20 combos étaient bien sur `main` (PR 242 à 245) mais invisibles en jeu. Menu pause > **Combos** : liste du héros local (nom · entrée, effet), lue dans `combo_help` de chaque `assets/data/heroes/*.json` (8 lignes par héros), `data_version` 159, textes `pause.combos*` dans `fr.po`. Test `tests/unit/ui/pause_combos_test.gd`. Pas de capture (pas de GPU ici) : à juger en jeu.
- 2026-12-07 (Claude, fil « Intégrer l'épée du Fantassin ») : **épée Tripo en main du Fantassin** (GLB envoyé par
  Juan David, sain malgré son nom « corrupted… » : 1 maillage, 9 662 tris, couleur de base 4K seule, pointe en y = 0).
  Source gardée `assets/models/weapons/source/wpn_epee_fantassin_tripo_raw.glb`. Textures 2K
  (`tools/art/epee_fantassin_tripo.py`) : couleur, lueur des veines cyan de la lame (corps de lame à 12 %), ORM (or et
  acier métalliques, cuir mat). Maillage `wpn_epee_fantassin_tripo.res` (`tools/art/epee_fantassin_tripo.gd`) :
  retourné (+Y vers la pointe), 1,05 m comme l'ancienne, fusée centrée sur celle de l'ancienne épée, donc même prise
  (`chr_fantassin_tripo.tscn > Epee`, transform inchangé) ; émission en MULTIPLY (ADD = épée blanche unie). Aucun code de
  jeu touché : `_fit_sword` garde la matière (`model_blade`), pulsations, aura et rallonge d'énergie s'y posent.
  Retour arrière : remettre `chr_fantassin_tripo_epee.res` dans l'ext_resource `3_epee` du .tscn. Test
  `tests/unit/player/fantassin_tripo_epee_test.gd`. Captures `tools/qa/capture_epee_tripo.gd` (gros plans main, en pied,
  ancienne/nouvelle, lame la plus basse par clip) et caméra de jeu : `production/qa/evidence/epee-tripo-2026-12-07/`.
  Reste : 3e coup, la lame descend 11 cm sous le sol sur quelques images (ancienne : 8 cm, lame plus large) ; à juger
  en jeu par Juan David.
- 2026-12-07 nuit (Claude, fil « Améliorer la qualité graphique cette nuit ») : **ennemis en préparation : liseré
  seul, plus de corps rouge uni** (rendu AAA). Mesuré en Forward+ : liseré coupé, les Faucheurs et le Tank restaient
  rouges unis ; la cause était l'éclat du corps (`telegraph_body_mix` 0,015 × éclat 4 = 0,06 d'émission rouge, plus
  fort que l'albédo peint dans la pénombre). `feedback.json > rim > telegraph_body_mix` = 0 : le liseré rouge (finesse 6)
  et le télégraphe au sol portent l'alerte, la texture reste lisible. Test `tests/unit/vfx/telegraph_body_glow_test.gd`
  (vu échouer à 0,015). Planche repos / avant / après
  `production/qa/evidence/rendu-nuit-2026-12-07/preparation-repos-avant-apres.jpg`. **Lisibilité du télégraphe à
  juger en jeu** ; repli : remonter `telegraph_per_glow` (0,6).
- 2026-12-07 nuit (Claude, fil « Améliorer la qualité graphique cette nuit ») : **ciel couvert nuageux à la Fonderie**
  (rendu AAA ; moodboard : plafond de nuages gris-bleu). Avant : dégradé uni `ProceduralSkyMaterial`, un aplat
  au-dessus des remparts. Nouveau `assets/shaders/fonderie_ciel.gdshader` (nuages en couches, horizon brumeux, halo
  voilé côté soleil, sans TIME : radiance calculée une fois), réglé par `arena_fonderie.json > sky`, posé par
  `FonderieLook.cloud_sky_material()` ; soleil pris dans `lighting_peint > moon_rotation_deg`. Ambiance inchangée
  (source couleur). Test `tests/unit/levels/fonderie_sky_test.gd`. Planche
  `production/qa/evidence/rendu-nuit-2026-12-07/ciel-haut-avant-apres.jpg`. Le château au loin reste en blocs plats.
- 2026-12-07 nuit (Claude, même fil) : **château au loin détaillé** : donjons crénelés, tourelle d'angle à flèche à
  8 pans, beffroi crénelé, meurtrières sombres, courtines crénelées, tournés vers la cour ; tout fusionné en deux
  maillages sans ombre (`fonderie_decor.gd > _castle`, appels de dessin 624 -> 619). Test
  `tests/unit/levels/fonderie_castle_test.gd`. Planche `rendu-nuit-2026-12-07/chateau-avant-apres.jpg`.
- 2026-12-07 nuit (Claude, fil « Améliorer la qualité graphique cette nuit ») : **alcôves de la Fonderie éclairées**
  (rendu AAA ; moodboard : chaque alcôve est éclairée par son néon). Avant : fond et voûte presque noirs (#0A0B0E),
  lumière faible juste sous l'arc, les arcades se lisaient comme des trous bleu nuit. Nouveau bloc
  `arena_fonderie.json > alcoves` (fond #22272E, lumière par travée 2,8 / 9,5 m posée devant la presse, néons plus
  vifs), lu par `fonderie_decor.gd > _alcoves()`. Test `tests/unit/levels/fonderie_alcoves_test.gd`. Planches
  `production/qa/evidence/rendu-nuit-2026-12-07/alcoves-*-avant-apres.jpg`. À juger en jeu (GPU). Néons : le matériau
  « sans ombrage » ignorait l'émission (tube à 0,93, jamais de lueur) ; ombré, albédo noir, il rayonne
  (`neons-avant-apres.jpg`).
  `production/qa/evidence/rendu-nuit-2026-12-07/alcoves-*-avant-apres.jpg`. À juger en jeu (GPU).
- 2026-12-07 nuit (Claude, fil « Améliorer la qualité graphique cette nuit ») : **ennemis devant le héros sans corps
  de « verre »** (rendu AAA). L'occlusion caméra rendait translucides TOUTES les faces de l'ennemi
  (`GeometryInstance3D.transparency`) : faces arrière, membres derrière le torse et liseré rouge visibles, amas rose en
  mêlée. `HeroOcclusion.set_material_fade` passe ses matériaux (propres à l'ennemi) en
  `TRANSPARENCY_ALPHA_DEPTH_PRE_PASS` : seule la surface avant se mélange, l'ennemi s'efface d'un bloc ; mode d'origine
  rendu à 0. Réglage `feedback.json > hero_readability > occlusion > enemy_fade_mode` (`prepass`, `dither`, `alpha` =
  ancien). `capture_occlusion.gd` : suffixe `verre` (ancien rendu) et `out=`. Planches
  `production/qa/evidence/rendu-nuit-2026-12-07/occlusion-*-avant-apres.jpg`. data_version 156. À juger en jeu.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA », écart 4) : **rouille de la Fonderie brune, plus rouge.**
  Avec les noirs francs de l'écart 1, la rouille (treillis, tuyaux, équerres des socles) se lisait rouge danger au
  centre de l'arène ; seules les déchirures des vagues restent rouges. `fonderie_decor.gd > rust`. Test
  `fonderie_palette_test.gd`. Planche : `production/qa/evidence/rendu-aaa-2026-12-06/rouille-planche.jpg`.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA », écart 2) : **vapeur de la Fonderie en volutes.** Elle
  sortait en petites boules rondes et nettes (texture radiale linéaire ; panneau face caméra qui ignorait la courbe de
  taille). Texture de nuage fractal partagée, panneaux de particules (taille et rotation suivies), fondu au contact du
  décor, panaches plus hauts (`fonderie_decor.gd > _steam`). Test `fonderie_steam_test.gd`. Planche :
  `production/qa/evidence/rendu-aaa-2026-12-06/vapeur-planche.jpg`.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA », écart 1) : **voile bleu-vert de la Fonderie retiré.** Le
  profil d'étalonnage `fonderie` (`arena_grade.json`) relevait les noirs au bleu nuit (#0C2130) : toute la cour baignait
  dans un bleu-vert sans contraste, loin du moodboard. Noirs francs, gris neutre, blanc chaud ; soleil moins orangé et
  ambiance gris neutre (`arena_fonderie.json`). Test `test_fonderie_keeps_deep_blacks_and_neutral_greys`. Captures
  Forward+ : `production/qa/evidence/rendu-aaa-2026-12-06/etalonnage-*`. data_version 155. À valider en jeu par Juan David.
- 2026-12-07 nuit (Claude, fil « Avancer le jeu chaque nuit ») : **corrections restantes de l'audit des héros**
  (`/mnt/project-files/audits/heros-2026-12-05/`). Fantassin « Consumé » : 1 PV par marque arrachée
  (`passive.heal_per_mark`), éclat d'Emprise 10 → 16, rayon 2 → 2,5 m. Sévère : Éventail à 2 éclats + 1 par paire de
  croissants bonus (5 au plus), 8° d'écart, explosion au premier ennemi touché puis plus rien (12 à 30 ;
  `combos.charge > blast_on_contact`) ; pile du Sceau : flammèche 18 → 9, Braise contenue épique 2 → 1,5 et seules les
  pulsations de base comptent (pas le Soufflet). Brèche : parade de base (`skill.parry_window_s` 0,15 s) qui remplit le
  stock et étourdit l'attaquant 0,5 s ; Parade parfaite l'élargit (la plus grande fenêtre compte). Demain-9 : Boucle
  temporelle légendaire 0,7 → 0,5 (exemptée du budget : sa force est dans la combinaison). data_version 155. Non joué
  à la main. À trancher : la Parade parfaite rare (0,17 s) ne vaut presque plus rien face à la parade de base (0,15 s).
- 2026-12-07 (Claude, fil « Adopter le nouveau modèle du Fantassin », nuit) : **nouvelle pose de base et nouvelles
  animations** sur le modèle Tripo (demande de Juan David). Banque : Universal Animation Library de Quaternius (CC0,
  copie glTF GitHub, os Rigify lus par `recibler_ual_fantassin.gd`). `hero_animator.gd > TRIPO_CLIPS` : repos =
  `ual/Sword_Idle` (garde d'épée basse), saut = `ual/Jump_Loop`, coup reçu = `ual/Hit_Chest` ; course, attaques,
  dash, mort, ultime et variantes d'attente inchangés (la main UAL tient l'épée à plat). Clips cuits par
  `cuire_animations_tripo.gd` (bibliothèque `ual`, pieds recalés ; `Jump_Loop` jamais sous le sol). Cape nettoyée :
  `patch_fantassin_tripo_glb.py` retire 910 points cyan isolés du tissu (`despeckle`, demande scipy), lueur adoucie
  (plages 3 %, intensité 1,6). Mesures : idle pieds −1 cm, glissement 3 mm ; saut Mixamo montait les pieds de 1 m.
  Test `tests/unit/player/fantassin_tripo_clips_test.gd`. Outil de planches `tools/qa/capture_clips_tripo.gd`.
  Crédits : `assets/animations/CREDITS-fantassin-posture.md`. Captures
  `production/qa/evidence/fantassin-tripo-2026-12-07/`.
- 2026-12-06 (Claude, fil « Adopter le nouveau modèle du Fantassin ») : Juan David adopte le modèle Tripo. Correctifs du
  modèle (avec le fil d'essai, qui cuit les clips) : `tools/art/patch_fantassin_tripo_glb.py` retouche le GLB en place
  (squelette et sommets intacts) : carte d'émission cyan tirée de la couleur de base, matériau double face (les éclats
  flottants étaient la cape d'une seule épaisseur vue de dos), poids de la cape et du tablier retirés de l'avant-bras,
  de la main, des doigts et des cuisses (auto-rig) vers le tronc, textures 4K -> 2K (GLB 10,6 -> 6,9 Mo). Erreur de
  reciblage trouvée (premier enfant d'os différent : hanches, Spine2, mains), corrigée dans `rig_retarget.gd`. Épée
  et lames du dos de l'ancien modèle attachées dans `chr_fantassin_tripo.tscn` (`tools/art/extraire_armes_fantassin.gd`),
  menus et hub via `TripoSwap.scene()`. Pieds : `tools/qa/mesure_pieds_fantassin.gd`. Captures
  `production/qa/evidence/fantassin-tripo-2026-12-06/correctifs-*.jpg`. Reste : petit pan sombre à la taille sur
  certains coups, mort couchée un peu dans le sol. PR prête à revoir, test en jeu par Juan David avant fusion.
- 2026-12-06 (Claude, fil « Tester le nouveau Fantassin en jeu ») : **ESSAI, branche de test seulement (PR brouillon,
  ne pas fusionner)**. Le GLB Tripo « fantasy warrior » habille le Fantassin en jeu : `chr_fantassin_tripo.glb` (carte
  rugosité/métal ramenée de PNG 4K à JPEG 2K : 38 → 10,6 Mo), `src/gameplay/player/tripo_swap.gd` (`ENABLED`).
  L'ancien modèle reste dessous et joue ses 10 clips ; son corps est masqué (épée et lames du dos gardées) ; un
  `PoseMirror` (SkeletonModifier3D) recopie chaque image sa pose sur le squelette Tripo, échelle ×1,71 calculée.
  Captures `production/qa/evidence/fantassin-tripo-2026-12-06/` (`tools/qa/capture_fantassin_tripo.gd`,
  `capture_cape_jeu.gd`). Tests héros et joueur verts (336). Menus et hub gardent l'ancien modèle.
  Puis **clips recalibrés en natif** : `tools/art/cuire_animations_tripo.gd` cuit les 10 clips, l'ultime et la posture sur
  le squelette Tripo (`assets/animations/fantassin_tripo{,_quaternius,_posture}.res`, reciblage `rig_retarget.gd`, os
  orientés par un enfant de même nom des deux côtés). Échelle mise dans l'import (`root_scale` 1,712844). Le Fantassin
  utilise `chr_fantassin_tripo.tscn` (`TripoSwap.replace_model`), HeroAnimator prend les bibliothèques Tripo (méta
  `rig`). Épée, lames, lueur, cape, menus : fil « Adopter le nouveau modèle du Fantassin ». Sans épée, le test
  `kit_augments_test > test_fantassin_sword_is_slimmer…` échoue (attendu jusqu'à l'attache de l'épée).
- 2026-12-06 (Claude, fil « Coder les 20 nouveaux combos des héros ») : **5 nouveaux combos de Demain-9** (audit des
  héros 2026-12-05, §3.2 de `demain_9.md`). Paradoxe (retour qui traverse un écho en attente : il part tout de suite à
  100 % et marque), Ancre plongeante (Piqué ancre posée : l'ancre attend l'atterrissage, 3e rebond −0,5 s sur
  l'Aller-retour), Élan inversé (écho d'Élan plein, ancre posée : part de l'ancre vers Demain-9), Contre-temps (retour
  qui touche un ennemi en préparation : interrompu, + jauge d'ultime ; ni Élite ni boss), Talon suspendu (percée sur
  une cible marquée : −50 % de recharge du dash, une fois par 2 s). Réglages : `demain_9.json > combos`. Tests :
  `tests/integration/heroes/demain_9_audit_combos_test.gd`. `enemy_base.gd` : `is_winding_up`, `interrupt_windup`.
- 2026-12-06 (Claude, fil « Coder les 20 nouveaux combos des héros ») : **5 nouveaux combos de Sévère** (audit des
  héros 2026-12-05, §3.2 de `severe.md`). Sceau porté (Comète à travers le Sceau : il avance de 3 m), Retour brûlant
  (croissant qui revient en traversant le Sceau : lui prend une pulsation et brûle, 20), Éclats enflammés (éclat de
  l'Éventail qui frôle un croissant posé : ×1,5 et explose au contact), Couronne scellée (vague de l'ultime qui atteint
  le Sceau : détonation ×1,5), Contre-sort (tir renvoyé par un croissant : −0,5 s sur la recharge du Sceau). Réglages :
  `severe.json > combos`. Tests : `tests/integration/heroes/severe_audit_combos_test.gd`.
- 2026-12-06 (Claude, fil « Coder les 20 nouveaux combos des héros ») : **5 nouveaux combos de Brèche** (audit des
  héros 2026-12-05, §3.2 de `breche.md`). Riposte de faille (remparts relancés ≤ 0,3 s après un coup encaissé en garde :
  traversants, étourdissent 0,5 s), Bélier blindé (dash en garde avec du stock : garde consommée, stock ajouté à l'onde
  d'arrivée, tag `belier_blinde`), Rupture chargée (clic ≤ 12 ticks après une Poussée pleine = Rupture tout de suite),
  Ancre de rempart (plongée ≤ 0,4 s après une convergence, réception à ≤ 2,5 m : faille depuis la convergence ×2, tag
  `ancre_rempart`), Bastion relevé (ultime en garde avec ≥ 20 de stock : 3 murs 3 s qui arrêtent les tirs). Réglages :
  `breche.json > combos`. Tests : `tests/integration/heroes/breche_audit_combos_test.gd`.
- 2026-12-06 (Claude, fil « Coder les 20 nouveaux combos des héros ») : **5 nouveaux combos du Fantassin** (audit des
  héros 2026-12-05, §3.2 de `fantassin.md`). Rattrapage en dash (dash à ≤ 1,2 m de la lame en vol depuis ≥ 0,25 s :
  rattrapage −50 % et clic suivant = finisher), Estoc dévorant (pointe de l'estoc plongeant sur une cible à 3 marques :
  arrachage 36 + éclat, sans réduire la recharge), Moulinet-Lame (lame lancée pendant les ticks actifs du Moulinet
  + 6 ticks de tolérance : 8 lames en cercle, ½ dégâts, 6 m), Estoc chargé armé (relâché dans la fenêtre de rappel :
  bonus de rappel ×2 et 4 premiers ticks invulnérables ; le rappel ne coupe plus la charge), Lame montante ×1,5 après
  un finisher qui touche. Réglages `fantassin.json > combos` (`dash_catch`, `plunge_devour`, `spin_throw`,
  `armed_thrust`, `jump_cancel.finisher_mult`) ; code `player.gd`, `hero_moves.gd`, `boomerang.gd` ; tests
  `tests/integration/heroes/fantassin_audit_combos_test.gd` (11). data_version 151. Non joué à la main.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA ») : **liseré de préparation plus fin** (rendu AAA, écart
  n° 3 : en préparation d'attaque, le liseré rouge additif couvrait tout le corps fin des Faucheurs, la mêlée devenait un
  amas rose uni). Éclat du corps en préparation `telegraph_body_mix` 0,04 → 0,015. `RimFlash.configure` lit `feedback.json > rim > telegraph_sharpness` (6) et `hit_sharpness` (3,
  inchangé) ; seul le bord de la silhouette s'allume en préparation, la texture peinte reste lisible. Ennemis et boss.
  Planche repos / avant / après `production/qa/evidence/rendu-aaa-2026-12-06/liseret-preparation-repos-avant-apres.jpg`
  (`tools/qa/capture_liseret.gd`). data_version 149. Lisibilité du télégraphe à confirmer en jeu.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA ») : **finition de l'image** (rendu AAA, écart n° 2 :
  image molle sous le TAA, aplats sans grain). La vignette de la Cour et de la Fonderie devient une passe de finition
  `assets/shaders/post_finish.gdshader` : netteté adaptative façon CAS, aberration chromatique légère dans les coins,
  grain de film fin (surtout dans les ombres), vignette inchangée. Réglages `arena_grade.json > finish`, posés par
  `ArenaGrade.apply_finish` ; qualité basse : vignette seule. `post_vignette.gdshader` gardé (plus utilisé). Radôme non
  branché (pas de vignette). Captures `production/qa/evidence/rendu-aaa-2026-12-06/`. data_version 150. À juger sur le PC.
- 2026-12-06 (Claude, fil « Améliorer le rendu graphique AAA ») : **relief de la pierre de la Fonderie** (rendu AAA,
  écart n° 1 relevé en Forward+ : sol et arcades en aplats sans normale, loin du moodboard aux dalles biseautées).
  Nouvel include `assets/shaders/stone_relief.gdshaderinc` (biseau des arêtes, dalles gondolées, grain, taches,
  arêtes usées plus claires) branché sur `fonderie_floor` et `fonderie_stone` ; réglages `arena_fonderie.json > relief`
  (`floor`, `stone`), posés par `src/levels/arena/stone_relief.gd`. Défauts neutres : la Cour qui réutilise le sol est
  inchangée. Captures `production/qa/evidence/rendu-aaa-2026-12-06/`. data_version 147. À juger sur le PC (GPU).
- 2026-12-06 (Claude, fil « Avancer le jeu chaque nuit ») : **à-coup de l'invité au premier boss** (suite du débit
  coop). L'apparition du premier boss figeait l'invité 320 à 480 ms : le préchauffage montrait le boss puis le libérait,
  et son modèle `bos_<id>_rig.glb` partait avec. `ReplicaWorld.prewarm` garde désormais une référence sur chaque modèle
  de boss (`BossPreload.model_paths`). Banc : image la plus longue 60 à 84 ms (avant ≈ 500), pointe 31 à 33 ko/s.
- 2026-12-06 nuit (Claude, fil « Avancer le jeu chaque nuit ») : **débit réseau de la coop sous le budget** (ADR-0015
  point 12, < 40 ko/s descendants). Mesure : l'état d'emplacement (portefeuille, forge et ses refus, XP…) repartait en
  entier (≈ 2 ko) à chaque gemme, 2 à 8 ko/s. Désormais seules les clés changées partent (`src/net/slot_delta.gd`, la
  barre d'XP part entière) ; un `_slot_states.erase` force toujours l'envoi complet. Le verdict du banc réseau moyenne
  une seconde d'à-coup de l'invité (image > 250 ms) avec la précédente, pointe brute plafonnée à 60 ko/s
  (`tools/net/verdict.py > stall_aware_peak`). Banc : moyenne 25 à 27 ko/s (avant ≈ 28), Cour, Cour de jour, Radôme,
  Fonderie, prédiction, reconnexion, rejouer : OK. À part : l'invité fige ≈ 500 ms vers la 4e seconde de partie.
- 2026-12-06 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **légendaires d'ultime refaits** (audit des héros,
  accord de Juan David). Brèche : Citadelle inversée attire depuis 1,5 × le rayon, vague sans recul, étourdit 0,6 s ;
  Citadelle chargée garde 3 s (stock repris relancé seul). Fantassin : Ressac d'acier à pleine puissance (0,65 → 1,0,
  bonus de la Tempête d'Emprise), arrache l'Emprise, aspire la meute. Sévère : Double couronne 0,8 → 1,0, la seconde
  vague pose 3 braises ; Couronne des bûchers 0,6 → 0,75, une touche par bûcher. Demain-9 : Point zéro rejoue 50 % de
  l'ultime sur le dernier écho (104 en duel, avant 11,7) ; Trois temps échos ×2 et marques de 6 s. data_version 146.
  Non joué à la main.
- 2026-12-06 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **écarts GDD / données** (audit des héros). GDD
  aligné sur les données (combo du Fantassin 12/12/30, recharge de la lame 3,5 s, marques 12, Sceau en quatre pulsations,
  flammèches 18, Frappe céleste devant elle, Piqué de Demain-9) ; valeurs de repli du code alignées sur les JSON ;
  modèle de puissance de Sévère (`skill_bonus_per_cast` 115 avec la détonation). data_version 145.
- 2026-12-06 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **passif de Sévère « Braise royale »** (audit des
  héros, priorité 3 : passif vide). Croissants et tessons/éventail posent une braise (3 max, 4 s) ; la détonation du Sceau
  les consomme, 10 dégâts par braise (`roster_kit.gd > _consume_braises`, `passive.braise`). Ligne du guide du hub et
  textes du Sceau mis à jour (fr.po). data_version 144. Non joué à la main.
- 2026-12-06 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **saut et estoc du Fantassin** (audit des héros,
  priorité 2). Combo 12/12/30 (le coup 1 tue le Pétard), estoc plongeant 34 → 26, récupération 14 → 18 ; la Lame montante
  ne sort que dans la fenêtre de combo (`jump_cancel.window_only`, `hero_moves.gd > on_jump`). Référence du test d'or
  réécrite (commit à part). Banc inchangé (89 / 417 / 462). data_version 143. Non joué à la main.
- 2026-12-05 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **combo de Demain-9 rabotée** (audit des héros,
  priorité 2). Combo 21/23/55, Ricochet 38, recharge 2,6 s, bonus de marque 34, plancher de recharge 1,4 s
  (`cooldown_cut_floor`) : Premier pas + Boucle temporelle ne descendent plus sous 1,4 s. Banc : cible 120,1 → 115,8,
  vague 360,4 → 355,2. data_version 142. Non joué à la main.
- 2026-12-05 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **Sceau de Sévère** (audit des héros, priorité 2).
  Pulsation 32 → 20, rayon 3,6 ; la détonation monte avec les pulsations déjà tombées : 40 + 25 par pulsation
  (`roster_kit.gd > _zone_total`). Poser plusieurs Sceaux d'affilée ne paie plus. data_version 141. Non joué à la main.
- 2026-12-05 nuit (Claude, fil « Rééquilibrer les kits des 4 héros ») : **abus de Brèche corrigés** (audit des héros,
  priorité 2). La garde stocke les dégâts avant armure (`packet.base`), conversion 0,6, plafond 40 ; pas d'attaque
  pendant la garde ; déplacement ×0,7 en garde ; à l'expiration, un stock non lancé part tout seul (`auto_throw`).
  Le Bélier prend sa récupération dans sa recharge (`dash_attack.cooldown_after_recover`). data_version 140.
  Non joué à la main. Build armure (augments) non touché : attend l'accord de Juan David.
- 2026-12-05 soir (Claude, fil « Rééquilibrer les kits des 4 héros ») : **ultimes du Fantassin, de Brèche et de Sévère
  renforcés** (audit des héros). Fantassin : lames 18 → 30 par passage, l'éclat d'Emprise ne charge plus l'ultime s'il ne
  touche personne (`player.gd > rust_rip`). Brèche : Citadelle 76 → 90, stock de garde ajouté (`ultimate.stock_ratio`).
  Sévère : Couronne 82 → 95, préparation 1,0 → 0,7 s. data_version 139. Non joué à la main.
- 2026-12-05 soir (Claude, fil « Rééquilibrer les kits des 4 héros », branche `claude/project-thread-dk9sdl`) :
  **ultime de Demain-9 refait** (audit des héros `audits/heros-2026-12-05/`, priorité 1). Avant : 1 appui de 18 + 1 écho
  sur une cible seule (36 dégâts, moins qu'un talon), préparation 1,1 s, trajet vulnérable. Maintenant `strikes` 4 appuis
  de 26 répartis à tour de rôle (`roster_kit.gd > ultimate`), un écho par appui : 208 en duel, 52 par ennemi sur 4 ;
  préparation 0,6 s, `invulnerability` 1,4 s jusqu'au retour. data_version 138. Non joué à la main : à ressentir en jeu.
  Suite : ultimes du Fantassin, de Brèche et de Sévère, puis les abus (Bélier, Sceau, combo de Demain-9, estoc).
- 2026-12-05 soir (Claude, fil « Régler l'éclairage et le post-traitement », branche `claude/project-thread-o1aq0k`) :
  **éclairage chaud / froid de la Fonderie** (note du rendu du 2026-12-05, point 1 : « lumière bleue plate », note 4/10,
  post-traitement 3/10). Constat en Forward+ (Vulkan logiciel) : un voile bleu de brouillard volumétrique (0,004) et
  une brume exponentielle forte (0,009) noyaient toute l'arène, soleil froid à 0,7. Maintenant : lumière principale
  chaude et basse (ombres longues), nouvelle lumière d'appoint froide sans ombre à l'opposé (nœud `Appoint`,
  `arena_look.gd`, clés `fill_*` du rendu peint, absente si `fill_energy` manque : Cour et Radôme inchangés), ambiance
  plus basse, brume de profondeur légère (`fog_density` 0,0045), brouillard volumétrique clair qui prend les rayons du
  soleil (`moon_fog_energy`), SSAO et lueur un peu plus forts. Le rendu « classique » rend le soleil, son orientation et
  la brume d'origine. Réglages : `arena_fonderie.json > lighting_peint`. Étalonnage `ArenaGrade` inchangé.
  Captures avant / après : `production/qa/evidence/eclairage-2026-12-05/`. data_version 137. À valider sur le PC (GPU).
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/dechirures-*`) : **déchirures à la place
  des portails** (avis extérieur, retenu par Juan David). `gates.look.style = tear` : fente cramoisie de 2,5 × 4 m
  (`assets/shaders/fx_wave_tear.gdshader`, `wave_gate_marker.gd`) qui s'ouvre en 1 s à l'annonce, pulse pendant la pause,
  se referme en 0,5 s quand la file est vide ; violette en Faille ; chevrons gardés, lumière 6 m. Portails de pierre
  retirés (`gate_portals.enabled` false, script gardé) ; dalle gravée à chaque point (`src/levels/wave_gate_slab.gd`,
  `gate_slabs`, 6 cm, sans collision), Fonderie comprise. Captures `production/qa/evidence/dechirures-2026-12-05/`.
  Référence Linux du test d'or mise à jour (commit à part).
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/pause-solo-*`) : **pause solo 6 → 8 s**
  (`arena_waves.json > break_time`, avis extérieur). GDD alignés ; référence Linux du test d'or du solo mise à jour (écart
  voulu, commit à part). La coop garde `coop_break`.
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/faille-portails-*`) : **Faille à 2 puis
  3 portes, 4 portes au plus** (avis extérieur, retenu par Juan David). `WaveGates.count(..., rift)` + `pick_more`,
  `wave_manager.gd > _add_rift_gates` ouvre les portes en plus au début de la vague de Faille (violettes).
  `arena_waves.json > gates.rift_count / rift_count_late / rift_late_from_wave / max_count`. GDD R9b, F6b, réglages.
  Captures `production/qa/evidence/faille-portes-2026-12-05/` (`tools/qa/capture_faille_portes.gd`).
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/renforts-distance-*`) : **renforts de
  boss à 4 m minimum du héros** (avis extérieur, priorité 2). `SpawnPlacer.keep_away` (pur, sans hasard) écarte le point
  demandé par le boss (Contremaître, Grand Recycleur, œufs de la Mère Crachat), `arena_waves.json > boss_add_min_distance`.
  Test d'intégration vu en échec sans le correctif.
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/apparition-son-*`) : **son à chaque
  apparition de groupe** (avis extérieur, priorité 1). `wave_manager.gd > _announce_group_sound` joue
  `arena_waves.json > spawn_sound.event` (`spawn_group`, P2, spatialisé) une fois par groupe et pour chaque renfort de boss,
  sans rafale (`min_gap` 0,6 s, `merge_radius` 6 m). Sons montés par `tools/audio/build_spawn_sfx.py` depuis la banque
  locale (BOOM Library Cinematic Series, crédits mis à jour). Non écouté dans le cloud : à régler au casque
  (`audio.json > spawn_group.volume_db`). L'invité d'une coop en ligne ne l'entend pas encore (apparitions côté hôte).
- 2026-12-05 (Claude, fil « Appliquer l'avis sur les portails », branche `claude/project-thread-d8od4w`) : **portails
  allégés** (avis extérieur `audits/avis-portails-apparitions-2026-12-05.md`). Cour et Radôme : 4 points de porte au lieu
  de 8 et 6 (milieux des côtés, 24 et 25 m), porte allumée et portail de pierre à l'échelle `gates.look.scale` 0,7
  (`wave_gate_marker.gd`, `wave_gate_portal.gd`), `gates.spread` 3 → 2,2 m. Hub : Astrolabe 0,6 → 0,3, reculé et descendu
  sous les tours ; anneau bleu `PORTAL_R` 5,4 → 3,5 m, lumière 2,4 → 1,4 (portée 15 → 10). Fonderie inchangée (pas de
  portail bâti). Captures `production/qa/evidence/portails-{avant,apres}-2026-12-05/`, `hub-*-portails-2026-12-05.png`.
  data_version 130. Suite : son par apparition, renforts de boss à 4 m, pause solo 8 s, Faille à 3 portes, déchirures.
- 2026-12-05 nuit (Claude, tâche planifiée, branche `claude/project-thread-i675rk`) : **coop en ligne sur toutes les
  cartes**. Avant : la coop en ligne jouait toujours la Cour de nuit (`net_session.gd` chargeait `ARENA`). Maintenant
  l'hôte choisit la carte au salon (bouton « Carte », départ = carte de l'écran de lancement), elle part aux invités
  dans `setup.map` avec la graine, l'invité la valide (`parse_setup` : carte connue et `online`) et charge la même scène
  (`NetSession.arena_path`). `arena_maps.json` : `online: true` partout, `data_version` 127. Harnais : `--map=<id>`
  (`tools/net/run_two.sh`), la sonde écrit la scène chargée et le verdict la compare. Vérifié à deux jeux reliés
  (connect, match, predict) sur Cour de jour, Radôme et Fonderie : même scène, empreintes identiques, prédiction OK.
  Captures `production/qa/evidence/net-salon-*-carte-2026-12-05.png`. Constat hors chantier : la pointe de débit du
  scénario `match` dépasse parfois 40 ko/s sur la Cour, aussi sur `main` (46,5 ko/s mesurés dans le cloud).
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit ») : **audit complet, dernier lot (4 points)** :
  14 — désaturation progressive portée par le décor de la Cour (paramètre global `decor_saturation`, shaders du décor),
  plus par l'Environment ; la Fonderie garde son plafond sur l'Environment ; 44 — métal, rugosité, usure procédurale et
  détails chauds ambre par matériau (`enemies.json > materials > tank`, `bosses.json > contremaitre > model > materials`),
  cartes PBR cuites prioritaires ; 45 — une ReflectionProbe par carte (`arena_maps.json > maps.<carte>.reflection_probe`),
  coupée en qualité basse, LightmapGI et SDFGI non faits (bake éditeur, mesure GPU) ; 47 — TAA sans MSAA par défaut,
  FSR 2 sous l'échelle 1, option « Résolution native », réglages v4 (migration de l'ancien MSAA 2x). À valider sur le PC
  en Forward+ : sonde (Cour de nuit plus sombre ?), Tank de nuit, FSR 2, ciel de jour non désaturé. data_version 126.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit ») : **audit complet, lot 11 (8 points)** :
  37 — valeur affichée à côté des curseurs, mode daltonien des codes danger (`feedback.json > colorblind`,
  `src/core/danger_palette.gd` : télégraphes, lueurs d'ennemis et de boss, flaques, alertes du HUD ; l'hôte envoie la couleur
  d'origine) ; 41 — file d'annonces bornée en bande haute (`hud.json > announce`), carte du boss sous sa barre, ramassages
  dans le bandeau (texte 3D coupé) ; 46 — un seul tonemapper AgX pour les arènes (`arena_grade.json > tonemap`, exposition
  1,15) ; 65 — compresseur sur Général, réverbération par carte (`arena_maps.json > reverb`), bus Voix prêt (aucune voix
  encore) ; 66 — fondus musicaux calés sur la mesure (`audio.json > music > tempo`) ; 67 — le Radôme sans décor détaillé
  suit SSAO et lueur ; 74 — GDD alignés sur les durées d'arrêt sur image de `feedback.json` ; 76 — relief semé avec la
  graine de la partie en local. À régler en jeu : réverbération, attente de mesure (jusqu'à 2,5 s), palettes daltoniennes,
  exposition commune. data_version 125.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit ») : **audit complet, lots 8 à 10 (19 points)** :
  7 — pendant l'Étourdi, les coups passent jusqu'au seuil de phase suivant, boss à 2 phases gardé à 1 PV (décision de
  Juan David, GDD boss-scriptes mis à jour), pas de `hit_landed` à 0 dégât ; 8 — gains de déséquilibre par étiquette pour
  chaque kit (`bosses.json > stagger > tag_gains`) ; 13 — la Fonderie hérite d'`arena_look.gd` (ArenaGrade, qualité,
  profil `fonderie`) ; 15 — sol mat au centre (masque radial d'humidité) ; 17 — couleurs de rareté de la bible ;
  18 — accent des icônes dans la couleur du héros ; 20 — planchers de texte 18/16 px (`UiTheme`) ; 24 — les compétences
  critiquent, l'esquive lue n'est dépensée que par un coup `empowered` ; 25 — Tank : orientation figée à 55 % de la
  préparation, cône rouge au sol ; 26 — télégraphe rouge franc de jour, tentures de la Cour désaturées ; 28 —
  `pitch_var` par événement, couches d'impact feu et faille (foudre : son manquant) ; 33 — l'arrêt sur image ne fige plus
  la caméra ; 34 — kick de FOV du dash soumis à « Secousse », FOV par défaut 70° ; 35 — chiffres de dégâts bornés à
  90 px et fusionnés ; 36 — éclat critique réduit, seuil de lueur 1,05 ; 39 — recharges en secondes, ultime en % puis
  halo ; 40 — jauge de déséquilibre 12 px ivoire avec libellé ; 42 — HUD en fondu sous l'écran d'amélioration ; 53 —
  une seule table de budget (`budget`), clés de secours retirées. Point 23 (Sévère au banc) : banc avec vague
  convergente sur la branche locale `lot9-p23-wip`, non intégré (tests rouges, Sévère 0,71). data_version 124.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit ») : **ennemi coincé dans le mur de la Fonderie** (bug signalé
  par Juan David). Cause : collision du muret épaisse de 1 m, une mêlée repoussée fort la traversait (Jolt) ; le filet
  `SpawnPlacer.escaped` ne ramenait pas un ennemi enfoncé dans le muret (seuil au dos du mur). Correction en données :
  `arena_fonderie.json > wall.thickness` 1 → 4 m (face intérieure inchangée), `arena_maps.json > escape_margin` 2,5 → 1,8.
  Test `fonderie_arena_match_test.gd > test_wall_holds_a_crowd_knocked_hard_against_it`. Cour et Radôme ont le même seuil
  au dos du mur, non modifiés. data_version 123.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit », branche `claude/project-thread-h25jp2`) : **audit complet,
  lots 6 et 7 (10 points)** : 60 — bourse sur une ligne, à côté des onglets ; 62 — textes visibles passés en clés de
  traduction ; 64 — télégraphe sonore propre au Pétard ; 70 — logique de partie réservée à l'hôte ; 71 — gains de méta de
  l'invité bornés ; 48 — matériaux d'effets partagés et réservoir audio ; 49 — étincelles de mort plafonnées (10
  émetteurs) et grands effets sous plafond ; 50 — quota de coups répliqués partagé par frappeur
  (`host_replicator.gd > take_hits`) ; 51 — l'invité redemande l'image complète après 3 écarts d'empreinte de suite
  (`net.json > hash_resync_after`, `image_request_cooldown_s`) ; 52 — réglages du héros lus dans `hero_controller.json`
  (seul écart : `dash.fov_lerp_k` 20 → 12, valeur réelle du jeu), gravité des ennemis dans `enemies.json > ai`.
  Restent à trancher (52) : `hero_dash.gd` inutilisé mais testé, `step_forward` non lus, `coyote_ticks` contraire à la
  règle « à la Smash ». data_version 122. Tests de régression vus en échec avant correction.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit », branche `claude/project-thread-h25jp2`) : **audit complet,
  lots 4 et 5 (11 points)** : 29 — pause possible sur l'écran d'amélioration en solo (`pause_menu.gd`, `levelup_ui.gd`) ;
  30 — relance liée à l'action `offer_reroll` et texte composé avec `binding_label` (à la manette en solo : croix haut,
  plus Y) ; 32 — échecs de renommage signalés (`save_failed`), options écrites via `.tmp` (`profile_service.gd`,
  `settings_service.gd`) ; 54 — confirmation avant Quitter en partie (`pause_menu.gd > quit_warning_key`) ; 56 — le dash
  annule la ruée de l'Estoc chargé (`player.gd > _dash_ready`) ; 59 — élision dans les noms d'Uniques
  (`unique_generator.gd > compose_name`) ; 58 — plancher de recharge du dash pour le Sablier (`player.gd >
  _dash_floor_left`) ; 61 — noms des stations du hub gardés à l'écran (`hub_station.gd > clamp_label_center`,
  `hud.json > hub_station_label`) ; 63 — données cassées signalées au menu titre, objets lus une fois (`game_data.gd`,
  `item_database.gd`) ; 72 — fermeture UPnP sans gel (`upnp_helper.gd`, `net.json > upnp_stop_wait_ms`) ; 73 — lame
  boomerang sans fonction anonyme qui capture le héros. data_version 121. Tests de régression vus en échec avant
  correction ; suite complète 2690 cas (2 échecs de `profile_save_perf_test.gd` dus à un autre Godot qui tenait le
  profil, verts relancés seuls).
- 2026-12-04 nuit (Claude, tâche planifiée, PR #206) : **à-coups à l'arrivée des boss**. Sonde
  `tools/perf/mesure_arrivee_boss.gd` (chronomètre scène, `_ready`, `_spawn_boss` et les 30 images suivantes). Constat :
  les pics de 145 et 170 ms du rapport cloud de #179 viennent du chargement direct de la **scène** du boss (75 à 330 ms),
  qui n'arrive que **sans écran** (préchargement en tâche de fond coupé par `LoadPolicy`). Sur le PC, la scène est déjà
  préchargée ; seul le modèle 3D (`bos_<id>_rig.glb`, ≈ 5 ms) se chargeait à l'entrée. Il est maintenant préchargé aussi
  (`src/gameplay/waves/boss_preload.gd`, `WaveManager._preload_bosses`/`_boss_model_ready`) et tenu toute la partie.
  Tests : `tests/unit/waves/boss_preload_paths_test.gd`, `tests/integration/waves/boss_arrival_preload_test.gd`,
  `arena_load_policy_test.gd` étendu aux modèles. Non mesurable ici : la 1re image avec rendu (shaders, effets d'arrivée).
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit », branche `claude/project-thread-h25jp2`) : **audit complet,
  lot 3 (5 points)** : 6 — mémoire de clic bornée à `input.buffer_seconds` avant la fin du coup, Sévère garde le clic
  jusqu'au retour d'un croissant (`player.gd`, `attack_runner.gd > ticks_left`) ; 10 — coop : Quitter et la fermeture de
  fenêtre envoient l'adieu avant de quitter (`net_session.gd > quit_game`, `leave_then`) ; 11 — coop : budget de pas par
  invité côté hôte et trames trop en avance rejetées (`input_channel.gd`, `net.json > input_step_budget_margin`,
  `input_max_lead_ticks`) ; 14 — plafond de saturation respecté (`arena_grade.gd > saturation_at`,
  `arena_grade.json > decor_desaturation`) — la désaturation par matériaux du décor reste à faire ; 16 — élites signalées
  par la taille et un liseré neutre, teinte du type gardée (`enemy_base.gd > _make_elite`, `enemies.json > elite.visual`).
  data_version 120. Tests : `hero_attack_buffer_test.gd`, `net_quit_test.gd`, `net_input_budget_test.gd`,
  `arena_saturation_test.gd`, `elite_tint_test.gd` (vus en échec avant correction). Suite complète : 2658 cas verts.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit », branche `claude/project-thread-h25jp2`) : **audit complet,
  lot 2 (5 points)** : 5 — dash et saut tamponnés (`hero_controller.json > input.buffer_seconds`, `player.gd >
  _tick_input_buffers`) ; 31 — profil en lecture seule : plus de défaite d'abandon ni de suppression des marqueurs, et
  marqueurs effacés seulement si la sauvegarde réussit (`profile_service.gd`) ; 57 — un ennemi tombé hors de l'arène ne
  compte plus comme un kill (`enemy_base.gd > died_by_hero`, `wave_manager.gd > _on_enemy_died`) ; 68 — coop : un choix
  « périmé » sur l'offre d'un autre joueur est refusé sans lui envoyer cette offre (`net_session.gd`, offer_choice) ;
  69 — coop : changement d'étal du Marchand après fermeture de la session sans erreur (`net_session.gd`).
  Tests : `hero_input_buffer_test.gd`, `profile_read_only_test.gd`, `fallen_enemy_kill_test.gd`,
  `net_offers_test.gd` (+2) (vus en échec avant correction).
- 2026-12-03 (Claude, fil « Remplacer les placeholders 3D », PR #202, branche `claude/project-thread-az743d`) :
  **audit visuel, lot 7 : placeholders et matériaux**. 1) **Boss « plastique »** : cause = rendu, pas modèle (rugosité
  ≥ 0,75 et métal ≤ 0,15 partout, aucun relief). `tools/blender/pbr_bake.py` cuit en plus de la texture peinte une carte
  ORM (G rugosité, B métal : arêtes usées en métal nu poli, rouille et suie mates, peinture semi-mate, saleté rugueuse
  dans les creux ; mêmes masques de bruit que la texture peinte) et une carte normale (arêtes arrondies, tôle martelée,
  rayures, piqûres, trame, grain). Les 4 boss et les 5 accessoires (`bos_prop_*`) reconstruits avec `build_bosses.py` /
  `boss_props.py` (bpy 5.3) : géométrie, os et clips identiques (triangles et bornes vérifiés). `toon.gd > is_pbr` :
  un matériau à cartes garde rugosité/métal (spéculaire 0,5) ; `boss_model.gd` ne les écrase plus. 2) **Caisses du
  convoi** : épave modélisée `assets/models/props/prp_convoi_epave.glb` (`tools/blender/convoy_wreck.py` : chariot couché,
  roues cerclées, caisses en planches à cornières, tonneau, bâche, corde ; 13 156 tris, 4,2 × 4,8 × 1,5 m, origine au
  sol, timon vers +Z), chargée par `event_director.convoy_visual(events.json > convoi_ecrase > model)`, repli sur les
  primitives ; data_version 119. Tests : `tests/unit/vfx/toon_pbr_test.gd`, `tests/integration/events/convoy_wreck_model_test.gd`,
  `boss_models_test.gd > test_boss_painted_material_keeps_its_baked_pbr_maps` (vu échouer sur les anciens modèles).
  Captures `production/qa/evidence/materiaux-2026-12-03/` (`tools/qa/capture_materiaux.gd`, planche avant/après).
  À juger sur PC (Forward+, les captures sont en OpenGL logiciel) : boss métalliques plus sombres (lisibilité de nuit),
  reflets en mouvement. Reste : l'épave n'a toujours pas de collision (elle avance pendant l'escorte) ; ennemis
  (`build_enemies.py`, même pipeline : `pbr = True` sur le Builder) et dalles des arènes non traités.
- 2026-12-03 (Claude, fil « Trouver une banque d'animations pour les héros », branche `claude/project-thread-ym473q`,
  PR #197, fusionnée sur demande de Juan David) : **prototype banque d'animations pro sur Sévère** (choix de Juan
  David). Plan et inventaire : https://claude.ai/artifact/4wV8FNqCte9cTYYnUGu5DZ. Outil `tools/art/recibler_ual_severe.gd`
  (Quaternius UAL Standard, CC0, copie glTF J-Ponzo hors dépôt) -> `assets/animations/severe_banque.res` (11 clips) ;
  branchement par données `heroes/severe.json > animation_bank` (enabled faux = clips d'origine) via
  `roster_animator.gd > apply_bank` (+ clés « hit » et « death ») ; données v118. Repos, combo 3 coups, charge, impact
  et mort remplacés ; lévitation, élévation, dash, plongeon, sceau et couronne gardent leurs clips. Tests :
  `tests/integration/heroes/severe_animation_bank_test.gd`, suite complète 2411 verts. Captures :
  `production/qa/evidence/severe-banque-avant-apres-2026-12-03.png` (planche), `severe-banque-jeu-avant-apres-2026-12-03.png`.
  Reste : avis de Juan David en jeu ; menu et fiche du héros lisent encore PROFILES (repos d'origine) ; prochaine étape
  logique = UAL 2 + Mixamo pour sceau/couronne, puis re-rig humanoïde de Brèche et Demain-9.
- 2026-12-04 (Claude, fil « Corriger les défauts de l'audit », branche `claude/project-thread-h25jp2`) : **audit complet
  du jeu** (75 points, `/mnt/project-files/audits/audit-complet-2026-12-04.md` du projet ; points manette mis de côté par
  Juan David, point 43 « on garde ») puis **lot 1 de corrections (5 points)** : 75 — en coop, les portes de la vague 1
  étaient tirées pendant l'attente du démarrage, sans graine ou avec celle du hub (`wave_manager.gd > _match_started`) ;
  9 — défaite d'équipe : un invité coupé (`net_absent`) comptait comme vivant (`match_server.gd > _team_wiped_now`) ;
  21 — tué pendant un coup ou une ruée, le héros reprenait ce coup à sa réapparition (`player.gd > _die`, `respawn`) ;
  22 — le Mur d'acier de Brèche pare aussi les orbes des Tireurs (`player.gd > _front_block`) ; 12 — avertissement
  d'abandon propre à l'hôte en ligne (`pause_menu.gd > abandon_warning_key`, `fr.po > pause.abandon_warning_host`).
  Tests : `coop_start_gates_test.gd`, `coop_team_wipe_test.gd`, `hero_death_attack_test.gd`,
  `hero_advanced_combos_test.gd` (+1), `pause_abandon_warning_test.gd` (vus en échec avant correction).
- 2026-12-03 (Claude, fil « Illustrer le menu et alléger les textes », branche `claude/project-thread-bivjs1`) : **audit
  visuel, axe 8 (menu) et reste de l'axe 3 (textes en jeu)**. Écran de préparation : vignette illustrée de la carte choisie
  (nom en Cinzel, badge jour/nuit, description) qui remplit le panneau à moitié vide (`src/ui/map_vignette.gd`, images
  `assets/ui/maps/*.jpg` + `map_art.json`, générées sans IA par `tools/art/gen_map_art.py` depuis les illustrations
  validées ; La Fonderie déjà prévue pour la PR #193). Choix du héros (solo et coop) : une seule carte a l'air choisie
  (cyan, halo, barre d'accent, losange) ; survol et focus clavier = liseré ivoire et équerres, sans cyan
  (`hero_card.gd > visual()`). Texte de prise d'objet : nom en Cinzel puis effet plus petit en Inter, décalé à droite du
  héros (`item_pickup_fx.gd`, `loot_items.json > pickup_fx`). Tests : `map_vignette_test.gd`, `hero_card_visual_test.gd`,
  `item_pickup_text_test.gd`. Captures : `production/qa/evidence/menu-illustre-2026-12-03/` (`tools/qa/capture_menu_illustre.gd`).
  À juger au PC : vignettes en mouvement, taille du texte de prise en combat. Hors champ : HUD (#200), cartes (#201).
- 2026-12-04 (Claude, même fil et même PR #196) : retours de Juan David sur les boss épiques. 1) **Phrases retirées**
  sous le nom (sous-titres `sub` et `phase_titles` supprimés de `bosses.json`, carte = épithète + NOM ; phase = NOM +
  « PHASE II »). 2) **Arrivée des boss** (`src/vfx/boss_arrival.gd`, posé par `boss_model.gd`, réglages
  `feedback.json > boss_arrival`) : `intro_time` 4 s (4,5 s le Grand Recycleur) ; le boss est enfoui puis sort de terre
  en accélérant, à-coups de secousse croissants, poussière, éclats et braises, lueur du sol à sa couleur, grondement
  `boss_arrival_rumble` (synthèse, `tools/audio/gen_boss_arrival_sfx.py`) ; à l'impact (55 % de l'entrée) onde d'air,
  débris, fumée, éclair, petit bond, `boss_slam`, puis rugissement (clip `intro`), carte-titre, flash, gel 90 ms, et la
  barre se remplit. Bandes cinéma dès l'apparition. Présentation seule (ADR-0005). Captures
  `production/qa/evidence/boss-arrivee-2026-12-04/` (outil `tools/qa/capture_boss_arrivee.gd -- <boss>`). Reste : juger
  au PC la durée (4 s), la profondeur et l'intensité ; pas de plan de caméra dédié (piste suivante si besoin).
- 2026-12-03 (Claude, fil « Rendre les combats de boss épiques », PR #196, branche `claude/project-thread-49rl36`) :
  **boss épiques** (Juan David : « la barre de vie […] super simple », « rendre le boss beaucoup plus épique »).
  1) **Barre de vie** dessinée en code (`src/ui/hud_boss_bar.gd`, réglages `hud.json > boss_bar`) : cadre en pointe,
  dégradé, traîne claire des dégâts, graduations, marques de phase en losange qui éclatent au franchissement,
  « PHASE II » et pourcentage ; elle se remplit pendant l'entrée (`fill_share` × `intro_time`). Phase lue sur la vie :
  marche aussi chez l'invité. Logique pure `boss_bar_model.gd` (`fill_ratio`, `trail_step`, `markers_passed`,
  `roman`, `phase_line`). 2) **Mise en scène** locale (`src/ui/hud_boss_show.gd`, `feedback.json > boss_show`) :
  entrée = bandes cinéma + flash à la couleur du boss + secousse + carte (épithète, NOM, sous-titre) ; phase = flash,
  gel d'image 180 ms du boss et de la caméra (hitstop, pas de ralenti global, ADR-0005), carte « PHASE II » + titre ;
  mort = gel 260 ms, flash, secousse (pas de carte : l'offre ou l'écran de fin s'ouvrent aussitôt). Remplace les
  bannières génériques boss/phase de `hud_extra.gd`. 3) **Textes** `bosses.json > epithet, phase_titles` (+ `sub` de
  l'Astrarique) : propositions à valider. 4) **Musique** : thèmes par couches = base seule pendant l'entrée, puis
  couches qui montent de phase en phase (`music_model.gd > boss_layers / boss_phase_of`, `audio.json > music >
  boss_layers`). PC (`tools/audio/SFX/.integration/music/`) : `combat_contremaitre.wav` et `combat_final.wav`
  présents ; manquent `combat_mere_crachat.wav` et `combat_astrarique.wav` ; l'Astrarique n'a aucun thème publié
  (joue la musique d’arène). data_version 117 (108 à 116 pris par d'autres fusions). Tests : `boss_bar_model_test.gd`, `music_model_test.gd`,
  `boss_fight_test.gd > test_epic_boss_bar_fills_during_intro_then_phase_card_and_death_effects_play`. Captures
  `production/qa/evidence/boss-epique-2026-12-03/` (outil `tools/qa/capture_boss_epique.gd`). Reste : invité en coop
  (pas de signal de phase répliqué : la barre change de phase mais la carte de phase ne s'affiche pas chez lui) ;
  juger au PC le rythme des cartes, l'intensité du flash et du gel, le volume des couches.
- 2026-12-03 (Claude, fil « Unifier le HUD de combat », branche `claude/project-thread-me86ec`, PR non fusionnée) :
  **HUD unifié** (audit visuel du 2026-12-03, axes 3 et 6). Un seul cadre : `UiTheme.hud_plate` (plaque `CelestePlate`,
  fond 88 %) pour les coins (éliminations, relances, vies), les offres en attente (étoile or), les alliés (couleur du
  joueur), les mutateurs, la sauvegarde, les annonces et l'aide des touches ; plus de `StyleBoxFlat` à bord net dans le
  HUD. Lexique : « Éliminations » partout (compteur classique, bilan, « Série d'éliminations », textes d'objets et de
  mutateur). Vie haute vert jade `#4CB88A` (`combat_hud_model.gd`). Touches : `settings_model.gd > key_label` affiche la
  touche physique dans la disposition du joueur (AZERTY : Z Q S D, plus de « WASD » dans le tutoriel et les icônes) et
  « Espace / Échap / Entrée » en français. Aide des touches : construite d'après `tutorial.json > keys` (plus de « ZQSD »
  en dur), seulement pour les profils à moins de 3 parties, 25 s (`hud.json > controls_hint`). Annonces : bandeau de
  40 px en haut sous la vague, sur plaque (`hud.json > banner`), au lieu de 84 px au centre. Tests
  `tests/unit/ui/hud_unify_test.gd`. Captures `production/qa/evidence/hud-{unifie,layout,top-and-corners}-apres.png`
  et `hud-unifie-avant.png` (`tools/qa/capture_hud.gd -- unifie apres`). À juger au PC : ZQSD sur clavier AZERTY, teinte
  jade, densité de l'aide, bandeau d'annonce en mouvement. Non touché : `arena.tscn` (texte en dur masqué par le code),
  `fonderie_test.tscn`, `cour_des_astres_morts.tscn` (aides propres aux scènes de test).
- 2026-12-03 (Claude, fil « Corriger les bugs de coop et des dégâts », branche `claude/project-thread-iwxn82`, PR non
  fusionnée) : **retours du test coop à 3 (Sévère hôte, Fantassin, Demain-9)**. 1) **Saut de Demain-9** : saut + attaque
  = piqué qui rebondit sur l'ennemi, décidé chez l'hôte ; quand l'invité prédisait autrement, il plongeait au sol, était
  reposé 2 m plus haut puis faisait le yo-yo. L'élan de l'hôte est rejoué en entier et gommé comme un recul
  (`src/net/prediction.gd`, `player.gd > _apply_net_acks`) ; test `tests/integration/net/prediction_demain_dive_test.gd`.
  2) **Dégâts trop hauts / barre du boss** : le chiffre additionnait sans fin les coups de TOUS les joueurs sur la même
  cible tant qu'ils ne s'arrêtaient pas (0,25-0,5 s) → « 50 000 » ; plafonné à 0,6 s de coups (`feedback.json > numbers >
  merge_max_s`). Et un boss arrêté à son seuil de phase annonçait le coup entier alors qu'il n'en perdait qu'une partie
  (ou rien pendant l'Étourdi au seuil) : `boss_base.gd` corrige `final_damage` (chiffre, total de partie, coups réseau).
  PV des boss en coop inchangés (bosses.json > coop, ×3,7 à 3 joueurs : choix de design, non touché). 3) **Attaques des
  autres invisibles en coop** : les invités ne recevaient que des « gestes » (animation) ; l'hôte envoie maintenant les
  trames de chaque héros (`EventBatch.E_FRAMES`, protocole réseau 5) et l'invité les rejoue sur la réplique au tick
  d'affichage (`player.gd > puppet` : présentation seulement, position/PV/dégâts de l'hôte ; `replica_world.gd`,
  `host_replicator.gd`). Corrige aussi les croissants de Sévère figés. Test à 3 joueurs
  `tests/integration/net/net_guest_puppets_test.gd`. 4) **Mode infini** noté dans `design/gdd/game-concept.md` > Idées à
  explorer (rien de codé). Suite du 2026-12-04 (réponse de Juan David) : 5) **chacun ne voit que ses propres
  chiffres de dégâts** (`DamagePacket.attacker_slot`, emplacement du héros dans les drapeaux des coups réseau
  `EventBatch.with_attacker`, `Feedback.shows_number_for`) ; 6) **PV des boss en coop** `k` = `s` = 1,0 (×2 / ×3 / ×4,
  données v116 ; choix délégué, analyse dans le GDD Multijoueur PVE > Boss en coop, CA-07 révisé à [0,78 ; 1,05]).
  Reste à valider à 2-3 PC : voir la PR (liste de vérifications).
- 2026-12-03 (Claude, fil « Prendre la prochaine story du sprint », PR #189, branche `claude/project-thread-gh4n1m`) :
  **portes des vagues bâties dans le décor** (suite des portes du 2026-12-02). Un portail de pierre permanent à chaque
  point de porte, tourné vers le centre (`src/levels/wave_gate_portal.gd`, construit par `WaveManager._build_gate_portals`,
  hôte et invité) : piliers solides (couche 1 : on ne les traverse pas, aucune apparition n'y tombe), socle, imposte,
  tête en plein cintre, clé, corniche, fond sombre. Annoncée, l'arche rouge s'allume pile dans l'ouverture, sans son
  ancien encadrement fantôme (`look.stone_hidden`) ; les ennemis sortent de l'ombre. Réglages `arena_waves.json >
  gate_portals` (Cour, pierre claire) et `arena_maps.json > radome > gate_portals` (béton gris) ; `data_version` 115 ; La Fonderie (#193) sans portails pour l'instant (`gate_portals.enabled` faux, à habiller en style industriel).
  Tests `tests/unit/waves/wave_gate_portal_test.gd` (5) + CA-16 étendu (`wave_gates_flow_test.gd`). Suite complète
  2 377 cas : seul `solo_golden_test` changeait (piliers = nouveaux obstacles : le parcours scripté et les apparitions
  bougent ; le Fantassin y meurt une fois) → référence Linux régénérée (commit à part), stable sur 2 passages.
  Captures `production/qa/evidence/portes-baties-2026-12-03/` (rendu Compatibility, Cour et Radôme).
  Reste : avis de Juan David en Forward+ (teinte de la pierre la nuit, portails proches de la caméra au Radôme) ;
  la référence golden Windows éventuelle.
- 2026-12-03 (Claude, fil « Ajouter une mécanique de progression », PR #192, branche `claude/project-thread-4yhjcu`) :
  **enchantement d'objets chez le Forgeron** (GDD Artisanat d'objets R3, F3 ; la Sève de Néon tombait sans servir).
  Écran du Forgeron en deux onglets (« Arme » : voies et mutations, inchangé ; « Objets · N sève » : enchantements ;
  les deux ensemble débordaient en 1080p). Sélecteur « ◀ objet ▶ » puis 3 propositions tirées dans le nouveau flux
  `craft:<slot>` au premier affichage de l'objet et gardées (rouvrir ne relance pas) ; un enchantement par objet,
  1 sève + 30 or, stats × rareté (`forge.json > enchant`, data_version 108). Stats sous `enchant:<objet>`, posées une
  seule fois (sinon un enchantement de PV max soignait à chaque achat : trouvé par la relecture). Sauvegardé avec la
  forge (suspension). Code : `src/gameplay/items/enchantments.gd` (règles pures), `run_forge.gd`, `match_server.gd`
  (`enchant_items`, `enchant_choices`, `buy_enchant`…), `forge_shop.gd`, `forge_shop_model.gd`, `fr.po`, `rng.gd`.
  Tests `tests/unit/items/enchantments_test.gd`, `tests/unit/ui/forge_enchant_model_test.gd`,
  `tests/integration/forge_enchant_test.gd` ; captures `production/qa/evidence/enchantement-2026-12-03/`
  (`tools/qa/capture_enchant.gd`). Décisions de Claude à valider : 8 effets de stats (pas encore feu/foudre/vol de vie
  sur coup), puissance par rareté, prix. Reste : invité réseau (section cachée), relance des propositions (R6),
  garde-fou F4, son et éclat à l'enchantement, icône de la sève dans la bourse (losange provisoire), fusion (R2).
- 2026-12-03 (Claude, fil « Corriger l'occlusion caméra en mêlée », branche `claude/project-thread-x1hq5e`) : **occlusion
  caméra** (audit visuel du 2026-12-03, axe 5 : « dans la mêlée, le premier plan bouche la vue »). Présentation seulement
  (ADR-0005), bras de caméra et collisions inchangés. 1) Un ennemi plus proche de la caméra que le héros qui le recouvre
  à l'écran, ou collé à l'objectif, devient translucide (`GeometryInstance3D.transparency`, max 0,65, boss exclus) puis
  redevient opaque. 2) Le décor (pierre de la Cour, pierre/murs/grilles de la Fonderie, panneaux/béton/roche/balisage du
  Radôme) est percé d'un trou tramé autour du héros quand il est entre la caméra et lui, et s'efface à moins de 0,35–0,9 m
  de l'objectif ; sols et dessus jamais percés, ombres intactes. Fichiers : `src/vfx/hero_occlusion.gd` (piloté par
  `hero_readability.gd`), `assets/shaders/occlusion_cutout.gdshaderinc` (+ 2 lignes dans 8 shaders de décor),
  `project.godot [shader_globals] occl_*`, `feedback.json > hero_readability > occlusion`, GDD Contrôleur R5 et cas
  limites. Tests : `tests/unit/feedback/hero_occlusion_test.gd` (14), `tests/integration/combat/hero_occlusion_melee_test.gd`
  (4). Captures `production/qa/evidence/occlusion-camera-2026-12-03/` (outil `tools/qa/capture_occlusion.gd`). Reste à
  juger au PC : trame du trou avec le TAA, force de la translucidité, trou dans le décor du Radôme en partie réelle.
  Note : une suite d'intégration lancée SEULE en premier affiche des erreurs `wave_gates.gd:81` (Rng non semé au premier
  chargement d'arène) ; déjà vrai sur `main` pour `hero_readability_melee_test.gd`, sans lien avec ce lot.
- 2026-12-03 (Claude, fil « Ajouter une nouvelle mécanique de combat », PR #194, branche `claude/project-thread-5i9zju`) :
  **se mettre à couvert** (GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur : ligne de vue vérifiée depuis
  le centre », jamais codé jusqu'ici). Une zone d'effet (paquet `area`) ne touche plus une cible si un élément fixe du
  décor (StaticBody3D du calque 1 sans `combat_profile` : mur, colonne, fût, socle, estrade) coupe le segment du centre
  du coup (+0,6 m) au buste de la cible (+0,9 m ; boss +2 m). Dans les deux sens : explosion du Pétard, onde de choc des
  boss, zones des héros. Exceptions (décision de Claude) : zones douces, cible à < 0,5 m du centre, et zones de boss à
  forme exacte (`exempt_tags` : pendule, cadran, alignement, presse, scie, aimant, jet, pièges…) pour que leur télégraphe
  ne mente pas. Code `src/gameplay/combat/area_cover.gd`, appel dans `Combat.apply` (serveur). Données
  `enemies.json > ai > area_cover` (`enabled` false = ancien comportement), data_version 113 (107 à 112 déjà pris sur main).
  Tests `tests/unit/combat/area_cover_test.gd` (6), `tests/integration/combat/area_cover_test.gd` (7, vraie physique) ;
  suite complète 2 397 / 2 397 (test d'or du solo inchangé). Vraie arène (Cour, socle de 0,9 m, Pétard qui explose) :
  derrière le socle 100 → 100 PV, à découvert à même distance 100 → 70 ; captures
  `production/qa/evidence/couvert-2026-12-03/` (outil `tools/qa/capture_couvert.gd`). Reste : ressenti à la main
  (rien ne montre encore au joueur que le couvert l'a protégé : petit éclat de pierre sur l'obstacle à envisager) ;
  le cercle du Pétard englobe toujours un héros à couvert.
- 2026-12-03 (Claude, fil « Illustrer les cartes d'amélioration », branche `claude/project-thread-wmtvl1`) : **cartes
  d'amélioration illustrées** (audit visuel du 2026-12-03, axe 8, première moitié : le menu n'est pas traité ici). Chaque
  carte solo a une zone d'illustration en haut : fond commun « Cour des Astres Morts », halo additif de la couleur de
  rareté (plus fort au survol / à la sélection), emblème en métal peint avec ligne d'énergie, fondu vers l'encre sous la
  ligne de rareté. 14 emblèmes (6 familles, 4 héros, mobilité, aimant, Unique, repli) produits sans IA par
  `tools/art/gen_card_art.py` → `assets/ui/cards/` ; choix de l'emblème et mise en page dans `assets/ui/cards/card_art.json`
  (Unique → objet → héros → famille → repli). Code : `src/ui/levelup_card_art.gd`, `levelup_card.gd` (carte 380 → 450 px
  de base). La bande coop reste sans image (compacte). Tests `tests/unit/ui/levelup_card_art_test.gd` ; captures
  `production/qa/evidence/levelup-{offer,rarities}-2026-12-03.png`. À juger au PC : taille des emblèmes, cartes d'un même
  héros qui partagent l'emblème, hauteur de l'écran à 1280×720.
- 2026-12-03 (Claude, fil « Appliquer l'audit visuel du jeu », branche `claude/project-thread-doj4of`, PR #199 fusionnée) :
  **audit visuel, lot 1 : télégraphes au sol et étalonnage commun des arènes** (`/mnt/project-files/audits/audit-visuel-2026-12-03.md`,
  axes 2 et 1). 1) Télégraphes : la bande rouge pure du grappin du Contremaître (et toutes les marques des boss) devient
  un décal translucide : voile léger plus dense près du bord, bord lumineux fin, **jauge de timing** qui se remplit de
  l'origine vers le bord (front lumineux, pulsation à la fin), zone pleine quand l'attaque est active. Shader
  `assets/shaders/fx_telegraph_decal.gdshader`, matière `src/vfx/telegraph_decal.gd`, réglages `feedback.json >
  telegraph > decal`. Branché sur `BossZones.mark_*` (+ `set_progress`) et les 4 boss, les flaques `hazard.gd`, la zone
  du tutoriel et l'entraînement du hub (`TelegraphDecal.spawn_disc`). Réseau : l'invité reconstruit la même matière
  (`world_props.gd`, clé « g ») et la jauge voyage dans l'octet d'opacité. 2) Arènes : `src/levels/arena/arena_grade.gd`
  + `assets/data/arena_grade.json` (profils night / day) : courbe ombres froides / hautes lumières or sur la Cour et le
  Radôme, brume et ciel teintés le jour. **Choix artistique en attente de Juan David** (option recommandée « jour
  céleste » appliquée). data_version 112 (109 à 111 pris par d'autres fusions). Tests : `telegraph_decal_test.gd`,
  `arena_grade_test.gd`, `world_props_test.gd` (+2), `net_replication_test.gd` adapté. Captures avant/après :
  `production/qa/evidence/telegraphes-2026-12-03/` (outil `tools/qa/capture_telegraphes_sol.gd`). Reste : test à la
  main (lisibilité en mouvement, mêlée), La Fonderie (PR #193) à brancher sur `ArenaGrade` quand elle sera fusionnée ;
  hors lot : impact (axe 4) et HUD (axe 6) dans d'autres fils, occlusion caméra, placeholders 3D, cartes illustrées.
- 2026-12-03 nuit (Claude, tâche planifiée « Grand chantier de nuit », PR #186, branche `claude/project-thread-i675rk`) :
  **viseur fixe, morceau 2** (suite de #181 ; décision de Juan David du 2026-12-02 : « tout part vers le viseur »).
  1) Compétences, charges (lâcher et orientation), ultimes (et leurs montées en charge), plongée, piqué de Demain-9,
  attaque en dash sans dash, frappe aérienne de Sévère et parade de face de Brèche suivent la visée de la trame
  (`player.gd > aim_forward`, lacet du viseur) au lieu du pivot de la caméra (les deux diffèrent en vue à l'épaule).
  2) Le Sceau de Sévère se pose sous le viseur, entre `aim.ground_min_m` (1,5 m) et sa portée (`player.gd >
  aim_ground_distance`, `AimRules.ground_distance`, hauteur mesurée au-dessus du vrai sol : juste aussi en lévitation).
  3) La lame du Fantassin (et l'éventail de `unique_recall_blades`) monte quand on vise vers le haut ; viseur baissé :
  à plat (à 1,1 m elle touche déjà les ennemis au sol). 4) **Aide à la visée à la manette** (`aim_assist_rules.gd`,
  `player.gd > gamepad_aim_assist / nudge_camera`, `local_input.gd > gamepad_look`, `hero_controller.json > aim >
  assist`) : seulement quand le stick droit bouge, jamais à la souris ; ennemi visible à moins de 6° du centre et
  30 m : caméra × 0,55 au centre (1 au bord du cône) et glissement vers lui à 14°/s au plus selon l'appui ; option
  « Aide à la visée (manette) » (Options > Jeu, `aim_assist`, `fr.po`). Présentation locale : la visée de la trame vient
  toujours de la caméra (rien de neuf côté réseau). Trame sans visée (bot, rejeu, test d'or) : inchangé. `data_version`
  111 (105 sur la branche, puis après la 110 de main). Tests : `aim_rules_test.gd` (+4), `aim_assist_rules_test.gd` (6), `tests/integration/heroes/aim_skills_test.gd`
  (vus échouer avant le changement ; dont trame avec / sans visée, Sévère en lévitation, pas d'aide à travers un mur).
  Relecture de code indépendante : 0 bloquant ; Sceau trop court en l'air, lames du rappel à plat, doc et tests faibles
  corrigés. Décisions prises seul : Sceau sous le viseur (et non toujours à pleine portée), lame à plat quand on vise
  bas, réglages de l'aide (6°, × 0,55, 14°/s), aide active par défaut. **Non vérifié : à la manette sur le PC** (force
  du collage et du ralentissement, ressenti), captures (aucun changement d'image fixe : à juger en mouvement).
- 2026-12-03 (Claude, fil « Ajouter de l'impact aux coups », PR #198, branche `claude/project-thread-uqolav`) : **impact des
  coups du héros** (audit visuel du 2026-12-03, axe 4 : « seul le chiffre réagit »). Tout existait mais trop faible ou
  coupé ; repris en feedback local (ADR-0005), sans toucher aux dégâts ni au serveur. 1) **Flash** : pic blanc de 2 images
  sur tout le corps puis déclin expo vers la couleur d'attaque (décision du 2026-11-23 gardée pour la traîne) ; critique
  plus fort et ×1,3 plus long ; repli photosensible = liseré faible plafonné (6/s), jamais de pic blanc
  (`src/vfx/hit_flash_curve.gd`, `rim_flash.gd > hit`, `flash_gate.gd > resolve`, `enemy_base.gd > _flash(crit)`,
  `replica_world.gd`). 2) **Écrasement** du corps visuel qui garde le volume (`hit_squash.gd`, `hit_common.squash`, pas
  sur les boss). 3) **Hit-stop par paliers** hit 50 / heavy 80 / crit 90 / finisher 100 ms, budget 160 ms/s ; Sévère :
  projectile critique = « crit » (`player._deal_attack_hits`, `roster_kit.impact_feel(…, is_crit)`). 4) **Secousse** :
  la caméra lit enfin `feedback.json` (ShakeModel, bruit lisse, roulis aussi pendant le gel) au lieu de 0,35 / 2,5 en
  dur ; combo 0,25, crit 0,4, projectile 0,15 (Sévère secoue enfin) ; **kick directionnel** (`camera_kick_model.gd`,
  `shake.kick`), coupé avec l'option secousse 0. 5) **Étincelles** : plus de doublon CPU+GPU (la gerbe CPU ne sert
  qu'en secours), gerbes GPU par palier light 10 / heavy 18 / crit 24 / finisher 28, cône 30–45°, vie 0,28 s ;
  photosensible : éclat ×0,5, pas de lumière. 6) **Chiffre critique** : pop d'échelle 1,8 → 1, vie 0,85 s, contour
  14 px (lu du JSON). data_version 110 (après la 109 de La Fonderie jouable). Tests : `hit_flash_curve_test`,
  `hit_feel_tiers_test`, `hit_spark_tiers_test`, `enemy_rim_flash_test` (+), suite complète 2 445 / 2 445.
  Captures avant/après depuis la caméra de jeu : `production/qa/evidence/impact-coups-2026-12-03/` (planches
  `planche-*-avant-apres.jpg`, outil `tools/qa/capture_impact_coups.gd -- <avant|apres> <héros> <crit 0|1>`).
  Reste à juger sur le PC (carte graphique, en mouvement, plusieurs ennemis) : intensité du pic blanc
  (`flash.core` 0,22, `rim.hit_emission` 0,5 : en rendu logiciel la silhouette devient blanche pleine 2 images),
  ressenti du hit-stop et du kick, couleur du chiffre critique #FFD933 proche de l'or des récompenses #FFC93C
  (arbitrage), taux de critique de base à 0 (les critiques n'existent qu'avec des objets). Non fait : hit-stop prédit
  côté invité en coop, critiques de Brèche non transmis à `impact_feel`, autres secousses en dur (ultimes, objets).
- 2026-12-03 (Claude, fil « Ajouter un ennemi ou une arène », PR #193, branche `claude/project-thread-iarfik`) :
  **La Fonderie jouable**, 3e arène (4e choix au lancement, après la Cour de nuit, la Cour de jour et le Radôme) (bible d'art § La Fonderie, moodboard
  `arene-industrielle.png` ; GDD Arène procédurale règles 3, 4b, 4e, 7 et Dependencies « portes ≥ 5 »). Scène de partie
  `src/levels/fonderie/fonderie_arena.tscn` (héritée de `arena.tscn`, comme le Radôme) : `fonderie_terrain.gd` (cour
  48 × 48 m, muret de collision, deux socles bas, habillage `fonderie_decor.gd` de la scène de test, inchangé) et
  `fonderie_look.gd` (ciel couvert froid, brume, réglages de la scène de test). Données `arena_fonderie.json` (nouveau
  domaine), `arena_maps.json > fonderie` (demi-côté d'apparition 22,5 m, bord des boss 24 m, 8 portes), `fr.po`,
  data_version 113 (107 à 112 déjà pris sur main). **Perf** : le décor de la scène de test faisait ≈ 3 400 appels de dessin ;
  en partie ses boîtes sont fusionnées par matériau et par côté (`merge_by_material`) → ≈ 600 (budget 2 000) ; les
  ogives ne sont pas fusionnées (elles disparaissaient). Hors coop en ligne (`online: false`, comme le Radôme). Relecture indépendante : deux points de la grille de
  réapparition (`match_server.gd > safe_point`) tombaient dans les socles → `respawn_probe` (données de la carte) les
  écarte par un test de collision ; texte du menu corrigé (socles de 0,6 m trop bas pour arrêter un tir, qui part à 1 m). Tests
  `tests/unit/levels/fonderie_layout_test.gd`, `tests/integration/levels/fonderie_arena_match_test.gd`,
  `map_catalog_test`, `wave_gates_test`. Captures `production/qa/evidence/fonderie-jouable-2026-12-03/` (outil
  `tools/qa/capture_fonderie.gd`, rendu logiciel). Reste : partie à la main sur le PC (Forward+, ressenti des socles
  comme couvert contre les Tireurs, 60 ennemis) ; primitives ≈ 2,4 M à l'image (ombres du décor) à mesurer sur la
  RTX 4060 ; boss sur cette cour plus petite (48 m) à essayer ; après la PR #189, vérifier que les portes bâties
  s'affichent bien sur la Fonderie ; décor en primitives (à remplacer par de vrais modules, comme au Radôme) ; mutateur « Nuit Néon » sans effet sur la
  Fonderie (comme au Radôme : il vit dans `arena_look.gd`) ; décider si les socles doivent servir de couvert (les
  monter à ~1,3 m) ; `breche_aaa_fx_test > test_energy_wave_grows…` a échoué une fois dans la suite complète, vert 4 fois
  seul (fichier non touché, à surveiller).
- 2026-12-03 (Claude, fil « Avancer les tâches Best Slayer », PR #195, branche `claude/project-thread-raw3eq`) :
  **Faille Instable**, événement du GDD (R2, F3) absent du code. Portail violet (poids 7, dès la vague 6, solo) ;
  [Interagir] l'ouvre : 3 + ⌊vague ÷ 5⌋ coffres (max 8) à rafler AU CONTACT en 25 s (source de gains « chest »),
  et des ennemis sortent (moitié du budget d'une vague, `WaveComposer.compose`). Tous ramassés ou 25 s écoulées : elle
  se referme. Fichiers : `event_director.gd` (section Faille Instable, `open_breach`, `open_chest`), `event_rules.gd`
  (`breach_chest_count`, `breach_danger`), `breach_chest.gd`, `events.json > faille_instable`, données v107, modèle
  d'équilibrage (`balance_model.gd` : occupe la pause, le bot rafle l'or des coffres). GDD § Faille Instable.
  Tests `tests/unit/events/breach_rules_test.gd` (3), `tests/integration/events/breach_event_test.gd` (6, dont un
  vrai contact physique). Captures `production/qa/evidence/faille-instable-2026-12-03/`
  (`tools/qa/capture_faille_instable.gd`). Reste : chez l'invité (coop), son d'ouverture et de coffre, vrai modèle de
  coffre (primitives), test à la main sur PC.
- 2026-12-03 (Claude, fil « Ajouter un contenu du GDD au jeu », branche `claude/project-thread-oh4q77`) : **boss
  adaptatifs, morceau 1** (GDD n° 13, jamais codé jusque-là ; Juan David veut avancer la construction du jeu). Le jeu compte
  la direction des esquives de chaque joueur (vue de sa caméra) pendant toute la partie, avec décroissance toutes les
  3 min ; à son apparition et à chaque phase, le boss fige les habitudes (≥ 55 % sur ≥ 12 esquives) et multiplie le poids
  de l'attaque-contre (×2 au plus), puis le dit une fois en sous-titre (« Tu esquives toujours à gauche. »). Contremaître :
  gauche/droite → Chaîne, arrière → Crochet, avant → Pilon (à valider). Fichiers : `boss_adaptive.gd`, `boss_observer.gd`,
  `boss_base.gd`, `wave_manager.gd` (création + suspension), `hud_extra.gd`, `bosses.json > adaptive`, data_version 107 (après la fusion du Convoi Écrasé).
  Tests : `tests/unit/bosses/boss_adaptive_test.gd`, `tests/integration/bosses/boss_adaptive_flow_test.gd`. Non vérifié :
  en jeu au clavier (sentir la chaîne revenir plus souvent, lisibilité du sous-titre). Prochaine étape : contres des
  autres boss, variantes (R5), part de dégâts par source.
- 2026-12-03 (Claude, PR #187, branche `claude/project-thread-61rjus`) : **« Rejouer » passe par l'écran de chargement** (audit 2026-11-30, chantier 5). Avant : `reload_current_scene` gelait l'écran de fin pendant la construction de l'arène et l'arrivée du héros se jouait sans écran. Maintenant `hud.gd > _replay` relance la scène de la partie (la plus haute qui contient le HUD : le Radôme relance le Radôme, pas l'arène qu'il instancie, `match_scene_path`) par `LoadingScreen.launch`, comme depuis le hub. « Hub » inchangé (changement direct). Sorties injectables (`hud.leave_match`) : 3 tests de `end_screen_test.gd` pressent les vrais boutons (Entrée, droite + Entrée) et vérifient la scène visée, une seule sortie, la pause levée, aucun ralenti laissé. Suite complète 2 374 / 2 374. Captures `production/qa/evidence/rejouer-*-2026-12-03.jpg` (Cour et Radôme : fin, chargement, arène relancée ; `tools/qa/capture_rejouer.gd`). Écart GDD signalé, non tranché : Menus & hub R10 dit « Rejouer relance avec une nouvelle graine (ou la même si l'option est cochée) » ; le code garde la graine choisie (code BS saisi ou partie reprise : même graine à chaque Rejouer ; graine 0 = nouvelle graine) et l'option « même graine » n'existe pas. À valider par Juan David : enchaîner Rejouer sur son PC (durée de l'écran, arrivée du héros).
- 2026-12-03 (Claude, fil « Ajouter l'événement Convoi Écrasé », branche `claude/project-thread-coqchj`) : **Convoi
  Écrasé** (GDD Événements aléatoires, R2, 4e événement). Piller ([Interagir]) = or tout de suite + embuscade annoncée
  par les anneaux d'arrivée (aussi pendant la pause : `wave_manager.gd > AMBUSH_ANY_PHASE`) ; rester près = escorte, le
  convoi avance vers le centre, au bout : double or + offre d'objets (`convoy_escorted` → `_grant_reward_offer`). Données
  `events.json > convoi_ecrase` (`solo_only` : écarté à plusieurs, pas encore répliqué), data_version 106 (105 pris par la PR #191 des boss adaptatifs). Règles pures
  `event_rules.gd > convoy_*`, épave procédurale `event_director.gd > convoy_visual()`. Tests `convoy_rules_test.gd`,
  `tests/integration/events/convoy_event_test.gd` ; captures `production/qa/evidence/convoi-ecrase-2026-12-03/`
  (outil `tools/qa/capture_convoi.gd`). Reste : test à la main (ressenti piller/escorter, taille de l'embuscade),
  réplication coop, vrai modèle d'épave, le convoi traverse les obstacles bas (pas de collision).
- 2026-12-02 (Claude, fil « Affiner le viseur », branche `claude/project-thread-0iwhod`) : **viseur discret** (Juan David :
  « beaucoup trop épais et pas assez discret » ; « effet de visé uniquement si un ennemi est à portée »). Traits, point et
  coins plus fins, plus petits et moins contrastés (`hud.json > aim_cursor > crosshair`, nouvelles clés `outline_px`,
  `outline_alpha`, `target_alpha`, `target_margin_m`). Les coins n'apparaissent plus que si l'ennemi sous le viseur est à
  portée du coup de base du héros (`aim_preview().reach` + marge, mesurée depuis le héros). Test
  `aim_cursor_test.gd > test_target_corners_only_when_the_enemy_is_within_reach`, captures avant/après
  `production/qa/evidence/viseur-discret-2026-12-02/` (outil `tools/qa/capture_viseur_discret.gd`).
- 2026-12-02 soir (Claude, conversation avec Juan David, PR #177, branche `claude/2026-12-02-equilibrage-roles`) :
  **équilibrage par rôle** (option A du rapport de la PR #174). Rapport : `production/qa/equilibrage-roles-2026-12-02.md`.
  - Décisions de Juan David : profil de dégâts par rôle relatif au Fantassin (`heroes/roles.json > damage_profile`) :
    Rempart boss 0,65–0,8 et vague 0,9–1 ; Assassin 1,2–1,35 et 0,8–0,9 ; Arcaniste 0,8–0,9 et 1,2–1,35. Plancher
    solo : ×1,5 la durée maximale d'un boss. F1 devient indicatif. GDD Héros R7 et § « Profil de dégâts par rôle ».
  - Banc d'essai au mannequin : `tools/balance/banc_mannequins.gd`, mesures dans `heroes/<id>.json > balance > measured`.
    Le modèle des tests est recalé dessus (`balance_model.gd > calibration`).
  - Kits réglés : Brèche (combo, Remparts 26 → 42, onde 3,9 m), Demain-9 (combo 22/25/62, portée 2,4 m, Aller-retour),
    Sévère (Sceau 4 × 32, détonation 70, rayon 3,2 m, recharge 3,6 s ; croissants 11/14/32). La 1re passe de Sévère
    (Sceau 42, rayon 3,8 m) était trop forte en vraie partie et a été ramenée le même jour.
  - Tests réécrits sur la nouvelle règle, avec des listes exactes d'écarts connus (Sévère en vague au banc ; boss 2 et
    final « courts » selon le modèle ; Demain-9 sous sa bande à 20 min selon le modèle) :
    `heroes_balance_test.gd`, `boss_ttk_test.gd` (heures d'arrivée 8 / 19 / 25,5 min), `power_curve_test.gd`.
  - Le bot de `partie_mesuree.gd` ne joue plus Brèche comme une héroïne à distance.
  - Reste : partie à la main de Juan David (Demain-9 puis Sévère, graine 1 : durée du 1er boss, ressenti), qui tranche
    les PV des boss ; rythme de partie quand les vagues tombent vite (Sévère 17 à 21 min) ; objets de Demain-9 ;
    contrôle visuel de l'onde de Brèche et du Sceau agrandis.
- 2026-12-02 (Claude, fil « prochaine étape », PR #183, branche `claude/project-thread-rnc5we`) : **tutoriel complété**
  (feuille de route M1 : télégraphes, cartes, Faille ; validé par Juan David). 3 étapes de plus dans la checklist (10) :
  1) **zone rouge à esquiver** : quand c'est la consigne en cours, un cercle rouge (couleur du corps à corps,
  `feedback.json > telegraph > colors > faucheur`) s'annonce sous le héros 1,2 s puis frappe ; hors de 2,5 m à l'impact =
  réussi, sinon bandeau « TOUCHÉ · [Shift] » ; 2) **autel des cartes** (x 6, z 3 ; socle, trois cartes de verre aux
  couleurs des raretés) : panneau avec 3 vraies cartes (commun, rare, épique du héros), en choisir une valide ;
  3) **la Faille** (x −6, z 3 ; voile violet de l'arène réduit) : l'ouvrir explique risque et récompense. Fichiers :
  `tutorial.gd`, `tutorial_model.gd` (`telegraph_dodged`, `sample_cards`, classe `Drill`), `tutorial.json`
  (`telegraph`, `cards`, `rift`), `fr.po`, `rift_director.gd > portal_visual` (statique, réutilisé), `hub.gd` (bandeau
  `tutorial_telegraph_missed`). Tests : `tutorial_model_test.gd`, `tests/integration/menus/tutorial_test.gd`.
  Captures Forward+ `production/qa/evidence/tuto-etapes-2026-12-02/` (outil `tools/qa/capture_tuto_etapes.gd`).
  Non vérifié : en jeu au clavier sur le PC (timing de la zone rouge, son). Reste : l'autel est un socle simple
  (à remplacer par un vrai modèle) ; chronométrer un inconnu jusqu'à la vague 1 (critère M1 : < 3 min).
- 2026-12-02 (Claude, conversation avec Juan David, PR #181, branche `claude/2026-12-02-viseur-fixe`) : **viseur fixe
  type AAA, morceau 1** (Juan David : « Pas un grand fan du tout du viseur […] Le viseur doit être fixe […] Même si on vise
  vers le haut eh bien le projectile part vers le haut » ; décidé : tout suit le viseur, mêlée comprise, aide légère à la
  manette). Viseur au centre exact (point + 4 traits, écart à l'attaque, coins sur un ennemi visé) dans
  `src/ui/hud_aim_cursor.gd` (remplace le curseur flottant ; `aim_cursor_model.gd` ne sert plus qu'à `aim_preview`),
  option renommée « Viseur ». Visée : `player.gd > _aimed` (rayon du centre de l'écran → point visé → lacet et tangage
  depuis la poitrine, `aim_rules.gd`, `hero_controller.json > aim`), portée par la trame (`InputFrame.aim_yaw/aim_pitch`,
  paquet réseau 6 → 10 octets par trame, `MatchServer.sanitize_frame` borne le tangage à ±85°). Attaques de BASE : mêlée
  du Fantassin et de Demain-9 (secteur incliné, `HitQuery.wedge(... pitch)`), croissants de Sévère (vers le point visé,
  arrêtés au ras du sol), remparts de Brèche (3D). Trame sans visée (bot, rejeu, test d'or) : comme avant. Vérifié :
  suite complète verte, 10 nouveaux tests, captures `production/qa/evidence/viseur-fixe-2026-12-02/`, relecture
  indépendante « oui avec réserves » puis corrections. **Prochaine étape (morceau 2)** : compétences et ultimes vers le
  viseur (lame du Fantassin, charges, ultimes), arc d'épée incliné à l'image, aide à la visée manette (ralentissement +
  léger collage sur ennemi), bots qui visent en hauteur. Note décor : les fines lignes en croix de la sculpture d'anneaux
  de la Cour font un « second viseur » derrière le centre de l'écran.
- 2026-12-02 (Claude) : **dash du Fantassin lisible** (feuille de route M1, choix laissé à Claude par Juan David) :
  images rémanentes et sillon s'effacent près du héros, dès leur première image (`dash_trail.gd > near_fade`). Couverture
  77 % → 36 % (Forward+). Toute la ligne M1 « héros jamais couvert à plus de 50 % » est tenue pour les 4 héros.
  L'outil `mesure_couverture_heros.gd` nomme maintenant le groupe d'effets coupable au-dessus du seuil. PR à suivre.
- 2026-12-02 (Claude, mission à la demande « Mesurer les FPS en partie chargée », page Suivi, PR #179, branche
  `claude/2026-12-02-fps-partie-chargee`) : **outil de mesure des images/s en vraie partie chargée** (complète la scène
  synthétique `tests/perf/arena_60_enemies.tscn` de #157, où 60 ennemis restent figés autour d'un héros qui tourne).
  `tests/perf/partie_chargee.gd` (hérite du bot de `tools/balance/partie_mesuree.gd`, profil « moyen ») : passe
  `preparer` sans écran et accélérée jusqu'à la pause avant la vague 14, puis suspension (sauvegarde de reprise) ;
  passe `mesurer` avec rendu, V-Sync coupée, reprise de la partie et mesure de chaque image jusqu'à la victoire ou
  15 min réelles (vagues 14 à 20, 2e boss, boss final). Rapport `production/qa/perf/partie_chargee_<héros>_<date>.md`
  (logique pure `tests/perf/partie_chargee_rapport.gd`) : par vague, par boss et entre les vagues, images/s, 1 % bas,
  95e centile, saccades > 33 ms, GPU, traitement, simulation (IA + serveur + Jolt), appels de dessin, ennemis, et les
  10 images les plus longues avec leur moment. Profil à part `user://mesure_partie_chargee/` (progression et partie
  suspendue du joueur intactes) ; héros soigné sous 90 % des PV. Lanceur `tools/perf/mesure_partie_chargee.bat`
  (≈ 3 + 15 min ; `… severe`, `… breche carte=radome`). Doc `tests/README.md`. Tests
  `tests/unit/perf/partie_chargee_rapport_test.gd` (8).
  **Bug trouvé par la mesure et corrigé** : l'aimant du Grand Recycleur figeait tous les cubes rappelés et crachait une
  erreur à chaque tick dès qu'un cube rappelé était détruit en route (`grand_recycleur.gd > _tick_pulled`, transtypage
  d'un objet libéré ; 4 491 erreurs pendant un boss final). Test `boss_new_attacks_test >
  test_magnet_keeps_pulling_when_a_pulled_cube_is_destroyed`, vu échouer avant le correctif.
  **Mesure cloud sans rendu** (Xeon 2,1 GHz, 2 cœurs ; seuls les temps CPU ont un sens, indicatifs) :
  `production/qa/perf/partie_chargee_fantassin_2026-12-02_cloud-sans-rendu.md`. Pas de simulation (IA + serveur + Jolt)
  5,5 à 8,8 ms en moyenne par vague, 8 à 10 ms dans les pics de 20 à 30 ennemis, pour 6 ms prévus (ADR-0012 : simulation
  3,0 + physique 3,0) sur un processeur de serveur nettement plus lent qu'un processeur de PC de jeu ; traitement hors physique 3 à 5 ms.
  Réglage par défaut vérifié : boss final atteint à 27:57, 92 s mesurées avant le plafond ; 0 erreur de script.
  **À-coups** de 110 à 215 ms à l'arrivée des boss (Mère-Crachat, Grand Recycleur ; les scènes sont déjà préchargées :
  instanciation et `_ready`) et en vague 12 à 14 : à confirmer sur le PC, où ils seront plus courts mais sans doute
  visibles. Vérifié : suite complète 2 345 / 2 345 (après fusion de `main` jusqu'à #180), passe avec fenêtre sous xvfb (rendu
  logiciel : affichage et rapport OK, chiffres sans valeur). **Non vérifié : la mesure sur la RTX 4060** — c'est elle
  qui dit si l'objectif 60 images/s est tenu. Commits poussés sur la branche, PR #179, fusionnée dans `main` par Claude.
- 2026-12-02 (Claude, mission à la demande `s-son-portes`, page de suivi, PR #180, branche `claude/2026-12-02-son-portes`) :
  **les portes des vagues s'entendent** (suite de la PR #165 ; GDD Vagues R9b § Visual/Audio, Sons & musique R2).
  Quand une porte se dresse pendant la pause : `gate_announce` à la position de la porte (deux coups de tambour de
  guerre, pierre qui frotte, sol qui gronde ; P1 donc audible hors champ avec la direction, ni cloche ni cuivre réservés
  à `wave_start`) ; quand la vague part : `gate_open` (herse de métal qui grince et claque, coup sourd, air ; P2), sous
  la cloche de `wave_start`. Une fois par temps ; pause sautée (reprise de partie suspendue) = ouverture seule ; invité
  en coop : mêmes sons par `mirror_gates`. Sons montés par `tools/audio/build_gate_sfx.py` (prises réelles CC0 :
  BigSoundBank #2338, #0580, #3179, #2359, Kenney, qubodup ; aucune synthèse), crédits `assets/audio/CREDITS.md` et
  écran de crédits. Données : `audio.json` (`gate_announce` 0 dB, `gate_open` −5 dB), `arena_waves.json > gates.look >
  sound_announce / sound_open` (vide = muet), `data_version` 101. Code : `wave_gate_marker.gd` (`announce(with_sound)`,
  `open()`, liste `played` pour les tests), `wave_manager.gd > _prepare_gates(with_sound)`. Vérifié : suite GdUnit4
  complète 2 333 / 2 333 avant la relecture puis suite complète finale (voir PR) ; tests `wave_gate_sound_test.gd`,
  `wave_gates_flow_test.gd` (pause sautée vue échouer avant le correctif) ; vraie arène sous xvfb (pilote audio Dummy,
  bus Master enregistré) : annonce à 0,15 s de la préparation à 25 m de la caméra, nettement à gauche pour une porte à
  gauche (G −27 dB / D −32 dB), ouverture avec `wave_start` et `stage_start` au départ de la vague. Relecture de code
  indépendante : 0 bloquant, 3 points corrigés. **Non vérifié : à l'oreille** (pas de sortie audio dans le cloud) —
  caractère (tambour + pierre), niveau de l'annonce pendant la pause et sous la musique, ouverture pas noyée sous la
  cloche. Décisions prises seul : annonce en P1, pas de son propre aux vagues de Faille.
- 2026-12-02 (Claude) : **couverture du héros par ses propres effets mesurée** (feuille de route M1, seuil 50 %).
  Outil `tools/qa/mesure_couverture_heros.gd` (héros peint en magenta, rendus avec et sans effets, 10 captures à
  30 ennemis ; mesurer en Vulkan/Forward+). Résultats dans `production/qa/lisibilite/README.md`. Correctif : un chiffre
  de dégâts qui recouvre le héros local devient transparent à 80 % (`feedback_service.gd > _fade_numbers_over_hero`,
  `NumberLayout.over_hero_transparency`, `feedback.json > hero_readability > numbers`) : Sévère 63 % → 24 %.
  **Reste dépassé : dash du Fantassin, 77 %** (images rémanentes, `dash_trail.gd`, effets du Fantassin à régler avec
  Juan David). `data_version` à jour. PR #176.
- 2026-12-02 (Claude, mission à la demande « Suivi Best Slayer » `idee-2026-12-02-signal-coop`, PR #178, branche
  `claude/2026-12-02-signal-coop`) : **signal de coop** (GDD Multijoueur PVE L8). Action `team_signal` (clic molette,
  G en plus, croix bas ; `settings_model.gd`, remappable) : le centre de l'écran désigne un ennemi (pointe au-dessus de
  la tête + cadre en coins autour du corps), sinon un objet (autel, marchand, portail, stèle, butin : losange évidé),
  sinon le sol (fanion sur sa hampe). Couleur du joueur, étiquette « J2 · 15 m », halo sombre, rien au sol ; hors écran,
  pastille au bord, un cran plus près du centre que les portes de vague. Un signal par joueur, 5 s, effacé à la mort de
  l'ennemi ; un toutes les 0,6 s. Fichiers : `src/ui/hud_signals.gd` (visée, dessin, groupe `team_signals`),
  `src/gameplay/match/team_signal_rules.gd` (choix de la cible, cadence, filtre), `NetSession.send_signal` /
  `_guest_signal` / `_rpc_signal` / `ref_of_node` / `node_of_ref` (l'invité demande par `_rpc_request` « signal »,
  l'hôte filtre et renvoie aux autres), `HostReplicator.node_of`, méta `net_ref` sur les répliques, son `team_signal`
  (réutilise `hero_lock_1.wav`), `hud.json > team_signal`. Vérifié : suite GdUnit4 complète verte (2 318 cas), 14
  nouveaux tests (règles + hôte/invité en mémoire) ; captures Cour (nuit) et Radôme (jour) dans
  `production/qa/evidence/signal-coop-2026-12-02/` (outil `tools/qa/capture_signal_coop.gd`) ; relecture DA
  indépendante « oui avec réserves » puis corrections (étiquette J1-J4, contour, hampe du fanion, pastilles décalées).
  Non vérifié : vraie partie en ligne à deux PC, son à écouter, rendu Forward+. Reste noté par la relecture : style
  encore « plat » à côté du HUD gothique (pas d'ornement), pointe blanche un peu proche du chevron de [Clic D].
- 2026-12-02 (Claude, mission à la demande « Jour et nuit selon la carte choisie avant la partie », page de suivi,
  PR #173, branche `claude/2026-12-02-jour-nuit`) : **la Cour des Astres existe aussi en plein jour** (chantier 4 de la
  priorité lisibilité du 2026-11-23 ; Juan David : « le jour et la nuit […] ça va dépendre de la map qu'on choisit avant
  chaque game »). Écran « Nouvelle partie » : Cour des Astres · nuit / Cour des Astres · jour / Radôme 12 · jour.
  Champ `time` par carte (`arena_maps.json`, données v98, `MapCatalog.time_of_day`) ; scène `src/levels/arena/
  arena_jour.tscn` (hérite de l'arène, `map_id` « cour_jour ») ; `arena_look.gd > _dress_day` : ciel de cumulus du
  Radôme recoloré (cobalt, nuages dorés à ombres lavande), soleil chaud bas qui projette de longues ombres, ambiante
  lavande, sol sec et pierre gris lavande (`arena_layout.json > lighting_jour`, `lighting_peint_jour`, référence
  `design/art/concepts/ambiance_jour_v1.png`). Le contre-jour ne s'affiche plus dans le ciel (`sky_mode`). Écran de
  chargement : « Cour des Astres · jour ». Coop en ligne : Cour de nuit tant que la carte n'est pas transmise aux
  invités (même limite que le Radôme, mission « Coop sur le Radôme »). Décisions prises seul : une carte « Cour ·
  jour » plutôt qu'un choix d'heure séparé (la consigne lie l'heure à la carte) ; ciel de jour réutilisé du Radôme
  plutôt qu'un 3e shader. Relecture DA indépendante : NON à la 1re passe (« terne, gris, smog », ciel délavé), ses
  valeurs chiffrées appliquées en 2e passe. Tests `tests/integration/levels/cour_jour_test.gd`, `map_catalog_test.gd`.
  Captures Forward+ (lavapipe) `production/qa/evidence/jour-nuit-2026-12-02/` (planche, menu, chargement) ; outils
  `capture_graphismes.gd -- … <carte> <date>` et `capture_choix_carte.gd -- <carte>`. Reste : avis de Juan David en
  jeu ; chiffres de dégâts blancs un peu justes devant les nuages clairs (contour à épaissir si ça gêne, ticket UI).
  Au passage : `coop_bots_test` échouait au hasard en suite complète (erreur moteur « p.d == 0 » de
  `unproject_position` pour un ennemi pile dans le plan de la caméra) ; `hud_danger.gd` ignore ce cas pour l'image,
  test `tests/unit/ui/hud_danger_camera_plane_test.gd` vu échouer avant le correctif.
- 2026-12-02 (Claude, mission à la demande « Suivi Best Slayer », PR #165, branche `claude/2026-12-02-portes-vagues`) :
  **les vagues arrivent par des portes annoncées** (GDD Vagues & apparitions R9b, F6b ; idée retenue par Juan David le
  2026-12-02). Une porte par vague (deux dès la vague 4 et toujours à plusieurs), tirée dans le flux `spawns` parmi les
  portes de la carte (Cour : 8 à 24 m ; Radôme : 6 à 25 m, dont l'entrée sud), jamais celle de la vague précédente,
  deux portes d'une vague à ≥ 30 m. Annoncée pendant la préparation ou la pause : arche de 5,2 × 7 m tournée vers le
  centre, encadrement de pierre, arête et voile cramoisis `#C81E2E`, chevrons et lueur au sol
  (`src/vfx/wave_gate_marker.gd`, `assets/shaders/fx_wave_gate.gdshader`) ; hors écran, pastille « arche + chevron »
  au bord de l'écran, dans un coin bas quand la porte est derrière (`src/ui/hud_gates.gd`). Les groupes sortent à
  tour de rôle des portes (`src/gameplay/waves/wave_gates.gd`, `wave_manager.gd > _pick_gate_position`) ; héros sur la
  porte → l'autre porte, sinon l'anneau F6 ; les renforts de boss et le filet de sécurité gardent l'anneau. Portes
  sauvegardées avec la partie suspendue (`gates_prev`, `gates_next`) ; coop en réseau : envoyées aux invités dans les
  bits libres de l'état de pause (`EventBatch.STATUS_GATES_SHIFT`, `WaveManager.gate_status` / `mirror_gates`). Données
  `arena_waves.json > gates`, `gate_points`, `arena_maps.json` (Radôme), `data_version` 97 (89 à 96 pris en même temps sur `main`). Décisions prises seul (à
  valider en jeu) : nombre de portes, séparation 30 m, rayon de sortie 3 m, cramoisi (le `#E0331F` virait à l'orange de jour), repère HUD.
  Vérifié : suite GdUnit4 complète 2 189 cas, seul le test d'or échouait (écart voulu) → référence Linux régénérée à
  part, stable sur deux passages ; 16 nouveaux tests ; captures 1280×720 (Compatibilité, rendu logiciel) Cour et Radôme
  dans `production/qa/evidence/portes-vagues-2026-12-02/` (passe1 à passe4 = versions précédentes ; relecture DA indépendante : NON puis « oui avec réserves »). Non vérifié : rendu
  Forward+ sur carte graphique, coop en réseau en vrai (le relais des portes n'est testé que côté hôte), son d'annonce
  (aucun son dédié), bandeaux « VAGUE n » et d'événement qui couvrent la porte 2 s (HUD partagé, non touché).
  Commits poussés sur la branche `claude/2026-12-02-portes-vagues`, PR #165.
- 2026-12-02 (Claude, mission à la demande `s-equilibrage-20`, PR #174) : **parties de 20 vagues mesurées**, aucune
  valeur de jeu changée. Outil `tools/balance/partie_mesuree.gd` : une vraie partie complète jouée sans écran par un bot
  (≈ 6 fois le temps réel), JSON par vague (horloge, durée, éliminations, dégâts, morts, niveau, DPS, PV des ennemis) et
  par boss (arrivée, durée, DPS au contact, part au contact) ; `lancer_parties.sh` (2 parties à la fois, un profil
  chacune), `rapport_parties.py` (tableau), `dps_modele.gd` (DPS prévu par `tests/balance/balance_model.gd`), mode
  d'emploi `tools/balance/README.md`. Rapport `production/qa/equilibrage-20-vagues-2026-12-02.md` (12 parties de
  référence, relu par un agent indépendant) : Fantassin dans la cible (27:35, boss en 65 / 112 / 137 s) ; Brèche,
  Demain-9 et Sévère tapent 2 à 3 fois moins fort sur cible unique que le Fantassin et que le modèle (boss 2 à 5 fois
  trop longs, parties de 32 à 40 min) alors qu'ils font jeu égal en vague ; en solo le 1er boss arrive vers 8 min, pas
  à 10:00 que suppose le modèle. Le bot meurt bien plus qu'un humain : les morts ne sont pas jugées.
- 2026-12-02 (Claude, mission à la demande, PR #175, branche `claude/2026-12-02-ecran-credits`) : **écran de crédits**.
  Accueil > ligne secondaire > « Crédits » (à côté du Hub et de la Cour : l'ordre validé de l'accueil ne bouge pas).
  Sections Création, Polices, Sons, Musique, Modèles/animations/matières, Moteur, lues dans `assets/ui/credits.json`
  (mentions exigées mot pour mot : Oculus Audio Pack 01 et Fireball de qubodup en CC BY 4.0 avec lien de licence et
  « modifié », Cinzel et Inter OFL, Godot MIT, FreeType). « Licences complètes » déplie les textes OFL des polices
  (désormais livrés à l'export : `include_filter` de `export_presets.cfg`) puis la licence MIT de Godot et les 102
  composants tiers lus dans le moteur. Code : `src/ui/credits_model.gd`, `src/ui/credits_screen.gd`, branchement dans
  `src/ui/main_menu.gd`, clés `menu.credits` / `credits.*` dans `fr.po`. Correction : Inter est « © 2020 » (et non
  2016) dans `assets/ui/fonts/CREDITS.md`. Tests : `tests/unit/ui/credits_model_test.gd`,
  `tests/integration/menus/credits_screen_test.gd` (dont l'année FreeType comparée au moteur et le filtre d'export).
  Captures : `production/qa/evidence/credits-*-2026-12-02-1920x1080.jpg` (`tools/qa/capture_credits.gd`).
  **Règle** : toute nouvelle ressource sous CC BY ou OFL s'ajoute à `assets/ui/credits.json` le jour où elle entre dans
  le jeu (Kenney et OpenGameArt, arrivés avec la PR #170, y sont déjà).
  Décision prise seul : ligne « Création : Juan David — conception, direction artistique et développement » (à
  ajuster par Juan David : nom de studio, autres contributeurs).
- 2026-12-02 (Claude, mission à la demande `s-dissolution`, PR #172, branche `claude/2026-12-02-dissolution-ennemis`) :
  **ennemis qui se dissolvent à la mort** (GDD Feedback & juice « Mort d'un ennemi : dissolution »). La dépouille ne
  s'enfonce plus d'un bloc dans le sol. Dès 30 % du clip de mort, elle part en gros morceaux, de la tête vers les pieds
  (l'axe suit l'os le plus haut du squelette, même couché). Un fil clair teinté de la couleur du corps borde la
  découpe, avec une bande calcinée derrière, et quelques braises et un peu de suie en P4. Le corps a disparu en
  1,1 à 1,3 s, contre 1,7 à 2,1 s avant.
  Fichiers : `src/vfx/enemy_dissolve.gd`, `assets/shaders/enemy_dissolve.gdshader`, `enemy_animator.gd` > `_make_corpse`
  / `_start_dissolve` / `_ash`, `feedback.json` > `enemy_dissolve` (`enabled: false` = ancien enfoncement).
  Tests : `tests/unit/vfx/enemy_dissolve_test.gd`, vu échouer sur l'ancien code. Captures Forward+ :
  `production/qa/evidence/dissolution-2026-12-02/` (outil `tools/qa/capture_dissolution.gd`, avant/après et mêlée de
  8 ennemis). La relecture DA indépendante a dit NON deux fois (grain blanc saturé, puis croûte gris pâle en mêlée),
  puis OUI à la 3e passe.
  Reste à valider par Juan David en jeu sur carte graphique : effet jugé « discret » en plein écran (si trop sage :
  `edge_energy` 0,8 → 1,0, pas plus), braises et suie à juger en mouvement, absence d'à-coup au premier ennemi tué
  (shader compilé à la première mort). Les boss gardent leur propre dépouille.
- 2026-12-02 (Claude, mission à la demande « Esquive au dernier moment », PR #167, branche `claude/2026-12-02-esquive-lue`) : **esquive lue**. Un vrai coup ennemi (non « soft ») ignoré pendant l'invulnérabilité du dash (ou de la ruée du Fantassin) est lu, une fois par dash : le dash redevient prêt 0,25 s après la fin du dash en cours (plancher du 2026-11-21 respecté, `HeroKit.read_dodge_cooldown`), et le prochain coup du héros dans les 1,5 s fait +50 % à toutes ses cibles du tick, rendu comme un coup lourd (`DamagePacket.empowered`, `feedback_service.gd`). Retour : éclat or #ffc23a plafonné à 60 % sur le héros, éclats or de part et d'autre du buste puis sur les côtés de la cible, tintement (événement `esquive_lue` qui réutilise `blade_catch_*.wav`, aucun nouveau fichier), indication « ESQUIVE LUE » au hub ; aucun ralenti. Détection serveur dans `Combat.apply` (`on_hit_evaded`), réglages `hero_controller.json > read_dodge`, données v95 (v90 à v94 prises par les PR fusionnées le même jour), GDD Contrôleur règle 10 + F4b + réglages. Tests : `tests/unit/heroes/read_dodge_rules_test.gd` (7), `tests/integration/heroes/read_dodge_test.gd` (6, par le vrai `Combat.apply`). Vérifié dans l'arène avec un vrai Tireur (`tools/qa/capture_esquive_lue.gd`, scénarios `esquive`, `controle`, `dash_seul`) : sans dash l'orbe fait 10 dégâts ; dash à 1,9 m de l'orbe → 0 dégât, recharge 0,333 s au lieu d'environ 0,6, coup suivant 30 au lieu de 20, bonus consommé. Planche `production/qa/evidence/esquive-lue-planche-2026-12-02.jpg` (dash ordinaire / esquive lue / coup renforcé). Relecture DA indépendante : 1re passe « visible de justesse, flash trop blanc, coup renforcé indistinct » → or saturé, flash plafonné, éclats ×1,6 sur les côtés (vers l'avant, la cible les cachait), coup lourd. Golden solo Linux régénéré à part (424 → 429 dégâts : le bot lit une esquive ; vu revenir à 424 avec `read_dodge.enabled = false`). Suite complète 2187 tests, seul écart le golden attendu, régénéré puis repassé vert ; après fusion de `main` (#158, #161, #164) : `tools/run_tests.sh` 2189 / 2189, puis 2195 / 2195 après #160, 2223 / 2223 après #162 et #163, 2241 / 2241 après #169, puis relancée après #168 et #170, code 0. Commits poussés sur la branche `claude/2026-12-02-esquive-lue`, PR #167, fusionnée dans `main` par Claude. Reste : avis de Juan David en jeu (manette, mêlée, boss) ; pas encore de signe sur l'arme entre l'esquive et le coup renforcé (idée de la relecture, à décider) ; en coop l'éclat et le son ne se jouent que chez l'hôte (le bonus et la recharge, eux, passent par l'autorité et l'accusé de prédiction) ; le chiffre de dégâts reste blanc (l'or est déjà pris par les critiques) ; air dash non rendu par l'esquive lue.
- 2026-12-02 (Claude) : **sons et musique présents dans le .exe** (feuille de route M1). Les 7 événements `local_only`
  (prises « catalogue Edge », lues dans l'éditeur seulement) ont maintenant un fichier publié CC0
  (`tools/audio/build_export_sfx.py`, crédits dans `assets/audio/CREDITS.md`) ; contrôle au spectre fait, écoute non.
  Dans l'éditeur, une prise locale garde la priorité (Juan David entend encore l'ancienne). Musique : sans « Call of Tyr »
  local, la partie se taisait ; elle joue maintenant la musique publiée, et en dernier recours `hub.ogg` (l'arène n'a
  plus de couche de base publiée depuis la PR #150). **Décision prise seul** : `hub.ogg` en combat plutôt que le silence,
  en attendant une vraie musique de combat sous licence (feuille de route : banques libres). Tests :
  `audio_variants_test > test_no_event_is_silent_in_the_exported_game`, `match_music_fallback_test` (vu échouer avant).
  Export Windows vérifié : les 7 sons et `hub.ogg` sont dans le paquet. `data_version` 94. PR #170.
- 2026-12-02 (Claude, mission « à la demande » de la page Suivi, PR #168, branche `claude/2026-12-02-projection-mur`, commits poussés) :
  **projeter un ennemi contre un mur ou un obstacle l'étourdit** (idée retenue `2026-12-02-projection-mur`). Un coup de héros dont le
  recul après résistance atteint 9,5 m/s (finishers, charge et attaques en dash fortes ; jamais les coups de combo) arme l'ennemi ;
  s'il heurte un mur ou un obstacle du décor (StaticBody3D) à 3 m/s au moins dans la face, il est étourdi 1 s (Élite 0,5 s), sans
  dégât bonus. Ni les boss, ni le Pétard mèche allumée (son explosion reste le contre). Code : `enemy_base.gd` > `_check_wall_slam`,
  `can_wall_stun`, `_on_wall_slam`, signal `wall_slammed` ; règles pures `enemy_rules.gd` > `wall_slam_*` ; `petard.gd` > `can_wall_stun` ;
  présentation `src/vfx/wall_slam_fx.gd` (éclats et poussière depuis l'arête de l'obstacle, étincelles, éclat plaqué sur la face,
  corps figé 60 ms, trois étoiles ivoire #F0E2BE qui tournent autour de la tête pendant l'étourdissement, visibles aussi chez
  l'invité car elles suivent la phase répliquée). Données : `enemies.json > ai > wall_slam`, `feedback.json > wall_slam` et
  `shake_near > wall_slam`, `audio.json > wall_slam` (boss_slam_1.wav coupé court, aucun son inventé) ; données v93 (v90 à v92 prises en parallèle par #163, #162 et #169). GDD Combat,
  cas limites, mis à jour. Tests : `tests/unit/enemies/wall_slam_rules_test.gd` (7), `tests/integration/enemies/wall_slam_test.gd`
  (8, physique réelle). Captures `production/qa/evidence/projection-mur-fantassin-*-v8-2026-12-02.jpg`
  (`tools/qa/capture_projection_mur.gd`, Radôme, rendu de compatibilité : Forward+ tué faute de mémoire dans le cloud).
  Relecture DA indépendante : « sonné » lisible après 3 passes ; reste NON sur le lien avec le bloc (le choc se voit peu depuis
  la caméra quand le héros cache la face du bloc, poussière invisible en compatibilité). À valider par Juan David sur PC.
- 2026-12-02 (Claude, mission à la demande, commits poussés sur la branche `claude/2026-12-02-recap-fin`, PR #169) : **récapitulatif de fin de partie**. À droite du bilan de l'écran de fin : « D'où viennent vos dégâts » (dégâts du joueur local par pièce de son kit, nommée comme en jeu, une ligne par effet d'objet suffixée « (objet) », 6 lignes au plus, « Autres coups » toujours en dernier) et « Objets décisifs » (3 au plus : apport mesuré ≥ 5 % d'abord, puis rareté). Fichiers : `src/ui/end_recap_model.gd` (logique pure), `src/ui/end_recap_panel.gd`, `hud_end_screen.gd` (deux colonnes), `hud.gd > _show_recap`, `match_server.gd` (`damage_sources(slot)`, compte par étiquette de coup), `wave_manager.gd` (gardé à la suspension), `hud.json > end_recap` (étiquette → pièce, `data_version` 92 après fusion avec le curseur de visée), `fr.po` (`recap.*`), `meta_end_panel.gd` (bandeau « Débloqué » à la ligne au lieu de faire déborder l'écran). GDD `hud-de-combat.md` R7 + CA-08b. Tests : `tests/unit/ui/end_recap_model_test.gd` (dont un garde-fou : toute étiquette de coup écrite en clair dans le code des héros doit être classée), `tests/integration/ui/end_recap_server_test.gd`. Captures `production/qa/evidence/recap-fin-2026-12-02/` (`tools/qa/capture_recap_fin.gd`, répartition des dégâts posée par l'outil, pas une partie jouée). Décisions de Claude à valider par Juan David : regroupement « Combos, ruées, plongées », définition des objets décisifs. Invité réseau : récapitulatif caché (les coups ne se résolvent que chez l'hôte) — à transmettre par l'hôte plus tard.
- 2026-12-02 (Claude, mission à la demande, PR #162) : **curseur de visée discret** (GDD HUD de combat R2, idée retenue
  par Juan David). Petit glyphe ivoire cerné de noir, posé à l'écran là où part le prochain coup du héros local
  (direction de la caméra, portée du héros, 1 m du sol) : entaille pleine en diagonale (Fantassin), crochets de remparts
  qui se resserrent au point de convergence au finisher (Brèche), croissant de lune plein, presque effacé sans croissant
  prêt (Sévère), chevron (Demain-9). Finisher prêt (y compris le finisher « pause ») : forme doublée, +35 %, plus
  opaque. Masqué en plan cinématique, pause, K.O., écran de fin ; option « Curseur de visée » (Options > Jeu, activée
  par défaut). Fichiers : `src/ui/aim_cursor_model.gd`, `src/ui/hud_aim_cursor.gd` (ajouté par `hud_extra.gd`),
  `player.gd > aim_preview()` (lecture seule), `hud.json > aim_cursor` (`data_version` 91), réglage `aim_cursor`,
  clé `options.aim_cursor`, tests `tests/unit/ui/aim_cursor_model_test.gd` et `tests/integration/ui/aim_cursor_test.gd`,
  captures `production/qa/evidence/curseur-visee-2026-12-02/` (`tools/qa/capture_curseur_visee.gd`). Décisions prises
  seul : glyphe 2D à l'écran plutôt qu'un marquage au sol (les cercles au sol sont réservés aux télégraphes ennemis),
  ivoire neutre (aucune couleur réservée), toujours droit. Reste : avis de Juan David en jeu sur carte graphique
  (taille 1,3 et opacité 0,7 à ajuster dans `hud.json` si trop ou pas assez visible). Suite complète après fusion de
  `main` : 2 210 cas, 0 échec. Commits poussés sur la branche `claude/2026-12-02-curseur-visee`, PR #162.
- 2026-12-02 (Claude, mission à la demande, PR #163, branche `claude/2026-12-02-alerte-sonore-ennemis`, commits poussés) :
  **chaque ennemi annonce son attaque avec son propre son** (GDD Sons & musique R6, CA-06). Faucheur : lame tirée du
  fourreau + tintement d'acier ; Tireur : gorge qui se remplit + aspiration ; Tank : acier qui grince + verrou qui
  claque. 2 variantes chacun, montées de prises réelles CC0 BigSoundBank par `tools/audio/build_telegraph_sfx.py`
  (aucune synthèse). Câblage : `audio.json > enemy_telegraphs` + `Audio.play_telegraph(enemy_id, …)` dans `enemy.gd`,
  `enemy_ranged.gd`, `tank.gd` ; repli sur `telegraph` pour un type absent. Le Pétard garde `fuse_beep`, les boss
  gardent `telegraph` (porte la baisse de musique) sous leurs `bos_<id>_windup_*`. Temps forts calés avant la plus
  courte préparation possible de chaque type ; niveaux égalisés sur 300 ms (relecture audio indépendante : 1re passe
  NON, corrigée). Vérifié : suite GdUnit4 complète, outil `tools/qa/ecoute_telegraphes.gd` (vraie arène, vraie IA :
  chaque type lance bien son fichier, variantes alternées ; preuves `production/qa/evidence/ecoute-telegraphes-*`).
  **Non vérifié : l'écoute** (aucune sortie audio dans le cloud) — à juger à l'oreille par Juan David, volumes dans
  `audio.json` (`telegraph_faucheur` −3,5 dB, `telegraph_tireur` +0,5, `telegraph_tank` −0,5). Limite connue,
  antérieure : en coop, les invités n'entendent aucune préparation d'ennemi (l'IA tourne chez l'hôte, rien n'est
  répliqué pour l'audio).
- 2026-12-02 (Claude, mission « Passer l'interface en Cinzel et Inter » de la page de suivi) : **typographie unique
  Cinzel + Inter** dans les deux styles d'interface. `src/core/ui_fonts.gd` : `title()` / `tech()` = Cinzel,
  `number()` = Inter gras à chiffres tabulaires (chiffres de dégâts, objets ramassés) ; style classique : titres à 75 %
  (`UiTheme.heading_size` dans les deux styles), boutons en Inter. Chiffres lisibles : le 1 de Cinzel se lisait « I »,
  donc vague et niveau du HUD (`hud.gd`), touche « [1] » des cartes d'offre (`levelup_card.gd`), valeurs « avant → après »
  de la forge (`forge_shop.gd`) et touches sous les icônes (`hud_ability_icon.gd`) passent en Inter. Pirata One et
  Oxanium ne sont plus chargées (fichiers gardés, exclus de l'export dans `export_presets.cfg`). Docs : art bible, guide
  `design/ux/style-interface.md` § 3, `assets/ui/fonts/CREDITS.md`. Tests `tests/unit/ui/ui_theme_fonts_test.gd`
  (dont balayage de `src/` contre les anciennes polices, vu échouer sur une référence plantée). Captures
  `production/qa/evidence/typo-*-{classique,celeste}-{avant,apres}-1920x1080.jpg` (`tools/qa/capture_typographie.gd
  -- <étiquette> <style> [hud-seul]`, avec `--fixed-fps 30` pour les chiffres de dégâts). Suite complète après fusion de
  `main` (dont la CI réparée, #158) : 2 182 / 2 182, code 0 (Godot 4.7.2 Linux, cloud).
  Relecture indépendante faite, ses points corrigés. Poussé sur `claude/2026-12-02-typo-cinzel-inter`, PR #160, fusionnée dans `main`.
  Reste : validation par Juan David sur son PC ; page web `tools/release/page_alpha/` encore en Pirata One / Oxanium.
- 2026-12-02 (Claude) : **un seul script de test + CI réparée** (feuille de route M0). `tools/run_tests.sh` (Linux,
  cloud, CI ; télécharge Godot s'il manque) et `tools/run_tests.bat` (Windows, double-clic) lancent la même suite sans
  écran ; ils affichent le détail de chaque échec (rapport + lignes du moteur). `.github/workflows/tests.yml` utilise le
  script : la CI va au bout en ~13 min (avant : faux écran à rendu logiciel, job tué à 50 min). `project.yaml >
  commands.test` pointe sur le script. Bug trouvé grâce à la CI : **Feedback restait branché sur un ancien émetteur
  d'événements de Combat** (variable statique recréée pendant la suite) et ne montrait plus chiffres, étincelles ni
  recul ; il se rebranche maintenant tout seul (`feedback_service.gd > _bind_combat_events`, test
  `feedback_events_rebind_test.gd` vu échouer avant). Cause exacte de la recréation non trouvée (rien dans les tests ni
  gdUnit ne remplace le cache) : à creuser si un autre service statique se comporte pareil. PR #155 (effets de Brèche,
  référence d'or Linux) fusionnée après résolution du conflit de HANDOFF et suite verte 2172/2172. PR #158.
- 2026-12-02 (Claude, PR #161, branche `claude/2026-12-02-fins-boutons`, partie de #156) : **écrans de fin vérifiés par les vrais boutons** (priorité 5 de l'audit du 30). Outil `tools/qa/parcours_fins.gd` : trois parties lancées comme depuis le menu, fins validées par de vraies entrées envoyées à la fenêtre (clic souris sur « Rejouer », Échap, flèche droite puis Entrée sur « Hub ») ; 14 / 14 en headless, et avec fenêtre (xvfb) la souris est bien recapturée après « Rejouer ». Aucun bug de navigation trouvé. Seul défaut vu sur les captures : « Kills » en anglais sur l'écran de fin et au menu → « Éliminations », comme la légende du HUD (`assets/i18n/fr.po`, `main_menu.gd`, trois tests mis à jour, l'un vu échouer avec l'ancien mot). Captures `production/qa/evidence/fins-boutons-2026-12-02/planche.jpg`. Suite complète 2168 / 2168 (cloud, Godot 4.7.2). Note : le verrou de l'écran de fin se compte en temps réel, un outil en `--fixed-fps` doit attendre en millisecondes. Reste : la capture du hub après la fin n'a pas été prise (rendu logiciel trop lent), le passage au hub est vérifié sans fenêtre.
- 2026-12-02 (Claude, mission à la demande, PR #164) : **test de la cape du Fantassin déterministe.** `tests/unit/player/fantassin_cape_test.gd`
  échouait au hasard en suite complète (1,2 à 1,3 cm de cape dans le corps, jamais seul) : il avançait la simulation au
  temps réel (`Time.get_ticks_usec`) pendant que le moteur avançait l'animation et les ressorts avec le delta de l'image.
  Maintenant le test pilote tout à pas fixe 1/60 s : `AnimationPlayer` et `Skeleton3D` en mode de mise à jour manuel
  (`advance(DT)`), cape via `cape_vivante.gd > advance(delta)` (nouveau, appelé par `_process`, comportement en jeu
  inchangé), phase de rafale fixée à 0 (5,5 pour le cas de pénétration), pénétration mesurée à la dernière mise à jour du
  pas. Vérifié : 6 passages du fichier (3 au calme, 3 sous charge processeur) aux mesures identiques à 9 décimales ;
  aucune pénétration non plus à 30 et 20 images/s régulières, l'ancien échec venait des à-coups du temps réel. Fichier
  2,2 s au lieu de 5 s. Rien de visible en jeu. Commits poussés sur la branche `claude/2026-12-02-cape-test-deterministe`,
  PR #164. Prochaine étape : aucune pour ce test ; s'il échoue encore, c'est un vrai changement de la cape ou du moteur.
- 2026-12-02 (Claude, PR #156, branche `claude/2026-12-02-texte-objets`, fusionnée dans `main` le 2026-12-02 après #155) : **le texte de prise d'objet ne masque plus le combat** (priorité 2 de l'audit du 30). Taille constante à l'écran quelle que soit la distance (`Label3D.fixed_size`), plus haut (2,6 m au-dessus des pieds), plus court (1,2 s) ; réglages dans `loot_items.json > pickup_fx > text_*`, données v89 ; `item_pickup_fx.gd`. Test `tests/unit/vfx/item_pickup_text_test.gd` (vu échouer avant). Captures avant/après en vraie partie au Radôme avec Demain-9 (`tools/qa/capture_texte_objet.gd`, `production/qa/evidence/texte-objet-2026-12-02/planche-*.jpg`) ; une première passe à 0,0008 était illisible, retenue : 0,0025. Relecture indépendante : « OK avec réserve » — le texte peut croiser la bannière « VAGUE N » si un objet est pris à cet instant ; le cas caméra collée n'est pas capturé (la taille fixe est vérifiée par le test). Suite complète 2168 / 2168 (cloud, Godot 4.7.2). Reste : avis de Juan David en jeu sur la taille ; décaler le texte pendant la bannière si ça gêne. Fusion (mission « Fusionner #155, #156 ») : suite complète rejouée dans le cloud sur chaque PR mise à jour avec `main`, #155 2172/2172 et #156 2174/2174, code 0 (#159 fusionnée ensuite ne touche que les hooks et la doc).
- 2026-12-02 (Claude) : **garde-fou Git, plus de push direct sur `main`** (feuille de route M0). `.claude/hooks/validate-push.sh` bloque désormais (exit 2) `git push origin main`, `HEAD:main`, `refs/heads/main` et un
  push sans branche nommée depuis `main` ; pousser une autre branche depuis `main` reste permis, `release/*` garde
  l'avertissement. `AGENTS.md` §6 aligné (la ligne « la VM de Claude n'a pas accès GitHub » contredisait `bs-livraison`),
  `.claude/docs/hooks-reference.md` mis à jour. Vérifié : 11 commandes passées au hook (5 bloquées, 6 permises). Ne
  touche pas Codex ni Juan David (le hook ne tourne que dans Claude Code). Poussé, PR ouverte.
- 2026-12-02 (Claude, tâche planifiée cloud « reprise des tâches en cours », PR #155, branche `claude/2026-11-30-breche-effets`, réservée par Codex le 30) : **erreurs moteur des effets de Brèche corrigées** (priorité 1 de l’audit `production/audits/2026-11-30.md`). Cause : l’arrivée de Brèche a un effet « rift » à l’instant 0, lancé par `HeroEntrance.play` pendant le `_ready` de l’arène (`MatchServer.start`) ; `add_child()` était refusé (« parent busy »), l’effet perdu, et le réservoir de gerbes `FxBursts` créé à ce moment restait hors de l’arbre : chaque gerbe de combat suivante (garde, charge, onde) plaçait un émetteur hors de l’arbre (`!is_inside_tree()`). Correctifs : `hero_entrance.gd` pose la séquence sans effets dans `play` (`_apply(false)`), les effets de l’instant 0 partent à la première image (et, derrière l’écran de chargement, quand il s’efface) ; `fx_bursts.gd` jette un réservoir orphelin et omet la gerbe tant que la scène prépare ses enfants ; `fx_shock.gd` omet l’onde dans ce cas. Aucun réglage, modèle ni mécanique changé. Tests de régression vus échouer avant le correctif : `hero_entrance_test > test_arrival_effect_at_time_zero_fires_on_the_first_frame_not_inside_play`, `fx_aaa_test > test_orphan_pool_…`, `test_shockwave_asked_while_its_parent_sets_up_children_is_skipped`. Outil de contrôle `tools/qa/audit_breche_fx.gd` (vraie partie lancée au Radôme avec arrivée, combat piloté) : 64 erreurs avant, 0 après pour Brèche, Sévère et Demain-9 (le Fantassin garde 9 lignes `material_get_instance_shader_parameters` propres au rendu factice du mode headless, sans lien). Captures sous xvfb, rendu Compatibility : `production/qa/evidence/breche-effets-2026-12-02/planche.jpg` (pilier violet de la Faille visible à l’arrivée, onde et bouclier en combat). **Référence golden Linux régénérée** (`tests/integration/match/fixtures/solo_golden_fantassin.linux.json`, commit à part) : `solo_golden_test` échouait déjà sur `main`, avec ou sans ce correctif (référence du 25/11, offres et objets changés par les données v87/v88 des PR #153/#154, validées sous Windows où il n’y a pas de référence) ; nouveau déroulé identique sur deux passages. Reste : avis de Juan David sur carte graphique (Forward+, onde de distorsion non visible en Compatibility) ; une référence `solo_golden_fantassin.windows.json` à enregistrer un jour sur le PC (`BS_UPDATE_GOLDEN=1`).
- 2026-12-02 (Claude) : **scène de mesure de performance réelle** (feuille de route M0). `tests/perf/arena_60_enemies.tscn`
  (+ `perf_driver.gd`, `perf_stats.gd`), lanceur Windows `tools/perf/mesure_perf.bat`, tests `tests/unit/perf/`,
  section dans `tests/README.md`. Mesure le vrai rendu (V-Sync coupée) sur la Cour puis le Radôme : vide, 30, 60 ennemis,
  combo, compétence ; rapport Markdown dans `production/qa/perf/`. Vérifié dans le cloud (exécution complète, sans erreur,
  chiffres non significatifs en rendu logiciel). **Reste : Juan David lance le .bat sur sa RTX 4060** ; le rapport dira si
  le critère M0 est rempli. PR #157.
- 2026-11-30 (Codex, PR #154) : quatre effets Uniques de compétence garantis par héros, attaques chargées renforcées et projectiles explosifs de Sévère liés au nombre de croissants possédés ; récompense de Faille réelle affichée (40 or, 1 poussière, choix rare ou mieux), texte lisible devant le portail. Données v88 ; rapport `production/audits/2026-11-30-uniques-charges-faille.md` et captures `production/qa/evidence/uniques-*-2026-11-30.jpg`. Suite complète locale Godot 4.7.2 : 2163/2163, code 0 ; cinq tests de Faille rejoués après le réglage de son invite. Changements poussés et livrés via la PR #154 ; prochaine étape : nouvelle partie dans le main du PC, avis de Juan David sur les Uniques et la charge de Sévère.
- 2026-11-30 (Codex, PR #153 fusionnée) : douze augments, raretés et équilibre v87 livrés dans `assets/data/`, avec audit et captures dans `production/audits/2026-11-30-equilibrage.md` ; la vague 20 attend son nettoyage avant le boss final dans `src/gameplay/waves/wave_manager.gd`, vérifié par `tests/integration/wave_transition_test.gd` et la suite complète Godot 4.7.2 (2 155/2 155). `main` poussé et récupéré sur le PC de Juan David. Prochaine étape : essai des nouvelles cartes en jeu et observation de la durée de la vague 20.
- 2026-11-30 (Codex, PR #152) : audit du parcours réel des quatre héros en Forward+ (`production/audits/2026-11-30.md`, captures). Le lancement du menu et de la porte du hub accepte les mots libres commençant par « BS », garde les codes partageables valides et refuse les codes incomplets ou compacts mal recopiés (`launch_model.gd`, `main_menu.gd`, `hub.gd`) ; les erreurs du champ s'effacent à la correction ou au retour dans les réglages. Relecture indépendante, essai graphique du menu vers l'arène et suite complète Godot 4.7.2 verte (2 151 / 2 151, code 0). Commits poussés sur `claude/2026-11-29-audit-jeu`, PR #152 ; prochaine étape : erreurs des effets d'arrivée et de combat de Brèche observées au Radôme.
- 2026-11-29 (Codex, PR #151) : `AGENTS.md` et `.agents/skills/bs-avance/SKILL.md` raccordent « avance » au skill partagé de `.claude/skills/bs-avance/`. Codex détecte le skill et la règle dans son contexte. Fichiers de jeu et tests identiques au `main` validé à 2150/2150. Livraison via la PR #151. Prochaine étape à la prochaine demande « avance ».
- 2026-11-29 (Codex, PR #149) : l’invité voit l’image rémanente et les éclats de Demain-9 à l’incantation puis au lancement de l’ultime (`demain_fx.gd`, `roster_animator.gd`, `player.gd`). Partie ENet locale vérifiée avec deux cibles touchées, retour au sol et les deux sons joués une fois chez l’invité. Test de régression en arène répliquée et suite locale 2150/2150, correctif livré via la PR #149. Reste à apprécier l’équilibre du mix sur deux postes.
- 2026-11-29 (Codex, PR #150) : le hub et le tutoriel jouent « Cathedral in the Forest » (`assets/audio/music/hub.ogg`, congusbongus, CC0) via `MusicService`. La couche audible `arena_0.wav` a été retirée et le MP3 de test automatique désactivé. Vérifié de l’accueil au tutoriel, en pause et au retour. Le paquet Windows contient la nouvelle piste. Suite locale 2149/2149, correctif livré via la PR #150. Prochain contrôle lors du retour de Juan David sur le volume.
- 2026-11-29 (Codex, PR #148) : `net_session.gd` joue le son d’arrivée à la position du héros invité quand l’écran de chargement disparaît. La reprise et le départ avant la fin du chargement restent silencieux. Déclenchement vérifié avec deux instances Godot reliées en ENet local et cas de reprise et d’annulation testés dans Godot. Suite locale 2149/2149. Code poussé dans la PR pour fusion dans `main`. Reste l’écoute du volume sur deux postes.
- 2026-11-29 (Codex, PR #147) : `replica_world.gd > apply_status` joue le départ de nouvelle vague chez l’invité (et l’accent local de début de stage à la première) ; l’entrée en phase boss joue le signal à la position du premier boss, une seule fois pour des jumeaux ; `net_session.gd` applique l’image de reconnexion sans rejouer ces signaux. Vérifié en arène invitée avec des lots réseau simulés, dont répétition de statut, jumeaux et reconnexion ; suite locale 2149/2149 ; code poussé, reste écoute en coop sur deux postes.
- 2026-11-29 (Codex, PR #146) : `tools/qa/cape_measure.gd` confirme les contacts de la cape sur les triangles de la peau animée ; la mesure de 1,32 cm provenait du plan prolongé d’un sommet voisin, sans face intersectée ; les contrôles de vraie pénétration passent et le test de course rejoue la phase de rafale 5,5 rad. Capture caméra de jeu dans `production/qa/evidence/cape-collisions-2026-11-29/`, quatre passages des tests de cape et suite complète 2149/2149 (Godot 4.7.2). Code poussé ; prochain contrôle lors d’un nouveau signalement, mesurer la pose concernée.
- 2026-11-29 (Codex, PR #145) : `audio.json > music > match_theme` sélectionne « Call of Tyr » (BOOM Nordic War Horns) en boucle en partie, boss et vie basse compris, depuis `tools/audio/SFX/.integration/music/nordic_match.wav` (WAV local ignoré) ; sans ce WAV, silence en partie ; `music_service.gd`, `music_model.gd`, `data_version` 85. Lecture contrôlée dans Godot en préparation, vague, pause et boss final, et retour en musique à l’accueil. Suite locale : 2146 cas verts au premier passage ; les 8 cas de cape passent au dernier rejeu, couvrant aussi les deux cas interrompus par le test de pénétration instable déjà documenté. Code poussé, WAV disponible sur le PC ; reste l’écoute de Juan David en partie.
- 2026-11-29 (Claude, tâche planifiée cloud « reprise des deux tâches en cours », PR #144, branche `claude/2026-11-28-ultime-demain9`, travail de Codex du 28) : **nouvel ultime de Demain-9 « Trois secondes d'avance » dans `main`.** Incantation de 1,1 s immobile, en lévitation (modèle monté de `hover_height` 0,48 m, retour au sol en `landing_time` 0,22 s, `roster_animator.gd > _update_demain_hover`), bras qui montent en trois poses (clip `temps/incantation` construit au chargement par `PoseBuilder`) ; plan de caméra rapproché (`demain_9.json > vfx > aaa > ult_camera`). Puis Demain-9 saute sur les ennemis les plus proches dans `distance` 8 m (`max_targets` 4, tri par distance puis nom, déterministe), frappe chacun à `strike_spacing` 1 m (`step_interval` 0,14 s, dégâts par `Combat`), revient à son point d'incantation, et les échos retardés frappent ensuite les mêmes points (`roster_kit.gd > _demain_targets`, `_tick_ultimate_travel`). Sans cible : il se repose sur place. Déplacement, attaque, compétence et dash bloqués pendant l'incantation et le trajet (`player.gd > _demain_casting`, aussi dans `net_lock_ticks` pour la prédiction réseau). Remplace les trois pas en étoile. Captures de Codex : `production/qa/evidence/demain9-ultime-2026-11-28/sequence.jpg`. Repris le 29 : `main` (#143) fusionnée dans la branche sans conflit, `data_version` 84. Suite complète 2149 / 2149 (cloud, Godot 4.7.2) avant fusion ; PR fusionnée en squash. **Test instable repéré, sans lien avec Demain-9** : `tests/unit/player/fantassin_cape_test.gd > test_cape_does_not_go_through_the_body_or_over_the_back_blades` a échoué 2 fois sur 3 passages complets de cette branche (un sommet de cape à 1,2-1,3 cm dans le corps ; les 2 derniers cas de la suite ne tournent alors pas, d'où 2147 cas) ; seul sur `main`, il a donné une fois 1,33 cm à la phase de rafale 5,5 rad. Cause : la phase de rafale de la cape est tirée par `Rng.cosmetic()` (`randomize()`) et le test avance la simulation au temps réel (`Time.get_ticks_usec`). À rendre déterministe (phase injectée, pas fixe) ou à desserrer, dans le chantier de la cape. Non vérifié : ultime en jeu sur carte graphique (Juan David), ultime en coop en ligne. Reste : avis de Juan David sur la durée d'incantation (1,1 s immobile) et la caméra.
- 2026-11-29 (Claude, tâche planifiée cloud « reprise des deux tâches en cours », PR #143, branche `claude/2026-11-28-integration-audio`, travail de Codex du 28) : **sons choisis raccordés au jeu.** Publiés (CC0, Qvantor, `assets/audio/CREDITS.md`) : ouverture du portail de Faille (`rift_open` → `qvantor_portal_open.wav`), fermeture (`rift_close`, `rift_director._remove_portal`) et fond sonore en boucle autour du portail (`RiftDirector.play_portal_hum`, `audio.json > portal_hum_db` -16 dB) ; aussi chez l'invité réseau (`replica_world.gd`). Nouveaux événements `local_only` (sans fichier publié) : `menu_mode_pick`, `stage_start` (vague 1), `coop_revive` (relève, hôte et invité), `breche_shockwave`, `breche_skill_layer`, `severe_fireball`, `boss_projectile_impact` (Mère Crachat) — leurs sons sont lus **dans l'éditeur seulement** depuis `tools/audio/SFX/.integration/sfx/<événement>.wav` (dossier ignoré par git, prises du catalogue Edge sous licence) ; dans un export ou sur une autre machine ils restent muets. Même principe pour la musique : `tools/audio/SFX/.integration/music/{home,hero_select,coop,loading,combat_<boss>,combat_final,low_health}.wav` (`music_service.gd > _select_local_theme`, couche « vie basse » sous 20 % de vie, `audio.json > music > low_health_*`). Coop : le drapeau « boss final » passe dans l'état de pause (`EventBatch.STATUS_FINAL_BOSS`, bit 0 libre) pour que l'invité ait la même musique. `data_version` 83 ; `match_server_test` lit maintenant `GameData.data_version` au lieu d'un nombre figé. Repris le 29 : relu, suite complète 2149 / 2149 (cloud, Godot 4.7.2) avant fusion ; PR fusionnée en squash. Non vérifié : écoute (pas de sortie audio dans la session cloud), présence des fichiers locaux sur le PC. Reste : avis de Juan David à l'oreille ; décider si les sons `local_only` doivent un jour être publiés (licence du catalogue Edge à vérifier) ou remplacés par des sons CC0.
- 2026-11-28 (Codex, réparation du push GitHub Desktop) — Les 689 fichiers de banques audio brutes restent sur le PC dans `tools/audio/SFX/`, désormais ignoré par `.gitignore` ; les autres modifications des commits locaux sont reprises depuis `origin/main` et les commits d’origine restent dans la branche locale `backup/main-avant-reparation-push-2026-11-28`.
- 2026-11-28 (Claude, tâche planifiée cloud « reprise des deux tâches en cours », PR #141, branche `claude/2026-11-27-son-boss`) : **son d'apparition de boss dans `main`.** Son « bionic power » (BigSoundBank CC0, 2,5 s, `assets/audio/sfx/boss_spawn_bionic.wav`) joué par `WaveManager._spawn_boss` juste après `boss_spawned`, à la position du boss (un seul son, pas un par jumeau) ; événement `audio.json > boss_spawn` (bus Effets, -4 dB, priorité 1) ; source dans `assets/audio/CREDITS.md`. Repris le 28 : `main` fusionnée dans la branche après #140, conflits résolus en gardant les deux sons (`audio.json`, `CREDITS.md`), `data_version` 82, `.import` du son ajouté. Suite complète verte (cloud, Godot 4.7.2) avant fusion ; PR fusionnée en squash. Non vérifié : écoute en jeu. Reste : avis de Juan David à l'oreille (le son se superpose-t-il bien au thème du boss ?) ; en coop en ligne, l'invité ne l'entend pas (`ReplicaWorld` émet `boss_spawned` sans passer par `_spawn_boss`, comme `wave_start` qui n'est joué que chez l'hôte) — ajout possible dans `src/net/replica_world.gd` si Juan David le veut.
- 2026-11-28 (Claude, tâche planifiée cloud « reprise des deux tâches en cours », PR #140, branche `claude/2026-11-27-son-arrivee`) : **son d'arrivée des héros dans `main`.** Son « vaisseau qui descend » (BigSoundBank CC0, 2,5 s, `assets/audio/sfx/hero_arrival_spaceship.wav`) joué par `hero_entrance.gd` au début de la phase `arrival` seulement, à la position du héros ; événement `audio.json > hero_arrival` (bus Effets, -6 dB, priorité 2) ; source dans `assets/audio/CREDITS.md`. Repris le 28 : `main` fusionnée dans la branche (sans conflit), `data_version` 81 (main était déjà à 80 par #142), `.import` du son ajouté (import Godot 4.7.2 headless). Suite complète 2149 / 2149 (cloud, Godot 4.7.2) avant fusion ; PR fusionnée en squash. Non vérifié : écoute en jeu (pas de sortie audio dans la session cloud). Reste : avis de Juan David à l'oreille (volume -6 dB face à la musique et au cri d'arrivée éventuel), arrivée des invités réseau toujours sans séquence donc sans ce son.
- 2026-11-27 (Claude, retours de Juan David en jeu « la cape n'est pas du tout une cape mais une texture collée » et « la pose est trop sérieuse », branche `claude/2026-11-27-fantassin-cape-vivante`) : **vraie cape v27 qui bouge + idle joueur.** Cape refaite dans Blender sur le PC (`tools/blender/fantassin_refonte/v27/v27_cape.py` : volume, 7 mm d'épaisseur, doublure bordeaux, plis, ourlet déchiré, lambeaux, trous, glissée sous les lames dorsales ; 1 844 tris, corps habillé hors tête ≈ 25 983, +1,0 %), posée dans le GLB de jeu par `tools/art/cape_fantassin_glb.py` (12 os `cape_{d,m,g}_{1..4}`, matière `M27F_CAPE`, 4 webp 1024) et animée par `SpringBoneSimulator3D` (`src/gameplay/player/cape_vivante.gd`, réglages `fantassin.json > cape`, purement visuel, hasard `Rng.cosmetic()`, garde de téléportation). Idle refait (`tools/art/fabriquer_posture_fantassin.gd`) : rebond sur deux appuis, épée qui se balance, tête qui penche, sans dandinement ; variantes `idle_epaule`, `idle_danse`, `idle_poignet` ajoutées, délai 3,5-7 s. `data_version` 80. Mesures, planches (caméra de jeu, studio), retour arrière et reprise PC : `production/handoff-fantassin-3d.md` § « Cape vivante + idle joueur », `production/qa/evidence/fantassin-cape-vivante-2026-11-27/`. Suite complète 2149 / 2149 (cloud, Godot 4.7.2) avant fusion ; commits poussés, PR fusionnée en squash. Reste : avis de Juan David en jeu sur PC (Forward+), contacts ourlet / jambe en fente d'attaque (capsules, 3 colonnes), cape turquoise vive. Le `.blend` de la cape reste sur le PC (`.scratch/fantassin-cape-27/27_cape.blend`).
- 2026-11-27 (Claude, demande de Juan David « une pose de base du Fantassin avec plus de prestance, il se dandine », branche `claude/2026-11-27-fantassin-idle-prestance`) : **nouvel idle ancré + 5 variantes d'attente.** `assets/animations/fantassin_posture.res` (bibliothèque « posture », 430 Ko) fabriquée par `tools/art/fabriquer_posture_fantassin.gd` (poses-clés par cibles, `pose_builder.gd`, pieds plantés, pointe posée au sol sans le traverser, lame hors des jambes) : `idle` (garde basse, épée tenue basse à droite, 2 respirations en 4,8 s), `idle_pointe` (gratte le sol), `idle_canne` (appui sur l'épée plantée, main gauche sur la hanche), `idle_nuque` (nuque qui craque, épaule roulée), `idle_moulinet` (2 tours de l'épée dans la main), `idle_lancer` (lance l'épée, 2 tours en l'air, la rattrape ; piste du nœud `Epee`). `hero_animator.gd` : `install_posture`, `pin_sword` (pistes « épée en main » ajoutées aux autres clips pour que l'épée revienne toujours en main), `_rest` (variante au hasard cosmétique après `fantassin.json > poses > rest > delay_s` [6, 11] s, jamais deux fois la même), `play_rest_variant` ; menu et fiche du héros jouent le nouvel idle. `data_version` 79. Mesures (`tools/qa/mesure_posture_fantassin.gd`) ancien → nouveau idle : roulis des épaules 19,9° → 0,3°, rotation du torse 24,7° → 0°, tête 29 cm → 1,4 cm, glissement des pieds 18 cm → 0, bouclage 1,06° → 0,06°. Banques regardées : Quaternius UAL 1 et 2 (CC0), crédits `assets/animations/CREDITS-fantassin-posture.md`. Tests `tests/unit/player/fantassin_posture_test.gd` (11). Planches `production/qa/evidence/fantassin-idle-prestance-2026-11-27/`. Détail `production/handoff-fantassin-3d.md` § « Idle avec prestance ». Retour arrière : supprimer `fantassin_posture.res` (le jeu revient seul à l'ancien `idle` du GLB) ou vider `poses > rest > variants`. Suite complète 2140 / 2140 (cloud, Godot 4.7.2) avant fusion ; commits poussés sur `claude/2026-11-27-fantassin-idle-prestance`, PR fusionnée en squash. Reste : avis de Juan David en jeu sur PC (poing fermé au rattrapé, nuque discrète de dos).
- 2026-11-27 (Claude, demande explicite de Juan David « pousse cette version du Fantassin pour que je puisse la jouer », branche `claude/2026-11-27-fantassin-integration-v22`) : **le Fantassin v22 est le modèle du jeu.** `assets/models/characters/chr_fantassin_anim.glb` (2,9 Mo) + 43 WebP externes 2048 (15,3 Mo), fabriqués par `tools/art/fantassin_glb_jeu.py` depuis le GLB d'essai v22 ; 10 clips Mixamo + ultime (`assets/animations/fantassin_quaternius.res`, `tools/art/recibler_ultime_fantassin.gd`) reciblés sur le squelette v22 (écart ≤ 1,9°, lame ≤ 0,9°) ; axe de l'épée remis sur +Y ; épée v22 gardée en jeu (`heroes/fantassin.json > weapon.model_blade`, `player.gd`, `main_menu.gd`, `hero_stage.gd`) ; `data_version` 78. Ancien modèle et retour arrière : `assets/models/characters/legacy/LISEZMOI.md`. Captures `production/qa/evidence/fantassin-integration-v22-2026-11-27/`, détail `production/handoff-fantassin-3d.md` § « Intégration v22 ». Reste : avis de Juan David en jeu sur PC (dos turquoise, poignet, rendu Forward+).
- 2026-11-27 (Claude, PC + MCP Blender, branche `claude/2026-11-27-fantassin-reglages-v22`) : **Fantassin v22 — bottes reprises (bout arrondi / facetté, semelle qui suit le pied), prise de l'épée refaite (doigts fermés en pose de repos, épée sous `mixamorig:RightHand` décalage documenté), bras droit infesté (atlas peau), épée refaite d'après `fantassin_refs_2026-11-27/` (IoU 0,96 / 0,93 / 0,86, 1 136 tris) ; livré pour avis, NON validé, rien dans le jeu** ; GLB d'essai Godot 4.7.2 err 0, 70 os ; corps habillé hors tête 25 737 tris (+0,5 % sur 25,6 k) ; `.blend` sur le PC `.scratch\fantassin-v22\22_modele.blend` ; détail `production/handoff-fantassin-3d.md` § v22 ; commits poussés, branche non fusionnée.
- 2026-11-27 (Claude, PC + MCP Blender, branche `claude/2026-11-27-fantassin-cou-v21`) : **Fantassin v21 — cou réparé, livré pour avis, NON validé, rien dans le jeu.** Causes trouvées : tête sans matière peinte depuis v18 (un seul emplacement `M18_PEAU` procédural -> tête et peau blanches dans le GLB), cou de T16 évasé (16,9 cm à l'anneau), haut-poly de l'écharpe à normales retournées (anneau noir). Corrigé sans toucher visage / cheveux (déplacement 0,000 mm) : cou 11,8 cm sous l'oreille, soudure 0 bord, peau cuite en atlas + tête `M15_TETE`, écharpe recuite. GLB d'essai Godot 4.7.2 err = 0, 70 os, contrat de nœuds inchangé, corps habillé hors tête 25 569 tris. Détail : `production/handoff-fantassin-3d.md` > « Cou réparé v21 ». Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v21-cou-*.jpg`. Branche poussée, non fusionnée.
- 2026-11-27 (Claude, conversation avec Juan David, branche `claude/2026-11-27-radome-grain-flaques-spawn`) : **Radôme 12, trois retours de Juan David en jeu.** 1) **Ennemi derrière le muret qui bloquait la vague** : cause non reproduite (900 apparitions simulées avec les 4 héros, aucune hors du disque) ; filet de sécurité `WaveManager._recover_escaped` + `SpawnPlacer.escaped` : un ennemi à plus de `escape_margin` m hors de l'arène pendant `escape_delay` s (arena_waves.json : 4 m, 2 s ; Radôme 2,2 m dans arena_maps.json) est ramené à un point d'apparition valable, avec un avertissement « sorti de l'arène en … apparu en … » dans le journal pour trouver la cause (test vu échouer avant). 2) **Grain sur toute l'image, personnage compris** : option « Lissage temporel (TAA) » (Options > Vidéo, activée par défaut, `video.taa`) ; SSIL coupé (`look_aaa.ssil` false) ; pénombre du soleil seulement avec le TAA ; graviers de l'asphalte adoucis (`decor_detail.asphalt` : normal_depth 0,5, detail_bias 1, speckle 0,5). Les options vidéo s'appliquent maintenant en pleine partie sur le Radôme (`radome_look.gd > apply_quality`, `video_changed`) : avant, changer la qualité en jeu ne faisait rien. 3) **Flaques** : eau plate (normale de l'asphalte aplatie dans la flaque) et lisse (`puddles.rough` 0,03), elles reflètent le ciel et ce qui est à l'écran sans grain. Sonde de réflexion essayée puis retirée : le rendu logiciel du cloud est tué faute de mémoire (> 5 Go) à sa capture, impossible de la vérifier. Grain mesuré (écart-type du détail fin, même image, rendu Vulkan logiciel) : 9,7 → 3,6 en caméra plongeante, 10,5 → 6,0 face aux flaques ; planche `production/qa/evidence/radome-grain-flaques-avant-apres-2026-11-27.jpg`. `data_version` 77. Reste : avis de Juan David sur carte graphique (le grain qu'il voit n'est pas reproductible en rendu logiciel) ; cause de la sortie de l'ennemi (lire l'avertissement du journal si ça se reproduit).
- 2026-11-27 (Claude, tâche planifiée cloud « reprise des deux tâches en cours », PR #123) : **refonte 3D du Fantassin v10 à v20 intégrée dans `main`** (scripts `tools/blender/fantassin_refonte/v10`-`v20`, planches `production/qa/evidence/fantassin-3d-2026-11-26/`, références `design/art/concepts/fantassin_refs_2026-11-26/`, passation `production/handoff-fantassin-3d.md`). Rien dans le jeu ; v20 toujours en attente de l'avis de Juan David, les `.blend` restent sur son PC. Les mentions « non fusionnée » des lignes v10 à v20 ci-dessous datent d'avant cette PR. Suite complète 2119 / 2119 dans la session cloud avant fusion. Suite du chantier : séance PC (MCP Blender), voir `production/handoff-fantassin-3d.md` > v20 > « Suite proposée ».
- 2026-11-27 (Claude, conversation avec Juan David, objectif « termine la tâche de l'arène avec un rendu AAA », branche
  `claude/2026-11-27-radome-aaa`) : **rendu AAA du Radôme 12**. Profil d'éclairage `arena_radome.json > look_aaa`
  (`radome_look.gd > apply_aaa`) : ombres 4 cascades sur 160 m, pénombre du soleil, SSAO renforcée, et en qualité
  d'effets haute SSIL (rebond de lumière), SSR (reflets des flaques), brouillard volumétrique éclairé par le soleil ;
  plaques du dôme épaisses et biseautées (`panel_thickness`) ; brèche élargie vers la piste, bâche drapée sur son bas ;
  ciel à cumulus bourgeonnants auto-ombrés, liseré argenté, cirrus, halo du soleil ; rochers lissés à strates (8
  modèles) ; couleur d'herbe variée par touffe. **Bug corrigé** dans `tools/blender/radome/kit.py` : les poutres
  perdaient leur orientation et leur place à l'export (mât d'antennes, escaliers, croisillons de la brèche en
  « moustaches ») ; modules recuits. `data_version` 71. ≈ 920 appels de dessin en jeu (budget 2 000). Captures et
  planche `production/qa/evidence/radome-decor-*-2026-11-26.jpg`. Second passage le même jour : la coque intérieure du
  dôme bouchait la brèche (retirée) ; tôles arrachées pliées au bord de la brèche (`torn_margin_deg`), projecteurs
  chauds sur les étages, lichen en plaques sur le dôme ; neige et givre moins blancs, asphalte gris moyen comme la
  planche. Brouillard volumétrique **mesuré** (`capture_radome_decor.gd -- <suffixe> novol`) : 15 % des pixels changent
  de plus de 8 niveaux (perspective aérienne sur le dôme et les montagnes). `data_version` 72. Troisième passage :
  gros blocs moussus et givrés au pied du muret sud (`nature > boulders`, `rock_moss`, `rock_frost`), plaques de neige
  au bord déchiqueté (`radome_snow.gdshader`), normale de détail sur le béton, normale et coulures de rouille sur les
  panneaux du dôme, rayons crépusculaires dans le ciel autour du soleil. `data_version` 73. Quatrième passage : **bug du ciel corrigé**
  (`LIGHT0_DIRECTION` pointe vers le soleil dans un shader de ciel ; le signe était inversé, d'où soleil, halo, rayons
  et éclairage des nuages sous l'horizon) ; rayons adoucis ; toundra sans motif répété (deux échelles tournées, fondu
  vers la couleur large au-delà de 35 à 90 m) ; vue à contre-jour ajoutée à l'outil de capture
  (`radome-decor-5-contre-jour-*`) : soleil et rayons vérifiés à l'image. Cinquième passage : cumulus détachés sans
  traînées (cellules de Worley érodées, plan de nuages en perspective) ; textures du dôme et du béton en 2048 px (colonies
  de lichen, rayures, auréoles, trous de banches, efflorescences, fissures fines). Sixième passage : étalonnage calé sur la
  planche par mesure (`tools/qa/mesure_colorimetrie.py`) : exposition 0,85, saturation 0,86, toundra, herbe et mousse
  désaturées, ciel plus contrasté ; écarts de luminance < 0,05 par bande. `data_version` 74. Septième passage :
  nuages plus lumineux côté soleil (`cloud_gain`), zénith plus bleu, toundra, herbe et mousse encore désaturées, peinture
  du dôme plus claire. Mesure contre la planche : luminance ciel 0,61/0,60, milieu 0,43/0,38, sol 0,35/0,32 ; saturation
  à ± 0,03. `data_version` 75. **Reste ouvert** (vu sur la planche comparative) : le cadrage de la planche est un plan
  rapproché sur le dôme avec le héros au premier plan, la caméra de jeu est plus haute et plus loin ; la plateforme
  circulaire pavée et ses bordures ne ressortent pas autant ; le jugement « AAA » attend Juan David sur son PC en
  qualité d'effets haute.
  Huitième passage : flaques plus grandes et quasi miroirs (reflet du ciel, halo humide), bordure de pavés clairs au
  bord de la piste (`decor_detail > puddles`, `pavers`), main courante en tube jaune passé au lieu d'un aplat vif ;
  nouvelle vue de l'outil de capture au bord de la piste, cadrée comme la planche (`radome-decor-6-bord-de-piste-*`).
  `data_version` 76. Reste : l'annexe est (angle 335) est un bloc nu ; les barrières basses lisent comme des éclats.
  Neuvième passage, deux bugs corrigés : les **annexes tournaient leur façade vers l'extérieur** (portes, fenêtres,
  escalier invisibles depuis la piste ; `radome_decor.gd > _build_annex_modules`, + 180°) et les **blocs jersey avaient
  leurs faces à l'envers** (normales vers l'intérieur, blocs noirs ; `radome_terrain.gd > jersey_mesh`, ordre des
  sommets et arêtes vives). Aucune donnée changée. Captures `radome-decor-*-v9-2026-11-26.jpg`.
- 2026-11-27 (Claude, branche `claude/2026-11-27-menu-noeud-orphelin`) : la suite sortait en code 101 (2 nœuds
  orphelins dans `hero_selection_test.gd`). Cause : `main_menu.gd` créait un `TextureRect` jetable pour changer
  l'ombre latérale ; remplacé par `_shade_texture()`. Suite revenue à 0.
  planche `production/qa/evidence/radome-decor-*-2026-11-26.jpg`. Écarts restants avec la planche (image de rendu non
  temps réel) : intérieur de la brèche peu lisible depuis la piste ; pas de rayons de soleil visibles dans le rendu
  logiciel du cloud (à juger sur carte graphique).
- 2026-11-26 nuit (Claude, PC + MCP Blender, branche `claude/2026-11-26-fantassin-equipement-v20`) : **Fantassin v20 — gilet / épaulière corrigés + TOUTES les pièces d'équipement modélisées (pantalon, bottes, jupe / ceinture, cape, brassard, bandage, épée, lames dorsales), livré pour avis, NON validé, rien dans le jeu.** Décalque automatique de la planche, haut-poly ≈ 6,4 M tris cuit sur bas-polys (atlas 2048 ; essai 4096 de la normale du gilet gardé à côté), corps habillé hors tête 25 567 tris, GLB d'essai Godot 4.7.2 err = 0 (contrat de nœuds respecté). IoU par pièce de 0,585 (bandage) à 0,889 (gilet) ; épaulière, écharpe de cape, pointes de la jupe et garde de l'épée encore en dessous de la planche. Détail : `production/handoff-fantassin-3d.md` > « Gilet / épaulière corrigés + TOUTES les pièces v20 ». Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v20-*.jpg`. Branche poussée, non fusionnée.
- 2026-11-26 (Claude, conversation avec Juan David, branche `claude/2026-11-26-radome-blender`) : **Radôme 12, chantier
  « Blender » séance 1 : textures cuites**. Juan David a jugé le décor v2 « pas fini » face à la planche ; décidé : passer
  par Blender (modules modélisés + vraies textures), sur Opus, en plusieurs séances. Fait : `tools/blender/radome/
  textures.py` (bpy 5.3 en module Python, cuisson Cycles CPU, aucun téléchargement) cuit 6 jeux PBR tuilables 1024 px
  (albédo, normale OpenGL, rugosité) dans `assets/textures/radome/` : béton, asphalte, peinture du dôme, acier rouillé,
  toundra, roche ; branchés dans les shaders `assets/shaders/radome/` (triplanaire, `use_tex`) et par
  `RadomeDecor.textured()` / `rusted_steel()`. Capture `production/qa/evidence/radome-decor-planche-avant-apres-2026-11-26.jpg`.
  Séance 2 commencée le même jour : module « section de soubassement » modélisé (`tools/blender/radome/build_socle.py`,
  variantes A porte / B grilles, ≈ 1 500 triangles, `assets/models/environment/radome/env_radome_socle_*.glb`) et
  instancié en anneau par `RadomeDecor._build_socle_modules` (MultiMesh par matériau, +26 appels de dessin).
  Séance 3 (même jour, « continue et termine ») : **chantier terminé**. Outils communs `tools/blender/radome/kit.py` ;
  annexes modélisées (`build_annexe.py` : porte sectionnelle, escalier, fenêtres, climatiseurs, mât et parabole ;
  cuve, fûts, échelle à crinoline ; 5 088 et 3 240 triangles), placées comme sur la planche de part et d'autre du dôme
  (`decor_detail > annexes`, décor seul) ; rochers sculptés, touffes d'herbe et plaques de neige semés en MultiMesh
  hors piste (`build_nature.py`, `decor_detail > nature`) ; anneau de montagnes à crêtes d'érosion (20 k triangles,
  `mountain_scale`, `snow_slope`) ; intérieur de la brèche (`build_breche.py` : antenne radar, trois étages,
  escaliers) ; flaques plus discrètes. Repli procédural gardé si un GLB manque. `data_version` 70. Coût : ≈ 840 appels
  de dessin en jeu (budget 2 000). Reste pour Juan David : validation sur son PC ; écarts connus avec la planche :
  rochers encore anguleux, intérieur de la brèche peu visible depuis la piste, ciel moins spectaculaire.
- 2026-11-26 (Claude, conversation avec Juan David, branche `claude/2026-11-26-radome-decor`) : **décor détaillé du
  Radôme 12** d'après la planche (point 6, choix de Juan David : le Radôme avant la Fonderie). `src/levels/radome/
  radome_decor.gd` (présentation seule, aucune collision, un maillage par matériau) : dôme géodésique (fréquence 5,
  panneaux blanc usé, charpente rouillée, brèche d'un seul tenant à l'est-sud-est avec étages, garde-corps et bâche),
  base à galerie, porche « 12 » à porte grillagée et cadre jaune et noir, annexes (mât d'antennes, parabole, fûts,
  échelles, lampes), toundra enneigée, rochers, lac, chaîne de montagnes ; piste en asphalte mat avec anneaux peints,
  caillebotis, muret en béton et garde-corps jaune, blocs « jersey » (collisions inchangées) ; ciel nuageux et soleil
  bas de l'ouest (`radome_look.gd`). Shaders `assets/shaders/radome/`. Réglages `arena_radome.json > decor_detail`
  (`enabled: false` = blocage gris). `data_version` 68. Coût mesuré (rendu logiciel) : +19 appels de dessin (≈ 620),
  +40 à 100 k primitives. Captures `production/qa/evidence/radome-decor-*-2026-11-26.jpg`, planche
  `radome-decor-planche-avant-apres-2026-11-26.jpg` (`tools/qa/capture_radome_decor.gd`). Test
  `tests/unit/levels/radome_decor_test.gd`. Reste : avis de Juan David sur carte graphique ; neige des sommets
  discrète ; perf à 60 ennemis non mesurée sur cette carte ; coop en ligne sur le Radôme (inchangé).
- 2026-11-26 (Claude, conversation avec Juan David, branche `claude/2026-11-26-ennemis-pesants`, partie de
  `claude/2026-11-26-telegraphes-impacts`) : **attaques ennemies pesantes** (anticipation, arrêt de frame,
  récupération : `src/gameplay/enemies/attack_weight_model.gd`, `enemy_animator.gd > _apply_weight`,
  `feedback.json > enemy_weight`) et **secousse des gros impacts ennemis proches** (`Feedback.shake_near`,
  `shake_near`, Tank et Pétard). Ennemis seulement (choix de Juan David). `data_version` 67. GDD R-W1 à R-W4. Planche
  `production/qa/evidence/ennemi-pesant-faucheur-avant-apres-2026-11-26.jpg` (`tools/qa/capture_ennemi_pesant.gd`).
  Suite : point 6 (finir la Fonderie et le Radôme d'après la bible d'art).
- 2026-11-26 (Claude, conversation avec Juan David, branche `claude/2026-11-26-telegraphes-impacts`) : **télégraphes
  ennemis lisibles + impact commun sur coup touché + son d'impact 2 couches par type d'ennemi.** Hors périmètre :
  attaques et sons du Fantassin, kits de Sévère, Brèche et Demain-9 (aucun de leurs fichiers touché). PR #114.
  Fait : (1) audit des télégraphes, mesuré (`tools/qa/capture_telegraphes.gd`, `mesure_telegraphes.py`, captures
  `production/qa/evidence/telegraphes-*-avant-2026-11-26.jpg`), deux options A (marques au sol) / B (silhouette et
  rythme) proposées ; **décision de Juan David : pas de refonte des télégraphes** (« on apprend à comprendre les
  mouvements ennemis ») : ne pas la reproposer ; (2) impact commun :
  recul visuel + sursaut (`hit_common.recoil`, `src/core/feedback/hit_recoil_model.gd`, `feedback_service.gd >
  _hit_recoil`), particule en P3 ; captures `impact-commun-*-2026-11-26.jpg` (`tools/qa/capture_impact_commun.gd`) ;
  (3) son d'impact 2 couches par type (`audio.json > enemy_impacts`, `imp_<type>_claque|masse`, clés `pitch`,
  `length_s`, `fade_s` dans `audio_service.gd`), fichiers existants seulement. `data_version` 66 (65 pris par #115). GDD R-I1 à R-I3.
  Tests `tests/unit/feedback/hit_common_test.gd`, `tests/integration/feedback/hit_common_recoil_test.gd`,
  `tests/unit/audio/enemy_impact_layers_test.gd`. Fusionné dans `main` (PR #114). Reste : écoute des sons sur PC ;
  constat hors périmètre : le flash d'un coup reçu teinte encore tout le corps en aplat saumon (Tank, Faucheur).
- 2026-11-26 (Claude, branche `claude/2026-11-26-hud-ko-competences`) : **la barre de compétences s'efface au K.O.**
  (décision de Juan David : « Oui cache ») — icônes, nom de la compétence et croissants de Sévère en fondu
  (`src/ui/hud.gd > _fade_skill_bar`, `hud.json > ko_skill_bar`, `data_version` 65), retour à la réapparition ou à la
  relève ; vie, XP et décompte restent. GDD `hud-de-combat.md` règle 2. Test `combat_hud_test.gd >
  test_ko_fades_the_skill_bar_out_then_back_on_respawn` ; capture `production/qa/evidence/ko-fantassin-mort-planche-2026-11-25.png`.
  **Rappel de Juan David (2026-11-26) : il veut des rendus de jeu AAA** — juger chaque changement visible depuis la
  caméra de jeu à ce niveau d'exigence.
- 2026-11-26 (Claude, PC + MCP Blender, branche `claude/2026-11-26-fantassin-tete-v8`) : **tête v8 du Fantassin (style peint de l'illustration), livrée pour avis, non validée, rien dans le jeu.** Forme recalée de face sur `tete_face_illustration.png` (écart moyen ≈ 0,7 %, max ≈ 2,6 %, lus sur grille), texture peinte par script sans projection, écailles en feuilles, 102 grandes mèches (3 060 tris), tête 5 262 + yeux 200 tris. Cheveux encore loin du dessin. Détail : `production/handoff-fantassin-3d.md` > « Tête v8 ».
- 2026-11-26 (Claude, PC + MCP Blender, branche `claude/2026-11-26-fantassin-tete-v7`) : **tête v7 du Fantassin livrée pour avis, non validée, rien dans le jeu.** Calage sur trois vues (face 0,27 % moyen / 1,06 % max ; profils 1,5 à 1,9 % moyen, 3,1 à 3,7 % max), sculpt multires, bas-poly 5 382 tris à un îlot, peau projetée depuis les références, cheveux 3 300 tris encore insuffisants. Détail, défauts et suite : `production/handoff-fantassin-3d.md` > « Tête v7 — séance PC du 2026-11-26 ». Planche : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v7-tete.jpg`. Commits locaux, non fusionnés.
- 2026-11-25 soir (Claude, branche `claude/2026-11-25-fantassin-3d-passation`) : **chantier « refonte 3D du Fantassin Consumé »
  mis en pause à la limite d'usage de Juan David.** Aucune version (v3 à v6b) n'est dans le jeu ; la tête v7 est à faire.
  Tout est dans `production/handoff-fantassin-3d.md` (exigences, références, état, reprise dans le cloud sans PC). La tâche
  quotidienne peut le reprendre : `assets/models/characters/` est ouvert pour ce sujet par Juan David. Refs :
  `design/art/concepts/fantassin_refs_2026-11-25/` ; scripts : `tools/blender/fantassin_refonte/` (les `.blend` restent sur le PC : trop gros pour GitHub).
  **2026-11-26 (Claude, tâche planifiée cloud, branche `claude/2026-11-26-fantassin-3d-reprise`)** : reprise bloquée, tête v7
  non commencée — le `.blend` v6b (point de départ prescrit) n'est que sur le PC et le sculpt par pinceau échoue sans
  interface (vérifié avec bpy 5.3). Constats et marche à suivre : `production/handoff-fantassin-3d.md` > « Reprise cloud
  du 2026-11-26 ». Prochaine étape : séance avec le PC allumé (déposer le `.blend` v6b compressé), puis tête v7.
- 2026-11-25 nuit (Claude, branche `claude/2026-11-25-animations-arrivee-mort`, PR #105) : **arrivées, morts et relèves
  refaites en vraies animations de squelette** (retours de Juan David sur #102 : « le personnage s'aplatit complètement en
  2D », « il s'écrase et rebondit », « je veux de vrais résultats »). Plus aucune échelle du corps : `Player._die`,
  `apply_replica_state`, `respawn` et `LYING_SCALE` ne touchent plus `Body.scale`. `src/gameplay/player/hero_sequence.gd`
  cuit les poses clés des données (`heroes/<id>.json > entrance > poses, keys` : images de clips, poses par cinématique
  inverse via `pose_builder.gd`, clips rejoués à l'envers, bassin sur place) en clips `seq/<phase>` du lecteur du héros ;
  `hero_entrance.gd` les joue, suspend `HeroAnimator` / `RosterAnimator` (coups sans effet sur la relève), décale le corps
  seulement pendant une chute / émergence / glissade (`offset`), place les remparts de Brèche (`walls`), coupe la
  silhouette à travers le sol pendant l'émergence, retient l'arrivée sur sa première pose tant que l'écran de chargement
  (#107) couvre l'arène (mesuré : 1,1 s, la chute se jouait derrière) ; bouger après `cancel_from` rend la main. `entrance_rules.gd` = lecture
  des données et courbes (pur). Fantassin : chute lame pointée, genou à terre lame plantée, relevé ; mort Mixamo ; relève
  en se redressant sur sa lame. Sévère : descente bras ouverts, robe qui flotte, pose ; mort fabriquée (sursaut, genoux qui
  lâchent, bascule sur le côté) ; relève par les braises. Brèche : émerge de la Faille dans la coquille de ses remparts qui
  s'ouvrent ; mort `Death01`, remparts posés au sol ; relève assise puis à genou. Demain-9 : glissade puis freinage
  accroupie ; mort `Death01` ; relève = rembobinage. Pas de clignotement d'invulnérabilité ni de pilier de lumière commun
  pendant une séquence (ils cachaient le relevé). `data_version` **63** (61 et 62 pris par #106 et #107). GDD `feedback-et-juice.md` R-F7. Tests
  `tests/unit/player/entrance_rules_test.gd`, `tests/integration/controller/hero_entrance_test.gd`. Captures image par image
  (`tools/qa/capture_entrance.gd`, `--fixed-fps 60`, modes arrivee / mort / releve / reapparition / partie) et planches
  `production/qa/evidence/entree-<héros>-<séquence>[-34]-planche-2026-11-25.png` (`tools/qa/planche_entree.py`) ; réglage
  rapide des poses sans arène : `tools/qa/apercu_sequence.gd`. Non vérifié : en jeu sur carte graphique, réseau réel.

- 2026-11-25 · Claude · Sélection des héros en deux étapes (solo et coop) : étape 1 = le héros seul (cartes à gauche, plateau complet au centre, fiche à droite, « CHOISIR »), étape 2 = le héros glisse à gauche et laisse la place aux réglages (solo) ou à l'équipe et aux réglages de l'hôte (coop). Fichiers : `src/ui/main_menu.gd`, `lobby_select_screen.gd`, `hero_stage.gd`, `celeste_header.gd` (nouveau), `ui_theme.gd`, `hero_portraits.gd`, `assets/i18n/fr.po`, captures `tools/qa/capture_ecrans_aaa.gd` et `capture_selection_coop.gd`. État : tests `tests/unit/ui` et `tests/integration/menus` verts, captures dans `production/qa/evidence/`, non commité. Reste : manette et 1280×720 à essayer en jeu.
- 2026-11-25 après-midi (Claude, branche `claude/2026-11-25-fantassin-consume`) : **le Fantassin n'est plus rouillé,
  il est consumé** (décision de Juan David : « l'aspect rouille ne rentre plus trop en compte », référence Viego).
  Noms choisis par lui : **Le Fantassin Consumé**, passif **Emprise**, ultime **Tempête dévorante** ; augments renommés
  « Emprise profonde », « Tranche dévorante », « Tempête d'Emprise » ; textes FR (fiche, guide, présentation) à jour.
  Noms internes `rust_*` / `storm_rust` gardés (données, réseau, tests). **Marques** : losanges turquoise (blanc froid à
  3) et, sur le corps de l'ennemi, fissures turquoise qui s'étendent avec les marques + brume de silhouette (nouveau
  shader `fx_emprise_overlay.gdshader` posé en `material_overlay` par `rust_marks.gd`, joueur local seulement, 12
  maillages au plus par ennemi). **Arrachage** : éclair, brume, volutes aspirées vers la poitrine du Fantassin
  (`FantassinFx.emprise_rip`, plafond de volutes en vol) ; **éclat à 3 marques** en énergie turquoise
  (`emprise_burst`). Plus de ferraille ni d'étincelles rouille (finisher, dash, traînée). **Sons** : couche discrète
  de pouvoir (souffles spectraux, murmures, drone, prises réelles Oculus) sous tous les sons du Fantassin, −12 à −18 dB ;
  deux sons nouveaux `fantassin_emprise_rip` (×3) et `fantassin_emprise_burst` (×2). Bible artistique et GDD héros à
  jour (ligne de palette « Énergie du Fantassin » turquoise). `data_version` 61. Preuves :
  `production/qa/evidence/fantassin-consume-*-2026-11-25.jpg`. Reste : le modèle 3D garde quelques détails rouillés
  dans ses textures (chantier « refonte 3D des héros », à reprendre avec lui) ; écoute des sons par Juan David.
- 2026-11-25 soir (Claude, conversation avec Juan David, branche `claude/2026-11-25-demain-sons-impacts-sol`) :
  **plus d'anneau à fissures sous les attaques des héros + sons de Demain-9 refaits autour du temps**. (1)
  `Fx.ground_hit` (`src/core/fx.gd`, réglages `feedback.json > ground_hit`) : onde d'air, poussière, lueur douce ;
  remplace les 44 `Fx.ring` courts / `Fx.impact` de `player.gd`, `hero_moves.gd`, `roster_kit.gd`,
  `severe_crescents.gd`, `hero_entrance.gd` (arrivées, #102), et la marque au sol de la mort d'un ennemi (`feedback_service.gd`). Rebond du Piqué de
  Demain-9 = éclats de temps au contact (c'était l'anneau de la capture de Juan David). Liseré de `fx_shockwave` 0,18
  → 0,08 (`FxShock.spawn` prend un `dust` optionnel). Restent 3 anneaux longs côté héros, verrouillés par
  `tests/unit/feedback/ground_hit_test.gd`. (2) `tools/audio/build_demain_sfx.py` : plus de prises jouet/cartoon ;
  anciens montages (dash, retour) relus depuis git `6e789d0` en couche de fond ; bégaiement, bande, envers ; nouveaux
  événements `demain_saut` (compétence) et `demain_retour` (retour à l'ancre). `data_version` **60** (59 pris par les entrées de héros, #102). GDD R-F5
  (complété) et R-F6. Preuve : `production/qa/evidence/impacts-sol-demain-2026-11-25.jpg`. Non vérifié : l'écoute (le
  cloud n'a pas de sortie son, contrôle au spectre seulement).
- 2026-11-25 (Claude, branche `claude/2026-11-25-arrivees-heros`, PR #102) : **arrivée sur l'arène, mort, réapparition et relève** propres à chaque héros
  (présentation seule). `src/gameplay/player/entrance_rules.gd` (courbes pures, testées) + `hero_entrance.gd` (nœud ajouté par `player.gd`) ;
  données `assets/data/heroes/<id>.json > entrance` (`data_version` 59) : Fantassin « plant » (chute et lame plantée, dalles fendues),
  Sévère « float » (descente lente dans la braise), Brèche « rift » (surgit de la Faille violette), Demain-9 « trail » (rattrape le présent en
  images rémanentes). Arrivée : `Player.begin_entrance` rend le héros immobile `lock_s` s (< 5 s de préparation, aucun ennemi présent) puis
  rend le contrôle ; appelée par `MatchServer.start` seulement si `MatchSettings.intro` (vrai depuis le menu et le hub, faux en test).
  Mort : corps propre à chaque héros (soubresaut, recul, tremblement) au lieu de l'aplatissement unique ; réapparition (solo et coop) = arrivée
  raccourcie ; relève par un allié : le corps se relève de la stèle (`Player.last_respawn_revived`). Décisions : relève non interrompue par les
  coups (la règle F10 de pause du compteur est inchangée, seule l'animation ne s'interrompt pas) ; pas de ralenti de mort (solo compris, ADR-0005) ;
  effets allégés pour les alliés. Tests : `tests/unit/player/entrance_rules_test.gd`, suite complète verte. Captures
  `production/qa/evidence/entree-*-2026-11-25.png` (`tools/qa/capture_entrance.gd -- <héros> <arrivee|suite>`).
- 2026-11-25 fin d'après-midi (Claude, conversation avec Juan David, branche `claude/2026-11-25-fantassin-camera-severe`) :
  **plan de caméra de l'ultime de Sévère + corrections du Fantassin** (« Je te laisse corriger le Fantassin »).
  Caméra : `src/gameplay/player/cast_camera.gd` (resserrement pendant la préparation, éjection puis retour),
  `src/vfx/screen_punch.gd` + `assets/shaders/fx_screen_punch.gdshader` (pincement puis coup de lentille, onde,
  séparation des couleurs), branchés dans `player.gd > _update_camera / _start_cast_camera / _release_cast_camera`,
  réglages `severe.json > vfx > aaa > ult_camera` (générique : tout héros peut en recevoir un). Local, mis à l'échelle par
  la secousse des options. Fantassin : finisher moins haut (rayon −0,7 m, ouverture 66°, inclinaison 52°, lame plus
  fine), ultime sans traits plats convergents ni éclat géant (4 lances de 3,4 m, croissants des lames atténués, étoile au
  sol atténuée), lame boomerang qui sonne et marque un arrêt à la touche (lames de la Tempête : arrêt lourd au plus
  toutes les 0,35 s), son de pleine charge `fantassin_blade_catch` (au lieu du son de parade). `data_version` **58**.
  Preuve : `production/qa/evidence/camera-ultime-severe-et-fantassin-2026-11-25.jpg` (Forward+ via Vulkan logiciel).
  Propositions de plans de caméra pour les 4 héros : rapport du jour. Non vérifié : en jeu sur carte graphique.

- **2026-11-25 · Claude · Refonte interface AAA (style Céleste v2), non commitée** — branche `claude/2026-11-25-ecrans-selection-chargement`.
  Fichiers : `src/ui/celeste_ornament.gd`, `celeste_plate.gd` (nouveaux), `hud.gd`, `hud_ability_icon.gd`, `forge_shop.gd`,
  `ui_theme.gd` (boutons, panneaux, `card_style`), `src/gameplay/events/event_poi.gd` (faisceaux),
  `assets/shaders/fx_beacon.gdshader` + `fx_beacon_ring.gdshader`, `design/ux/style-interface.md` (validé),
  tests `tests/unit/ui/celeste_ornament_test.gd`, captures `tools/qa/capture_hud_aaa.gd`, `capture_ecrans_aaa.gd`,
  `capture_faisceau.gd`. Preuves : `production/qa/evidence/aaa-*.png`, `levelup-rarities-2026-11-12.png`,
  `forge-ecran-aaa-*`. État : tests UI 163 verts, lints chaînes et hasard verts. Reste : plaque de cœurs du HUD,
  boutons secondaires de l'accueil (Hub, Cour des Astres, coop), recapture du HUD en arène après les plaques v2,
  essai 1280×720 et manette, suite complète avant fusion.
- 2026-11-25 soir (Claude, conversation avec Juan David, branche `claude/2026-11-25-ecrans-selection-chargement`, locaux,
  rien de commité) : **écran de chargement de partie + nouvel écran de sélection des héros en coop** (demande : « écran de
  chargement au lancement » et « sélection coop pas très sexy, plutôt façon Valorant / LoL »). (1) **Chargement**
  (GDD Menus & hub R11) : `src/ui/loading_screen.gd` (couche 200) + `loading_model.gd` ; une carte par joueur (portrait,
  nom, rôle, « J2 · toi »), barre à progression réelle du chargement en arrière-plan puis étape « mise en place »,
  astuce + phrase sarcastique tournantes (9), durée minimale 1,6 s, étape « en attente des autres » en coop ; branché
  sur le menu principal, le hub (solo) et `NetSession._load` (reste jusqu'à RUNNING). Désactivé en headless. Réglages
  `hud.json > loading_screen`. (2) **Sélection coop** : `src/ui/lobby_select_screen.gd` (couche 90) +
  `lobby_screen_model.gd` + `hero_stage.gd` (héros 3D tournable) + `hero_portraits.gd` ; colonne d'équipe (J1 à J4 avec
  état hôte / verrouillé / choisit / libre), fiche du héros, grille de 4 tuiles ; branché par
  `net_lobby_panel.gd > _update_screen()` (anciens widgets et noms de nœuds conservés, cachés derrière).
  `data_version` **58**. Textes `loading.*` et `lobby.*` dans `fr.po`. Preuves : `production/qa/evidence/chargement-*-v2.png`,
  `selection-coop-*-v2.png`. Tests : `tests/unit/ui/loading_model_test.gd`, `lobby_screen_model_test.gd`.
  **À valider par Juan David** : le ressenti des deux écrans au clavier / souris / manette ; astuces et phrases à relire
  par `bs-team-narratif` ; portrait du Fantassin = planche en T (à remplacer) ; carte non transmise en ligne donc absente
  du chargement coop ; `HeroStage` duplique le code d'aperçu du menu (à factoriser) ; le style Céleste d'interface
  reste en brouillon (`design/ux/style-interface.md`) : ces deux écrans le suivent à la demande de Juan David. Non
  vérifié : flux coop réel en ligne (lobby → écran) hors tests, 1280×720 et autres échelles d'interface.
- 2026-11-25 après-midi (Claude, conversation avec Juan David, branche `claude/2026-11-25-revue-attaques`, PR #101) :
  **revue AAA des attaques des 4 héros** (demande : « qualité, sensation de force de frappe, bruits »). (1) **Brèche
  revient aux vagues d'énergie** de la PR #100 (choix de Juan David : la version « pierre qui se soulève » fusionnée
  le matin par la tâche planifiée contredisait sa direction), avec les sons réels de `main` (`sfx` + `skill_throw`,
  `guard`, `quake`) ; énergies des vagues remontées (elles étaient trop discrètes), front du Bélier dressé ; shaders
  `fx_faille_*` et sons synthétiques restants retirés ; PR #100 à fermer. (2) **Force de frappe** : `feedback.json`
  hit-stop projectile 30 / léger 45 / lourd 90 / ultime 110 (était 60), secousse 0,35 / 0,55 / 0,85 ;
  `roster_kit.gd > impact_feel` donne enfin arrêt sur image et secousse aux coups de Sévère et de Brèche ; attaque
  en dash et coup chargé = coups lourds pour tous. (3) **Sons** : Demain-9 en prises réelles
  (`tools/audio/build_demain_sfx.py`, 24 fichiers, `demain_9.json > sfx`) ; attaque en dash = son de touche du héros ;
  plus de « dash » doublé au coup chargé ; éclats de Sévère sonores ; critique +3 dB. (4) **Demain-9 en AAA** :
  `demain_fx.gd` (lames de temps en volume + échos, lance au coup chargé, traîne en tube et lances aux pas, écho en
  étoile), `vfx > style`/`aaa`. `data_version` **57**. GDD § « Force de frappe et sons » (R-F1 à R-F5). Planches :
  `attaques-aaa-demain-avant-apres-2026-11-25.jpg`, `attaques-aaa-breche-vagues-2026-11-25.jpg`. Non changés (à
  décider avec Juan David) : finisher du Fantassin jugé trop grand, fissure de son ultime proche du zigzag, boomerang
  muet à la touche ; croissants de Sévère petits depuis la caméra et « pas assez feu » ; caméra qui finit derrière un
  ennemi à la compétence de Demain-9. Non vérifié : sons non écoutés, rendu sur carte graphique.
- 2026-11-25 matin (Claude, tâche planifiée, branche `claude/2026-11-24-attaques-breche`, PR #94) : **attaques AAA de
  Brèche, version « pierre qui se soulève » — REMPLACÉE le 2026-11-25 par les vagues d'énergie (choix de Juan David), sons gardés** (priorité de Juan David du 2026-11-24 ; Sévère était finie, Demain-9 commencé par Codex). Reprise de la
  réservation du 2026-11-24 restée sans commit. Langage : la pierre qui se soulève et le vide violet de la Faille.
  Boîte à outils : `fx_meshes.gd > rock_shard` (éclat de basalte facetté), `rock_slab` (dalle), `rift_volume`
  (déchirure en fuseau plein), shaders `fx_faille_stone` (basalte mat, veines violettes qui refroidissent, chaleur par
  instance sur un matériau partagé) et `fx_faille_void` (vide au cœur sombre, lèvres violettes ; aussi traînes en tube).
  `breche_fx.gd` (style "aaa" par défaut, "peint" = 22 nov.) : fissures RAYONNANTES à longueur et départ propres
  (jamais de front en cercle), remparts qui labourent le sol + coup de poing d'énergie + front + traîne, éperon à côté
  de la cible, entrechoc au finisher, mur de 7 dalles pour la garde, mur d'énergie et 3 fissures pour la poussée,
  traîne + front pour le Bélier (images rémanentes communes coupées pour elle), dalle au Bond du bélier, 6 piliers de
  basalte à l'ultime dans l'arc opposé à la caméra puis éruption de 8 m (fissures côté caméra raccourcies). Plafond
  `max_stones` 90 (45 en qualité basse), espacement des éclats selon le budget restant, 4 éperons au plus par 0,25 s.
  **Sons** : 26 fichiers `breche_*` en prises réelles BigSoundBank (CC0) par `tools/audio/build_breche_sfx.py`, aucune
  synthèse (R-A9) ; branchés par `breche.json > sfx` (`swing`, `finisher`, `impact`, `thrust`, `plunge`, `parry`,
  `dash`, `ult_windup`, `ult_release`) ; la touche d'un rempart a enfin un son. Correctifs de relecture : son de la
  Citadelle muet (return dans `_release_ultimate`), parade jouée deux fois, `fx_trail.gd > expire` libère la traîne
  sans affichage (serveur). GDD `feedback-et-juice.md` § Brèche (R-B1 à R-B5). `data_version` **56** (55 pris par
  #98). Outil : scénario `pieces` de `capture_fx_lab.gd` pour Brèche. Preuve : `production/qa/evidence/attaques-aaa-
  breche-avant-apres-2026-11-25.jpg`. Avis DA indépendant (2e passe) : ultime OUI ; combo, finisher, garde, coup
  chargé, dash, attaque sautée PRESQUE — reste : flashs rose-blanc sur l'ennemi touché au combo et au Bélier (impact
  commun + flash rouge de l'ennemi), éclats de premier plan à l'attaque sautée. Non vérifié : sons non écoutés ; rendu
  en OpenGL logiciel. Commits poussés sur la branche, PR #94.
- 2026-11-25 (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-25-severe-feu`) :
  **sons de Sévère refaits une 4e fois : le feu d'abord.** Retour de Juan David sur la PR #96 : « ça ne fait pas
  assez feu, on est un peu à côté de la plaque » (verre brisé, gong, tonnerre et tissu y pesaient autant que le feu).
  Les 29 `severe_*` sont remontés par `tools/audio/build_severe_sfx.py` (réécrit) à partir de **vraies prises de feu**
  trouvées sur GitHub (copies d'enregistrements Freesound déposées par d'autres projets, licence vérifiée une à une) :
  boules de feu qui passent (Julien Matthey, julianmateo_, LookIMadeAThing, EpicSoundEffects, qubodup), flammes qui
  éclatent (magnuswaker, Za-Games, NearTheAtmoshphere, qubodup), déflagrations (ReadeOnly, Kreastricon62,
  Electroviolence), lance-flammes (sergeeo), torche (DanielVega), braises (Sauron974, kingsrow), fond sombre (LilMati),
  plus BigSoundBank. Liste exacte avec adresses figées et licences : **`tools/audio/severe_sources.json`** ;
  téléchargement : **`tools/audio/fetch_severe_sources.py <dossier>`** (gère les fichiers Git LFS). Tout est CC0 sauf
  « Fireball » de qubodup (**CC BY 4.0**, mention à ajouter au futur écran de crédits avec l'Oculus Audio Pack).
  Technique : les prises de feu sont très graves (grondement sous 120 Hz) et sourdes ; on coupe le grondement, on
  remonte la présence et on ajoute un grésillement (grand feu filtré) calé sur l'enveloppe de chaque flamme
  (`presence`, `suivre`, `gresille`). Mêmes fichiers, mêmes événements, `audio.json` inchangé, `data_version`
  inchangée. Écarté : les packs Epic Stock Media, Gregor Quendel et Ocular Sounds trouvés dans d'autres dépôts
  (licences personnelles d'autres studios, pas les nôtres). Non vérifié : je ne peux pas écouter ; fichier d'écoute
  envoyé à Juan David.
- 2026-11-25 (Claude, branche `claude/2026-11-25-choix-de-carte`, PR #98) : **choix de la carte au lancement**
  (demande de Juan David, remplace le lien « Radôme 12 (essai) »). Écran « Nouvelle partie » : rangée **Carte**
  (Cour des Astres · nuit / Radôme 12 · jour + description). Cartes dans `assets/data/arena_maps.json`
  (`data_version` 55), logique `src/core/map_catalog.gd`, `MatchSettings.map`. **Radôme jouable en vraie partie** :
  `src/levels/radome/radome_arena.tscn` hérite de `arena.tscn` (métadonnée `map_id`, décor `radome_terrain.gd`,
  lumière de jour `radome_look.gd`, héros au sud) ; arène ronde dans les apparitions et la remise en place
  (`SpawnPlacer.in_arena/clamp_to_arena` : `arena_radius`), réapparition sur la piste (`safe_point`), boss dans le
  carré inscrit (`boss_arena_edge` 20 m) ; la carte est enregistrée dans la partie suspendue et reprise (menu, hub).
  Coop en ligne : Cour seulement. Tests : `map_catalog_test`, `spawn_placer_disc_test` (1 000 tirages),
  `radome_arena_match_test`. Captures : `production/qa/evidence/carte-radome-0*-2026-11-25.jpg`.
- 2026-11-24 (Codex, PR #97) — Test du verrou de profil portable (`tests/unit/profile/profile_lock_and_config_test.gd`) : un processus enfant remplace l’hypothèse d’un PID 1 vivant, avec nettoyage en fin de test ; commits poussés, suite Godot 4.7.2 Windows : 1 986 cas, zéro échec, zéro erreur GdUnit4 ; la CI GitHub n’a pas démarré à cause de la facturation.
- 2026-11-24 (Codex, PR #97) — Piqué de Demain-9 branché sur les éclats d’argent au rebond et à la réception (`hero_moves.gd`, `demain_fx.gd`), avec déformation de l’air au sol et variante qualité basse ; 140 tests ciblés verts, captures et audit dans `production/qa/evidence/demain-talon-plongeant-2026-11-24.jpg` et `production/audits/reprise-codex-2026-11-24.md` ; poursuivre le reste du kit après la coordination avec la PR #94.
- 2026-11-24 matin (Claude, tâche planifiée, branche `claude/2026-11-24-attaques-breche`, PR #94) : **attaques AAA de
  Brèche, langage NOBLE : ses remparts volants libèrent des vagues d'énergie.** Direction donnée par Juan David en
  cours de session (« un kit plus noble », « un vrai protecteur » à la Galio, la Faille brute réservée à un futur héros ;
  puis « j'aime pas les remparts [de pierre qui sortent du sol]… plutôt une vague d'énergie provoquée par ses remparts
  volants »). `breche_fx.gd` (section « Briques AAA ») : `energy_wave` (front en arc PLEIN dressé à mi-hauteur qui
  s'élargit, nouveau shader `fx_energy_wave`), `wave_burst` (vague + écho, toujours à l'opposé de la caméra du joueur
  local), `swing_arc` (geste du lancer en volume + traîne + distorsion), `rempart_launch` (traîne en tube + front de
  force sur le rempart qui vole), `rempart_hit` (éclat, étincelles, petite vague depuis la cible), `ram_start`
  (Bélier), `_guard_shield` (bouclier en ogive), `line_wave` (Chute du rempart), `push_front` (Poussée),
  `citadel_rise` (deux arcs qui tournent autour de lui pendant la préparation). Images rémanentes du dash coupées pour
  Brèche en AAA ; éclat ivoire au lieu de violet à la préparation de l'ultime. Sons : 9 événements `breche_*` (24
  fichiers), `tools/audio/build_breche_sfx.py` (synthèse), `heroes/breche.json > sfx` ; le son ne dépend pas du style.
  Données `heroes/breche.json > vfx > style` ("aaa" / "peint") et `vfx > aaa`, `data_version` 55. GDD
  `feedback-et-juice.md` § Brèche (R-A10 à R-A13). Tests `tests/unit/feedback/breche_aaa_fx_test.gd`. Une première
  version en pierre de taille (dalles, merlons, tours) a été écartée par Juan David et retirée.
  `production/lecons.md` condensé (détail des modèles 3D déplacé dans `production/lecons-modeles-3d.md`).
- 2026-11-24 nuit (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-24-severe-sons-reels`) :
  **sons de Sévère refaits une 3e fois, en prises de son réelles uniquement.** Juan David a refusé la version « feu
  magique » (« on dirait des sons pour des jeux en pixels ») et demandé « des sfx de qualité, type réaliste, dark
  fantasy » venant d'une banque en ligne. Cause du rendu « pixel » : les couches fabriquées (cloches en synthèse,
  flamme accordée, scintillements d'interface). **Règle désormais écrite au GDD (`feedback-et-juice.md` R-A9) : aucun
  son fabriqué pour un héros** — pas d'oscillateur, pas de note accordée, pas de bruit généré. Les 29 fichiers
  `severe_*` sont remontés par `tools/audio/build_severe_sfx.py` (réécrit) à partir de **BigSoundBank** (Joseph
  Sardin, **CC0**, enregistrements réels 48 kHz 24 bits, lus depuis le miroir
  `github.com/mydevspace2/free-sfx-download`) et de l'**Oculus Audio Pack 01** (**CC BY 4.0**) : embrasement de gaz,
  poudre-éclair, grand feu, allumette, âtre, verre et miroir brisés transposés vers le grave (obsidienne), gong et
  cloche d'église très bas, cymbale à l'envers, tonnerre (Frappe céleste), chuchotements, tissu et drapeau (velours).
  Traitements : découpe, transposition, filtres, réverbération de cour, limiteur doux (`plafond`, `fini`). Mêmes noms
  de fichiers, mêmes événements, `audio.json` inchangé (niveaux ressentis égaux aux anciens), donc `data_version`
  inchangée (**54**). Le « SFX Kit » de Wyzowl n'est plus utilisé. Ajouté au dépôt : `severe_charge_1.wav.import`,
  oublié dans la PR #95. **Limite du cloud à connaître** : depuis l'atelier de Claude, seuls GitHub, npm et PyPI
  répondent ; les sites de banques (Sonniss, itch.io, Freesound, BigSoundBank en direct…) sont injoignables, et le
  dossier Téléchargements du PC (où sont les zips Sonniss GDC 2026 et « Free Cinematic SFX ») n'est pas accessible.
  Pour qu'une session monte des sons à partir de ces banques : déposer les zips dans `design/audio/sources/` (dossier
  déjà ignoré par Git). Non vérifié : je ne peux pas écouter ; contrôle au spectre (plus aucune raie tonale dominante,
  graves ≤ 18 %, impacts à mi-crête en moins de 3 ms) et fichier d'écoute envoyé à Juan David.
- 2026-11-24 soir (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-24-severe-sons-magiques`) :
  **sons de Sévère refaits en « feu magique »** (Juan David : « je trouve qu'il ne correspond pas trop au personnage »,
  puis, à ma question sur l'identité voulue : « feu mais plutôt magique »). Les 29 fichiers `severe_*` sont remontés par
  **`tools/audio/build_severe_sfx.py`** (nouveau) : flamme qui chante sur une note (résonateur en peigne), cloche de
  verre accordée en ré mineur à chaque coup (accord ré-la sur les gros coups, arpège ré-la-ré sur la Couronne),
  scintillements, aspirations, velours de la robe, verre brisé pour la séparation des croissants ; presque plus de
  grave (`severe_braise` et `severe_couronne` étaient faits à 89 % de grave). Sources : « SFX Kit » de Wyzowl (**CC0**),
  « Oculus Audio Pack 01 » (**CC BY 4.0**, crédit déjà dû pour le Fantassin), synthèse. Nouveau son `severe_charge`
  (coup chargé prêt, `severe.json > combos > charge > full_sound`). Volumes ajustés dans `audio.json` (les sons vivent
  dans le médium). Retirés : les recettes `severe_*` de `build_attack_sfx.py` (ses fonctions de flamme restent, elles
  sont réutilisées), les trois recettes de Sévère de `build_sfx.py`, `tools/audio/gen_severe_sfx.py`. **Brèche et
  Demain-9 : monter leurs sons dans un fichier à eux sur ce modèle**, avec une identité propre (GDD
  `feedback-et-juice.md` R-A9). `data_version` **54**. Non vérifié : je ne peux pas écouter ; contrôle au spectre et
  fichiers d'écoute avant/après envoyés à Juan David dans la conversation.
- 2026-11-24 soir (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-24-fantassin-boomerang-dash`, PR #92) :
  **dernière tranche des attaques AAA du Fantassin : lame boomerang et dash.** Lame : elle vole inclinée
  (`vfx > boomerang > bank_deg`, pivot de présentation dans `boomerang.gd`), croissants d'énergie en volume qui tournent
  avec elle (`FantassinFx.boomerang_spin`, remplace le disque plat en style AAA), braises semées, éclat au demi-tour
  (`blade_turn`) et à la réception (`blade_catch`), entaille du lancer (`blade_throw`). Dash : `FantassinFx.dash_burst`
  (lance dans l'axe, fumée, étincelles) appelé par `dash_trail.gd > _on_dashed` pour le Fantassin seulement.
  **Commun à tous les héros** : `hero_ghost.gdshader` (images rémanentes du dash) n'a plus le rendu « fil de fer »
  (liseré + corps transparent, uniformes `crack_strength`, `body_glow`, `rim_*`). Sons : `fantassin_blade_throw`,
  `fantassin_blade_catch`, `fantassin_dash` (7 fichiers, mêmes sources et crédits), branchés par `sfx`. `data_version`
  **53** (52 pris par la PR #91 de Sévère). Outil : scénarios `lame` (lame figée devant le héros) et `elan` (dash seul) de `capture_fx_lab.gd`. Preuve :
  `production/qa/evidence/fantassin-boomerang-dash-2026-11-24.jpg`. Non vérifié : sons non écoutés ; rendu jugé en
  OpenGL logiciel. Le kit du Fantassin est maintenant entièrement passé en AAA ; restent ses retours en jeu.
- 2026-11-24 matin (Claude, conversation avec Juan David « Suivant », branche `claude/2026-11-24-severe-finitions`,
  PR #91) : **attaques AAA de Sévère, 2e tranche** — les cinq pièces jugées faibles par la relecture DA. **Ultime** :
  front de 7 flammes plus hautes et plus droites (`aaa > front`), vague lisible à travers les ennemis. **Éruption**
  (attaque aérienne, Envol de braise, détonation du sceau) : colonne de 3 m, langues presque verticales de 1,6 à 2,7 m,
  sol roussi assombri (plus de « nappe dorée »). **Sceau** : colonne de 3,4 m à la pose (dépasse un Tank), pulsations
  1,8 fois plus hautes. **Coup chargé** : éventail de feu en volume devant elle sur l'ouverture des éclats, petite lame
  de feu dressée sur chaque éclat en vol. **Attaque en dash et dash** : les images rémanentes communes
  (`dash_trail.gd`, nouveau drapeau `active`) sont coupées pour Sévère en AAA ; comète et traîne de feu plus larges.
  Les clés partagées avec le rendu « peint » ne bougent pas (`front_flames` reste à 5). `data_version` **52**.
  Preuve : `production/qa/evidence/attaques-aaa-severe-finitions-2026-11-24.jpg`. Reste : le sceau et le coup chargé
  restent discrets quand ils éclatent derrière un groupe (cape et ennemis devant la caméra).
- 2026-11-24 (Claude, tâche planifiée, branche `claude/2026-11-24-attaques-severe`, PR #89) : **attaques AAA, étape 2 :
  Sévère** (priorité de Juan David du 2026-11-24). Boîte à outils enrichie, réutilisable pour Brèche et Demain-9 :
  `fx_meshes.gd > flame_tongue` (langue de flamme pleine et tordue), `src/vfx/aaa/fx_trail.gd` (traîne en tube qui suit
  un objet, s'amincit quand il ralentit, repart de zéro après un saut de position), `src/vfx/aaa/fx_shock.gd` (onde de
  choc commune ; le Fantassin garde la sienne), shaders `fx_fire_volume` (feu en volume, rampe rouge sombre → orange →
  jaune pâle) et `fx_heat_haze` (brume de chaleur). **Sévère** (`severe_fx.gd`, `vfx > style` = "aaa", "peint" rend le
  22 nov.) : flammes en volume partout, lame de feu qui tourne sur chaque croissant lancé + traîne en tube, flammes des
  mains et croissant de feu au finisher, comète à l'attaque en dash, éclats en comètes au coup chargé, éruption (colonne,
  langues, onde de choc, éclats) à l'attaque aérienne, à l'Envol de braise et à la détonation du sceau, couronne de
  pointes de feu au-dessus de sa tête + bûcher à la préparation de l'ultime, front de flammes couchées ensuite ;
  **éventail orange au sol de l'ultime et anneau de l'Envol de braise retirés**. Plafond de 64 flammes vivantes.
  **Sons** : 18 fichiers `severe_*` en synthèse maison (banque Oculus inaccessible depuis la session), recettes dans
  `tools/audio/build_attack_sfx.py`, contrôle `tools/audio/check_attack_sfx.py` ; branchés par `severe.json > sfx`
  (lancer, touche, finisher, éventail, Frappe céleste, ultime). `data_version` → **51** (49 et 50 pris par #88 et #90). Outils : `capture_fx_lab.gd`
  (scénario `pieces`, coup chargé de chaque héros, appels de dessin par image), `capture_kit_fx.gd` (attaque en dash) ;
  les deux ne rendent plus le héros invulnérable (il clignotait). Preuve :
  `production/qa/evidence/attaques-aaa-severe-avant-apres-2026-11-24.jpg`. GDD `feedback-et-juice.md` § Sévère (R-A6 à
  R-A9). **Non vérifié** : sons non écoutés ; rendu jugé en OpenGL logiciel. **Avis DA indépendant (3e passe) : pas encore au
  niveau du Fantassin** (détail dans « Prochaine étape » et le rapport du 2026-11-24).
- 2026-11-24 (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-24-fantassin-plongeon-pause`) :
  **retours de Juan David sur les attaques AAA du Fantassin.** (1) **Entailles affinées** (« assez énorme ») : largeur et
  épaisseur réduites d'un tiers, et elles grossissent avec la portée des augments (`vfx > slash_aaa > reach_growth`,
  `FantassinFx.slash_growth`). (2) **Saut + clic = Estoc plongeant** (« pas vraiment une animation sympa ») : suspension
  de 9 ticks lame armée vers le sol (`plunge > windup_ticks`, `windup_rise`), chute, lame plantée devant lui ; coup
  d'estoc sous la pointe (`stab_*` : 34 dégâts directs, 1 marque de Rouille), onde de 20 autour, une touche par ennemi
  (`player.gd > _plunge_stab`). Poses fabriquées par cibles, sans Blender : `src/gameplay/player/pose_builder.gd`
  (réutilisable pour les autres héros), données `poses > plunge`, branchées dans `hero_animator.gd` ; traîne sous la
  lame et geyser d'énergie (`vfx > plunge_aaa`). (3) **Moulinet renforcé** (« je ne vois pas l'intérêt de ce coup ») :
  0,85 → 1,25 × finisher, rayon × 1,3, recul 14, 2 marques de Rouille ; deux entailles en tour complet + onde
  (`FantassinFx.moulinet`), son `fantassin_spin`. `data_version` → **50** (la PR #88 du Radôme 12 avait pris 49). GDD `heros-et-competences.md` (tableau
  Par héros) et `feedback-et-juice.md` R-A6, R-A7. Outils : `tools/qa/capture_pose.gd` (vues d'une pose),
  `capture_fx_lab.gd` scénarios `moulinet` et `plongeon` (héros invulnérable par `hub_mode`, sans clignotement).
  Preuve : `production/qa/evidence/fantassin-plongeon-moulinet-entailles-2026-11-24.jpg`. **Décisions prises sans
  validation chiffrée de Juan David** : valeurs du Moulinet et de l'estoc (à ajuster en jeu). **La tâche du matin**
  traite désormais Sévère, Brèche puis Demain-9 avec les consignes du Fantassin (modifiée le 2026-11-24 à sa demande).
- 2026-11-24 (Claude, branche `claude/2026-11-24-arene-radome`, PR #88) : **Le Radôme 12, phase 1 (blocage en volumes
  gris)**. Planche validée par Juan David rangée en `design/art/PNG/arene_radome_12_jour.png`. Piste ronde de 60 m
  (planche : 46 m ; agrandie pour la coop à 4, comme la Cour), muret de 32 pans avec garde-corps (collision à 6 m),
  9 couverts bas de 0,75 m (trois « portes » de deux blocs à 19 m, trois blocs seuls à 14 m, centre libre de 11 m),
  4 apparitions de héros au sud face au dôme, 16 apparitions d'ennemis sur l'anneau de 22 m ; périphérie sans
  collision : dôme, porche, annexes, portail. Éclairage de jour provisoire. Données `assets/data/arena_radome.json`
  (`data_version` 49), logique `src/levels/radome/radome_layout.gd`, scène `radome_test.tscn` (V : vague de
  12 Faucheurs, B : Tank, R : replacer le héros, Échap deux fois : menu), lien « Radôme 12 (essai) » au menu.
  GDD Arène procédurale : surface des arènes fixes jusqu'à 3 000 m². Tests : `tests/unit/levels/radome_layout_test.gd`,
  `tests/integration/radome_scene_test.gd`. Captures : `production/qa/evidence/radome-0*-blocage-2026-11-24.jpg`.
  Relecture level design appliquée (portes, anneau d'apparition à 22 m, porche, pans de 6 m, garde-corps).
- 2026-11-23 soir (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-23-attaques-aaa`, PR #86) :
  **attaques AAA, étape 1 : le Fantassin comme héros modèle** (demande de Juan David : « des attaques de qualité digne
  d'un jeu AAA. Plus de 2,5D », référence League of Legends ; il autorise à reprendre complètement les attaques).
  **Épée vue à travers** corrigée : l'épée n'était pas dans `_model_mats`, donc n'écrivait pas le stencil du héros et
  la silhouette `hero_xray` dessinait le bras par-dessus la lame (test de régression dans
  `hero_readability_melee_test.gd`). **Boîte à outils réutilisable pour les 3 autres héros** : `src/vfx/aaa/fx_meshes.gd`
  (croissant plein, lance, ruban), `src/vfx/aaa/fx_bursts.gd` (gerbes GPU en réservoir plafonné : étincelles, braises,
  fumée animée, éclat, débris, ferraille), shaders `fx_energy_volume`, `fx_energy_trail` (traîne + distorsion),
  `fx_particle(.gdshaderinc, _smoke)`, `fx_shockwave`, textures calculées `assets/vfx/textures/` (outil
  `tools/vfx/bake_textures.py`). **Fantassin** (`fantassin_fx.gd`, `vfx > style` = "aaa" ; "peint" rend l'ancien rendu) :
  entailles en volume, lance de l'Estoc, lances + onde de choc + éclat pour l'ultime, étoiles au sol affinées, fumée et
  débris en particules. **Impact commun** (`feedback.json > impact > aaa`) : éclat + étincelles GPU, entaille plate
  réduite aux coups lourds. **Réaction du corps touché** (`feedback.json > hit_react`, `feedback_service.gd`), pas sur
  les boss. **Sons** : 21 fichiers montés par `tools/audio/build_attack_sfx.py` depuis « Oculus Audio Pack 01 »
  (**CC BY 4.0 : crédit obligatoire dans le jeu distribué**, voir `assets/audio/CREDITS.md`) + synthèse ; sons par héros
  via `heroes/<héros>.json > sfx` (`player.gd > _attack_sfx`), souffle au départ du coup (nouveau), tintement de critique
  (`combat_events.crit`). `data_version` 47 → **48**. Outils : `tools/qa/capture_fx_lab.gd` (un scénario par lancement),
  `tools/qa/planche.py`. Preuves : `production/qa/evidence/attaques-aaa-fantassin-*-2026-11-23.jpg`. GDD
  `feedback-et-juice.md` § Attaques AAA. **Non vérifié** : les sons n'ont pas été écoutés (contrôle au spectre
  seulement) ; rendu jugé en OpenGL logiciel, pas en Forward+ sur carte graphique ; coût GPU non mesuré (banc CPU à
  60 ennemis + combo : 2,9 ms en moyenne, pire image 20,8 ms). **À faire ensuite** : validation de Juan David en jeu,
  puis Sévère, Brèche, Demain-9 avec la même boîte à outils ; compétence (lame boomerang) et dash du Fantassin pas
  encore refaits ; crédit Oculus à afficher dans le jeu ou sur la page de téléchargement avant la prochaine alpha.
- 2026-11-23 nuit, fusion (Claude, conversation « remodélisation du Fantassin ») : PR #82 (HUD du tutoriel allégé + contour des héros affiné) fusionnée dans `main` sur demande de Juan David (« tu n'as pas fusionné tout ce qui a été fait récemment »). Elle était restée ouverte. `main` fusionné dans la branche avant ; `data_version` **47** (44 pris par la branche, 45 et 46 déjà pris par #85 et #83).
- 2026-11-23 (Claude, conversation boss, même branche `claude/2026-11-23-hud-entrainement`, PR #82) : **contour des
  héros affiné** (demandes de Juan David : « trop abusé », puis « réduis encore »). `arena_waves.json >
  player_outline.thickness` 0,03 → 0,012 → 0,006 m et `feedback.json > hero_readability.outline_alpha` 0,7 → 0,5 →
  0,35. Vaut en solo et en coop (même réglage). Capture
  `production/qa/evidence/contour-heros-avant-apres-2026-11-23.png` ; GDD `feedback-et-juice.md` R-M1. À valider par
  Juan David : finesse en jeu, et en coop si la couleur de chaque joueur se reconnaît encore dans la mêlée (non
  vérifié à plusieurs héros). `capture_hud_tutoriel.gd` accepte un 3ᵉ argument `net` (3D à pleine résolution).
- 2026-11-23 (Claude, conversation boss, branche `claude/2026-11-23-hud-entrainement`) : **HUD du tutoriel allégé**
  (demande de Juan David, capture à l'appui : « il est très invasif »). La liste des 7 actions et le grand panneau
  de touches sont remplacés par une petite plaque en haut à gauche (progression en losanges, consigne en cours et sa
  touche) et un bandeau de touches d'une ligne en bas. Fichiers : `src/levels/tutorial/tutorial.gd`,
  `tutorial_model.gd` (`current()`, `goal()`, `line()`, `goal_keys()`, `last_done`), `assets/data/tutorial.json`
  (`actions` par action ; ligne « Menu » retirée du bandeau, « Échap : menu » reste sous la plaque), `data_version`
  43 → 44, tests `tests/unit/tutorial/`, `tests/integration/menus/tutorial_test.gd`, outil
  `tools/qa/capture_hud_tutoriel.gd`, GDD `tutoriel-et-accessibilite.md` § Affichage allégé. Les plaques viennent du
  thème (`PlatePanel`) : aucun restylage, compatible avec les deux styles d'interface. À valider par Juan David :
  taille des textes en jeu, et s'il veut pouvoir masquer le bandeau de touches.
- 2026-11-23 nuit, fusion (Claude, conversation « remodélisation du Fantassin ») : PR #83 fusionnée dans `main` sur
  demande de Juan David (« fusionne tout ce qui a été fait »). `main` fusionné dans la branche juste avant (#84 barres
  de vie, #85 code couleur). `data_version` **46** : #84 et la branche avaient pris 44 chacun de leur côté, #85 a pris
  45 ; le changement de `weapon.scale` du Fantassin prend donc le numéro suivant. Suite GdUnit4 sur l'état fusionné :
  1933 / 1933.
- 2026-11-23 (Claude, branche `claude/2026-11-23-code-couleur`, PR #85) : **chantier 2 « code couleur »**.
  **Flash des ennemis touchés** dans leur couleur d'attaque éclaircie de 35 % (`feedback.json > rim.hit_tint`) au lieu
  du blanc qui délavait le rouge des Faucheurs ; pulsation raccourcie (`hit_time_mult` 0,8) pour retomber entre deux
  coups du combo ; pendant une préparation d'attaque, la couleur du télégraphe n'est plus remplacée par le coup reçu
  (`rim_flash.gd`). **Barre de PV à mi-niveau** en ivoire `#e8dfc6` au lieu du jaune doré (or réservé aux récompenses),
  traînée de vie perdue en gris chaud pour rester lisible à côté (`hud.gd`). **Repères d'apparition** : anneau qui se
  resserre (opacité 0,65) au lieu d'un disque plein qui se lisait comme une flaque au sol (`wave_manager.gd`).
  Texte rouge des cartes : déjà réglé le 2026-11-22 (Bourreau argent acier). `data_version` 45. GDD HUD (R9, F1, CA-03)
  et Feedback (flash, liseré) mis à jour. Tests : `enemy_hit_flash_color_test.gd`, `combat_hud_model_test.gd`
  (mi-vie loin de l'or), `enemy_rim_flash_test.gd` (préparation non délavée ; vus en échec sur l'ancien code).
  Captures : `production/qa/evidence/code-couleur-{flash,reperes-vie}-avant-apres-2026-11-23.jpg`. Relecture DA
  indépendante appliquée. **Non fait** (choix de Juan David : les héros gardent les couleurs de leurs concepts) : cape
  rouge de Sévère, tenue vert acide de Demain-9. Suite : chantier 4 « jour et nuit », puis chantier 5 « finition ».
- 2026-11-23 (Claude, branche `claude/2026-11-23-barres-taille-fixe`, PR #84) : **fin du chantier 1 — barres de vie des
  ennemis à taille bornée à l'écran**. Au premier plan elles montaient à ~280-490 px avec la caméra rapprochée (#80) ;
  elles restent maintenant entre 58 et 104 px à 1080p (×1,3 pour un Élite), proportionnelles à la hauteur de l'écran
  (`feedback.json > hero_readability.bar_size`, `data_version` 44). Calcul dans le shader `health_bar.gdshader` (vertex)
  et le même en GDScript (`health_bar_3d.screen_width`, `screen_size`) pour l'effacement des barres sur le héros
  (`hero_readability.gd`). GDD HUD R3 et réglages mis à jour. Tests : `tests/unit/ui/health_bar_size_test.gd` (9 cas).
  Captures : `production/qa/evidence/barres-taille-{avant,apres}-2026-11-23.png` (`tools/qa/capture_barres_taille.gd`).
  Relecture indépendante : signe de la projection (`abs`) corrigé — sans lui, en Compatibilité, toutes les barres
  tombaient à la taille minimale. Suite complète 1926 cas (1 échec attendu : `data_version` figé dans
  `match_server_test`, mis à 44 puis relancé vert). **Reste du chantier 2** : flash des ennemis qui délave le rouge,
  barre de PV sans or, tache rouge au sol, texte rouge des cartes.
- 2026-11-23 nuit, suite (Claude, même conversation, même branche, PR #83) : **épée affinée et rallonge d'énergie**
  (demandes de Juan David : « l'épée un peu plus fine », « le rendu est-il bien quand on augmente la portée ? »).
  **Constat** (capture `tools/qa/capture_rallonge.gd` avant modification) : la rallonge sortait du milieu du biseau,
  pas de la pointe, avec un éclat blanc large à sa base. **Fait** : lame et garde affinées de 20 % (`FIN` dans
  `epee_fantassin.py` : 17 cm de large au lieu de 21, épaisseur 16 mm) ; `player.gd` : la rallonge part du milieu
  de la lame et penche jusqu'à l'axe de la pointe d'acier (`_blade_middle_x`, uniform `lean` de
  `energy_blade.gdshader` ; rien ne change pour une lame symétrique) ; GDD `heros-et-competences.md` mis à jour.
  **Vérifié** : import sans erreur ; captures à +35 % et +90 % (maximum) dans
  `production/qa/evidence/fantassin-v13-epee-rallonge-2026-11-23.jpg` ; suite GdUnit4 : 1916 réussis, et le test de
  durée `test_full_profile_save_under_50ms` a échoué pendant qu'une capture tournait sur la même machine, puis
  réussi relancé seul avec les deux tests que son échec avait fait sauter. **Reste** : à +90 % la rallonge est une
  aiguille de 1,1 m, plus longue que la lame elle-même ; à juger en jeu.
- 2026-11-23 nuit (Claude, même conversation, même branche, PR #83) : **Fantassin v12**, retour de Juan David sur la v11
  (« un vrai problème avec sa main gauche : énorme, amorphe » ; il avait raison, mes gros plans de cette main étaient
  mal cadrés et je ne l'avais pas regardée). **Causes** : main fermée en demi-poing (une boule), d'une seule couleur
  sans rien qui sépare les doigts, et 12 % plus grande que sur la planche. **Fait** : main gauche ouverte et relâchée
  comme sur le splash art ; mains à l'échelle 0,88 (0,92 avant) et affinées (`make_hands(mince=(0.90, 0.92))`, nouveau
  paramètre, sans effet par défaut) ; `pieces_fantassin.ombrer_mains` : teinte par sommet d'après le relief (creux entre
  les doigts et plis plus sombres, phalanges plus chaudes), matériau `mains` ; bandage gauche prolongé jusqu'à la main.
  **Outil de contrôle à réutiliser** : vues orthographiques à échelle fixe centrées sur un os, dans une pose du jeu
  (`tools/blender/heros_splash/rendre_os.py`).
  **Vérifié** : import Godot sans erreur, suite GdUnit4 complète (résultat dans la PR), planches
  `heros-fantassin-planche{1,2}-v12-2026-11-23.png`, avant/après `fantassin-v12-main-gauche-2026-11-23.jpg`.
  **Reste** : mains sans ongles ni plis dessinés ; peau du haut du bras gauche très claire dans Godot.
- 2026-11-23 fin de soirée (Claude, même conversation, même branche, PR #83) : **Fantassin v11**, retour de Juan David sur
  la v10 (« encore des anamorphoses au niveau des mains », « l'épée n'est pas tenue dans la main »). **Causes mesurées** :
  la base des mains est raccordée au corps, qui gardait au poignet la largeur du gantelet et des bandages dessinés
  (section de 10 x 16 cm à droite, 8 x 13 cm à gauche : mains en moufle) ; l'épée gardait l'attache de l'ancien modèle,
  et le poing se retrouvait à cheval sur la garde, 8 cm sur la lame. **Fait** : `affiner_corps` ramène l'avant-bras et la
  base des mains à une section de poignet (ovale de 4,7 x 6,2 cm) ; `heroes_fb.make_hands` garde les articulations des
  doigts repliés (`h.mains`) ; `run9_fantassin.py` en tire la prise (creux du poing droit, axe des phalanges) et
  l'écrit dans `pieces.json > prise` ; `assemble_fb.py` y pose l'objet `Epee` (axe tourné de 13,5°, origine déplacée
  de 6 cm, la face de la lame garde son orientation). La poignée passe dans le poing, la garde 3 cm au-dessus de l'index.
  **Vérifié** : import Godot sans erreur, suite GdUnit4 complète (résultat dans la PR), planches d'animations
  `heros-fantassin-planche{1,2}-v11-2026-11-23.png`, avant/après `fantassin-v11-mains-epee-2026-11-23.jpg`.
  **À regarder en jeu par Juan David** : la lame part 13,5° plus loin de l'avant-bras qu'avant et la garde est 6 cm plus
  haut. Les entailles d'énergie (`fantassin_fx.gd`) sont placées par le code, sans lire la position de l'épée : vérifier
  à l'œil qu'elles tombent toujours sur la lame. **Pour les autres héros** :
  `make_hands` et `assemble_fb.py` sont communs ; l'ajout ne fait rien sans `prise` dans le manifeste, mais Brèche,
  Sévère et Demain-9 n'ont pas été reconstruits pour le confirmer.
- 2026-11-23 soir (Claude, même conversation, même branche, PR #83) : **Fantassin v10**, retour de Juan David sur la v9
  (« les bottes sont énormes, et il y a un problème avec ses bras »). **Cause** : le corps est calé sur la silhouette de
  la planche, bottes, bandages et gantelet compris ; les vrais volumes posés par-dessus doublaient l'épaisseur. Les
  bandages et le gantelet étaient aussi posés jusque sur la main (la main, pièce à part, commence à 92 % de l'avant-bras).
  **Fait** (`pieces_fantassin.py`) : `affiner_corps` ramène le corps à sa taille nue sous les pièces modelées
  (avant-bras effilés, bas de jambe rentré dans la botte, mollet serré sous le bandage ; l'original reste dans
  `corps_brut.npz`) ; bottes à la taille de la planche (31 cm de long, 12,8 cm de large, tige de 13 cm au lieu de 18) ;
  bandages fins et gantelet ajusté, recalés avant la main ; main gauche mi-close (ouverte, elle se retrouvait paume en
  l'air dans la pose d'attente) ; la cape suit le bras là où elle le touche (le bras la traversait). `habits_fb.py` :
  `Coque.avec_min`. **Leçon pour les autres héros** : dès qu'une pièce est modelée, retirer son épaisseur du corps.
  **Vérifié** : import Godot sans erreur, suite GdUnit4 complète (résultat dans la PR), planches d'animations
  `heros-fantassin-planche{1,2}-v10-2026-11-23.png`, avant/après `fantassin-v10-bras-bottes-2026-11-23.jpg`.
  **Reste** : main droite en boule autour de la poignée, épaules à la texture baveuse (restes de la planche), et la
  liste de la v9 (silhouette trapue, mèches plates, pantalon peint).
- 2026-11-23 fin de journée (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-23-fantassin-refonte`) :
  **Fantassin v9 installé dans le jeu** (« installe » de Juan David, avec son retour sur la v8 : chaussures pas fidèles,
  cape collée au corps, épaulière qui rentre dans le cou, cou trop long, habits = image collée sur un corps lisse, épée à
  refaire exactement comme le splash art).
  **Fait** : habits en relief (`tools/blender/heros_splash/habits_fb.py`, nouvel outil réutilisable pour les autres héros :
  enveloppe du corps, sangles, plaques taillées, boucles, pans de tissu, le tout dessiné bras baissés) ; pour le Fantassin
  (`pieces_fantassin.py`) gilet, plaques de plastron, deux baudriers croisés à boucle, ceinture à grosse boucle, tassettes,
  pagne de toile, brassards, gantelet à blocs, bandages, sangles de jambe, col d'étoffe (le cou ne paraît plus long),
  épaulière en toit de neuf dalles posée loin du cou avec joints lumineux, cape en poncho drapée sur le bras (plis, ourlet
  en lambeaux), bottes à semelle crantée, bout renforcé et sangles à boucle. Épée du splash art (`epee_fantassin.py`) :
  lame de pierre puis de cristal veiné, garde de laiton, 1,38 m, `assets/models/weapons/wpn_epee_fantassin.glb`,
  `fantassin.json > weapon.scale` = [1, 1, 1], `data_version` 44. Cheveux allégés : 113 600 triangles (141 000 avant).
  `assemble_fb.py` : `remplacer` (maillage d'une pièce gardée pris dans un autre GLB) et `repos_du_squelette` (voir piège).
  **Piège trouvé** : réassembler un héros sur le GLB du jeu **déjà installé** liait les bras de travers (matrices de
  liaison bras baissés prises pour le repos par Blender). Corrigé pour le Fantassin par `repos_du_squelette` ; les autres
  héros n'ont pas l'option : à vérifier avant leur prochaine réinstallation.
  **Vérifié** : import Godot 4.7.2 sans erreur ; suite GdUnit4 complète (résultat en tête de la PR) ; rendu en jeu
  `production/qa/evidence/rendu-fantassin-v9-2026-11-23.png`, planches d'animations
  `heros-fantassin-planche{1,2}-v9-2026-11-23.png` (repos, course, 3 attaques, etc.), capture depuis la caméra de jeu dans
  l'arène `camera-fantassin-1-calme-v9-2026-11-23.jpg`, comparaison au splash art `fantassin-v9-vs-splash-2026-11-23.jpg`.
  Rendu Compatibilité (OpenGL logiciel) seulement : à regarder en Forward+ sur le PC.
  **Non fait** : `controle_articulations.py` ne lit pas le squelette Mixamo tourné (écart de repère 2,5 m) ; pas de
  relecture indépendante ; les captures « mêlée » et « mur » de `capture_camera_epaule.gd` (trop lentes sans carte
  graphique). **Reste, face au splash art** : silhouette encore trapue (le dessin a la taille fine et les jambes
  longues, la planche de face/dos qui sert de mesure est plus large) ; mèches plates ; pantalon encore peint sur le
  corps ; épaulière plus sage que le bloc fendu du dessin ; cape d'un seul pan (le dessin en superpose plusieurs) ;
  bras gauche sans veines turquoise ; visage peu détaillé de près.
- 2026-11-23 soir (Claude, conversation héros 3D, branche `claude/2026-11-23-demain-severe-finitions`) : **retouches de
  Demain-9 et Sévère d'après le retour point par point de Juan David**. **Demain-9** : jambes relevées sur la planche
  agrandie (cuisse pleine, genou serré, mollet, cheville de 5 cm ; elles étaient 10 à 25 % trop fines sous le genou),
  baskets refaites d'après `design/art/concepts/wpn_demain_9_sneakers_v1.png` avec un col chaussette qui raccorde la
  cheville, bras de la manche ramené à 11 cm (section ronde, il faisait 13 à 15 cm et l'avant-bras 8,5), gant noir long
  qui suit l'avant-bras, main plus grande, cheveux bruns en mèches balayées au lieu de la coupe au bol.
  **Sévère** : cape à la silhouette de la planche (elle était 20 à 35 % trop large en bas, pans avant projetés vers
  l'avant), galons dans le dos, cornes articulées et plus épaisses, jambes teintées peau puis ivoire (la projection y
  peignait le rouge de la cape), pieds pendants pointe vers le sol avec garde de cheville.
  Outil : `corps_mh.py` (`bras_rond`, `bras_plafond`, `bras_max`, `gants`, `teinte_jambes`), `shoe_fb.py` (`cheville`,
  `garde`, `pitch`, `yaw`), `cloth_fb.velvet_cape2` (`eclat`, `plis`, `galons_dos`), `controle_articulations.py` (les pièces
  attachées à un os, comme les cornes, manquaient sur les planches de contrôle alors qu'elles étaient dans le jeu).
  Vérifié : suite complète lancée seule 1913 / 1913, planches comparées et captures en jeu
  `production/qa/evidence/heros-{demain_9,severe}-*-2026-11-23.*`. **Reste** : cheveux de Demain-9 encore plus bouclés
  que la planche ; lames de tibia opaques sur les planches de contrôle (translucides en jeu) ; chaussures de Sévère
  relevées de 11 cm dans la jambière pour ne pas entrer dans le sol ; Brèche trapu, Fantassin non refait. Commits poussés
  sur la branche, PR #81 ; suite complète relancée seule après fusion de `main` (#80) : 1919 / 1919. Livraison demandée
  par Juan David (« je ne vois pas les modèles à jour sur le jeu »).
- 2026-11-23 (Claude, conversation caméra, branche `claude/2026-11-23-camera-epaule`, PR #80) : **caméra plus proche, à
  l'épaule** (demande de Juan David d'après une image de référence : vue plus dynamique, héros décalé, sans trop
  zoomer). `hero_controller.json > camera` : 3,9 m au lieu de 6,2, pivot 1,6 m, tangage -10° au lieu de -15°
  (`pitch_deg`, une scène peut encore l'imposer par `start_pitch_deg`), `shoulder_offset` 1,1 m (héros à gauche de
  l'écran), `shoulder_wall_margin` 0,3 m (un rayon vers la droite réduit le décalage devant un mur), `shoulder_k`.
  Code : `player.gd` (`shoulder_target`, `_update_shoulder`, `camera_shoulder_scale`). Mêlée : `feedback.json >
  hero_readability.camera_crowd` recul 1,5 m (au lieu de 0,8) et `shoulder_center` 0,8 (héros recentré quand il est
  cerné), `hero_readability.gd`. `data_version` 43. GDD Contrôleur mis à jour (règle 5, réglages). Tests :
  `tests/unit/controller/camera_shoulder_test.gd`, 2 tests ajoutés à `hero_readability_melee_test.gd` (le test du mur
  échoue bien sans le garde-mur), suite complète 1919 / 1919 avant le dernier réglage, puis tests caméra, combat, coop
  et serveur 182 / 182 après. Captures : `production/qa/evidence/camera-fantassin-{1-calme,2-melee,3-mur}-{avant,apres}-2026-11-23.jpg`,
  planche `camera-epaule-avant-apres-2026-11-23.jpg` (`tools/qa/capture_camera_epaule.gd`). **Reste** : en mêlée, un
  ennemi entre la caméra et le héros le cache encore en partie (silhouette visible) ; touche pour changer d'épaule à
  ajouter si Juan David la veut ; ressenti à valider sur son PC.
- 2026-11-23 (Claude, conversation « remodélisation du Fantassin », branche `claude/2026-11-23-fantassin-refonte`, **jeu non
  modifié, rien d'installé**) : **Fantassin reconstruit de zéro sur la chaîne `heros_splash`, candidat v8.** Demande de Juan
  David : plus fidèle au splash art, « gros problèmes aux épaules », visage, coupe et épée qui ne correspondent pas.
  Fait : corps MakeHuman habillé sur le squelette Mixamo du jeu (épaules, aisselles et coudes humains, pose de liaison bras
  baissés), habits projetés depuis la planche nettoyée, tête modelée d'après la vue de face de la planche avec la corruption
  turquoise, cheveux bruns en mèches (ils étaient noirs), mains avec doigts (poing droit fermé pour l'épée), bottes,
  épaulière en dalles de pierre, cape. Outils : `tools/blender/heros_splash/run9_fantassin.py`, `pieces_fantassin.py`,
  `nettoyer_planche_fantassin.py`, `reperes/prep_fantassin.py` ; marche à suivre dans le README du dossier.
  Vérifié : rendus Blender (Cycles) au repos du jeu et dans 4 poses (`attack_1`, `attack_3`, `run`, `throw`) :
  `production/qa/evidence/fantassin-v8-vs-splash-2026-11-23.jpg`, `fantassin-v8-poses-2026-11-23.jpg`.
  **Non fait** : aucun test Godot (Godot absent de la session), `controle_articulations.py` non lancé (il lui faut le relevé
  de poses de Godot), pas de relecture indépendante, modèle non installé. 120 000 triangles (mèches 44 000) : à alléger.
  **Jugement honnête face au splash art** : épaules et corps en net progrès ; visage et coupe ressemblants mais mèches plates ;
  épaulière trop plate et trop claire ; cape encore un panneau raide (le dessin montre un poncho en lambeaux qui tombe de
  l'épaule) ; bottes sans forme (ni sangles ni semelle crantée) ; corps trop trapu (le dessin a la taille fine et les jambes
  longues) ; le bras gauche traverse la cape quand il se lève.
  **Épée** : non refaite. Celle de `.scratch/refonte-splash/concepts/fantassin_v5/wpn_epee_fantassin.glb` (tirée du splash
  art, lame large à pointe en biseau) est plus proche du dessin que celle du jeu ; pour l'installer, `fantassin.json` >
  `weapon.scale` passe à [1, 1, 1] (+ `data_version`), puis vérifier la rallonge d'énergie et la prise dans le poing.
- 2026-11-23 (Claude, conversation héros 3D, même branche `claude/2026-11-22-corps-heros`) : **silhouette de Demain-9 et
  bras de Sévère repris** (« proportions difformes », « on dirait du caoutchouc » : le corps du 22 n'avait pas été comparé
  à la planche). **Demain-9** : squelette remis aux proportions du dessin (`os` : bassin 9 cm plus haut, axe du personnage
  à 328 px au lieu de 315, épaules à 33 cm au lieu de 43), jambes et bras mesurés sur le dessin et non plus sur un gabarit
  tracé à la main, ligne d'épaule relevée jusqu'au col (le cou paraissait long), col évasé posé sur les épaules,
  chaussures raccordées. Ses clés de position du bassin sont recuites (`assets/animations/demain_9_motion.res`).
  **Sévère** : bras à l'épaisseur du dessin (6,5 cm et non 10), corps sec et musclé, plus de bandes grises (la texture
  lisait le fond du dessin), main raccordée au poignet sans manchette, avant-bras fondu vers la teinte de la main.
  **Brèche** reconstruit avec le même outil (poignets raccordés), proportions inchangées. Outil : `corps_mh.py`
  (`bras_dessin`, `jambes_dessin`, `relief_*`, `ligne_epaule`, `fondu_main`), `comparer_planche.py` (modèle à côté de la
  planche, même pose), vues `mainG` / `mainD` du contrôle. Vérifié : tests des héros 95 / 95, suite complète lancée
  seule 1876 / 1876, planches comparées `production/qa/evidence/heros-<héros>-vs-planche-2026-11-23.jpg`, captures en
  jeu `heros-<héros>-jeu-*-2026-11-23.png`. **Reste** : Brèche est plus trapu que sa planche (jambes courtes, tête
  grosse : même défaut de squelette que Demain-9, à traiter de la même façon avec ses animations) ; cape de Sévère ;
  Fantassin non refait. Commits poussés sur la branche `claude/2026-11-22-corps-heros`, PR #79 ; suite complète relancée seule après fusion de `main` (#76 à #78) : 1913 / 1913. Fusion demandée par Juan David le 2026-11-23.
- 2026-11-22 fin de soirée (Claude, conversation héros 3D, branche `claude/2026-11-22-corps-heros`) : **corps de Brèche,
  Sévère et Demain-9 refaits** (« je ne vois aucune diff », « répare les modèles pour qu'ils soient comme il se doit » :
  la reprise des poids du soir ne suffisait pas, la forme elle-même était fausse). Le corps en tubes est remplacé par le
  corps MakeHuman (CC0) mis aux mesures du squelette du jeu et habillé à la largeur du dessin : vraies épaules, aisselles,
  hanches. Le maillage est **lié bras baissés** (pose naturelle), plus bras en croix ; le repos du squelette et les
  animations ne changent pas. Plaques d'armure posées sur le corps, un os par plaque, plus d'allègement destructeur
  (Brèche : 30 000 triangles de plaques au lieu de 19 000 froissés). Texture déroulée autour des bras et des jambes.
  **Sévère** : épaules, coudes et poignets du squelette ramenés sur le dessin (ils étaient 5 à 11 cm trop à l'extérieur,
  le bras pivotait au milieu du biceps) ; ses 15 animations, des rotations, sont conservées ; épines toujours attachées à
  `Spine2`. Outils : `tools/blender/heros_splash/corps_mh.py`, `relier_pose.py`, `assembler.py` (Blender dans le cloud,
  module `bpy`) ; marche à suivre pour un nouveau personnage dans le README du dossier. Cibles de corps MakeHuman ajoutées
  (`tools/blender/makehuman/targets/macrodetails`). Test ajouté : bras liés baissés. Planches dans les poses du jeu
  `production/qa/evidence/corps-breche-{argile,texture}-2026-11-22.jpg`, captures caméra de jeu
  `heros-breche-jeu-{pied,rapproche}-apres-2026-11-22.png` (Sévère et Demain-9 : preuves remplacées par celles du 23). **Reste** : cape de Sévère (forme de cloche dans le dos, bras
  qui la traversent), jonction main / poignet visible sur les bras nus de Sévère, Fantassin non refait.
- 2026-11-23 matin (Claude, tâche planifiée, branche `claude/2026-11-23-heros-dans-la-melee`, PR #78) : **chantier 1
  « voir son héros dans la mêlée »** (priorité lisibilité AAA). Présentation locale seulement (ADR-0005), réglages
  `feedback.json > hero_readability` (`enabled: false` = ancien comportement), `data_version` 42.
  Contour du héros local aussi en solo (`src/vfx/hero_readability.gd`, enfant du héros local posé par `player.gd`),
  adouci (`outline_alpha` 0,7) ; silhouette à travers ce qui cache le héros, alliés compris
  (`assets/shaders/hero_xray.gdshader`, chaînée par `src/core/player_outline.gd` derrière la passe de contour du
  moteur : vérifié sur 4.7.2, coupée en qualité d'effets Bas). Caméra : `player.set_camera_assist` (recul + tangage
  bornés, sans dérive du tangage joueur) piloté par la pression de la foule. Barres de vie : `health_bar_3d.set_occluding`
  (fondu quand elles couvrent le héros). Chiffres : `src/core/feedback/number_layout.gd` (place libre, couloir de montée
  libre, 70 px au plus au-dessus de la cible, héros évité). Répulsion entre ennemis : déjà dans la simulation serveur
  (R6, 1,2 m), non modifiée (décision notée au rapport). Tests : `tests/unit/feedback/hero_readability_test.gd`,
  `tests/integration/combat/hero_readability_melee_test.gd` ; `coop_allies_hud_test.gd` adapté (contour en solo,
  opacité). Captures : `production/qa/evidence/melee-*-2026-11-23.jpg` (`tools/qa/capture_melee.gd`). Relecture
  DA : progrès net mais « pas encore AAA » ; reste : barres de vie à taille fixe à l'écran, flash des ennemis qui délave
  le rouge (chantier 2), teinte du trait pour Demain-9. Rapport : `production/daily-reports/2026-11-23.md`.
- 2026-11-23 (Claude, conversation interface, branche `claude/2026-11-23-maquette-interface`, PR #77) : **maquette
  jouable du nouveau style d'interface** (« Céleste + Faille », inspiration et non copie des planches). Style par défaut
  « Nouveau », ancien style dans Options > Jeu > Style d'interface > Classique (accueil rechargé aussitôt ; en partie,
  appliqué à l'écran suivant). Thème : Cinzel (titres, libellés courts, OFL), Inter pour les boutons, cadres aux coins coupés, cyan
  seulement sur l'actif, un reflet par cadre (`src/ui/celeste_box.gd`, `src/ui/ui_theme.gd`). HUD : plaques en éclat à
  découpe propre, « Éliminations » + nombre sur trois chiffres, compétences en losanges. Titre : entrées en texte seul
  avec bandeau au survol. Sélection : titres ramenés à 75 % (`UiTheme.heading_size`). Bandeau de la forge restylé.
  Corrections : changer de style repart du thème du moteur (sans restes de l'autre style) ; contour des plaques qui
  pouvait se recouper (fond de plaque absent selon la taille). Relecture indépendante faite. Tests :
  `tests/unit/ui/ui_style_test.gd`, `end_screen_test.gd` (légende masquée en fin). Captures :
  `production/qa/evidence/hud-style-*`, `style-*`. Outils : `tools/qa/capture_hud_style.gd`, `capture_ecrans_style.gd`.
  Reste à valider par Juan David : le style entier, la vie à mi-niveau en jaune (proche de l'or), le compteur « 000 ».
- 2026-11-22 soir (Claude, conversation héros 3D, branche `claude/2026-11-22-articulations-heros`) : **articulations de
  Brèche, Sévère et Demain-9 refaites** (« de sérieux problèmes d'articulations, bras, coudes, épaules »). Cause : chaque
  membre était un tube à poids rigides (0 sommet partagé entre le buste et le bras), les plaques se tordaient. Les poids
  viennent maintenant du corps MakeHuman (CC0, 163 os peints à la main) mis aux mesures du squelette du jeu ; plaques sur
  un seul os. Seuls JOINTS_0 et WEIGHTS_0 changent dans les trois GLB (textures, squelettes, animations identiques).
  **Processus pour tout héros** (`tools/blender/heros_splash/README.md`, « Articulations ») : `articuler_heros.py` (poids),
  `tools/qa/dump_poses_heros.gd` (poses réelles du jeu, sans rendu), `controle_articulations.py` (planche dans les poses
  du jeu, à comparer à la planche de référence avant toute intégration). Test `heroes_skin_weights_test.gd` (vu échouer
  sur les anciens modèles : épaules à 0 sommet partagé, 2 557 et 935 sommets de plaque sur plusieurs os). Suite complète
  1 875 / 1 875. Planches
  `production/qa/evidence/articulations-<héros>-{avant,apres}-2026-11-22.jpg`, captures en jeu
  `heros-<héros>-jeu-*-articulations-2026-11-14.png`. Reste : arête au sommet de l'épaule (pas de clavicule dans le
  squelette), torse en boîte de Demain-9 et Sévère, texture étirée sur le dessus des bras, plaques de hanche de Brèche
  froissées (allègement trop fort), Fantassin non traité (modèle à refaire, épaulière qui se déforme).
- 2026-11-22 nuit (Claude, branche `claude/2026-11-22-coop-retours-test`) : **retours du premier test entre amis**
  (alpha 0.2.0 **build 4**, données v41, **protocole réseau 4**). 1) **Pause entre les vagues en coop** :
  12 s au moins (`arena_waves.json > coop_break`), puis elle attend tout joueur vivant qui a sa forge, l'étal du
  Marchand ou une offre ouverte (45 s au plus) ; HUD « Vague suivante dans 8 s » / « on attend J2 » (invité compris) ;
  le surplus sort de l'horloge de rythme `MatchServer.pace_clock` (boss à l'heure, enrage, limite de temps, ennemis
  vivants, XP, réapparition gardent le rythme du solo). 2) **Rejouer ensemble** : après une victoire ou une défaite en
  ligne, la session reste ouverte et revient au salon (`NetSession._back_to_lobby`) ; « Rejouer ensemble » mène à
  l'accueil où le salon se rouvre, « Quitter vers le hub » le quitte. Le harnais à deux processus
  (`tools/net/run_two.sh replay 15`, nouveau) a trouvé un bug que les tests en mémoire ne voyaient pas : seconde partie
  sans tampon d'entrées pour l'invité (corrigé, test vu échouer). 3) **Musique de test** : `musique-test.mp3` à côté de
  l'exe (`build_alpha.sh --musique-test`, zips suffixés `-musique-test`, jamais dans le pck ni dans Git ;
  `publish_itch.sh` refuse ces zips sans `--avec-musique-test`). Relecture indépendante : 1 bloquant (captures), 2 élevés
  (invité coupé à la fin de partie, nom du zip de test) et 6 moyens traités. Captures
  `production/qa/evidence/coop-pause-attente-2026-11-22.png`, `fin-rejouer-ensemble-…`, `salon-retour-…`.
- 2026-11-22 soir, fin (Claude, branche `claude/2026-11-22-coop-audit`) : **audit de parties coop complètes**
  (`tools/qa/audit_coop.gd`, 2 à 4 héros bots, mode tranche, normal) : 0 erreur du moteur sur 8 vagues à 4 joueurs.
  **Bug trouvé et corrigé** : les éliminations n'étaient jamais créditées au joueur (l'ennemi quitte le groupe
  « enemy » avant l'émission de `killed`) → bilan de fin à 0 par joueur et objectifs de méta « éliminations » jamais
  atteints en réseau. `MatchServer.is_enemy` (profil de combat), test avec un vrai ennemi tué par un vrai coup, vu
  échouer avant. Juan David a créé la page itch.io https://stater67.itch.io/best-slayer (Restricted) ; WeTransfer en
  secours ; la page claude.ai « Best Slayer alpha coop » pointe vers itch.io. **Alpha 0.2.0 build 3** construite avec la
  correction (SHA-256 dans `design/multijoueur/deploiement.md`), remise dans la conversation ; suite complète
  1 847 / 1 847.
- 2026-11-22 soir, suite (Claude, branche `claude/2026-11-22-page-telechargement`) : **page du jeu pour les amis**
  publiée sur claude.ai (« Best Slayer alpha coop », privée, source `tools/release/page_alpha/`), bouton vers le
  dossier Drive « Best Slayer — alpha coop ». Le zip ne peut pas être mis en ligne depuis la session (Drive 10 Mo,
  itch.io bloqué, GitHub Release 403, archives refusées par les pages) : Juan David le dépose dans le dossier et
  partage dossier et page (`design/multijoueur/deploiement.md` § 2, « Voie la plus rapide »). Coop à 4 en ligne
  vérifiée : `run_bots.sh 120`, 119 / 119 empreintes pour chacun des 3 invités.
- 2026-11-22 soir (Claude, conversation multijoueur, branche `claude/2026-11-22-coop-finitions`) : **coop finie, alpha
  0.2.0 build 2** (données v40 après fusion de #69, protocole réseau 3). **Exe Windows lancé et testé sous Wine** (`tools/release/wine_run.sh`
  : accueil, salon, partie ; hôte ou invité Windows contre Linux, et Windows contre Windows : 33-34 empreintes
  identiques, 0 différente). **Contour à la couleur du joueur** (L5, CA-14 : `src/core/player_outline.gd`, stencil,
  `arena_waves.json > player_outline`, captures `coop-contours-*-2026-11-22.png`). **Retour d'un invité après un
  plantage** (`src/net/rejoin_ticket.gd`, billet `user://net/rejoin.json`, rechargement de l'arène, état du héros,
  gains comptés une seule fois : `ProfileService.launch_leftover / resume_multi`), vérifié avec de vrais processus
  (`tools/net/rejoin_after_crash.py 15 10` : 29 / 0). **Marques de Rouille de l'invité** (`src/net/mark_mirror.gd`) et
  **mutateurs chez l'invité** (`MatchServer.adopt_mutators` ; avant, Nuit Néon tout éclairée et sans bandeau chez lui).
  Relecture indépendante : 1 bloquant (attente de l'image du monde abandonnée à la première image), 2 élevés
  (expulsion forcée d'une liaison, comptage des gains non testé) et 10 moyens traités. Suite complète 1 846 / 1 846
  après fusion de main (#69). Zips dans `build/` (SHA-256 dans `design/multijoueur/deploiement.md`). Reste :
  vrai Windows (D3D12, pare-feu, SmartScreen), UPnP et Tailscale réels, page itch.io (Juan David).
- 2026-11-22 nuit (Claude, branche `claude/2026-11-22-vfx-severe`) : **effets de Sévère, Brèche et Demain-9 refaits**
  (« le résultat me plaît, continue avec les autres personnages »). Un module par héros : `src/vfx/severe_fx.gd`
  (flammes `fx_flame_tongue`, sol roussi `fx_cinders`, braises en particules GPU, fumée), `src/vfx/breche_fx.gd`
  (déchirures `fx_rift_tear`, pics de pierre, éclats flottants, mur de garde `fx_barrier`), `src/vfx/demain_fx.gd`
  (rémanences via la traînée de dash, lignes de vitesse, éclats de temps, aiguilles d'horloge). Branchés dans
  `player.gd`, `roster_kit.gd`, `severe_crescents.gd`, `hero_moves.gd` ; réglages `heroes/<héros>.json` > `vfx` ; plus
  d'anneau de `_area` pour ces héros ; rendu « Classique » = anciens effets. Données v39. Captures `kit-<héros>-*`.
- 2026-11-22 (Claude, conversation multijoueur) : **mode coop terminé et prêt à faire tester** (objectif de Juan David).
  Local (1 à 4 héros), en ligne (salon, prédiction, reconnexion, UPnP), équilibrage solo/coop, boss à la menace,
  alpha 0.2.0 b1 (Windows + Linux, `design/multijoueur/deploiement.md`). Endurance 25 min en réseau sous pertes en
  rafales : 1 477 / 1 477 empreintes identiques. Bilan : `production/daily-reports/2026-11-22.md` (dernière partie).
  Reste : lancer l'exe sous Windows, UPnP et Tailscale réels, page itch.io (étapes dans le document).
- 2026-11-22 (Claude, branche `claude/2026-11-22-deploiement-alpha-coop`, non commitée) : **alpha coop 0.2.0 build 1 construite et vérifiée, publication gratuite prête** (E29, `design/multijoueur/deploiement.md`).
  - Version : `alpha.json` 0.2.0 b1, données v36 inchangées ; exe Windows en 0.2.0.1.
  - `export_presets.cfg` : nouveau preset « Linux » ; les deux presets excluent `assets/audio/music/_local/` (la musique sous droits `override.mp3` était dans le pck !) et `assets/models/characters/source/` (non chargé). Le pck passe de 587 à 295 Mo.
  - `tools/release/build_alpha.sh [--verif]` : exports, contrôle des pck, zips, SHA-256, notes de release. `check_pck.py` liste et contrôle le pck. `smoke_net_release.py` vérifie le réseau du build release. `publish_itch.sh` envoie le zip avec butler. `tools/net/run_two.sh` accepte `GODOT_BIN` (export debug).
  - Notice `README-testeurs.txt` : section coop.
  - Zips dans `build/` (VM) : windows 163 200 296 o, SHA-256 `932047de…3424b` ; linux 153 236 558 o, `db15bcaa…959d7`.
  - Vérifié :
    - harnais `connect 10` et `match 30` sur l'export debug : OK ;
    - build release, hôte et invité réels : 33 empreintes identiques sur 33, 19 éliminations ;
    - suite ciblée : 260 / 260.
  - Non fait : la GitHub Release (la session de Claude n'a pas le droit d'en créer : HTTP 403) et itch.io (injoignable depuis la VM).
  - Reste à Juan David : créer la page itch.io restreinte, lancer `publish_itch.sh`, créer la release `alpha-0.2.0-b1` (§ 3 et § 4 du document), puis les séances « connexion seule ».
- 2026-11-22 soir (Claude, branche `claude/2026-11-22-boss-menace`, non commitée) : **ciblage des boss à la menace** (décision de Juan David, `production/daily-reports/REPONSES.md`) — `target_selector.gd` (menace par les dégâts récents, demi-vie, provocation de Brèche prioritaire), `enemy_base.gd` (profils Élite et boss, cible verrouillée de la préparation à la fin de l'attaque par `bosses.json > targeting.lock_states`, sans toucher `src/gameplay/bosses/`), données v35 ; coop des boss remesurée ×1,01 à ×1,03 le solo (`k` = `s` = 1,35 gardés) ; B5/B6 non retenus ; test d'or vert sans régénération. Reste : Juan David essaie un boss à 2-4 joueurs.
- 2026-11-22 soir (Claude, branche `claude/2026-11-22-vfx-fantassin`) : **effets du Fantassin refaits depuis zéro** à la
  demande de Juan David (« juste des cercles avec des éclairs par terre », « des effets très différents entre chaque
  personnage »). `src/vfx/fantassin_fx.gd` + shaders `fx_fantassin_slash`, `fx_ground_gash`, `fx_dust`, `fx_spin_disc`
  (entailles qui se tracent, dalles fendues, poussière, éclats de pierre et de ferraille, lames croisées de la charge,
  disque de la lame boomerang, étoile de coupes de l'ultime), branchés dans `player.gd` / `hero_moves.gd` /
  `boomerang.gd` ; réglages `heroes/fantassin.json` > `vfx` ; rendu « Classique » = anciens effets. Onde ronde des
  impacts coupée (`feedback.json` > `impact.wave_size` 0). Demain-9 en blanc argenté (`hero_roster.gd`). Données v35 (après les fusions de #63 en v33 et #65 en v34).
  Captures `production/qa/evidence/kit-*` (`tools/qa/capture_kit_fx.gd`). Relecture DA : « pas encore niveau LoL ».
- 2026-11-22, J3 (Claude, branche `claude/2026-11-22-coop-salon-reconnexion`, non commitée) :
  **coop entre amis à distance : salon, portraits des alliés, reconnexion, hôte qui part, UPnP.**
  - **Plantage de l'invité au chargement** (signal 11 dans `arena_cour.gd`), cause trouvée : un chargement en
    arrière-plan pendant la construction du décor, avec le rendu factice sans écran. `src/core/load_policy.gd` : jamais
    en arrière-plan sans écran (scène de l'arène, boss préchargés). Avant : 1 « RID » sur 6 passes ; après : 0 sur 7.
  - **Salon (E23)** : chaque joueur choisit son héros (le même héros deux fois est permis en PVE), l'invité se dit
    « prêt », l'hôte choisit le mode et la difficulté et lance quand tous sont prêts. Adresses à donner (réseau local,
    réseau privé, Internet). Tout au clavier et à la manette.
  - **Portraits des alliés (E22)**, en haut à droite : héros, couleur de joueur, niveau, vie, à terre et délai,
    « ◆N » offres, « déconnecté ». Le nom de chaque allié est affiché au-dessus de son héros.
  - **Hôte qui part (E27)** : l'invité garde ses gains de méta (défaite) et revient au menu avec son bilan. Chaque poste
    note sa progression à chaque fin de vague (`multi_run.json`) ; elle est appliquée au lancement suivant après un
    plantage. Un départ volontaire ne rapporte rien.
  - **Reconnexion (E26)** : l'invité coupé revient avec son secret dans les 60 s, à son emplacement, avec une image
    complète du monde. Un mauvais secret est refusé ; passé le délai, il est parti.
  - **UPnP (E28)** : port ouvert dans un fil et refermé en quittant ; CGNAT ou double box → message Tailscale ;
    délai de connexion de 8 s avec message clair.
  - Protocole réseau 2, données v34. Détails : ADR-0015, ADR-0009, ADR-0011 (précisions du 2026-11-22).
  - Captures : `production/qa/evidence/net-salon-hote-e23-2026-11-22.png`, `net-salon-invite-e23-2026-11-22.png`,
    `coop-allies-hud-2026-11-22.png`.
  - Harnais : `tools/net/run_two.sh reconnect 40`.
  - Reste à valider par Juan David :
    - UPnP sur sa vraie box ;
    - une coupure Wi-Fi réelle ;
    - un invité qui relance le jeu (le secret n'est pas gardé sur disque : pas de retour possible) ;
    - le contour des alliés (seul le nom est fait).
- 2026-11-22, J2 suite (Claude, branche `claude/2026-11-22-reseau-prediction-heros`, non commitée) :
  **les 4 héros de l'invité sont prédits et tiennent les pertes en rafales.**
  - Perte simulée en rafales `--net-burst` (`src/net/loss_model.gd`, Gilbert-Elliott).
  - Paquet d'entrées v2 : 9 trames de 6 o.
  - Chez l'hôte : attente jusqu'à 10 ticks puis rattrapage à 2 trames par tick (`NetSession.host_inputs`).
  - ENet n'étrangle plus nos paquets non fiables (cause des trous d'entrées au début des parties).
  - Compétence et ultime lancés tout de suite chez l'invité ; recalage des recharges, blocages, ultime, élan vertical
    et contact prédit (accusé de 38 o).
  - La jauge d'ultime de l'invité restait à 254/255 : corrigé.
  - `run_two.sh predict 60 --guest-hero=… [--burst]` : 0 correction visible pour chaque héros. Données v33. Détails
    dans ADR-0015.
- 2026-11-22, J2 (Claude, branche `claude/2026-11-22-reseau-prediction`, non commitée) :
  **le Fantassin de l'invité répond au tick même de l'entrée (E18a, E18b, E19 du Fantassin).**
  - Essai `prototypes/rejeu-mouvement/` → décision dans ADR-0015 : rejeu physique des vitesses, plus le modèle pur du
    recul.
  - Durées du héros en ticks (`player.gd`), test d'or inchangé.
  - `src/net/prediction.gd` (accusé 34 o, rejeu fantôme, correction douce, recalage combo et dash, horloge ±5 %).
  - Chez l'hôte : un invité prédit attend au lieu de répéter. Le pivot d'un héros distant suit le lacet de sa trame
    (attaques mal orientées depuis J1).
  - Latence simulée `--net-lag/--net-loss`, `run_two.sh predict 60` : écart moyen 0,31 cm, 0 correction visible.
  - Données v32.
  - Reste : E19c (Brèche), E19d (Sévère, Demain-9), ressenti sous clumsy à faire par Juan David.
- 2026-11-22 (Claude, session planifiée, branche `claude/2026-11-22-graphismes-impacts-lumiere`) : **graphismes, 1re passe**
  (priorité de Juan David : « niveau LoL »). Impacts des coups des héros : éclat en étoile, entaille en croissant,
  onde brisée, lumière brève, à la couleur du héros ou du type de dégâts (`src/vfx/hit_impact.gd`,
  `assets/shaders/fx_hit_impact.gdshader`, `feedback_service.gd` > `_impact`, `feedback.json` > `impact`). Rendu « peint »
  de la Cour (`arena_look.gd`, `arena_layout.json` > `lighting_peint`) : ambiance plus sombre et bleutée, sol mouillé
  qui reflète, pierre assombrie, bougies plus fortes, contre-jour qui suit la caméra, lumière qui accompagne le héros,
  vignette ; SSIL, SSR, brouillard volumétrique léger et ombres douces en qualité haute. Options vidéo « Rendu »
  (Classique = avant le 22/11 / Peint) et « Qualité des effets » (bas / moyen / haut) ; SSAO et glow des options
  s'appliquent enfin dans l'arène. `data_version` 30. Captures `production/qa/evidence/gfx-*-2026-11-22.png`
  (`tools/qa/capture_graphismes.gd`, Forward+ logiciel via Vulkan lavapipe). Hub non touché. Suite complète 1 641 / 1 641.
  Commits poussés sur la branche, PR #60 fusionnée (squash) dans `main`. À valider : fps en qualité Haute sur le PC.
- 2026-11-22 nuit, relecture G1 (Claude, même branche, non commitée) : **3 élevés et 9 moyens traités** — cibles des coups en u16 + drapeau héros ; offres de l'invité demandées puis résolues à la RÉPONSE de l'hôte (`_rpc_offer_answer`, id de l'objet vérifié, relance verrouillée, délai 3 s), testé avec une vraie MatchServer hôte (`tests/integration/net/net_offers_test.gd`) ; effets `Fx` dans le groupe `fx`, jamais répliqués (anneaux de boss rejoués par `E_FX`) ; morts sans coup (mèche, chute), ennemi mort avant annonce, orbe reculée du retard d'affichage, E_BOSS sans état, héros parti ; refus de forge en clés (`forge.refusal.*`) ; repli 15 instantanés/s (`net.json`, données **v30**) ; ADR-0015/0016 et GDD Gestion à jour ; **Marchand, Autel et Faille chez l'invité** (`src/net/event_mirror.gd`, étal par joueur, achat validé par l'hôte) ; ciblée 365/365 ; `match 60` avec Tireurs et boss : 59/0, 21,8 ko/s (pointe 28,3).
- 2026-11-22 nuit, fin (Claude, même branche `claude/2026-11-22-reseau-repliques`, non commitée) : **trous de l'invité comblés** — télégraphes et décor des boss répliqués sans toucher à `src/gameplay/bosses/` (`src/net/world_props.gd` : marques au sol, accessoires, zones, œufs/cubes, stèles ; repérés par un créneau de physique des boss chez l'hôte, priorité 1000 entre deux portes), éliminations et série, relances, portefeuille, forge (achat demandé à l'hôte), alliés à terre, statuts des héros (invulnérabilité, clignotement, jauge d'ultime, recharges, transformations), `timeout_max_ms` 15 s + préchauffage des scènes chez l'invité, méthode d'horloge E14a décidée et testée (`net_clock.gd`), F3 traduit (`net.f3.*`) ; option de harnais `--net-boss=<id>` ; ciblée 308/308, `match 60` : 59/0 empreintes, 21 ko/s, éliminations 362/362 ; captures `net-invite-boss-2026-11-22.png`, `net-invite-boss-couloir-2026-11-22.png`. Reste : Marchand, Autel et Faille chez l'invité (objets d'événement non répliqués), marques posées par les héros sur les ennemis.
- 2026-11-22 nuit, suite (Claude, branche `claude/2026-11-22-reseau-repliques`, non commitée) : **l'invité voit et joue la partie de l'hôte (E12-E17, sauf E14a)** — codec d'instantanés 12 o/entité < 1 200 o (`src/net/snapshot_codec.gd`), identifiants réseau, événements fiables regroupés par instantané (`event_batch.gd`, liste blanche des scènes), `host_replicator.gd` (hôte, lecture seule) et `replica_world.gd` (invité : vraies scènes sans IA, interpolation 100 ms, coups/morts/sons locaux, gemmes, orbes, butin, boss et barre de boss, HUD vague/chrono/kills, empreinte chaque seconde, écran de fin), `net_clock.gd`, offres de l'invité (miroir local → l'hôte valide, `MatchServer.remote`), XP de l'invité, F3 + journal `user://logs/net_*.log` ; `enemy_ranged.gd` ne tire plus de hasard chez l'invité ; `net.json` : `replica_follow_per_s` retiré (orphelin), données toujours v29 ; `run_two.sh match 60` : 59 empreintes identiques / 0 différente, 18 ko/s descendants (60 ennemis) ; capture `production/qa/evidence/net-invite-ennemis-2026-11-22.png`. Reste : essai ±5 % d'horloge (E14a), télégraphes de zone et œufs des boss (code des boss interdit), stèles, portefeuille/forge/Marchand/Autel/relances de l'invité, statuts/recharges/jauge d'ultime des héros distants, F3 non traduit.
- 2026-11-22 nuit (Claude, branche `claude/2026-11-22-reseau-fondations`, non commitée) : **coop en réseau E08-E11 du plan multijoueur** — `assets/data/net.json` (données v29), `src/net/` (registre des emplacements + secret 128 bits Crypto, poignée de main versionnée avant tout RPC, transports hors ligne / ENet / en mémoire, salon par IP, canal d'entrées 3 trames, état des héros provisoire, session avec démarrage synchronisé, chargement en arrière-plan, limites de débit), invité en réplique (`wave_manager.gd > _start_replica`, `player.gd > replica`), boutons provisoires de l'accueil (`net_lobby_panel.gd`), arguments `-- --net=host|join:IP --bot`, harnais `tools/net/run_two.sh` / `run_bots.sh` (OK, échec vu sur une autre data_version) ; l'invité voit l'arène et les héros, PAS les ennemis (E12-E13 ensuite) ; ciblée 240+ cas verts, test d'or inchangé ; captures `production/qa/evidence/net-*-2026-11-22.png` ; relecture sécurité traitée (SEC-001 à 007, M5, M6, faibles : places rendues, entrées seulement en partie, bonjours limités, plafond du démarrage, `ready_timeout_s` 45, héros d'un invité coupé invulnérable, « Rejouer » d'une coop réseau → accueil ; notes dans ADR-0016).
- 2026-11-22 soir (Claude, branche `claude/2026-11-22-boss-coop`, non commitée) : **boss en coop équilibrés par les données** — `bosses.json > coop` `k` = `s` = 1,35 (1,0 avant) : le boss ne vise qu'un héros (B4 non codé) et les autres frappent plus, donc durée et étourdissements en coop N = 2 à 4 = ×1,01 le solo (`tests/balance/boss_ttk_test.gd`, vus échouer à 1,0 : ×0,80 à 0,86) ; données v28 ; B4-B6 « non codé, bloqué : demande d'autorisation de modifier le code des boss » (changement minimal décrit dans le GDD Multijoueur PVE, « Boss en coop »). Revenir vers 1,0 quand B4 sera codé.
- 2026-11-22 (Claude, branche `claude/2026-11-22-equilibrage-coop`, non commitée) : **lot d'équilibrage coop et solo** (décisions Q1 A, Q2 A, Q3 A ; GDD Multijoueur PVE A6, recommandations 1, 3-10, 12, 13) — modèle `tests/balance/balance_model.gd` (Failles, Autels, forge, Uniques ; `power_curve_test.gd`, `boss_ttk_test.gd` par héros), rendements décroissants + hâte (`stat_block.gd`, `stats.json`, fiche et cartes en valeur réelle), 1 Unique par partie, Faille « rare ou mieux », plafonds d'empilement, parité des héros à 20 min (affinités, rouille 12, flammèches 7), PV des boss 11 500 / 30 500 / 94 000, coop : PV ×(1 + 0,2 (N − 1)), second affixe dès 3 joueurs, boss `k` = `s` = 1, or divisé par M(N) avec arrondi aléatoire, provocation de la garde de Brèche, Bourreau argent acier `#d9e2ec` (capture `production/qa/evidence/bourreau-argent-2026-11-22.png`) ; données v27 ; test d'or du solo régénéré ; ciblée 1 130 / 1 130. Reste : B4 (boss : attaques par héros, sinon la coop dure 0,8 fois le solo), Juan David essaie une partie solo et une coop à 3-4 dans `coop_local_test.tscn`.
- 2026-11-21 (Claude, branche `claude/2026-11-21-e06-e07-coop`, non commitée) : **E06 et E07 du plan multijoueur —
  pause et interactions par le serveur, corrections « joueur 1 »**. Pause : menu Échap, Forgeron, Marchand et écran de
  fin passent par `MatchServer.set_paused` (refusé hors solo) ; en coop le menu s'affiche par-dessus le jeu qui continue
  (rappel « La partie continue », Suspendre « solo seulement »). Interagir : bit `InputFrame.INTERACT` (sérialisé,
  gardé par `sanitize_frame`, produit par `local_input.gd`, jamais par les bots) ; `event_poi.gd` retient tous les héros
  présents et lit la trame de chacun après eux (priorité 10, une fois par trame) : Autel, Marchand, Faille servent le
  héros qui appuie. Forge par emplacement (`_forges`, `can_use_forge(slot)`, `buy_at_forge(action, slot)`…, défaut 1 =
  solo inchangé) ; l'écran du Forgeron sert le joueur local, est créé au démarrage de la partie en coop (avant : jamais
  créé en coop) et refait ses cartes pour le héros local ; Marchand : étal du joueur local, payé par son portefeuille,
  directeur cherché jusqu'à sa création (avant : jamais branché en coop). `abandon(slot)` : en coop seul le joueur
  quitte (stèle et offres retirées, héros libéré, `player_left`), défaite seulement s'il était le dernier ; le menu
  ramène alors ce joueur au hub. E07 : marques de Rouille par Fantassin (`rust_mark_state.gd`, un nœud
  `RustMarks<emplacement>` par héros, seules celles du héros local affichées) ; mode `arena_coop_<mode>` au profil
  (`profile_mode()`) et « or gagné » annoncé seulement en solo (avant : restait en attente et était compté par le
  prochain enregistrement solo sans annonce, ex. reprise refusée d'une suspension) ; bilan de fin coop : kills et dégâts de l'équipe puis du joueur local (`player_stats(slot)`) ; `T_pvp` lu
  dans `arena_waves.json > pvp_respawn` (données v26) ; prime du mode tranche pour chaque joueur en coop ; **série
  d'éliminations d'équipe gardée** (décision notée dans le GDD Multijoueur PVE, « Partage », P9). Solo inchangé (test
  d'or vert sans régénération). Tests `tests/integration/coop/coop_pause_test.gd`, `coop_interactions_test.gd`,
  `coop_abandon_test.gd`, `coop_player_slots_test.gd` (vus échouer en remettant l'ancien comportement). Capture
  `production/qa/evidence/coop-pause-2026-11-21.png` (`tools/qa/capture_coop_pause.gd`). Reste : Juan David essaie Échap,
  la forge et le marchand dans `coop_local_test.tscn` ; départ de l'hôte (Q7, E27) ; N réduit dès la vague suivante après
  un abandon (pas de délai de grâce, à confirmer).
  Relecture G1 traitée (même jour) : commandes du héros local retenues tant qu'un menu est ouvert en coop
  (`LocalInput.blocked`, `hold` / `release` par le menu pause, le Forgeron et le Marchand : trame neutre) ; Forgeron
  fermé au début de la vague ou à la mort du héros ; étal fermé si le héros s'éloigne ou tombe, achat de loin refusé
  par le serveur ; **étal du Marchand par joueur** (`EventDirector.stocks`, `stock_of(slot)`, flux `merchant:<slot>`,
  solo inchangé) ; garde serveur `buyer_slot` (un héros hors partie ne paie jamais avec le joueur 1) ;
  `Feedback.local_slot` = 0 hors solo sans héros local ; points d'intérêt parcourus par emplacement croissant, sans
  allocation par tick ; `wave_manager.abandon` retient l'emplacement local ; `forge.unavailable` dans `fr.po`.
- 2026-11-21 (Claude, branche `claude/2026-11-21-e05-offres`, non commitée) : **E05a-c du plan multijoueur — offres
  d'amélioration par joueur, sans pause en coop** (décisions de Juan David, options A). Serveur : en coop l'offre est
  tirée À LA MONTÉE DE NIVEAU (`MatchServer.reserve_offer`, flux `loot:<slot>`) et rangée par emplacement
  (`OfferLedger.queue` : récompenses puis niveaux), relances par emplacement, Uniques dans `uniques:<slot>`
  (`ItemDB.unique_stream`), récompense de boss pour chaque héros, Faille et Autel pour l'emplacement concerné
  (`rift_director` payait par rang d'inscription : corrigé). Touches remappables `open_offer` (C + Souris 4 fixe / LB),
  `offer_prev`/`offer_next` (molette, ←/→ / stick droit, croix), `offer_reroll` (R / croix ↑ maintenus 0,5 s) dans
  l'écran d'options (`settings_model.gd` : liaisons fixes `extra`, partage du stick droit avec `look_*` seulement).
  Indicateur `src/ui/offer_indicator.gd` (« ◆ OFFRE ×N [touche liée] », ★ si récompense). `levelup_ui.gd` en mode
  « bande » : rangée en bas (titre et aide à gauche, cartes compactes, texte complet de la carte choisie à droite), ni
  voile ni pause, souris capturée, Espace/A/Y/Maj/clics passent au héros, stick droit suspendu pour la caméra, enchaînement
  après un choix, ouverture seule à la mort. **Solo inchangé** (test d'or vert sans régénération). Bots : prennent la
  1re carte de leurs offres. Données v25 (`progression.json > offer_band`). Ciblée 336 / 336 (dont test d'or, sans régénération). Tests `coop_offers_test.gd` (24 ; ceux d'un correctif vus
  échouer sans lui), `item_unique_stream_test.gd`, `offer_band_model_test.gd`,
  `settings_offer_actions_test.gd` ; `levelup_pending_test.gd` passe en vraie coop (règle 8 : la suivante s'affiche).
  Captures `production/qa/evidence/coop-offre-*-2026-11-21.png` (`tools/qa/capture_coop_offres.gd`,
  `capture_options_offres.gd`). Relecture G1 traitée : objet au `max_stacks` refusé au choix (« maxed ») et carte
  remplacée à l'ouverture (`MatchServer.refresh_offer`, flux `loot_reroll:<slot>`, sans relance consommée), choix
  refusé sans héros dans l'emplacement (« no_hero ») et après la fin (« match_over »), menus au premier plan (groupe
  `ui_modal` : pause, options, boutiques) prioritaires sur la bande, stick lu dans l'état de la manette, compteurs
  d'offres par emplacement, textes et noms de touches dans `fr.po`, forge non bloquée par une offre en coop.
  **Décision** : `open_offer` (C / LB) est la touche des offres partout, solo compris (Tab = tableau de bord seulement ;
  noté dans le GDD Multijoueur PVE, « En solo »). **Réseau (J1)** : le serveur devra déduire l'emplacement de la
  connexion qui envoie une demande d'offre, jamais du paramètre `slot` envoyé par l'interface.
  Reste : Juan David ouvre ses offres au clavier et à la manette dans `coop_local_test.tscn` ; rappel entre les vagues
  (règle 10), losange sur les alliés (14), report pendant un hit-stop, bande « en grand » à la mort.
- 2026-11-21 (Claude, branche `claude/2026-11-21-e04-mort-reanimation`, non commitée) : **E04a-b du plan multijoueur —
  mort par héros et réanimation** (décision de Juan David, option A). `match_server.gd` : une attente par emplacement
  (`_downs`, la 2e mort n'écrase plus la 1re), délai coop F3 lu dans `arena_waves.json > coop_respawn` (Difficile × 1,5,
  Cauchemar sans réapparition automatique, M7), défaite d'équipe en fin de tick (M2, raison `team_wiped`), lecture
  `downed()`, `lock_revives()` branché sur `phase_changed` des boss (M5). Nouveaux `revive_rules.gd` (M3-M4, F10) et
  `revive_marker.gd` (stèle à la couleur du joueur L5), bloc `revive`. `player.gd::respawn` prend une part de PV.
  HUD coop (`hud_extra.gd`, textes `hud.*` de `fr.po`), bots qui vont relever (`bot_driver.gd`). Solo inchangé (test
  d'or vert sans régénération). Données v24. Tests `coop_death_revive_test.gd`, `coop_death_hud_test.gd`,
  `revive_rules_test.gd`. Capture `production/qa/evidence/coop-reanimation-2026-11-21.png`
  (`tools/qa/capture_coop_reanimation.gd`). Reste : Juan David relève un bot dans `coop_local_test.tscn`.
- 2026-11-21 (Claude, branche `claude/2026-11-21-e03-n-heros`) : **E03a-c du plan multijoueur — 1 à 4 héros sur un
  PC**. `MatchSettings.players` / `team_mode` (validés par `normalize_players`, ignorés à la reprise), héros 2-4 créés
  par `wave_manager.gd` (points d'apparition vérifiés contre le décor, `coop_hero_spawn_*` dans `arena_waves.json`),
  caméra du héros local, bots `bot_driver.gd` (passent par `MatchServer.submit_input`), HUD et services sur le héros
  local (`Feedback.local_hero_near`), gemmes vers le héros vivant le plus proche (cache par tick), butin par
  emplacement, orbe renvoyé crédité au bon héros, scène `src/levels/arena/coop_local_test.tscn` (1 joueur + 3 bots,
  F6). Garde `ProfileService.base_dir()` (un dossier vide n'écrit plus à la racine du dépôt). Données v23. Tests
  `tests/integration/coop/` (22 cas). Suite 1 385 / 1 385, test d'or inchangé. Capture
  `production/qa/evidence/coop-local-2026-11-21.png`.
- 2026-11-21 (Claude) : **objectif fixé par Juan David (`/goal`) : terminer le mode coop (équilibré, sans bug), puis
  une façon gratuite de le distribuer.** Les questions encore ouvertes du rapport du 2026-11-21 sont tranchées par
  l'option recommandée (A) : Q1 freins de puissance, Q2 PV +20 %/joueur et 2e affixe dès 3, Q3 boss k = 1,0 + attaques
  de groupe, Q4 délai + réanimation en 3 s, Q5 touche C (+ souris 4) / LB, Q6 pause gardée en solo, Q7 fin propre si
  l'hôte part, Q8 Steam plus tard, Q9 UPnP + Tailscale/ZeroTier, Q10 60 s de grâce. Révisables par Juan David.
- 2026-11-21 (Claude, branche `claude/2026-11-21-e02b-emplacement`) : **E02b du plan multijoueur**. Mode d'équipe
  explicite `MatchServer.team_mode` (« solo » / « coop » / « pvp », 4e argument de `start()`, « solo » par défaut ;
  `is_solo()` le lit au lieu de compter les héros) ; **emplacements stables** (`player.gd > slot`, attribué par
  `register_hero` : le sien s'il est libre, sinon le plus petit libre ; `hero_in_slot`, `slot_of_hero`) utilisés par
  `submit_input`, `_hero_for`, `event_director.slot_of`, `rift_director._slot_of` ; correction de
  `Feedback.local_hero()` (testait `has_method("is_local")` alors que c'est une propriété : renvoyait toujours le premier
  héros). Test `tests/integration/match/slot_and_mode_test.gd` (vu échouer sur l'ancien `local_hero`). Test d'or
  inchangé. Suite 1 360 / 1 360. Reste à faire par Juan David : une partie solo de contrôle (« rien n'a changé »).
  Prochaine étape : E03a (plusieurs héros dans la scène, caméra du héros local).
- 2026-11-21 (Claude, branche `claude/2026-11-21-e02a-submit-input`) : **E02a du plan multijoueur**. `MatchServer`
  avance son horloge avant les héros (`process_physics_priority` = −100, quel que soit l'ordre des nœuds) ; nouveau
  point d'entrée `MatchServer.submit_input(slot, frame)` (emplacement strict, trame recopiée et bornée par
  `sanitize_frame`, appliquée au tick suivant sans tampon en solo) ; sans nouvelle trame, un héros répète la dernière
  direction et les boutons tenus, jamais les fronts montants (`player.gd::_next_frame`). Test d'or régénéré exprès
  (l'ordre des ticks décale d'un tick une réapparition : 21 éliminations au lieu de 20 sur la minute jouée). Tests :
  `tests/unit/match/submit_input_sanitize_test.gd`, `tests/integration/match/submit_input_test.gd` (vus échouer sans
  le correctif). `boss_models_test` stabilisé (fenêtre de 400 ticks trop courte quand le boss se repositionne avant sa
  première attaque ; à noter : ce repositionnement varie d'une exécution à l'autre malgré la graine fixe). Suite
  1 355 / 1 355. Prochaine étape : E02b (emplacement stable, mode explicite, `local_hero`).
- 2026-11-21 (Claude, branche `claude/2026-11-21-test-or-solo`) : **E00, test d'or du solo** (plan multijoueur, J0).
  `src/gameplay/player/scripted_input.gd` (bot d'entrées déterministe, fonction du seul numéro de tick ; resservira aux
  bots locaux puis réseau), `tests/integration/match/solo_golden_test.gd` (vraie arène, graine 20261121, mutateurs
  coupés, Fantassin scripté, 60 s simulées ≈ 1 min réelle, compare snapshot du serveur, éliminations, offres, niveau,
  XP, PV, inventaire, position au cm), référence **par système** `tests/integration/match/fixtures/
  solo_golden_fantassin.linux.json`. Vu échouer avec `budget_base` 12 → 13 (valeur restaurée). **Sur le PC Windows** :
  la référence Windows n'existe pas encore, le test avertit et passe ; l'enregistrer une fois avec `BS_UPDATE_GOLDEN=1`
  (voir `tests/README.md`) puis committer le fichier. Prochaine étape du plan : E02a (ordre des ticks, `submit_input`).
  Suite complète 1 347 / 1 347 au 2e passage. **Test instable repéré (pas lié à ce travail)** :
  `tests/integration/bosses/boss_models_test.gd > test_model_follows_the_boss_from_intro_to_its_first_telegraph` a
  échoué 2 fois sur 4 (seul et dans la suite ; boss à graine fixe, donc probablement l'échantillonnage du clip
  d'animation par tick de physique alors que le modèle change de clip au rythme de l'affichage). Domaine boss : à
  regarder par la conversation qui s'en occupe, non modifié ici.
- 2026-11-21 (Claude, branche `claude/2026-11-21-dash-et-adr-reseau`) : **réponses de Juan David appliquées**
  (`production/daily-reports/REPONSES.md`, 2026-11-21). ADR-0015 et ADR-0016 **Accepted** ; budget réseau d'ADR-0006 et
  de `control-manifest.md` remplacé (40 ko/s par invité) ; `architecture.md` à jour. **Plancher absolu de la recharge du
  dash** pour tous les héros : durée du dash + 0,25 s (`hero_controller.json > dash > cooldown_min_extra_seconds`,
  `player.gd > dash_cooldown_min()`, `hero_dash.gd`, affichage de la fiche dans `hud_model.gd`) ; données v22. GDD
  Contrôleur F4 et GDD PVP (Q1 Débordement, Q6) à jour. Suite complète 1 346 / 1 346.
- 2026-11-21 matin (Claude, branche `claude/2026-11-21-multijoueur-pvp-plan`, PR #48) : **multijoueur, sujets 5 et 6**.
  `design/gdd/multijoueur-pvp.md` (mode Débordement recommandé pour le 2v2, règles PVP dans un futur `pvp.json`, TTK
  héros contre héros chiffré), `design/multijoueur/plan-de-realisation.md` (jalons J0 → J5, étapes E00-E36 d'une nuit,
  ≈ 76 nuits jusqu'à l'alpha entre amis), scripts de calcul `tools/balance/multijoueur/`. Relus par des agents
  indépendants et corrigés. 4 questions de plus (Q11-Q14) dans `production/daily-reports/2026-11-21.md`.
- 2026-11-21 nuit (Claude, branche `claude/2026-11-21-multijoueur-conception`, PR #47) : **conception multijoueur, 1re nuit**
  (documents seulement, aucun code de jeu modifié). `design/multijoueur/etat-des-lieux.md` (systèmes à joueur unique,
  fichier:ligne), `design/multijoueur/technique.md` (hôte-joueur, ENet puis Steam, NAT, sécurité de l'hôte, horloge,
  bande passante, tests d'alpha, sources), `docs/architecture/adr-0016-transport-reseau-et-plateforme.md` (Proposed),
  section « Précisions du 2026-11-21 » dans ADR-0015 (Proposed), `design/gdd/multijoueur-pve.md` (diagnostic de
  puissance chiffré, coop, boss, augments sans pause avec touche C / LB), prototype jetable
  `prototypes/reseau-2-instances/` (ENet 4.7.2 OK ; instantané compact 22,95 ko/s à 20 Hz, naïf 229,9 ko/s ; entrées
  1,4-2,6 ko/s), premier audit `production/audits/2026-11-21.md`. Quatre documents relus par un agent indépendant et
  corrigés. 10 questions pour Juan David dans `production/daily-reports/2026-11-21.md`.
- 2026-11-20 (Claude) : **héros refaits d'après les splash arts, intégrés au jeu** — Brèche, Sévère et Demain-9 (v12 + v11 des
  cheveux de Brèche) remplacent `assets/models/characters/chr_<héros>_rig.glb` ; nouveaux croissants de Sévère dans
  `assets/models/weapons/wpn_croissant_severe.glb`. Mêmes squelettes et mêmes noms de nœuds que les anciens modèles (animations
  `breche_quaternius.res` et `demain_9_motion.res` inchangées, épines de Sévère toujours sur `BoneAttachment3D` Spine2).
  Plaques d'armure allégées (Brèche 213 k → 113 k triangles, Sévère 156 k → 109 k ; Demain-9 188 k, ancien 316 k).
  Suite GdUnit4 complète verte (1 301 cas) ; captures en jeu `production/qa/evidence/heros-<héros>-jeu-*-splash-2026-11-14.png`.
  Sources : `tools/blender/heros_splash/` (scripts) et `.scratch/refonte-splash/` sur le PC (pièces, .blend). Détail des étapes
  ci-dessous (v4 à v12).
- 2026-11-20 (Claude, sans commit) : **têtes de Brèche, Sévère et Demain-9 refaites d'après les références haute définition**
  `design/art/trellis/*_tpose_face.png` (retour de Juan David : « les visages et les coupes ne ressemblent pas »). Méthode : 478
  repères du visage (MediaPipe) détectés sur la référence et sur la tête MakeHuman, pose de la tête dans le dessin estimée
  (Brèche ~30° menton levé, Sévère ~11°, Demain-9 ~3°), déformation pour que la vue de face recouvre la référence (écart
  moyen < 0,5 mm), oreilles et crâne recalés, visage de la référence projeté puis tête remise droite. Cheveux : coque
  dimensionnée sur les silhouettes face/dos, texturée par le dessin ; Demain-9 : ~2 500 mèches (cartes alpha) arrêtées sur
  la silhouette de la référence. Fichiers : `.scratch/refonte-splash/heros_v4/` (pièces, scripts, repères,
  `chr_<héros>_rig_v4.glb`, `<héros>_v4.blend`, assemblés sur les squelettes du jeu). **Rien n'est encore dans `assets/`.**
  Restes : plaques de Brèche trop lourdes (~127 k triangles), mèches de Demain-9 encore plus raides que le dessin,
  col de Demain-9 noir au lieu du col jaune, budget des cartes de cheveux à vérifier dans Godot.

- 2026-11-20 (Claude, sans commit) : **v5 des héros Brèche, Sévère et Demain-9** (retours de Juan David sur la v4).
  Brèche : crâne raccourci (pose de tête fixée à −12° au lieu de −30°, arrière du crâne ×0,88, coque de cheveux 9–12 mm),
  tenue retexturée depuis la référence HD (liseré doré continu, plastron lissé, épaulières et tassettes recollées).
  Sévère : dôme du crâne arrondi, zone des oreilles nettoyée, pics ancrés sur l'épaule et la cape (plus en lévitation).
  Demain-9 : cou corrigé (col roulé noir + col jaune ouvert, plus de col projeté sur la peau), mèches plus flottantes.
  Fichiers : `.scratch/refonte-splash/heros_v5/` (`chr_<héros>_rig_v5.glb`, `<héros>_v5.blend`, scripts, planches
  `tetes_v5_vs_reference.png` et `corps_v5_vs_reference.png`). Triangles : Brèche 218 k, Sévère 157 k, Demain-9 193 k.
  **Rien dans `assets/`, aucun commit.** Restes : cheveux de Brèche trop « bosselés », coupe de Demain-9 encore plus courte et
  moins ondulée que le dessin, cape de Sévère moins ample que la référence, polycount à réduire avant intégration (ADR-0012).

- 2026-11-20 (Claude, sans commit) : **v6 des héros Brèche, Sévère et Demain-9 + croissants de Sévère** (retours de Juan David sur la v5).
  Têtes recalées de face sur les références HD (`design/art/trellis/`), sans inclinaison : les yeux, la bouche et le menton se
  superposent au dessin, le crâne n'est plus trop haut. Brèche : cou épais visible, col montant ouvert devant (liseré),
  cheveux plus bas sur les tempes. Sévère : dôme du crâne recalé rangée par rangée sur la silhouette de la référence,
  oreilles agrandies et décollées, cou dégagé sous un col plus bas. Demain-9 : col roulé noir + col jaune-vert court,
  yeux avec paupière et ligne de cils. Corps : mains à plat (Brèche, Sévère), jambes de Demain-9 retracées (cuisses, genoux,
  mollets, chevilles), lames de cristal devant les tibias, chaussures modélisées (`shoe_fb.py`) : baskets de Demain-9 d'après
  `wpn_demain_9_sneakers_v1.png`, bottes de Brèche, bottines pointues de Sévère. Cape de Sévère refaite sans simulation :
  évasée jusqu'au sol, traîne dans le dos, bords en cascade, velours et galon or. Croissants : 2 éclats d'obsidienne facettés
  avec fissures de lave (`scripts/crescent.py`), même structure de nœuds que `wpn_croissant_severe.glb`
  (Equipment > Croissant > Fragment, Fragment2), fichier dans `projectiles/` (pas copié dans `assets/models/weapons/`).
  Fichiers : `.scratch/refonte-splash/heros_v6/` (`chr_<héros>_rig_v6.glb`, `<héros>_v6.blend`, scripts, planches).
  Triangles : Brèche 209 k, Sévère 156 k, Demain-9 188 k. **Rien dans `assets/`, aucun commit.**
  Restes : coupe de Demain-9 encore en carré (le dessin est plus volumineux et rejeté sur le côté), cristaux opaques dans
  l'aperçu (alpha 0,5 dans le GLB, à vérifier dans Godot), polycount à réduire avant intégration (ADR-0012).

- 2026-11-20 (Claude, sans commit) : **v7 des têtes de Brèche, Sévère et Demain-9** (retours de Juan David sur la v6, vues de profil).
  Brèche : le crâne trop long vers l'arrière est ramené à 198 mm (front → occiput). La coque de cheveux n'a plus de bosses : elle suit
  le crâne, est plus fine derrière et porte une texture de mèches peignées vers l'arrière. Elle descend sur les tempes sans couvrir
  les oreilles. Le cou est fermé par une encolure ronde marine et le col monte plus haut derrière. Sévère et Brèche : les oreilles ne
  suivent plus la hauteur du dessin (tête levée, menton haut) et sont placées à hauteur anatomique (haut au sourcil, lobe à la base
  du nez). Les oreilles et les bords du visage du dessin sont effacés de la projection, pour qu'aucune oreille ne soit peinte sur la joue.
  Demain-9 : tête et cols avancés de 25 mm, bas du cou incliné vers l'avant ; le cou est au-dessus du buste vu de profil.
  Fichiers : `.scratch/refonte-splash/heros_v7/` (`chr_<héros>_rig_v7.glb`, `<héros>_v7.blend`, scripts, planche
  `planches/tetes_v7_avant_apres.png`). Corps, pieds, cape et croissants inchangés depuis la v6. **Rien dans `assets/`, aucun commit.**

- 2026-11-20 (Claude, sans commit) : **v8 du crâne de Brèche** (« ce n'est pas un crâne humain »). Cause : sur le dessin, il lève le
  menton, donc le haut du crâne y paraît écrasé. Je calais la hauteur du crâne sur ce dessin : la voûte ne faisait que 9,5 cm
  au-dessus des yeux, contre 12 cm entre les yeux et le menton, et elle était étroite et plate. Corrigé avec des proportions humaines :
  voûte de 11,8 cm, front redressé, boîte crânienne en ovale vue de face (17,8 cm de large au-dessus des tempes, arrondie jusqu'au
  sommet), arrondie aussi de profil, longueur de 19,8 cm. Cheveux : 11 mm sur le dessus, 6 mm sur les côtés et derrière.
  Fichiers : `.scratch/refonte-splash/heros_v8/breche/` (`chr_breche_rig_v8.glb`, `breche_v8.blend`), planche
  `heros_v8/planches/breche_crane_v8.png`. Sévère et Demain-9 : inchangés depuis la v7. **Rien dans `assets/`, aucun commit.**

- 2026-11-20 (Claude, sans commit) : **v9 de la tête de Brèche** (« il n'y a aucun problème pour toi ? »). Vérifiée sans texture,
  la v8 avait un visage plat comme un masque et des plis dans la géométrie entre la joue et l'oreille. Nouvelle méthode : visage calé
  dans la pose du dessin (menton levé, -15°), puis tête remise droite. Proportions du crâne réglées dans la tête droite (voûte 11,8 cm,
  dôme, 19,8 cm de longueur, `skull_post`), joues lissées (Taubin, `side_smooth`), oreilles posées à hauteur humaine. Yeux : paupière
  et cils. Cheveux : gris, racines plus sombres à l'implantation, plus de volume sur le dessus, côtés plus courts, bord avant fondu.
  Fichiers : `.scratch/refonte-splash/heros_v9/breche/` (`chr_breche_rig_v9.glb`, `breche_v9.blend`), planche
  `heros_v9/planches/breche_tete_v9.png`. Restes : les cheveux font encore « calotte », moins ondulés que sur le dessin ; Sévère n'a pas
  encore cette méthode (même dessin menton levé). **Rien dans `assets/`, aucun commit.**

- 2026-11-20 (Claude, sans commit) : **v10 de la tête de Brèche** (« crâne, cheveux et oreilles encore bizarres »). Sans texture,
  la v9 avait un crâne carré (front haut et plat, dessus aplati). Cause : les retouches successives (hauteur forcée, élargissement par
  rangées, oreilles déplacées) déformaient une tête humaine. Nouvelle méthode, `aniso` : la tête MakeHuman entière est étirée une
  seule fois (largeur x1,11, hauteur x0,93) pour que le visage colle au dessin, sans retouche du crâne ni des oreilles.
  Elle garde donc une boîte crânienne et des oreilles humaines. Oreilles agrandies x1,15 et décollées (`ear_tune`). Cheveux :
  mèches ondulées peignées vers l'arrière, sculptées dans la coque (relief + texture alignés, `mat_uv="locks"`), bord avant calé
  sur la ligne d'implantation (`hair_clamp`). Fichiers : `.scratch/refonte-splash/heros_v10/breche/` (`chr_breche_rig_v10.glb`,
  `breche_v10.blend`), planche `heros_v10/planches/breche_tete_v10.png`. **Rien dans `assets/`, aucun commit.**

- 2026-11-20 (Claude, sans commit) : **v11 des cheveux de Brèche** (« ils flottent, on dirait un chapeau »). Cause : l'épaisseur des
  cheveux était calculée dans la tête inclinée au lieu de la tête droite, d'où un rebord épais dans la nuque, et le bord restait
  décollé de 4 à 6 mm du crâne. Corrigé : bord mesuré dans la tête droite, reposé sur la peau, épaisseur qui tombe à zéro sur
  3–4 cm, implantation abaissée dans la nuque, cheveux courts peints sur la peau sous le bord (`fuzz`, sans toucher aux oreilles),
  matière mate. Fichiers : `.scratch/refonte-splash/heros_v11/breche/` (`chr_breche_rig_v11.glb`, `breche_v11.blend`), planche
  `heros_v11/planches/breche_cheveux_v11.png`. **Rien dans `assets/`, aucun commit.**

- 2026-11-20 (Claude, sans commit) : **v12 : nouvelle méthode de tête appliquée à Sévère et Demain-9** (Brèche = v11 inchangée).
  Visage calé dans la pose du dessin (Sévère -12°, Demain-9 0°), tête humaine étirée d'un seul bloc (`aniso`), oreilles d'origine
  légèrement agrandies (`ear_tune`) au lieu d'être déplacées à la hauteur du dessin, joues lissées (`side_smooth`), coins de la
  bouche lissés (`mouth_smooth`, plis du recalage), arrière du crâne de Sévère à la teinte du visage. Vérifié sans texture (géométrie)
  et sur Sévère animée (Idle_Loop) dans Blender. Fichiers : `.scratch/refonte-splash/heros_v12/` (`chr_<héros>_rig_v12.glb`,
  `<héros>_v12.blend`, scripts `run9_*.py`, planche `planches/tetes_v12.png`). Corps, pieds, cape et croissants : comme la v6.
  **Rien dans `assets/`, aucun commit.**
- 2026-11-18 soir (Claude, Blender via MCP, **rien de commité, jeu non modifié**) : **Brèche, Sévère et Demain-9 refaits
  de zéro** d'après leurs planches `design/art/concepts/chr_*_poses_v1.png` (consigne de Juan David : même niveau de
  détail que le Fantassin v7, sans reprendre les anciens maillages). Outils dans `.scratch/refonte-splash/heros/` :
  `heroes_fb.py` (corps en anneaux texturés face/dos, relief des armures d'après la couleur du dessin, tête MakeHuman CC0
  ajustée aux yeux et au menton du dessin, mains MakeHuman à doigts), `cloth_fb.py` (tissus simulés), `run_<héros>.py`,
  `assemble_fb.py` (dans Blender : squelette et animations du GLB du jeu, simulation, export). Seuls le squelette et les
  animations du jeu sont repris. Livrables (mêmes noms que les assets du jeu, **non installés**) :
  `heros/breche/chr_breche_rig.glb` (72 000 triangles : armure en relief, tête modelée, cheveux blancs, mains),
  `heros/severe/chr_severe_rig.glb` (96 000 : cape de velours rouge simulée à galons or, épines noires recourbées en
  vraie géométrie, crâne rasé, jambières sculptées en relief, 15 animations conservées),
  `heros/demain_9/chr_demain_9_rig.glb` (87 000 : coupe au carré en mèches modélisées, gants noirs à bouts jaunes, pan
  holographique translucide, lames de cristal des tibias), + un `.blend` par héros. Armes déjà séparées dans le jeu
  (`wpn_remparts_breche.glb`, `wpn_croissant_severe.glb`, `demain_kicks.gd`), non touchées. Limites : flancs étirés (pas
  de vue de profil pour ces trois héros), cou un peu bas sur Sévère, mèches de Demain-9 un peu raides, rendu vérifié en
  pose en T et une pose d'animation de Sévère seulement, **rien testé dans Godot**.

- 2026-11-18 (Claude, Blender via MCP, **rien de commité, jeu non modifié**) : **refonte du Fantassin d'après le splash art, v1 candidate**
  (`design/art/f4-le-deserteur-v3-corruption.png`). Fichiers hors dépôt dans `.scratch/refonte-splash/` :
  `heros_refonte_wip.blend` (les 4 héros importés, Fantassin modifié) et `chr_fantassin_refonte_v1.glb` (même rig 33 os,
  mêmes 10 animations, mêmes noms de nœuds, plus un nœud `Epauliere`). Fait : jambes ×1,10 et tête ×0,86 (repos du rig
  et translations des hanches ajustés), épaulière remplacée par une dalle de pierre taillée (152 triangles, texture
  projetée depuis le splash art, poids 0,7 épaule / 0,3 bras), cape allongée ×1,42 à ourlet déchiqueté, cheveux bruns.
  Défauts connus : restes de l'ancienne épaulière en manchon sur le bras gauche, trous dans la cape, corps toujours à
  87 000 triangles. Non fait : remplacement de `chr_fantassin_anim.glb`, tests Godot, `tools/art/ancrer_pieds.gd`,
  script reproductible (les étapes ont été faites en direct dans Blender), Brèche, Sévère, Demain-9.
  **v2 le même jour** (retour de Juan David : « pas convaincu, regarde bien le design ») : `chr_fantassin_refonte_v2.glb`.
  Épaulière refaite en 4 plaques de pierre superposées dont les contours sont tracés sur le splash art (texture = le
  dessin lui-même, 152 triangles, poids épaule) ; ancienne cape supprimée et remplacée par un pan de dos et un pan avant
  propres (980 triangles, ourlet déchiqueté, fissures lumineuses du dessin) ; le gabarit `Epee` est remplacé dans la
  main par l'asset `wpn_epee_fantassin.glb` (nœud toujours nommé `Epee`, matériau `sword` au lieu de Lame/Fissure/
  Laiton/Cuir : à vérifier côté code avant intégration) ; restes de l'ancienne épaulière passés en cuir sombre
  (matériau `SousEpaule`). Toujours non testé dans Godot, toujours pas de script reproductible.
  **v3 le même jour, modèle recommencé de zéro** (retour de Juan David : v1 et v2 ne ressemblent pas au splash art, ne
  plus partir de l'ancien maillage). `.scratch/refonte-splash/v3/` : `build_parts.py` (détoure le splash art, gonfle
  chaque silhouette en volume : tête, torse, bras, jambes, 4 plaques d'épaulière, pan avant de cape ; pan de dos
  généré ; texture = le dessin), `fantassin_v3.blend`, `chr_fantassin_refonte_v3.glb` (77 600 triangles, rig 33 os aux
  proportions du dessin, 10 animations, nœuds `Fantassin`, `Epee` = asset `wpn_epee_fantassin`, `Lames`). v1 et v2
  abandonnées. Limites : un seul dessin de face, donc dos du corps = texture de face en miroir, côtés étirés, bras
  gauche (caché par la cape sur le dessin) sans vraie texture ; poids par chaîne d'os, déformations non vérifiées hors
  repos ; non testé dans Godot.
  **v4 le même jour, d'après les planches de `design/art/concepts`** (consigne de Juan David : utiliser ces concepts pour
  les persos ; épée du Fantassin fine comme sur le splash art, pas l'énorme de la planche). Outils dans
  `.scratch/refonte-splash/concepts/` : `build_hero.py` (hors Blender : détoure la planche face/dos, gonfle chaque pièce,
  texture l'avant par la vue de face et l'arrière par la vue de dos ; réglages par héros dans `<héros>/config.json`) et
  `assemble_hero.py` (dans Blender : squelette et animations du GLB du jeu, proportions de la planche, export).
  Fantassin fait : `concepts/fantassin/chr_fantassin_concept_v4.glb` (86 000 triangles, 10 animations, nœuds `Fantassin`,
  `Epee`, `Lames`) ; épée tirée du splash art (0,96 m lame + garde, 0,19 m de large). v1 à v3 abandonnées.
  Limites : côtés étirés (pas de vue de profil exploitée, `chr_fantassin_turnaround_profils.png` existe), haut du bras
  gauche texturé en pierre (caché par l'épaulière sur la planche), vérifié en pose de repos seulement, non testé dans
  Godot. À faire : Brèche, Sévère, Demain-9 avec le même outil (planches `chr_*_poses_v1.png`), puis intégration.
  **v5 le même jour, vrai volume d'après les 4 vues** (Juan David : v4 « horrible » ; il a fourni face, dos et profils, et
  demande l'épée et le boomerang dissociés du personnage). `.scratch/refonte-splash/concepts/` : `build_loft.py` (largeur
  lue sur la face, profondeur sur les profils, texture cuite depuis les 4 vues dans un atlas 2048 ; lames du dos retirées de
  la texture du dos et construites à part), `assemble_hero.py`. Livrables dans `concepts/fantassin_v5/`, **mêmes noms que
  les assets du jeu, non installés** : `chr_fantassin_anim.glb` (corps 40 000 triangles, 33 os, 10 animations, nœuds
  `Fantassin`, `Epee` sur la main droite, `Lames` sur `Spine2`), `chr_fantassin_lames.glb` (boomerang seul, 10 000
  triangles, maillage debout dans le plan XY comme l'ancien : `boomerang.gd` le couche lui-même), `wpn_epee_fantassin.glb`
  (épée seule du splash art, 6 000 triangles, +Y vers la pointe, poignée à l'origine, nœud `Epee`), `fantassin_v5.blend`.
  Avant d'installer : `fantassin.json` > `weapon.scale` vaut [0.46, 0.7, 0.5] pour l'ancienne épée de 1,47 m ; la nouvelle
  fait déjà 0,95 m de lame, donc passer l'échelle à 1 (et `data_version`), puis vérifier la rallonge d'énergie. Limites :
  épaulière en bloc facetté et cape en bloc (pas les dalles et pans superposés du concept), mains en moufles, raccords de
  texture visibles de trois quarts, liseré clair sur la jambe gauche vue de côté, animations vues seulement au repos et
  au lancer, **rien testé dans Godot**. v1 à v4 abandonnées.
  **v6 le même jour** (retour de Juan David : « c'est mieux » ; cape = amas de texture, cheveux, pieds tordus). Mêmes
  fichiers dans `concepts/fantassin_v5/`, régénérés. Cape : nappe de tissu fine et ouverte en 5 pans qui se recouvrent
  (devant, flanc, dos), plis, ourlet irrégulier, texture dépliée pan par pan depuis la zone de cape de chaque vue (plus de
  projection mélangée). Cheveux : volume de tête lissé + 4 silhouettes de mèches croisées (face, profil, 2 diagonales),
  tuiles de texture dédiées et accentuées ; la lame du dos n'est plus prise dans les cheveux. Pieds : axe des bottes
  redressé, section plus carrée, axe du profil droit recalé (1290 px), liseré clair des jambes retiré. Corps 50 000
  triangles. Limites : cape rigide avec le torse (pas de simulation), bras gauche qui peut traverser la cape selon la pose,
  dessus de l'épaulière strié de près, toujours **rien testé dans Godot** ni installé.
  **v7 le même jour, vraies pièces modélisées** (Juan David : habits réussis, mais mains, cape, épaulière et visage à
  refaire ; « s'il y a un nez, le modèle doit en avoir un »). Nouveau script `concepts/detail_fantassin.py` (dans Blender,
  après `assemble_hero.py` lancé avec `DEFER_EXPORT` et `KEEP_HEAD`) et `make_epauliere.py` (textures). Tête : la tête
  MakeHuman au visage modelé et la coiffure en mèches du GLB du jeu (travail du 14-15 nov.) sont reprises et replacées
  sur le nouveau corps, cheveux reteints en brun. Mains : mains MakeHuman (CC0) avec doigts, droite refermée sur la
  poignée, gauche détendue, teinte de peau unie. Épaulière : 6 dalles de pierre taillées superposées (biseaux, tranches,
  fissures turquoise émissives), rigide sur l'épaule. Cape : tissu drapé par simulation Blender sur le corps (épinglé de
  la poitrine au dos côté gauche, ourlet déchiré, fentes), épaisseur ajoutée, texture de tissu générée. Épée replacée
  dans le poing, poignée à tours de cuir et pommeau. Livrables régénérés dans `concepts/fantassin_v5/` (mêmes noms :
  `chr_fantassin_anim.glb` 80 000 triangles, `chr_fantassin_lames.glb`, `wpn_epee_fantassin.glb`) + `fantassin_v7.blend`.
  Vu dans Blender : pose en T, repos, une image d'attaque. Limites : cape figée après simulation (suit le torse, ne flotte
  pas), bras gauche sans relief musculaire, mains d'une teinte unie, mains du rig sans os de doigts (poses fixes),
  raccord tête/cou visible de profil, **rien testé dans Godot**, non installé ; `weapon.scale` à remettre à 1.
  Attention outils : `/mnt/user-data/outputs` se synchronise avec retard, envoyer les fichiers sous un nom neuf et
  comparer les pixels (les PNG sont réencodés au transfert).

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

- 2026-11-16 (Claude, branche `claude/2026-11-16-nettoyage-skills`) : **allègement des skills `bs-*`** à la demande de Juan David (moins de répétitions, même comportement). `bs-studio` : tableau équipe → modules retiré (source unique = `bs-savoir/SKILL.md`), roster réduit aux directeurs et leads (les spécialistes se lisent dans `.claude/agents/`), règle de collaboration resserrée ; un hub absent doit désormais être écrit au rapport. Les 15 `bs-team-*` : bloc « Suite » identique retiré (déjà dans `bs-studio`), phrases « Réponds en français » et « Aucun commit sans demande » retirées (déjà dans `bs-studio` §3), « Rapport final » réduit aux éléments propres à l'équipe. Aucune porte G1-G9 ni phase d'équipe retirée. ~4,8 Ko en moins (≈1,2 k tokens au total, ≈0,5 k par déroulé). Retour en arrière = `git revert` du commit. Codex n'est plus utilisé (demande de Juan David, 2026-11-16) : mentions retirées de `CLAUDE.md`, `AGENTS.md` (titre, branches `codex/*`) et des skills `bs-*` ; la coordination avec la tâche de nuit reste.

- 2026-11-16 (Claude, branche `claude/2026-11-16-nettoyage-skills`) : **nettoyage des skills, moins de réflexion et de tokens** à la demande de Juan David. Ajout des hubs `.claude/skills/blender-hub` (94 modules Blender, chargé seulement par les équipes `bs-team-*`) et `.claude/skills/bs-savoir` (24 modules Godot/gamedev) : un seul skill listé chacun, modules lus à la demande (`modules/<nom>/MODULE.md`). `bs-studio` (§3.7, §4, §5 bis, nouveau §5 ter, rapport) et `bs-team-asset` (étape 4 bis) pointent vers les hubs ; `Skill` ajouté à leurs `allowed-tools`. 57 skills du kit passent en `disable-model-invocation: true` (plus listés ni auto-déclenchés, toujours lançables avec `/nom`) : doublons des `bs-team-*` (`team-combat`, `team-audio`, `team-ui`, `team-level`, `team-narrative`, `team-polish`), phases de cadrage et de sortie (`start`, `setup-engine`, `brainstorm`, `art-bible`, `map-systems`, `create-*`, `sprint-plan`, `gate-check`, `release-checklist`, `localize`…), outils de test et de méta (`skill-test`, `skill-improve`, `test-*`…) et `claude-code-game-studios`. Restent auto : `bs-*`, `code-review`, `smoke-check`, `balance-check`, `bug-report`, `quick-design`, `propagate-design-change`, `ux-design`, `ux-review`, `sprint-status`, `perf-profile`, `settings`, `security-audit`, `prototype` (+ les 5 déjà manuels : `dev-story`, `story-done`, `hotfix`, `day-one-patch`, `launch-checklist`). Rien n'est supprimé ; retour en arrière = `git revert`. Aucun fichier de jeu touché.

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

- 2026-12-07 (Claude, fil « Intégrer l'épée du Fantassin ») : **cape du Fantassin séparée du bras, main gauche
  détendue** (2e retour de Juan David en jeu, après la PR 260 : « la cape est toujours collée au coude, elle n'est pas
  séparée ; problème avec l'articulation de la main gauche »). Cause : le modèle Tripo n'a pas de bras sous la cape,
  le tissu faisait manche et les clips lançaient le bras loin devant. 1) `patch_fantassin_tripo_glb.py` :
  `CAPE_ARM_SHARE` 0,25, le tissu du bras va à la clavicule et au buste (2 405 → 63 sommets à plus de moitié sur le
  bras). 2) Nouveau `src/gameplay/player/bras_sous_cape.gd` (SkeletonModifier3D, nœud `BrasSousCape` de
  `chr_fantassin_tripo.tscn`) : après l'animation, écart du bras gauche à son repos borné à 22°, poignet à 25°, doigts
  (soudés dans le maillage) ramenés à 85 % vers leur repos. Torsion gardée. Réglages exposés sur le nœud. Test
  `tests/unit/player/fantassin_bras_sous_cape_test.gd` (échoue sur le GLB de la PR 260 : 2 385 sommets). Captures
  `production/qa/evidence/fantassin-cape-bras-2026-12-07/`. Reste : le bras gauche balance moins en course et en coup,
  à juger en jeu.
- 2026-12-09 (Claude, fil « Ajouter des squelettes aux 3 boss ») : **squelettes des 3 boss Tripo**, rig seul, non
  branchés (pas de clips ; `bosses.json > model > scene` inchangé, PV et logique intouchés). Bruts « Boss Arcanique »,
  « Boss Crapaud », « Boss Rouages » (fichiers du projet, `boss-tripo/`) → `assets/models/bosses/bos_astrarique_tripo.glb`
  (30 os : pétales qui s'ouvrent, plaques du Cadran, pendule, anneau et lunes), `bos_mere_crachat_tripo.glb` (23 os :
  mâchoire qui ferme, canon qui rentre, gorge, cheminées, carapace, 4 pattes), `bos_grand_recycleur_tripo.glb` (24 os :
  pinces à 2 mâchoires, scies, presse, aimant, grue, jambes). Hauteurs = anciens GLB. Outil
  `tools/blender/rig_boss_tripo.py` (poids par distance aux os + pièces rigides + 3 règles mesurées), poses de test
  `tools/blender/pose_test_boss_tripo.py`, planches `production/qa/evidence/squelettes-boss-tripo-2026-12-09/`, test
  `tests/integration/bosses/boss_tripo_rigs_test.gd`. Analyse des attaques, notes « trop de projectiles » de la
  Mère-Crachat et écart GDD sur l'Astrarique en giga boss final : `design/art/squelettes-boss-tripo.md`. Reste : avis
  de Juan David sur les déformations, clips, matériaux.
- 2026-12-10 (Claude, audit AAA constat 6, Fonderie) : **éclairage en 3 couches et îlots de props** — 8 feux de forge en bord de piste derrière le muret et haut-fourneau focal au nord avec sa coulée (`fonderie_decor.gd > _forges / _furnace`), soleil bas, contre-jour froid, ambiante 0,32 → 0,2, brouillard de hauteur toutes qualités, courbe en S (`arena_grade.json > profiles > fonderie > s_stops`), 4 îlots bas (≤ 1 m, 5-15 m du centre, collision) avec débris et suie (`fonderie_islands.gd`), tout réglé dans `arena_fonderie.json` (`forges`, `islands`, `lighting_peint`) ; data_version 180 ; tests verts (`tests/integration/levels/fonderie_islands_test.gd`), planche `production/qa/evidence/eclairage-fonderie-2026-12-10/` ; branche `claude/project-thread-uqky62-eclairage-fonderie` poussée, PR à ouvrir ; suite : valider en jeu (lisibilité des télégraphes près des feux, ennemis qui longent les îlots), puis le Radôme.
- 2026-12-10 (Claude, audit AAA constat 24, partie 3, partiel) : **attaque de base, attaque sautée, ruées et dash sortis de `player.gd`, sans changement de comportement** (2 605 → 1 950 lignes) dans trois modules sans nœud créés avec le héros comme en partie 2 (`src/gameplay/player/hero_attack.gd`, `hero_plunge.gd`, `hero_rush.gd`, état toujours sur le héros, branchements des légendaires `_item_fx` et autorité de `Combat.hit` inchangés, 15 relais gardés), tests `player_split_test.gd` (+3 cas) et suites rapide et complète vertes, branche `claude/project-thread-uqky62-player-attaque` poussée sans PR ; suite pour passer sous 1 500 lignes : `on_damage` et réactions aux kills, arrivée et réapparition, répliques réseau, XP, recharges du dash.
- 2026-12-10 (Claude, audit AAA constat 24, partie 4) : **`player.gd` passe sous 1 500 lignes (1 950 → 1 477), sans changement de comportement** : quatre modules sans nœud de plus dans `src/gameplay/player/` (`hero_setup.gd` ancien `_ready`, `hero_progress.gd` kills et XP, `hero_life.gd` arrivée, réapparition et répliques réseau, `hero_tick.gd` pas de simulation), `on_damage` rejoint `hero_hurt.gd` et le plancher et les verrous du dash `hero_rush.gd`, branchements `_item_fx` (#283) et connexions de Combat aux méthodes du héros gardés, relais pour les appelants externes, tests `player_split_test.gd` (+4 cas) et suites rapide et complète vertes ; branche `claude/project-thread-uqky62-player-reste` poussée sans PR (part de la PR 316) ; suite : constat 24 fermé côté `player.gd`, `net_session.gd` (2 712 lignes) reste à découper.
- 2026-12-10 (Claude, audit AAA constat 6, Radôme) : **éclairage en couches et îlots de props, jour céleste gardé** — soleil plus bas et plus chaud (`look_aaa > sun_*`), contre-jour froid sans ombre (`rim_*`), 8 projecteurs en bord de piste derrière le muret (`decor_detail > floodlights`, `accent_*`), ambiante 0,32 → 0,18, brouillard de hauteur toutes qualités, courbe en S dans un profil `radome` (= day + `s_stops`, télégraphes du jour via `telegraph_profile`), 4 îlots bas à 11-15 m (fûts, caisses, parabole, poutrelles ; `arena_radome.json > islands`, constructeur partagé `fonderie_islands.gd`) ; data_version 181 ; tests verts (`tests/integration/levels/radome_islands_test.gd`), planche `production/qa/evidence/eclairage-radome-2026-12-10/` ; branche `claude/project-thread-uqky62-eclairage-radome` poussée, PR à ouvrir (`fonderie_islands.gd` et `arena_grade.gd > curve` sont aussi dans la PR Fonderie : garder la version du Radôme, qui ajoute les fûts et la parabole) ; suite : valider en jeu, projecteurs peu visibles de jour.

- 2026-12-10 (Claude, fil « Refaire le décor de La Fonderie ») : **trait de lumière corrigé et décor moins primitif** — cause du trait : soleil du rendu peint à 16°, l'ombre des murs crénelés (13,5 m) couvrait presque toute la cour avec un bord net en diagonale ; soleil remonté à 50°, pénombre `moon_soft_deg` 6 (qualité haute) et nouveau `moon_shadow_blur` 3 (autres qualités, `arena_look.gd`) dans `arena_fonderie.json > lighting_peint` ; test `tests/unit/levels/fonderie_sun_shadow_test.gd` (vu en échec sur les anciennes valeurs). Décor : braseros = vasque tournée + braises en éclats + flammes en volume (`fx_fire_volume`) + étincelles (fini les boules) ; îlots refaits dans `fonderie_islands.gd` (vrais lingots chanfreinés, creuset tourné renversé + coulée en scorie, poutrelles en I à raidisseurs, caisses à cornières et croix ; débris en éclats au lieu de plaques ; Radôme concerné aussi pour caisses et poutrelles), métal des îlots moins métallique (0,25) ; socles avec plaque d'acier et ceinture rivetée ; presses d'alcôve à colonnes tournées et vérin ; haut-fourneau octogonal cerclé avec cheminée ; data_version 200. Capture fixe `tools/qa/capture_fonderie_decor.gd`, planche `production/qa/evidence/fonderie-decor-2026-12-10/planche-avant-apres.jpg`. Suite : vrais modèles (Blender ou Tripo HD) pour îlots et alcôves selon le choix de Juan David ; valider en jeu.

- 2026-12-11 (Claude, fil « Refaire le décor de La Fonderie », étape 2) : **5 modèles Blender détaillés pour les îlots et les presses d'alcôve** — lingots sur palette sanglée, creuset renversé cerclé avec tourillons et scorie, poutrelles en I rivetées, caisses à cornières, presse à colonnes et vérin ; script reproductible `tools/blender/fonderie/build_props.py` (bpy 5.3) → `assets/models/environment/fonderie/env_fonderie_<type>.glb`, un maillage par matière (`<type>_<matière>`), matières posées par le jeu. `FonderieIslands.place_module` charge le GLB et l'étire à la taille de l'îlot ; repli procédural si le fichier manque (Radôme inclus). Test `tests/unit/levels/fonderie_props_modules_test.gd` (noms, au sol, tailles). Planche `production/qa/evidence/fonderie-decor-2026-12-10/planche-blender.jpg`. Suite : valider en jeu.

- 2026-12-17 (Claude, fil « Prototyper les portails d'apparition tournants ») : **PROTOTYPE portails tournants, carte cachée `proto_portails` seulement** — `src/gameplay/waves/rotating_gates.gd` (logique pure, flux `spawns` de la graine partagée) : 14 points sur l'anneau (20 en mode infini), 2 portails au début puis jusqu'à 7 en vague 20 (paliers `by_wave`) et jusqu'à 15 en mode infini (`endless_*`, aucun mode infini encore), filet de sécurité 6 s, lueur 1 s avant la sortie, ouverture à ≥ 7 m des héros, porte qui attend (héros à < 7 m → pas de sortie, relogée après 4 s), fermeture après 3 groupes ou 8,4-14 s, pas de point répété dans la vague ni à la suivante (règles levées seulement quand tout a servi). Branché par 5 petits crochets dans `wave_manager.gd`, actifs seulement si la carte déclare `rotating_gates.enabled` (`arena_maps.json > proto_portails`). Scène `src/levels/proto_portails/proto_portails_arena.tscn` (héritée de la Cour). Tests `tests/unit/waves/rotating_gates_test.gd`, captures `production/qa/evidence/portails-tournants-*-2026-12-17.png` (`tools/qa/capture_portails_tournants.gd`). Reste : coop en réseau (l'invité ne voit pas les portails : `gate_status` limité à 8 points), sauvegarde de partie suspendue, essai en jeu par Juan David, puis décision de l'étendre aux vraies arènes.

## En cours
- 2026-12-21 (Claude, fil « Lancer la mini-version Unreal ») : **réécriture Unreal Engine 5.9, étape 1 = mini-version**
  (Fantassin, Fonderie, Faucheur/Tank/Pétard, Contremaître) dans `unreal/` (projet `unreal/BestSlayer/`, ignoré par Godot
  via `.gdignore`). Rien d'autre du dépôt n'est touché ; le jeu Godot reste la référence. Socle C++ posé : module
  `BestSlayer`, lecture des JSON de `assets/data/` (une seule source d'équilibrage), tests `BestSlayer.Data.*`,
  `unreal/tools/build-and-test.ps1`. Compilation et import des modèles : sur le PC de Juan David (Remote Control).
  Plan : `/mnt/project-files/unreal/plan-mini-version.md`. Branche `claude/project-thread-4xk2a2`, PR brouillon.
  Suite : ennemis (`Enemies/`), Contremaître (`Bosses/BSBossBase`, `BSContremaitre`, présentation par événements BP_*),
  boucle de vagues (`Waves/BSWaveDirector`, règles de la tranche `unreal/BestSlayer/Data/mini_version.json`).
  `r.PathTracing=False` obligatoire (plantage du pilote RTX à l'ouverture de l'éditeur sinon).
- 2026-12-19 (Claude, tâche planifiée de nuit, branche `claude/nuit-1219-empilement-degats`) : **[Fait, PR 448 non fusionnée]
  empilement des dégâts** : dégâts × critique × compétence d'un coup de héros intacts jusqu'à ×4, puis rendement
  décroissant (`stats.json > damage_chain`, ×8 → ×5,7, plafond ×7 ; GDD Combat F1 étape 2 bis) ; couche mult de
  `skill_damage_mult` compressée ; outil `tools/balance/empilement_degats.gd` (pire build : ×33,7 → ×6,7) ; rapport
  `production/audits/2026-12-19-empilement-degats.md`. data_version 280. À juger : le critique pèse moins sur un build
  déjà très fort (relever `free_until` sinon).
- 2026-12-18 (Claude, fil « Appliquer les textures PBR au décor », PR 438, suite de la 434) : **matières CC0 sur les
  surfaces encore lisses** (demande de Juan David : textures téléchargées sur l'arène, le décor et la tour ; Fanal et
  fumée laissés à la PR 434). Fond, voûte et joues des alcôves en maçonnerie scannée (`fonderie_decor.gd >
  _scanned(stone_dark, "dark")`, `arena_fonderie.json > relief > scans > dark`, valeur perçue inchangée), château
  lointain en briques lisibles de loin (`scans > far` : 5 m, relief 1,6), tôles du mobilier PvP moins rosées
  (`arena_debordement.json > layout > materials > plaque` : saturation 0,12). Touche aussi La Fonderie du solo.
  data_version 272. Captures : `production/qa/evidence/textures-pbr-decor/`. Test : `fonderie_alcoves_test.gd`.
  Passe 2 (Juan David : « pas beaucoup de différence », vise 8/10) : murs, piliers et arcades en maçonnerie scannée
  ENTIÈRE (`mur_grand_appareil` = large_sandstone_blocks ; `fonderie_stone.gdshader > scan_full`, `scan_tint`,
  `scan_ao`), blocs procéduraux effacés ; château lointain et parapet PvP sur la même pierre (le parapet virait au rouge).
  Herses et cadres en fer forgé rouillé (`materials > fer`). Lumière de la Fonderie : lune 0,95, feux 13 / 14 m,
  haut-fourneau 13, SDFGI 1,5, SSIL 1,3 (plus de contraste lune / feu). data_version 276.
  Forme des décors (PR suivante) : chaperons des créneaux, corbeaux de mâchicoulis, cordons (`fonderie_decor.gd >
  _wall_details`), château avec talus, contreforts et fenêtres éclairées (`castle > lit_every`), éboulis au pied du
  muret sans collision (`wall_details > rubble_piles`, hachage fixe `_h01`, pas de tirage global). data_version 277.
  PR 445 (fusionnée) : à 80 m, 6 travées faisaient monter les ogives au-dessus du mur (triangles clairs sur le ciel) →
  `FonderieDecor.bay_count(half, bays)` (10 travées au Débordement) ; château écarté (× half/24) ; vapeur éclairée.
  Cour du Débordement (PR suivante) : voies de wagonnets et tas d'éclats sans collision (`debordement_yard.gd`,
  `arena_debordement.json > yard`). data_version 278. Vues `voies`, `fond-tele` de `capture_pvp_arene.gd`.

- 2026-12-18 (Claude, fil « Remplacer la Foreuse par Le Fanal », branche `claude/fanal-juge-1797600000`) :
  **[Fait, PR à fusionner] corrections du juge extérieur** (captures `production/qa/evidence/pvp-fanal-juge/`, suite complète 4 244 cas verte) (/mnt/project-files/audits/fanal-2026-12-18/, Juan David : « fais tout ce
  que l'agent dit »). Tour : flamme plus grosse, tête (`Fixe/Tete` : lanterne + flèche) qui penche à 0 PV, veines plus
  larges (`fanal_matiere.gdshader > rift_width`), flaque de lumière violette au sol (`FlaqueFaille`, jamais d'anneau),
  `look_scale` [1,08, 1,2, 1,08] (collision des étriers suivie), contre-jour lunaire (`fanal_look > moon_rim`), pierre
  plus claire. Arène : vapeur coupée à 16 m des Fanaux et forges ÷2 (`debordement_arena.gd > tame_decor`,
  `arena_debordement.json > decor_tame`), fût des Brèches en pierre, bannières de laine scannée CC0
  (`pvp_banniere.gdshader`, `tissu_laine_caban/`, `PvpFurniture.emblem`) au lieu des plaques, sur les étendards, les
  Brèches, les étriers de la tour et les contreforts des remparts (`debordement_ramparts.gd`, `layout > ramparts`),
  ligne médiane (`layout > centre_line`), couverts mi-hauteur (`islands`). data_version 276.
  **Tours suivants (juges v3 à v7, même PR ; Juan David : « minimum 8/10 »)** : veines croissantes avec la pression
  (`rift_pressure`, `rift_keep_hi`, `rift_edge`), flèche tombée à pans de pierre couchée de profil
  (`fanal_look > spire_shell`, `collapse_spire_rest`, `collapse_rubble`, `FanalLook.fallen_spire_xf`), pinacles posés
  au sol, vitraux intacts au-dessus de 30 % de PV, appoint froid (`fill_light`), bannières bouclier / losange en
  paires fixes (`layout > emblem > cloth, charge`), 4 couverts près des tours, alcôves froides, néons sourds,
  braseros éteints à moins de 16 m d'un Fanal (`decor_tame`), créneaux du château sur parapet, pierre de la Fonderie
  anticrénelée (`fonderie_stone.gdshader`). Capture : vues `_moi` (`tools/qa/capture_fanal.gd`). Notes du juge v6 :
  tour 7, intégration 7, arène 5,5.
- 2026-12-18 (Claude, fil « Remplacer la Foreuse par Le Fanal ») :
  **Fumée du Fanal et matières scannées** (demande de Juan David : fumée « trop noire, pas assez réaliste », matériaux
  téléchargés sur l'arène, le décor et la tour). Fumée éclairée grise en volutes (`fanal_look.gd > billow_image`,
  `fanal_look > smoke_*`). Matières CC0 ajoutées (pierre_blocs_medievaux, mur_chateau, debris_briques, pierre_grain,
  cuivre_patine) : Fanal en vraies couleurs (`fanal_matiere.gdshader > color_mix`), grain réel sur la pierre de la
  Fonderie (`fonderie_stone.gdshader > scan_*`, `arena_fonderie.json > relief > stone > scan`), château lointain, fer et
  rouille en triplanaire (`relief > scans`, `fonderie_decor.gd > _scanned`). Touche aussi La Fonderie du solo. data_version 275.
- 2026-12-18 (Claude, tâche planifiée de nuit, branche `claude/nuit-1218-musiques`, PR brouillon 432) : **[En cours,
  commits poussés] musiques de combat variées** (journal de la nuit du 13 : « le code ne joue qu'un thème arena »).
  Fait : 6 vraies pistes OpenGameArt **CC0** (licence relevée sur chaque page), OGG Vorbis q5, silences rognés, −13 LUFS
  pour les arènes (comme `arena.ogg`, +3 dB de `theme_gain_db` comme lui), −14 LUFS pour le boss, crête ≤ −1,5 dBTP :
  Cour = `arena.ogg` + `arena_cour_b.ogg` (« Call to Battle », Eldritch Grim, cuivres de marche sombre) ; Radôme =
  `arena_radome_a.ogg` (« QaziJamJam », Emma_MA, l'autrice d'`arena.ogg`, orchestre et tambours épiques, 4 min) +
  `arena_radome_b.ogg` (« The Final Battle », skrjablin, orchestral dramatique) ; Fonderie = `arena_fonderie_a.ogg`
  (« Heavy Battle 1 », MintoDog, guitares lourdes 190 BPM, boucle d'origine) + `arena_fonderie_b.ogg` (« Kohle und
  Stahl… », Spring Spring, martial industriel façon Red Alert) ; Astrarique = `boss_astrarique.ogg` (« Fall of
  Nightmares [Epic, Orchestral] », nene, auteur du thème du Contremaître, orchestre et voix). Liens, empreintes sha256,
  durées dans `assets/audio/CREDITS.md`. Choix faits sans écoute (la VM n'a pas de sortie son) : description, tags,
  licence, tempo et raccord de boucle mesurés ; chiptune et « 8 bits » écartés.
  Code : `music_model.gd > arena_theme` (liste `audio.json > music > arena_themes` par carte, rotation toutes les
  `arena_rotate_waves` = 2 vagues, déterministe ; hors vague on compte la vague qui vient, donc le changement tombe à la
  pause, jamais en vague ni en boss), `theme_for` / `targets` prennent la carte et la vague, `music_service.gd` lit
  `WaveManager.map_id()`. Débordement, hub, victoire/défaite, piste de test et pistes locales inchangés. `data_version`
  270 ; note de `theme_gain_db` raccourcie (historique dans le GDD), budget des notes d'`audio.json` 8987/9000.
  Tests `tests/unit/audio/music_arena_themes_test.gd` ; `tests/unit/audio` + `tests/unit/data` 150 cas verts,
  `tests/unit/feedback` + `credits_model_test` 295 cas verts (suite complète non lancée). GDD Sons & musique R9.
  À faire : **écoute par Juan David** (pistes choisies sans écoute ; un `_local/nordic_match.wav` ou
  `audio-prive/music/nordic_match.wav` présent masque toutes ces musiques, c'est `match_theme`) ; tempo inconnu
  (bpm 0, fondu immédiat) sauf `arena_fonderie_a` ; capture/essai en jeu ; suite complète avant fusion.
- 2026-12-17 (Claude, fil « Remplacer la Foreuse par Le Fanal », branche `claude/project-thread-j1wacp`) :
  **[Fait, PR 430 fusionnée le 2026-12-18] la Foreuse devient Le Fanal** (choix de Juan David : même règles, nom et look neufs, « pas d'aspect forge »).
  Étape 1 (cette PR) : tour-lanterne gothique `tools/blender/pvp/build_fanal.py` → `assets/models/pvp/prp_fanal.glb`
  (47 k tris), `src/gameplay/pvp/fanal_look.gd` (flamme qui DESCEND avec les PV, Faille qui MONTE avec la pression,
  vitraux, pinacles, flèche), shaders `fanal_matiere|verre|flamme.gdshader`, réglages `pvp.json > fanal_look`, tests
  `tests/unit/pvp/fanal_look_test.gd`, captures `tools/qa/capture_fanal.gd`, GDD multijoueur-pvp.md renommé. Carottier
  retiré (foreuse_look.gd, shaders foreuse_*, GLB, build_foreuse.py). Étape 2 (même PR 430, après la fusion du HUD
  allégé PR 431) : code renommé (`fanal.gd`, groupe `pvp_fanal`, clés `fanal*` de pvp.json / arena_debordement.json /
  hud.json, `opening_fanal_*`, sons `pvp_fanal_*`), textes fr « le Fanal / les Fanaux », en « Beacon » ; data_version 270.
  `tools/balance/pvp/RESULTATS.md` garde « Foreuse » (rapport daté).
- 2026-12-17 (Claude, tâche planifiée de nuit, branche `claude/nuit-1217-volant` partie de `claude/nuit-1216-soigneur`) :
  **[Fait, PR 427 fusionnée le 2026-12-17] nouvel ennemi Volant** (réponse de Juan David au questionnaire du 13 : « soigneur, volant »), PR 427,
  commits poussés. À fusionner après la PR 416 (Soigneur).
  Fait : `src/gameplay/enemies/volant.gd` + `volant.tscn` (silhouette procédurale `enemy_shapes.gd > _volant` : corps
  compact couché, bec et cornes de corne sombre, yeux braise, queue à dard, serres pendantes, grandes ailes de
  gargouille en éventail — membrane de cuir veiné sur baleines de cuivre noirci, battues procéduralement),
  `enemy_base.gd` (couleur de corps ; exceptions de collision des ennemis au sol avec le groupe `flying` ; grille de
  séparation sans les volants), données `enemies.json > types > volant`, vagues (`arena_waves.json` : dès la vague 8,
  poids 1, part 0,12, coût 2), `wave_manager.gd`, `event_batch.gd` (scène en fin de liste), télégraphe rouge
  `feedback.json`, sons PROVISOIRES transposés (`audio.json > telegraph_volant` = cri de la Mère-Crachat ×1,45 (un fichier de préparation ne se partage pas entre ennemis),
  `volant_pique` = dash ×0,72, `volant_impact` = breche_plunge ×1,15 ; sans note : budget des notes d'audio.json à
  9000), astuce de chargement fr/en, registre, GDD `ia-ennemie.md` (type, règles, F7, cas limites, réglages, CA-16).
  data_version 267.
  Décisions (à valider par Juan David) : 22 PV, vol à 1,4 m (corps de 1,4 à 2,3 m), 5 m/s, orbite à 6,5 m en fixant
  le héros (laisse 21 m du centre) ; toutes les 3,6 s si le héros est à 3 – 10 m : cabrage 0,85 s (visée figée 0,25 s
  avant), piqué 17 m/s (≤ 10 m), 14 phys., recul 7, un coup par héros ; 1,3 s au sol (dégâts reçus ×1,25) puis 0,6 s
  de remontée ; un cabrage interrompu ou un étourdissement le fait tomber. **Touchable partout** (pas de règle « vol
  = projectiles seulement » : injuste pour Brèche et le Fantassin) ; ce qui le protège est la distance. Lecture :
  rouge `#E0331F`, ligne de piqué en l'air vers le buste du héros, traînée, poses d'ailes ; emplacement au sol = vraie
  ombre portée + serres (la tache d'ombre a été refusée le 14). Aucun cercle au sol.
  Tests : `tests/unit/enemies/volant_test.gd` (14), `tests/integration/enemies/volant_dive_test.gd` (10).
  Capture : `tools/qa/capture_volant.gd` → `production/qa/evidence/volant-2026-12-17/` (v2 = ailes refaites, plans
  2-4 vides car la capture partait de SPAWN ; v3 = préparation saturée en saumon ; v4 = aile entière rouge-orangé ; v5 = état final : ailes sombres à veines rouges, ligne rouge vers le héros ; la traînée du piqué ne se voit pas sur l'image figée).
  Reste : vrais sons, essai manette/souris en jeu (le piqué est-il trop punitif ? la ligne assez lisible de loin ?),
  bots qui visent en hauteur, Débordement (laisse de 21 m autour du centre non vérifiée sur ce plan), modèle Tripo
  éventuel, suite complète puis fusion.
- 2026-12-16 (Claude, tâche planifiée de nuit, branche `claude/nuit-1216-soigneur`, PR 416, commits poussés) :
  **[Fait, PR 416 fusionnée le 2026-12-17] nouvel ennemi Soigneur** (réponse de Juan David au questionnaire du 13 : « soigneur, volant »).
  Fait : `src/gameplay/enemies/soigneur.gd` + `soigneur.tscn` (silhouette procédurale `enemy_shapes.gd > _soigneur` :
  grand et fin, capuche pointue, bâton à lanterne nacrée en cage), `enemy_base.gd > receive_heal` (+ `healed_total`),
  données `enemies.json > types > soigneur`, vagues (`arena_waves.json` : dès la vague 7, poids 1, part 0,12, coût 2),
  `wave_manager.gd` (scène, repère nacré), `event_batch.gd` (scène répliquée ajoutée en fin de liste), couleur de
  télégraphe `feedback.json`, sons PROVISOIRES par réutilisation transposée (`audio.json > telegraph_soigneur` =
  level_up ×0,78, `soigneur_soin` = gem ×0,72 ; aucun fichier nouveau), astuce de chargement fr/en, registre
  `design/registry/entities.yaml`, GDD `ia-ennemie.md` (types, règles du soin, F6, cas limites, réglages, CA-15).
  data_version 251.
  Décisions (à valider par Juan David) : 16 PV, 0 armure, aucune attaque ; soin 15 % des PV max de la cible par
  impulsion (Élite ciblée ×0,5), plafond cumulé 60 % par cible, jamais lui-même ni un boss ni un Fissureur sous
  terre ; 3 cibles max (Élite Soigneur 4, rayon ×1,3) à 7 m ; toutes les 4 s ±10 %, préparation 0,9 s
  interruptible ; fuite sous 5,5 m (×1,15), retrait 3 m derrière ses alliés, seul à 10 m, laisse de 16 m autour du
  centre ; couleur nacre `#E8FFF6` (le turquoise est pris par l'énergie du Fantassin) ; colonne + filaments, aucun
  cercle au sol. Tests : `tests/unit/enemies/soigneur_test.gd`, `tests/integration/enemies/soigneur_heal_test.gd`.
  Capture : `tools/qa/capture_soigneur.gd` → `production/qa/evidence/soigneur-2026-12-16/` (v3 = état final :
  filaments et colonne nets depuis la caméra de jeu ; le corps reste pâle, bleuté, malgré l'albédo de fer sombre :
  à reprendre si Juan David préfère une silhouette sombre, la lanterne seule portant la lumière).
  Reste : vrais sons (banque de Juan David), chiffres verts « +PV » au-dessus des soignés (à décider), modèle Tripo
  éventuel, le « volant » du questionnaire (autre ennemi), suite complète puis fusion.
- 2026-12-15 (Claude, tâche planifiée de nuit, branche `claude/nuit-1215-offre-pvp`, au-dessus de la PR 394) :
  **offre PvP structurée** : en partie PvP, chaque offre de niveau = 1 carte d'attaque, 1 de défense, 1
  spéciale ; cartes de base `_pvp` à faible variance (commun/rare/super rare 50/35/15) et plafonds cumulés par stat
  (rapport PvP §2.3–2.4).
  Fait (commits poussés, PR 407 brouillon) : `pvp_items.json > base_cards` (23 cartes), `base_caps`, `offer`
  (`special_fallback_after`, `kit_max_rarity`) ; `PvpItems.roll_level_offer` / `clamp_to_caps` ;
  `MatchServer._roll_pvp_offer` (protection rare sur l'attaque, compteur sans spéciale) et `_capped_item` à la prise ;
  critique héros contre héros ×1,5 (`PvpHeroCombat.duel_crit_damage`, branché dans `Combat.apply`) ; traductions fr/en ;
  data_version 249. Tests `tests/unit/items/pvp_offer_structure_test.gd` (13) + 1 test d'intégration
  `pvp_items_scene_test.gd` ; items, pvp, integration/pvp, match, i18n, data, progression, combat verts.
  Reste : vérifier en jeu (écran d'offre PvP, icônes des familles Précision / Vitesse / Réflexes sans art dédié),
  décider si les cartes de base doivent compter pour les transformations de famille, `crit_chance_max` de
  `pvp.json` toujours non branché, Aimant `_pvp` non proposé, suite complète avant fusion.
- 2026-12-14 (Claude, tâche planifiée de nuit, branche `claude/nuit-1214-objets-pvp`) : **[En cours] objets PvP du
  Débordement** : en partie PvP, la 3e carte de chaque offre de niveau devient un des 19 objets spéciaux
  (`pvp_items.json`, poids 50/35/15, exemplaires max), et leurs effets sont codés par lots. Cartes de base `_pvp`,
  plafonds et protection contre la malchance : étape suivante.
  Fait (commits poussés, PR 394 brouillon) : carte spéciale (`src/gameplay/items/pvp_items.gd`, `MatchServer._roll_offer`,
  relances comprises ; PvE et boss inchangés) ; effets `src/gameplay/items/pvp_item_behaviors.gd` branchés sur
  `Combat.apply` (`outgoing_multiplier`), `hero_hurt`, `hero_progress`, `hero_tick`, `hero_rush`, `hero_setup`,
  `debordement_director` (Brèche) et `reroll_state` (relances gratuites) ; 18 objets proposés, Cape de fumée
  `enabled: false` (P-Furtif à répliquer) ; textes fr/en des cartes ; data_version 238 ; tests
  `tests/unit/items/pvp_items_offer_test.gd`, `pvp_item_behaviors_test.gd`, `tests/integration/pvp/pvp_items_scene_test.gd`
  verts (dossiers items, pvp, data, i18n, heroes, player, match, integration/pvp). Reste : suite complète, essai en jeu
  (ralentissements et dash ×2 non prédits chez l'invité, effets visuels vus seulement chez l'hôte), Cape de fumée,
  écarts listés dans `design/gdd/multijoueur-pvp.md` D4, offre structurée et protection contre la malchance.
- 2026-12-15 (Claude, `/bs-avance`, branche `claude/project-thread-oeabup`, PR 414) : **malédictions et cadeau
  empoisonné du Débordement** (envois du menu, touches 6 à 8 : Cadeau, Brouillard, Chair lourde). Brouillard = Nuit
  néon en fondu sur l'écran de l'équipe maudite 15 s (`neon_night.gd > set_forced`) ; Chair lourde = saut et dash ×0,8
  12 s + chaînes lestées (`src/vfx/heavy_curse_fx.gd`) ; Cadeau = coffre `src/gameplay/pvp/poisoned_gift.gd` (or 60 %
  ou 3 Pétards ; explose s'il est ignoré 20 s). Refus « déjà maudits ». Réglages `pvp.json > debordement > curses / gift`,
  data_version 250. Tests `tests/integration/pvp/debordement_curses_test.gd` + unitaires pvp. Captures
  `production/qa/evidence/pvp-maledictions/` (`tools/qa/capture_debordement_maledictions.gd`). Reste : confirmation par
  un 2e allié (GDD D5), mini-boss envoyable, réplication réseau (l'invité ne voit pas encore la nuit ni les chaînes).
- 2026-12-13 (Claude, nuit PvP/questionnaire, branche `claude/project-thread-0857yq`) : **toutes les réponses du questionnaire du 13**, une PR par lot. Fusionné (PR 381) : super-armure du combo, dégâts ennemis +9 %/vague, aimantation de mêlée 10°, niveaux en réserve en solo, rendements décroissants des multiplicateurs de dégâts, notion toon retirée, shader baker à l'export, socle PvP (`pvp.json`, règles de combat, économie Rancune/envois, duel branché sur `Combat.apply`). En cours : option de plafond de dégâts, historique de positions (latence), puis Débordement jouable, contenu. Journal des choix à relire : `production/audits/2026-12-13-nuit.md`.
- 2026-12-13 (Claude, tâche planifiée de nuit, branche `claude/nuit-1213-fissures`, PR 380) : **fissures du
  Fissureur en volume** (chantier 5 de l'audit du 12, partie ennemis ; les boss sont dans la PR 379). Fait :
  `src/vfx/fissure_fx.gd` (cicatrice `fx_fissure_scar.gdshader` : bande annoncée qui s'assombrit et se fêle avec un bord
  net, puis crevasse brisée, lave en dégradé avec croûte ; plaques du sol soulevées par leur bord intérieur, MultiMesh ;
  lueurs ; éclats chauds), `src/vfx/rock_mesh.gd`, `FxBursts.ROCK`, et les débris `DEBRIS` de tout le jeu deviennent des
  blocs de pierre texturés au lieu de cubes gris. Couloir de télégraphe du Fissureur à 0,08 d'opacité (`mark_alpha`).
  Réglages `enemies.json > fissureur > fissure_look`, data_version 229. Relecture DA indépendante : 5/10 → 6,5/10 (OUI)
  puis 3e passe. Reste : voir la fissure en vraie partie sur le PC (IA qui bouge) ; les autres débris (héros, boss)
  sont à revoir à l'œil avec les nouveaux blocs.
- 2026-12-12 (Claude, tâche planifiée de nuit, branche `claude/nuit-1212-outils`) : **outils de preuve réparés**
  (chantier 3 de l'audit du 12). `capture_boss_epique.gd` referme toutes les offres de récompense, y compris celle qui
  s'ouvre après la séquence de mort, et ne dit « BOSS OK » que si aucun écran ne recouvre le boss (vérifié : image 6 =
  Grand Recycleur, `production/qa/evidence/outils-preuve-2026-12-12/boss-epique/`). `capture_levelup.gd` date ses images
  du jour et accepte `out=res://<dossier>` (n'écrase plus `levelup-offer-2026-12-03.png`). `recycler_scraps.gd`
  `_make_visual` : repli en boîte si le .glb existe sans être importé (`load` nul). Non fait : `capture_combat.gd` pose
  toujours ses ennemis pendant « Prépare-toi » (outil, pas un bug du jeu).
- 2026-12-12 (Claude, tâche planifiée de nuit, branche `claude/nuit-1212`) : **regard extérieur du 12 décembre**
  (`production/audits/2026-12-12.md`, 78 captures Forward+ sans mode daltonien). Notes : combat 2,5 ; lisibilité 2 ;
  personnages 3 ; décor 3 ; ennemis et boss 3,5 ; interface 3,5 ; équilibrage 2 ; contenu 3,5 ; stabilité 3 ; audio 2.
  Chantiers : 1 jetons d'attaque (déjà refusé par Juan David le 9, à revoir avec lui), 2 caméra et héros visible
  (décision 3a), 3 outils de preuve (`capture_boss_epique`, `capture_levelup`, `capture_combat`, `recycler_scraps.gd:296`),
  4 Fantassin, 5 télégraphes et zones au sol en volume.
- 2026-12-11 (Claude, tâche planifiée de nuit, branche `claude/nuit-1211`) : **les 6 super rares de famille changent
  le combat** (audit AAA constat 8, lot 3 ; GDD Objets R16 lot 3). Élan du bourreau (`dash_strike`, frappe en zone à
  la première touche après un dash), Lames en éventail (`skill_fan`, 3 lames avec la compétence), Sève de combat
  (`hit_mend`, soin tous les 15 coups), Égide (`skill_ward`, bouclier après la compétence, absorbé dans
  `hero_hurt.on_damage`), Contre-courant (`hurt_recharge`, un coup reçu raccourcit la recharge de compétence), Sursaut
  (`skill_dash_reset`, la compétence recharge le dash). Stat réduite de moitié, `effect_points` 1,5, effets exclus des
  Uniques (`unique_generator.excluded_effects`). Emblèmes `emblem_item_<id>_super_rare` (`gen_card_art.py --items`),
  traductions fr/en. Captures `production/qa/evidence/objets-super-rares-2026-12-11/` (`capture_objets_comportement.gd --
  super_rares`). data_version 212. Reste : synergies nommées ; ressenti manette en main.
- 2026-12-11 (Claude, fil « Animations de mort des 4 boss ») : **fins de mort des 3 autres boss** (choix de Juan David,
  jamais d'enfoncement). Recycleur : rouages d'épaule qui tournent avec étincelles (`rouages_vivants.gd`), à la mort
  rouages et bras arrachés (`boss_shatter.gd` mode `keep_body`), fumée bras et four, chute en arrière (clé `death`
  refaite), cratère `fx_crater.gdshader` + onde de choc, puis évaporation (dissolution). Crapaud : croassement, à plat en
  étoile, mâchoire sur le canon sorti, flaque visqueuse `fx_acid_puddle.gdshader`. Contremaître : s'éteint (lumières qui
  clignotent), genoux puis à plat, fumée, chaîne couchée au sol (plan de collision). Poses couchées posées au sol par
  `ground()` dans `anime_boss_tripo.py`. Réglages `bosses.json > <boss> > model > shatter`. Planches
  `production/qa/evidence/boss-mort-2026-12-10/planche-*-fin.jpg`.
- 2026-12-10 (Claude, fil « Animations de mort des 4 boss ») : **l'Astrarique éclate en morceaux** (demande de Juan David :
  explosion type Faille, pas de feu). `src/vfx/boss_shatter.gd` découpe le maillage skinné en morceaux rigides par os
  (bras, couronne, anneau, lunes, pétales), les projette, ils rebondissent et restent au sol ; éclats violets, souffle
  `boss_shatter` (feedback.json), flash, son. Réglages `bosses.json > astrarique > model > shatter` (boss sans ce bloc :
  mort inchangée). Tests `tests/unit/vfx/boss_shatter_test.gd`. Planche `production/qa/evidence/boss-mort-2026-12-10/
  planche-astrarique-eclats.jpg`. À juger au PC par Juan David.
  Suite (même jour, choix 2 de Juan David) : les débris ne s'enfoncent plus, ils restent posés jusqu'à la fin de
  l'arène sur une cicatrice violette lumineuse (`fx_rift_scar.gdshader`, réglages `scar_*`). Capture longue :
  `capture_boss_mort.gd -- astrarique long` → `planche-astrarique-debris.jpg`.
- 2026-12-10 (Claude, fil « Animations de mort des 4 boss », branche `claude/project-thread-qvelb4`) : **vraies morts des
  boss**, demandé par Juan David (plus de voile blanc, les couleurs restent). Le voile blanc (flash du coup fatal resté
  allumé, `rim_flash.gd > clear()`) est corrigé par le fil « Brancher les nouveaux modèles 3D ». Ici : clés `death` de
  `arcanique()` (3,4 s : sursaut, spasme lumineux, chute lourde, rebond, l'anneau bascule) et `rouages()` (3,6 s :
  rejeté en arrière, titube, tombe à genoux, s'effondre en avant) dans `tools/blender/anime_boss_tripo.py`. GLB du
  Recycleur à régénérer après la PR du fil modèles 3D (carte de lueur du four), robot du Contremaître après la PR 326,
  Crapaud par le fil « Refaire les attaques du Crapaud ». Capture `tools/qa/capture_boss_mort.gd -- <boss>`.
  Astrarique fusionnée (PR 327). Contremaître robot : clé `death` de `robot()` (3,6 s : rejeté en arrière, titube, à
  genoux, face contre terre), GLB régénéré depuis `/mnt/project-files/robot-steampunk/bos_contremaitre_robot.glb`
  (sans clips), planche `production/qa/evidence/boss-mort-2026-12-10/planche-contremaitre.jpg`.
- 2026-11-25, repris le 2026-11-26 (Claude, tâche planifiée cloud, PR #108, branche `claude/2026-11-25-cameras-sequences`) :
  **caméras cinématiques des arrivées, morts, réapparitions et relèves** (voir la ligne du 2026-11-25 dans l'historique
  de la PR : caméra `src/gameplay/camera/`, plans `heroes/<id>.json > entrance > camera`, `feedback.json >
  sequence_camera`, option « Plans cinématiques », ADR-0017). Repris le 26 : 1) **correctif** — en partie lancée depuis
  le menu, l'arrivée se jouait sur la caméra de jeu (la caméra du plan, ajoutée en différé, n'était pas encore dans
  l'arbre quand `MatchServer.start` lance l'arrivée) : `SequenceCamera._on_sequence_started` attend son entrée
  (test `test_arrival_started_by_the_match_on_the_spawn_frame_still_plays_its_shot`, vu échouer avant) ; 2) mort en
  coop : la caméra tourne pour que l'allié ne bouche plus le premier plan (`ShotRules.ally_clear_yaw`,
  `coop.ally_clear_deg` 120°, `ally_yaw_k`, `ally_weight` 0,35) ; 3) corps cadré sous le décompte « Réapparition
  dans… » (plans `defaults > death`, `aim_fwd`) ; 4) test `shot_rules_test` corrigé (reste flottant : 31e pas
  fantôme). Vérifié par captures 1280×720 (rendu logiciel) : vraie partie depuis le menu pour le Fantassin et Brèche
  (raccord 0 m / 0°, verrou 0, contrôle rendu, mort puis réapparition par le serveur), mort solo Fantassin, mort coop
  Demain-9, relèves Demain-9 et Fantassin (`production/qa/evidence/camera-*-planche-2026-11-25.png`). Reste :
  validation par Juan David sur carte graphique ; pendant la tenue de mort le corps frôle la barre de compétences du
  HUD (le masquer pendant le K.O. ? décision d'interface) ; Demain-9 mort solo non capturée.
  **2026-11-27 (Claude, tâche planifiée cloud, branche `claude/2026-11-27-camera-mort-demain9`)** : les deux restes faisables sans carte graphique sont clos. Barre de compétences pendant le K.O. : déjà réglée par la PR #115 (fondu à la mort, retour à la réapparition). Demain-9 mort solo capturée depuis la vraie caméra pilotée (`capture_entrance.gd -- demain_9 mort dos 8 camera`, 8 images, `err=0` à chaque image, passage au plan de réapparition à 3 s) : planche `production/qa/evidence/camera-demain_9-mort-planche-2026-11-25.png` (date du nom imposée par l'outil, prise le 27). Constat : visage et buste sous le décompte comme pour le Fantassin, mais Demain-9 tombe sur le dos jambes vers le haut de l'écran et le texte « Réapparition dans… » traverse ses jambes (images 3 à 7) ; aucun réglage changé (cadrage à juger par Juan David : `aim_fwd` propre à Demain-9 dans `heroes/demain_9.json > entrance > camera > death` si besoin). Reste : validation sur carte graphique.
- 2026-11-25 (Claude, PR #102 puis #105) : arrivées, morts et relèves jouées par le squelette (voir « Fait »). Reste : arrivée des invités réseau (leurs répliques n'ont que mort et relève), pose de canalisation du sauveteur pendant la relève, validation en jeu par Juan David sur carte graphique.
- 2026-11-25 (Claude) : **Le Radôme 12** est jouable et choisi au lancement (PR #98). Reste (coop en ligne faite
  le 2026-12-05, voir « Fait ») : décor fidèle à la planche
  (dôme géodésique, modules), lumière de jour finale. Ne pas reprendre ailleurs.
- 2026-11-23 (Claude) : **style d'interface nouveau en attente de validation** par Juan David
  (`design/ux/style-interface.md`, statut brouillon). La tâche du matin ne restyle aucun autre écran tant que ce guide
  n'est pas marqué « validé par Juan David ».
- 2026-11-20, mis à jour le 2026-11-23 (Claude) : refonte 3D des héros (Brèche à remettre aux proportions de sa planche,
  Fantassin à refaire et à installer, coiffure de Demain-9, cape de Sévère) — chantier de Claude, ne pas reprendre
  ailleurs. Tout nouveau héros passe par « Le corps », « Nouveau personnage » et « Contrôle dans les poses du jeu » de
  `tools/blender/heros_splash/README.md`. Fichiers : `assets/models/characters/`, `tools/blender/heros_splash/`, `.scratch/refonte-splash/` (PC).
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
- **2026-12-08 (Claude, audit extérieur)** — 5 chantiers classés pour M1 (détail dans `production/audits/2026-12-08.md`) :
  1) héros repérable en mêlée : ennemis entre caméra et héros qui couvrent la moitié de l'écran (bs-team-vfx, moyen) ;
  2) réparer les outils de preuve (couverture 0 px, `capture_alpha` et `LoadingScreen`, choix de carte dans
  `capture_combat`, boss final jamais filmé) ; 3) flash d'impact qui blanchit les cibles en silhouettes plates (vfx,
  petit) ; 4) vague 3 de Brèche qui ne se vide pas en 60 s (équilibrage, 2 parties mesurées au Radôme) ; 5) combat
  de boss lisible (caméra collée au Contremaître, titre en double, carte « Phase II » sur le K.O.).
- **2026-12-05 (Claude, coop sur toutes les cartes)** : Juan David lance une coop en ligne avec un ami sur le Radôme
  puis la Fonderie (bouton « Carte » du salon). Vérifier : même décor chez les deux, collisions des socles de la
  Fonderie chez l'invité, portails du Radôme, écran de chargement. Le retour après redémarrage d'un invité sur une autre
  carte que la Cour n'est pas encore couvert par un test automatique.
- **2026-12-04 (Claude, à-coups des boss, PR #206)** : sur le PC, lancer `tools/perf/mesure_partie_chargee.bat` (rapport
  avec rendu) et regarder les images autour des boss (18:14 et 27:57 dans le rapport cloud). Si une arrivée dépasse
  33 ms avec rendu, c'est la 1re image (shaders, effets) : piste suivante, préchauffer matières et particules de
  l'arrivée pendant la pause qui précède le boss. Serveur sans écran : l'à-coup de chargement de scène y reste.
- **2026-12-03 (Claude, viseur fixe morceau 2, PR #186)** : Juan David essaie à la manette (Fantassin puis Sévère) :
  l'aide colle-t-elle trop ou pas assez ? (`hero_controller.json > aim > assist` : `slow_factor`, `pull_deg_s`,
  `cone_deg`). À la souris : le Sceau de Sévère tombe-t-il bien sous le viseur ? Reste du morceau 2 : arc d'épée incliné
  à l'image quand on vise en hauteur (effets `FantassinFx.slash`, `SwordArc`), bots qui visent en hauteur (quand les
  ennemis volants arriveront), `target_height` propre à chaque ennemi (Tank plus haut).
- **2026-12-02 (Claude, FPS en partie chargée, PR #179)** : Juan David double-clique
  `tools/perf/mesure_partie_chargee.bat` sur son PC (≈ 18 min, ne rien toucher) et commite le rapport
  `production/qa/perf/partie_chargee_fantassin_*.md`. Selon ce rapport : si le 95e centile tient 16,6 ms, l'objectif 60
  est atteint en solo ; sinon la colonne la plus haute (GPU ou simulation) dit où chercher (`bs-team-performance`).
  Dans tous les cas, regarder les saccades à l'arrivée des boss (110 à 215 ms dans le cloud) : instancier le boss
  pendant la pause d'avant, ou étaler son `_ready`.
- **2026-12-02 (Claude, portes des vagues)** : à valider par Juan David en jeu (taille et rouge de l'arche, lisibilité
  depuis la caméra, deux portes dès la vague 4). Suite possible : un son d'annonce de porte (`bs-team-son`, banque
  existante), de vraies ouvertures dans le décor de la Cour (galeries) pour que les portes soient des passages bâtis,
  relancer les parties mesurées de l'équilibrage (#174, `tools/balance/lancer_parties.sh`) : elles datent d'avant les
  portes, qui changent d'où arrivent les ennemis,
  et un test réseau qui vérifie l'affichage des portes chez l'invité (`tests/integration/net/`).
- **2026-12-02 (Claude, équilibrage mesuré)** : choisir parmi les options A / B / C du rapport
  `production/qa/equilibrage-20-vagues-2026-12-02.md` (recommandée : A, essai au mannequin dans `partie_mesuree.gd`
  pour départager modèle et bot, une partie à la main avec Brèche graine 1, puis recalage de `boss_ttk_test.gd` sur
  les heures réelles d'arrivée des boss). Relancer les mesures après tout changement de kit ou de boss.
- **2026-12-02 (Claude, projection contre le mur, PR #168)** : sur PC (Forward+), juger le choc au Radôme ; si le lien avec le bloc
  ne se lit pas, ajouter une pose « plaqué contre le mur, penché de 15° en arrière » pendant l'étourdissement (proposition de la
  relecture DA, non faite) et grossir la poussière. Le flash cyan du coup reçu (impact commun) atténue le rouge des Faucheurs :
  à arbitrer à part (relecture DA).
- **2026-11-30 (audit, Codex)** : corriger les erreurs `add_child()` / `!is_inside_tree()` des effets de Brèche au lancement d'une partie au Radôme et pendant la vague ; vérifier l'arrivée à la caméra du joueur et l'absence d'erreurs moteur. Puis réduire la place du texte de progression au centre du combat (capture Demain-9 dans `production/audits/2026-11-30/`).
- **2026-11-24 (Claude) — PRIORITÉ de Juan David : attaques AAA de Sévère, Brèche, Demain-9** (mêmes consignes que le
  Fantassin, GDD `feedback-et-juice.md` § Attaques AAA), puis repasse à regard neuf sur les trois.
  **Sévère** : 1re tranche (PR #89) et 2e tranche (PR #91) livrées ; à valider par Juan David en jeu.
  **Brèche** : livrée le 2026-11-24 (PR #94) en langage NOBLE — ses remparts volants libèrent des vagues d'énergie
  (Juan David : « un vrai protecteur », Galio ; la Faille brute est réservée à un futur héros) ; à valider en jeu. **Suivant : Demain-9** (coups de pied vifs, éclats de temps,
  échos), puis la repasse à regard neuf sur les trois. Banque Oculus : le dépôt `facebookincubator/meta-open-sound`
  n'est pas autorisé pour la tâche planifiée (à ajouter dans une conversation claude.ai).
- **2026-11-23 matin (Claude) — rappel de la PRIORITÉ de Juan David : jeu lisible et digne d'un AAA, aucun nouveau
  système.** Chantier 1 livré (PR #78) ; suite : finir le chantier 1 (barres de vie à taille fixe à l'écran), puis
  chantier 2 « code couleur » (barre de PV sans or, tache rouge au sol, texte rouge des cartes, flash des ennemis),
  chantier 4 « jour et nuit », chantier 5 « finition ». Interface (chantier 3) seulement après « validé par Juan David »
  dans `design/ux/style-interface.md`.
- **2026-11-23 (Claude) — PRIORITÉ fixée par Juan David : lisibilité globale et interface digne d'un AAA.** Remplace la
  priorité « graphismes » du 22. Ordre : 1) voir son héros dans la mêlée, 2) code couleur, 3) refonte de l'interface
  « Céleste + Faille » (après validation de la maquette, `design/ux/style-interface.md`), 4) jour et nuit selon la carte
  choisie avant la partie, 5) finition graphique. Logo actuel conservé (nom du jeu non définitif). Pas de nouveau système.
  Détail : `production/daily-reports/REPONSES.md` (2026-11-23) et la consigne de la tâche du matin.
- **2026-11-22 nuit (Claude)** — Les 4 héros ont leurs effets propres (Fantassin validé par Juan David). Suite :
  ses retours sur Sévère, Brèche, Demain-9 ; puis ennemis (flash au coup, dissolution à la mort), lumière du hub,
  chiffres de dégâts qui se chevauchent, taille des personnages à l'écran (décision de caméra avec Juan David).
- **2026-11-22 (Claude) — PRIORITÉ fixée par Juan David le 2026-11-22 : booster les graphismes (« niveau LoL »).**
  Le multijoueur est en pause. Ordre : 1) effets d'attaque des héros, 2) lumière et post-traitement (arène, hub),
  3) shaders de matériaux (décor, ennemis, sol), 4) juice. Fait le 22 : impacts des coups + rendu peint de la Cour.
  Suite : effets propres à chaque héros (traînées d'arme, compétences, ultimes : Sévère croissant de braise, Brèche
  remparts violets, Demain-9), lumière du hub, flash et dissolution des ennemis, chiffres de dégâts qui se chevauchent.
- **2026-11-21 (Claude) — PRIORITÉ fixée par Juan David le 2026-11-20 : multijoueur, PVE coop d'abord, PVP ensuite.**
  Conception et recherche seulement (pas de code réseau avant validation). Reprendre au dernier rapport de
  `production/daily-reports/` et aux documents de `design/multijoueur/` et `design/gdd/multijoueur-*.md`.
  Fait le 2026-11-21 : les 6 sujets (état des lieux, technique, coop PVE, augments, PVP, plan chiffré). Suite : selon
  les réponses de Juan David (Q1-Q14 du rapport du 2026-11-21) ; sans réponse, **E00 (test d'or du solo)** puis E02-E07
  du plan (préparation du code à N héros, sans réseau, sans changement visible en solo).
  Audit du 2026-11-21 : 5 chantiers hors multijoueur (voir son héros dans la mêlée, code couleur, ambiance de l'arène,
  partie mesurée avec testeurs, interface allégée) pour les nuits où la priorité est bloquée.
- **État réel au 2026-11-20 (Claude)** — remplace les consignes plus anciennes ci-dessous (focus augments/forge du 13 nov.,
  mission 3D « suspendue » : ces points sont livrés ou levés par Juan David, qui a relancé la refonte 3D des héros) :
  1. **Héros Brèche, Sévère, Demain-9** : refaits d'après les splash arts et intégrés au jeu (voir « Fait » 2026-11-20).
     Reste : coiffure de Demain-9 (carré au lieu du volume rejeté sur le côté du dessin), à valider en jeu par Juan David.
  2. **Fantassin** : refonte v7 prête sur le PC (`.scratch/refonte-splash/concepts/fantassin_v5/`), **non installée** ; reprendre
     les mains, la cape (« un amas de texture ») et le raccord tête/cou avec la méthode de `production/lecons.md`, puis
     l'installer (`weapon.scale` à remettre à 1). Chantier de Claude : la tâche de nuit n'y touche pas.
     **2026-11-26 — visage v9** (branche `claude/2026-11-26-fantassin-visage-v9`, non fusionnée, rien dans le jeu) : tête du Human Base Mesh recalée + illustration validée projetée de face ; planche `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v9-visage.jpg`, détail dans `production/handoff-fantassin-3d.md` § Visage v9. En attente de l'avis de Juan David.
     **2026-11-26 — visage et cheveux v10** (branche `claude/2026-11-26-fantassin-visage-cheveux-v10`, non fusionnée, rien dans le jeu) : mâchoire carrée, dessous du menton, oreilles refaites, arcades adoucies, peau rapprochée du dessin, 45 mèches dessinées à la main (tête 5 479 tris, cheveux 3 197) ; planche `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v10-tete.jpg`, détail dans `production/handoff-fantassin-3d.md` § Visage et cheveux v10. Cheveux de profil et de dos encore faibles. En attente de l'avis de Juan David.
     **2026-11-26 — tête v11** (branche `claude/2026-11-26-fantassin-tete-v11`, non fusionnée, rien dans le jeu) : glabelle / racine du nez adoucies (la barre était géométrique), dôme du crâne un peu aplati, cheveux réécrits pour naître du crâne (nappe qui épouse le crâne à la place de la calotte « ballon », 45 mèches à racine sur le cuir chevelu, 3 181 tris ; tête 5 479) ; planche `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v11-tete.jpg`, détail dans `production/handoff-fantassin-3d.md` § Tête v11. Mèches encore en feuilles pointues, loin des vagues du dessin. En attente de l'avis de Juan David.
     **2026-11-26 — tête v12** (branche `claude/2026-11-26-fantassin-tete-v12`, non fusionnée, rien dans le jeu) : mâchoire recarrée (silhouette de face imposée, gonion 5,8 cm), cheveux refaits en 24 groupes de mèches sculptés selon la coupe du dessin (raie, frange diagonale, pattes, nuque étagée ; 3 462 tris ; tête 5 480), brun chaud sans aucun bleu ; planche `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v12-tete.jpg`, détail dans `production/handoff-fantassin-3d.md` § Tête v12. Coupe lisible de face, encore raide de profil et sur la couronne. En attente de l'avis de Juan David.
     **2026-11-26 — tête v13** (branche `claude/2026-11-26-fantassin-tete-v13`, non fusionnée, rien dans le jeu) : nouvelles références de Juan David (`design/art/concepts/fantassin_refs_2026-11-26/` : tête chauve 3 vues, cheveux 4 vues) ; tête v12 recalée en orthographique sur les 3 vues (silhouette de face 0,33 % en moyenne, profils 0,3 à 1,1 %) et texturée par projection des 3 vues (tête 5 480 tris) ; cheveux refaits en 91 rubans qui naissent du cuir chevelu (3 450 tris, brun sans bleu) ; planche `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v13-tete.jpg`, détail dans `production/handoff-fantassin-3d.md` § Tête v13. Visage proche de la référence ; cheveux encore en rubans plats, moins fluides que la référence. En attente de l'avis de Juan David.
     **2026-11-26 — tête v14** (branche `claude/2026-11-26-fantassin-cheveux-v14`, non fusionnée, rien dans le jeu) : visage v13 validé et inchangé ; cheveux refaits en 99 grosses mèches épaisses (tubes fermés, 5 886 tris ; tête + cheveux 11 281) ; cou soudé au buste v5 (même anneau de 141 sommets, 0 vide) ; œil sain éclairci. Reste : cheveux plus hirsutes que la référence, spirale du dessus pas nette. Détail : `production/handoff-fantassin-3d.md` § Tête v14.
     **2026-11-26 — assemblage v15** (branche `claude/2026-11-26-fantassin-assemblage-v15`, non fusionnée, rien dans le jeu) : cou de la v14 trop long corrigé, jugé sur planches du CORPS ENTIER à côté du splash ; tête × 1,04 et descendue (menton 156,8 → 152,6 cm), cou visible 11,8 → 7,6 cm (0,59 → 0,36 tête), 8,8 → 8,3 têtes ; mèches du bas remontées, côtés resserrés ; peau consumée prolongée vers la clavicule ; détails `production/handoff-fantassin-3d.md` § Assemblage v15.
     **2026-11-26 — bras, cou, cheveux v16** (branche `claude/2026-11-26-fantassin-bras-cou-v16`, non fusionnée, rien dans le jeu) : bras musclés (biceps 11,0 → 13,8 cm, avant-bras 9,1 → 11,6, proches de la référence), cou élargi avec SCM et trapèzes remontés (soudure intacte, visage intouché), cheveux raccourcis au-dessus du col (point bas 153,3 → 155,7 cm) ; planches `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v16-*.jpg`, détail `production/handoff-fantassin-3d.md` § v16.
     **2026-11-26 — corps + équipement v17** (branche `claude/2026-11-26-fantassin-corps-equipement-v17`, non fusionnée, rien dans le jeu) : anatomie nue refaite sur Human Base Mesh CC0 (héroïque, ≈ 8,3 têtes comme la v15-v16, cou cousu à la tête v16 intouchée) ; équipement MODELÉ en pièces séparées (gilet, plastron à plaques, bandoulières, ceinture + jupe, bracelets, bandages, pantalon, bottes à semelle, épaulière en dalles, cape trouée) et cuit en 3 atlas PBR 2048 ; cheveux brun foncé ; corps habillé 23 535 tris ; GLB test ouvert dans Godot 4.7.2. Épée et lames : étape 2. Détail : `production/handoff-fantassin-3d.md` § v17.
     **2026-11-26 — corps athlétique + gilet + épaulière détaillés v18** (branche `claude/2026-11-26-fantassin-detail-v18`, non fusionnée, rien dans le jeu) : corps refait en athlète fin (biceps 15,2 -> 10,8 cm) ; gilet et épaulière en haut-poly détaillé (309 k / 170 k tris : craquelures, biseaux, rivets et points de couture un par un, perforations, boucle, fissure turquoise) cuits sur bas-polys 4 680 / 1 766 tris, atlas 2048 ; GLB test ouvert dans Godot 4.7.2 (err 0). Détail : `production/handoff-fantassin-3d.md` § v18.
     **2026-11-26 — gilet + épaulière DÉCALQUÉS v19** (branche `claude/2026-11-26-fantassin-gilet-epauliere-v19`, non fusionnée, rien dans le jeu) : chaque plaque du gilet (16) et chaque dalle de l'épaulière (8) relevée en polygone sur la planche (`tools/blender/fantassin_refonte/v19/v19_trace.json`) puis extrudée en vraie épaisseur (cuir 7-13 mm empilé en couches, pierre 3,5-4,8 cm) ; IoU silhouette gilet 0,86, épaulière 0,91 ; boucle décalée côté droit (34,7 % réf. / 37,9 % rendu) ; bas-polys 5 705 / 1 906 tris cuits 2048 ; GLB test Godot 4.7.2 err 0 ; corps habillé hors tête 24 969 tris. Détail : `production/handoff-fantassin-3d.md` § v19.
  3. **Boss** (PR #44) et **rangement des skills** (PR #43) : fusionnés dans `main` le 2026-11-20 (PR #46, suite complète
     verte : 1 344 cas). `bs-avance` du dépôt = version du compte (mémoire `production/lecons.md`, audits `production/audits/`).
  4. **Tâche de nuit** : réflexion multijoueur (technique, équilibrage, augments, PVE puis PVP), sans code réseau ; hors de
     `assets/models/characters/`, `assets/models/bosses/`, `src/gameplay/bosses/`, `tools/blender/`, `.claude/skills/`.
  5. CI GitHub en panne depuis le 15 nov. : lancer la suite GdUnit4 complète dans la session avant chaque fusion.
- Lignes plus anciennes, gardées pour l'historique (périmées au 2026-11-20) :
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

- 2026-12-15 (fil HUD et menus) : icône du dash remplacée par l'image Gemini (version peinte sombre d origine (éclaircie), jugée meilleure par Juan David), 128 px, noir détouré en alpha. data_version 248.

## 2026-12-18 (soir) — Fanal : juges v10 à v12 (PR 442)

- Fait : pierre du Fanal accordée aux remparts (mesures PIL : fût ≈ #313945), drap adverse brun terne `#7E5E48` + losange fer, verre éteint en suie, suie sur la tête tombée (`collapse_soot`), lumières de ruine baissées (`dead_keep`), flamme peinte, flèche en ardoise CC0 (`ardoise_toit`, Poly Haven roof_slates_02), fûts de la cour plus clairs (`islands.metal_tint` : une cour peut maintenant changer les réglages des îlots).
- Notes des juges : v10 7,5/7/6,5 ; v11 7,5/7,5/6,5 ; v12 7,5/7,5/6,5 (plateau). Rapports et captures : /mnt/project-files/audits/fanal-2026-12-18/.
- Piège : le visualiseur d'images montre les PNG plus clairs ; mesurer au PIL.
- Reste pour 8/10 : vraie flamme peinte lisible dans la cage, flèche tombée remodelée (Blender), bande haute des remparts pixelisée (cause inconnue), fond droit, fûts, braise de la porte de forge.

## 2026-12-21 — Unreal : les 4 ennemis de base (PR 460 → claude/project-thread-4xk2a2)

- Fait : Faucheur, Tank, Pétard, Tireur en C++ (`unreal/.../Enemies/BSEnemyBrains.*` logique pure à 60 Hz, `BSEnemyTypes.*`, nouvel `ABSEnemyProjectile` étiqueté `EnemyProjectile`, renvoyable une fois à l'épée). Valeurs lues dans `enemies.json` et `feedback.json`.
- Combat du héros (ajout validé par le fil d'orchestration) : renvoi d'orbe = gel + secousse (`FBSHeroCombat::ReflectFeedback`) + `OnOrbsReflectedBP` (« reflect ») ; l'aide à la visée ignore les orbes.
- Tests : `bash unreal/tools/cloud-tests/run.sh` → 58/58. Compilation Unreal et tests PC : à faire par le fil mini-version (`-NoLiveCoding`).
- Reste : Tireur absent des vagues (ajouter `"tireur"` à `mini_version.json`), visuels/sons en Blueprint sur les `BP_*`, Élites, palette daltonienne, séparation O(N²).

## 2026-12-21 — Unreal : La Fonderie (branche claude/project-thread-l78nam, issue de la PR 457)

- Arène portée en C++ (`unreal/BestSlayer/Source/BestSlayer/*/Arena/`), lue dans les JSON du jeu Godot ; Godot et `main` intouchés.
- Navigation : génération dynamique autour d'un invocateur porté par l'arène (`DefaultEngine.ini`), pas de volume à poser.
- Vérifier sur le PC : `unreal/tools/arena/validate-fonderie.ps1` (compilation, matériaux, carte, tests, validation en jeu).
- Rendu (2026-12-21, relecture AAA) : sol `M_ArenaFloor` (portage de `pbr_floor.gdshader`), métal en fusion `M_ArenaMolten`, porte de forge = `env_porte_forge.glb` importé (`SM_Porte_*`, composants étiquetés `PorteForge`). Points de jeu : `ABSArenaActor::GetGatePoints()`, `GetHeroStart()`, TargetPoint « PorteBoss ». Axes : X d'Unreal = −z de Godot, Y = x.

## 2026-12-21 — Unreal : HUD de combat et écran des cartes (PR 462 → claude/project-thread-4xk2a2)

- Fait : HUD Slate en C++ (`unreal/.../UI/` : `ABSCombatHud`, `UBSCombatHudWidget`, `UBSOfferScreenWidget`) : vie du héros (traînée, flash, vie basse), dash, ligne de vague et bannières, barre de boss (phases, marqueurs), direction des coups, cartes d'amélioration (verrou anti-clic, rareté, Unique, détail des effets, manette), mode daltonien (`feedback.json`), mouvement réduit. Logique pure dans `BSHudModels.*` / `BSOfferModels.*`, valeurs dans `hud.json`.
- Tests : `bash unreal/tools/cloud-tests/run.sh` → 75/75 (combat + ennemis + HUD). Code moteur non compilé : compilation PC par le fil mini-version (`-NoLiveCoding`), qui branche `BSCombatHud` comme HUD Class du mode de jeu.
- Aperçu : console `BSHudPreviewOffer 2`, `BSHudPreviewUnique`. Émulations Python (pas Unreal) dans `production/qa/evidence/hud-unreal-2026-12-21/`.
- Reste : tirage réel des objets et relances, aperçu avant/après des stats, packaging des polices (`unreal/BestSlayer/Fonts/`) et de `assets/ui/v3`, touche du dash fixe (« Maj »), captures Unreal.

## 2026-12-21 — Unreal : scène jouable de la mini-version (claude/project-thread-4xk2a2, PR 457 brouillon)

- ÉTAT DE COMPILATION : dernier commit entièrement vert sur le PC = `65860962` (192/192 tests, 2026-12-22). `ba812193` (tête de `claude/project-thread-4xk2a2`) n'ajoute que la PR 475 (Python et PNG). Partie de contrôle : victoire, 86,5 i/s en moyenne (boss 84,2), 35 remises en vie par l'aide de capture (équilibrage non prouvé). SONDE DE L'ARÈNE ROUGE : 13 trajets porte → centre refusés (petit trou de navigation au point de départ ; la traversée est-ouest est réparée) ; le jeu n'utilise pas cette navigation. Preuves : branche `claude/project-thread-4xk2a2-preuves`. Pièges MSVC / UE 5.9 : boucles sur FJsonObject::Values à typer en TPair<FString, TSharedPtr<FJsonValue>> ; paramètre d'UFUNCTION portant le nom d'un membre (C4458 dans le .gen.cpp) ; retour [[nodiscard]] ignoré (C4834) ; TryGetBoolField accepte une chaîne et la lit comme faux.
- RÈGLE (2026-12-22, PC éteint une semaine) : `claude/project-thread-4xk2a2` ne reçoit que du code compilé et vert sur le PC. Tout le reste s'accumule sur `claude/project-thread-4xk2a2-matin` (dernier passage PC), puis `claude/project-thread-4xk2a2-cloud`.
- VERT SUR LE PC (2026-12-22, `claude/project-thread-4xk2a2` = 657336bf, MSVC, UE 5.9) : tout le lot de la nuit (#474, #476 à #482, #484 à #487) compile, 450/450 tests, partie automatique gagnée à 91,6 i/s, héros, ennemis et Contremaître texturés. PC éteint une semaine : `4xk2a2` ne bouge plus, tout s'empile sur `claude/project-thread-4xk2a2-cloud`.
- ATTEND LE PC — jamais compilé avec MSVC (`-cloud`) : `UBSMatchFeed` (Waves/), `FBSBossCamera` et `FBSBossFraming` (Presentation/), PvP (#483), `ABSMatchDirector` branché sur la source commune. À relancer avant de jouer : `setup_play_materials.py` (préparations en contour) et `tools/arena/build_fonderie.py` (drapeaux SkeletalMesh et Nanite de la porte).
- Combat/ (2026-12-22, `-cloud`, ajout pur) : `UBSHeroCombatComponent::RetuneConfig` change les réglages sans couper le coup ni les recharges ; `ResetCombat(part des PV, protection en secondes)`, défauts 1 et 0 = comportement d'avant. Test `BestSlayer.Combat.RetuneKeepsTheFight`.
- Arènes et menus reliés à la partie complète (2026-12-22, `-cloud`, jamais compilé MSVC) : `Arena/BSArenaStage` décrit et pose l'arène quelle qu'elle soit (La Fonderie, Radôme ; une nouvelle arène s'ajoute là), utilisé par `ABSGameMode` et le son (ambiance et thèmes du Radôme). Menus : état lu dans `UBSMatchFeed` (mini-version et partie complète), `BSMenuTravel` écrit l'adresse de la partie (`BSHero`, `BSMode`, `BSMap`, `BSDifficulty`, `BSSeed`), carte `L_Radome` chargée si elle existe. `bs.Menu.Auto` reste à 0. Test `BestSlayer.Menus.Lancement`. À VOIR SUR LE PC : `L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode` avec `bs.Menu.Auto 1`, accueil → partie au Radôme → pause → fin → rejouer.
- Astrarique habillée (2026-12-22, `-cloud`, jamais compilé MSVC) : `ABSPlayAstrarique` (`Bosses/Astrarique/BSPlayAstrarique`) = modèle animé, corps de collision, zones au sol, corps caché quand elle se brise ; `astrarique` ajoutée à `SliceBosses()`. Essai : `-BSBoss=astrarique` dans la partie complète.
- ATTEND LE PC — jamais lancé en jeu : menus (`bs.Menu.Auto 1`), Radôme, Astrarique, objets, cartes et progression, Élites, Demain-9, Brèche, Mère-Crachat, Grand Recycleur, sons. Partie complète (`BSMatchGameMode`) : démarre et tient 45 s avec Sévère sans plantage, mais le héros y était encore un pion de formes simples ; ses vrais modèles sont branchés depuis (`UBSRosterPresenter`), jamais vus. Équilibrage non prouvé (31 remises en vie pour gagner). Sonde d'arène jamais verte. À la première zone de boss après un réglage des matériaux, le sol est vert pâle le temps que le shader se compile (boss_03s) : à revoir au lancement suivant.
- ATTEND LE PC — modèles de Sévère, Demain-9 et Brèche BRANCHÉS (2026-12-22, `-cloud`) : `Animation/BSRosterAnimator` (portage de `roster_animator.gd`, tests `BestSlayer.Animation.Roster*`) et `Presentation/BSRosterPresenter` (écoute les événements des kits, lévitation, ultime de Demain-9, coups reçus, éclats de Sévère et remparts de Brèche). Avant de les voir : `prepare-models.ps1`, `import_models.py`, `setup_play_materials.py`, `setup_materials.py`. À regarder : sens des éclats et des remparts (lacet +90° déduit du GLB, jamais vu), pieds au sol, pose de charge, impacts calés. Sans import, les formes simples restent. `body.shape` des boss (presentation.json) : gardé en données, PAS branché avant un essai sur PC (héros coincé possible).
- DÉCISION DU CRÉATEUR (2026-12-22) : plus de « mini-version ». Unreal 5.9 est le moteur du jeu complet. Le jeu s'ouvre désormais sur l'accueil et la partie complète (`BSMatchGameMode`, `bs.Menu.Auto 1` dans DefaultEngine.ini) ; `BSGameMode` (partie courte du Fantassin) ne sert plus qu'aux mesures (`?game=/Script/BestSlayer.BSGameMode`). `-BSNoMenu` ou `-BSAutoPlay` : partie directe. ATTEND LE PC : premier lancement complet par l'accueil.
- Arrivée des boss (2026-12-22, `-cloud`, jamais compilé MSVC) : `UBSBossStage` (Presentation/, coupure `bs.Boss.Staging 0`) joue la porte de forge (Contremaître), le saut (Mère-Crachat) et la Faille (Astrarique), verrouille la caméra sur le boss, montre la barre au bon moment et applique enfin les secousses des boss (elles n'étaient reliées nulle part). Tests `bash unreal/tools/cloud-tests/run.sh arrivee_boss`, images `bash unreal/tools/vfx-preview/preview.sh <dossier> arrivee`. ATTEND LE PC : battants et morphs de la porte, cadrage, lisibilité en jeu.
- À BRANCHER (rien n'est actif en jeu) : progression (`UBSProgressionSubsystem::StartSlice`, essai : console `bs.Progression 1` ; le Fantassin ne lit pas encore les stats par nom ; HUD sans niveau, XP ni or), objets (`IBSItemEffectHost` sur le héros, `FBSItemHurtHook` par `AddHurtHook`, appels OnAttackHits, OnFinisher, OnSkillUsed, OnDashStart, OnDashEnd, OnKill, OnHitDealt) ; partie complète (source commune `UBSMatchFeed` dans Waves/, déjà publiée par `ABSWaveDirector` et lue par les sons ; `ABSMatchDirector` doit la publier ; pilote automatique à relier). Effets visuels : BRANCHÉS (`ABSVfxWorld` posé par `ABSGameMode`), coupure par `bs.Vfx.World 0`. PvP Débordement (#483) : règles pures, présentes dans la branche cloud, rien de branché.
- Grand Recycleur qui s'assemble (2026-12-22, `-cloud`, jamais compilé MSVC) : ses morceaux attendent dans l'arène dès le début de la partie (`BSRecyclerScraps`), puis s'envolent et le construisent pièce par pièce (`BSAssembleModel`, `BSRecyclerShow`), scies qui montent en régime et sifflent. Modèle découpé par `glb_split_parts.py`, accessoires dépouillés de leur squelette par `glb_unskin.py` (sans quoi le cube, la scie, l'œuf et le poids ne se chargeaient jamais). Relecteur neuf : 6,5/10 avant corrections (murets invisibles, bruits, flou des scies corrigés). Restent : rythme des claquements monotone, pièces en vol peu lumineuses, arrivée longue non passable, option « Plans cinématiques » absente des menus Unreal. ATTEND LE PC : `matin.ps1 -Retour` (réimport obligatoire), puis `-BSBoss=grand_recycleur` ; regarder les emplacements `piece0_pNN`, `ShowMaterialSection` à chaque LOD, l'axe des scies.
- Fin de partie mise en scène et ennemis qui se dissolvent (2026-12-22, `-cloud`, jamais compilé MSVC) : `UBSEndStage` (Presentation/, coupure `bs.End.Staging 0`) prend la caméra à la victoire et à la défaite dans tous les modes, cadre toujours le visage du héros, ajoute contre-jour, braises ou cendres, étalonnage, netteté ; les menus attendent ce moment avant l'écran de fin. Les ennemis vaincus jouent leur clip de mort puis se défont en braises (avant : disparus en 0,23 s), matériau `M_BS_Personnage_Dissolution`. Écart voulu avec Godot : forme de la dissolution dans `Data/presentation.json > dissolve`. Tests `bash unreal/tools/cloud-tests/run.sh fin_partie`, images `bash unreal/tools/vfx-preview/preview.sh <dossier> fin_`. ATTEND LE PC : `setup_materials.py` (nouveau maître), exposition et force des lumières, console `bs.Menu victoire` / `defaite`.
- Lisibilité en combat (2026-12-22, `-cloud`, jamais compilé MSVC) : contours de lumière sur les corps, zones de danger en décalque au sol, barre de boss ; réglages dans `Data/presentation.json`. ATTEND LE PC : relancer `setup_play_materials.py` PUIS `setup_materials.py` (contours, décalque, dissolution), vérifier que le contour (120 cd) ne brûle pas le sol.
- Fin de partie, corrections après relecture à 5/10 (2026-12-22, `-cloud`, pas renotée) : le plan contourne le corps du boss et les murs (`FBSEndShot::SetSwing`, `FreeShare`), suit le héros, garde la netteté pendant le fondu ; plan large si le héros est à terre ; geste de victoire de Sévère, Demain-9 et Brèche (`presentation.json > end_stage.victory_clips`, clips choisis sans les voir) ; braises le long du front de matière, son `impact_feu` ; plan passable (Entrée, Échap, A, Start). Option « Plans cinématiques » (complets, réduits, désactivés) lue par la fin de partie et le gros plan du Recycleur ; « réduire les animations » impose au moins le plan fixe. ATTEND LE PC : `bs.Menu victoire`, `bs.Menu defaite` (avec un boss debout à côté), ombres du matériau troué (Substrate, VSM), éclat du liseré (gain 6), matériaux chargés par chemin dans un jeu empaqueté (AlwaysCook).
- Effets d'objets branchés sur les quatre héros (2026-12-22, `-cloud`, jamais compilé MSVC ni vu en jeu) : `UBSHeroItemsComponent` (Items/, créé par `BSMatchHeroRig::TakeItem` au premier objet à effet) écoute le kit, `BSItemFeed` ordonne les événements, `BSItemCueFx` choisit silhouette, couleur et son dans `Data/vfx.json > items.look`. Relecteur neuf : 6/10 avant corrections (depuis : une silhouette par famille, foudre aérienne, états qui durent visibles, jauge d'ultime et « Temps volé » nourris, explosions de masse fondues) ; pas renoté. Écarts voulus avec Godot : cinq effets passent du rouge (réservé aux ennemis) à l'acier ou à la braise ; le bonus d'esquive lue ne s'applique pas aux coups d'objets ; les objets liés à la compétence du Fantassin, pas encore portée, ne lui sont plus proposés (`FBSItemCatalog::NotePortGaps`, à retirer avec le portage). Tests `bash unreal/tools/cloud-tests/run.sh items vfx`, images `bash unreal/tools/vfx-preview/preview.sh <dossier> objet_` (copies dans `production/qa/evidence/unreal-objets-2026-12-22/`). ATTEND LE PC : prendre un objet à effet avec chaque héros, écouter les sons (choisis sans les entendre), regarder l'Égide tenue et la mort de masse.
- Mot « mini-version » retiré de `unreal/` (2026-12-22) : la partie courte de mesure garde `BSGameMode` ; ses règles sont dans `Data/partie_courte.json` (ex `mini_version.json`).
- Menus et partie complète (2026-12-22) : sensibilité et inversion affichées dans les options avec `ABSMatchPlayerController` ; le chrono s'arrête à la mort du boss, pas à la fin de sa chute.
- Relecture de tout le code écrit depuis 657336bf contre les pièges MSVC (2026-12-22) : rien trouvé. À regarder d'abord si MSVC refuse : `BSRecyclerShow`, `BSDissolveSkin`, `BSEndStage`, `BSBossStage` (liste dans `engine-shim/API-SUPPOSEES.md`).
- ATTEND LE PC — commandes : RETOUR DU PC : `powershell -ExecutionPolicy Bypass -File unreal\tools\matin.ps1 -Retour` (compile, teste, prépare et réimporte modèles et sons, refait matériaux, Fonderie et Radôme, joue la mini-version puis une partie complète par héros et par boss, sonde l'arène). Sans réimport : `powershell -ExecutionPolicy Bypass -File unreal\tools\matin.ps1` (option `-BudgetMinutes 60` sans contrainte de temps) ; il pousse ses preuves dans `production/qa/evidence/unreal-matin-*` de la branche des preuves. Matériaux seuls : `UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs>/unreal/tools/setup_play_materials.py -AllowCommandletRendering -unattended`, puis `setup_materials.py`. Si un dossier isolé ne compile pas (partie complète, menus, Radôme, Astrarique, objets), le script l'écarte et relance sans lui ; `resume.json` dit lequel. Partie complète : `L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode -BSHero=severe -BSBoss=crapaud -BSMode=tranche -BSSeed=12`.
- Fait : mode de jeu `ABSGameMode` (carte par défaut `L_Fonderie`) : directeur de vagues au centre de l'arène, ennemis et boss jouables (`Game/BSPlayActors.*`, corps de collision des scènes Godot), boss par le TargetPoint « PorteBoss », HUD `ABSCombatHud`. `ABSPlayableHero` (caméra à l'épaule de `hero_controller.json`, ressenti des coups, fov du dash), `ABSPlayerController` (Enhanced Input créé en C++ ; ZQSD/souris/clic/espace/Maj, manette ; Entrée relance en fin de partie, console `BSRestart`).
- Présentation : `UBSModelPresenter` + `UBSClipAnimInstance` (clips choisis comme `enemy_animator.gd`, `boss_model.gd`, `hero_animator.gd`, fondus sans Blueprint d'animation), `UBSDangerZoneDecals` (zones du boss, bord organique), orbe du Tireur visible (`ABSPlayOrb`). Réglages : `unreal/BestSlayer/Data/presentation.json`. Matériaux : `unreal/tools/setup_play_materials.py` (à lancer après `import_models.py`).
- Tireur dans les vagues dès la vague 2 (choix de Juan David, 2026-12-21).
- Tests : cloud 79/79 (dont `BestSlayer.Presentation.*`) ; PC à faire : `BestSlayer.Play.*`, `BestSlayer.*`.
- Reste (sous AAA, connu) : pas de VFX ni de sons d'impact (événements `BP_*` non branchés), cadavres retirés après 0,23 s (Godot garde la dépouille), pas de pose additive (poids des attaques, flinch), entrée du boss sans mise en scène de porte.

## 2026-12-21 — Unreal : sons et musique (branche claude/project-thread-c3ifx5 → claude/project-thread-4xk2a2)

- Fait : `unreal/.../Audio/` = portage de `audio_service.gd`, `audio_voice_model.gd`, `music_service.gd`, `music_model.gd`. Logique pure (voix 48 / 4 par son / P1 jamais coupé, variante jamais répétée, variations, doublons, ducking, atténuation F2, intensité F1, thèmes de carte et de boss, calage sur la mesure, fins de partie) + `UBSAudioSubsystem` (UTickableWorldSubsystem) qui écoute les délégués existants du combat, des ennemis, des boss et des vagues sans rien modifier. Valeurs lues dans `assets/data/audio.json` (+ `heroes/<id>.json > sfx`, `arena_maps.json`, `hero_controller.json`).
- Déclencheurs par données : `unreal/BestSlayer/Data/audio_cues.json` ; format et lignes `UBSAudioSubsystem::Cue(...)` à poser, fichier par fichier, dans `Private/Audio/README.md` (Pétard, Tank, Contremaître, écran des cartes ; autorisées par l'orchestrateur en commit séparé après l'extinction du PC).
- Sons : `UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_audio.py" -unattended -stdout` (→ `/Game/BestSlayer/Audio/{sfx,music}`, boucles et lecture silencieuse réglées à l'import, rapport `Saved/import-audio.json`).
- Tests : cloud 96/96 (module `audio`, 17 tests `BestSlayer.Audio.*`). Moteur (`BSAudioSubsystem`, `BSAudioDataLoader`) NON compilé : compilation PC par le fil mini-version.
- Reste : écoute en jeu sur le PC, `Data/` à embarquer au packaging, réglages de volume du joueur (CA-01), réverbération d'arène, compresseur, boucles de présence des boss, musique privée (`_local`). Écarts GDD ↔ code listés dans le README d'Audio/.

## 2026-12-21 — Unreal : animateurs du héros, des ennemis et des boss (claude/project-thread-ev88oc → claude/project-thread-4xk2a2, PR brouillon)

- Fait : portage de `hero_animator.gd`, `enemy_animator.gd`, `boss_model.gd`, `crowd_variety.gd`, `attack_weight_model.gd`, `hero_flinch.gd` en logique pure (`unreal/.../Animation/`) : coups calés sur l'impact, moulinet (tour du modèle), départ/arrêt de course, réception, coup léger/lourd, postures de repos sans répétition, variété de foule (même hachage que Godot), poids des attaques ennemies, gel au coup porté, préparation et intro des boss calées sur leur durée, pas des boss. Réglages : `unreal/BestSlayer/Data/animation.json` + JSON du jeu (`heroes/<id>.json > poses`, `feedback.json`, `bosses.json`). Un héros ou un boss s'ajoute par données (table de clips par id).
- Branchement : `UBSModelPresenter` délègue aux animateurs si `bUseAnimators` (composant) ou console `bs.Anim.Animators 1` (avant l'apparition des personnages). DÉSACTIVÉ par défaut : comportement de la scène inchangé.
- Tests : `bash unreal/tools/cloud-tests/run.sh animation` (20 tests, dont parité des valeurs avec le GDScript) ; total cloud 99/99. Code moteur (`BSAnimationData.cpp`, présentateur) non compilé au cloud : à compiler sur le PC.
- Écarts signalés : clip de course `run` (Godot, base Mixamo) contre `ual__Jog_Fwd_Loop` dans presentation.json.
- Relecture AAA (agent neuf) : 6/10 avant corrections. Corrigé : préparation des boss sur la vraie durée (télégraphe minimal), coups calés sur les phases mises à l'échelle de la vitesse d'attaque, coup reçu via `OnHeroHurtBP` (ignore esquive, brûlure, super-armure), gel sur coup qui fige le geste tenu et le tour du moulinet, fondu d'un coup ≤ armement, ordres de `Tick` joués dans la même image, réglages mis en cache par type, graine de repos par instance, pas de mort jouée pour le Pétard qui explose.
- Reste (sous AAA) : penché du buste au coup reçu (flinch, calculé mais pas encore appliqué aux os), direction et recul du coup reçu (absents de `FBSHeroHurtInfo`), gel de l'ennemi quand son coup touche, signaux sonores des boss (calculés, non joués), charge/rising/compétence/ultime (pas d'événement côté combat Unreal). Pose ajoutée des ennemis écrasée pendant le retour après gel (`UpdateFrozen`). Poids des coups reçus par les ennemis (direction, coup lourd) non renseigné. Armement de la percée = celui du combo (à vérifier). Pas de mise en scène d'arrivée ni de pulsation de lueur des boss, ni d'agonie des ennemis.
## 2026-12-21 — Unreal : la Mère-Crachat, boss « Crapaud » (branche claude/project-thread-qr54f3 → PR brouillon vers claude/project-thread-4xk2a2)

- Fait : `Bosses/BSCrapaud.*` (laser verrouillé, Mortier et flaques d'acide, Couvée, Gorgée, bond de phase 2), `BSCrapaudEgg.*` (œuf cassable, éclosion en Tireur), logique pure `BSCrapaudLogic.*`. Valeurs : `bosses.json > mere_crachat`. Présentation : événements `BP_*` et accesseurs (rien dans Presentation/).
- Communs boss (commits isolés 6bb2328, 7d1ac3b) : données aplaties (`Numbers`, `Strings`), `AddStaggerAmount`, recul réglable de l'orbe. `SliceBosses` charge `mere_crachat`.
- Tests : `bash unreal/tools/cloud-tests/run.sh crapaud` → 11/11 ; tout : 94/94. Code moteur NON compilé (pas de PC) : compilation et `BestSlayer.Bosses.*` sur PC à faire.
- Reste : Blueprints (faisceau, crachats, flaques à bord organique, œuf, sons, clip « hop »), fenêtre d'esquive du laser à juger en jeu (0,8 s), gueule ouverte ×2 seulement via `ReceiveHeroHit`.
## 2026-12-21 — Unreal : Grand Recycleur (branche claude/project-thread-tyl3u4 → claude/project-thread-4xk2a2, après Crapaud)

- Commun boss (e6b1151) : `CanUseAttack` + `FBSBossAttackSelector::Choose` filtré (tirage inchangé sans filtre, test `BestSlayer.Bosses.SelectorUnchanged`), `phases` (3 phases), listes JSON aplaties en `<clé>_<i>`, `FBSBossData.Props`, module cloud `boss`.
- Recycleur : logique pure `Bosses/BSRecycleurLogic.*` (griffes, cubes, scies et rebonds, aimant, fonte, broyeurs, calendrier de l'apparition « assemble », rouages vivants), acteur `ABSGrandRecycleur` (`Bosses/BSRecycleur.*`), cubes et scies (`Bosses/BSRecycleurProps.*`). Module cloud `recycleur` (12 tests).
- ÉTAT : cloud 104/104 ; acteur NON compilé sur le PC (essai demandé au fil mini-version le 21/12).
- Écarts avec Godot : télégraphes du cube et de l'Aimant élargis à la zone exacte des coups ; l'entrée imposée (`boss_intro_time`) est allongée jusqu'à la carte-titre de l'assemblage ; valeurs codées en dur dans `grand_recycleur.gd` gardées en constantes (renforts « faucheur », pas des broyeurs 0,5 s…) ; `grand_recycleur` absent de `final_boss_pool`.
- Reste : entrée `grand_recycleur` dans `presentation.json` + import du GLB et des accessoires, classe de présentation et choix du boss (GameMode), épaves de `recycler_scraps.gd`, effets et sons sur les `BP_*`, type « feu » des ondes de la Fonte (la base n'a pas de type d'onde).
## 2026-12-21 — Unreal : sons et musique (branche claude/project-thread-c3ifx5 → claude/project-thread-4xk2a2)

- Fait : `unreal/.../Audio/` = portage de `audio_service.gd`, `audio_voice_model.gd`, `music_service.gd`, `music_model.gd`. Logique pure (voix 48 / 4 par son / P1 jamais coupé, variante jamais répétée, variations, doublons, ducking, atténuation F2, intensité F1, thèmes de carte et de boss, calage sur la mesure, fins de partie) + `UBSAudioSubsystem` (UTickableWorldSubsystem) qui écoute les délégués existants du combat, des ennemis, des boss et des vagues sans rien modifier. Valeurs lues dans `assets/data/audio.json` (+ `heroes/<id>.json > sfx`, `arena_maps.json`, `hero_controller.json`).
- Déclencheurs par données : `unreal/BestSlayer/Data/audio_cues.json` ; format et lignes `UBSAudioSubsystem::Cue(...)` à poser, fichier par fichier, dans `Private/Audio/README.md` (Pétard, Tank, Contremaître, écran des cartes ; autorisées par l'orchestrateur en commit séparé après l'extinction du PC).
- Sons : `UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_audio.py" -unattended -stdout` (→ `/Game/BestSlayer/Audio/{sfx,music}`, boucles et lecture silencieuse réglées à l'import, rapport `Saved/import-audio.json`).
- Tests : cloud 96/96 (module `audio`, 17 tests `BestSlayer.Audio.*`). Moteur (`BSAudioSubsystem`, `BSAudioDataLoader`) NON compilé : compilation PC par le fil mini-version.
- Reste : écoute en jeu sur le PC, `Data/` à embarquer au packaging, réglages de volume du joueur (CA-01), réverbération d'arène, compresseur, boucles de présence des boss, musique privée (`_local`). Écarts GDD ↔ code listés dans le README d'Audio/.

## 2026-12-21 — Unreal : animateurs, corrections de la deuxième relecture (claude/project-thread-ev88oc → 4xk2a2, suite de la PR 467)

- La PR 467 (fusionnée, tête `6947720`) a été compilée sur le PC. CE LOT-CI NE L'EST PAS : `BSModelPresenter.*` et `BSClipAnimInstance.*` ont changé depuis. Aucun contrôle visuel : garder `bs.Anim.Animators` à 0 par défaut.
- Corrigé (relecture par un agent neuf, 6,5/10 avant ces corrections) : phases d'IA reçues par signal et non lues à l'image (le tir du Tireur se perdait), clip imposé des boss (`ForcedClip`), penché du buste du héros appliqué aux os (`UBSClipAnimInstance::SetFlinch`), sens du coup reçu (héros et ennemis), coup lourd sur les ennemis, attaquant figé quand son coup touche, boucle conservée pendant le figé.
- Tests : `bash unreal/tools/cloud-tests/run.sh animation`, puis `run.sh` complet.
- Garde brisée du héros (`hit_heavy`, recul ≥ 12 m/s) : `Knockback` ajouté à `FBSHurtResult` et `FBSHeroHurtInfo` (combat, ajout pur accordé par le fil d'orchestration).
- Reste (sous AAA) : signaux sonores des boss calculés, non joués ; charge, lame montante, compétence, ultime (pas d'événement côté combat Unreal) ; pose des ennemis écrasée pendant le retour après gel (`UpdateFrozen`) ; armement de la percée = celui du combo (à vérifier) ; arrivée et lueur des boss, agonie des ennemis.

## 2026-12-22 — Unreal : Sévère et socle commun des héros (branche claude/project-thread-kamcbt → claude/project-thread-4xk2a2, PR brouillon)

- Fait : kit complet de Sévère en logique pure 60 Hz (`Hero/Severe/BSSevereConfig`, `BSSevereCrescents`, `BSSevereKit`), composant moteur `UBSSevereKitComponent` et personnage `ABSSevereCharacter`. Valeurs lues dans `assets/data/*.json`. Clips et événements déclarés (`OnSevereEvent`), rien dans Presentation/ ni Animation/.
- Socle `Hero/Common/` : `BSHeroBody`, `BSHeroWorld`, `BSKitBolts`, et `UBSRosterKitComponent` (monde réel, 60 Hz, impacts, gel, secousse) réutilisable par Demain-9 et Brèche.
- Tests : `bash unreal/tools/cloud-tests/run.sh severe` (32), tout : 192/192. Code moteur vérifié en syntaxe avec des en-têtes factices, NON compilé par UHT/MSVC : compilation PC à faire.
- Écart à connaître (identique dans Godot) : les croissants ratent une cible immobile droit devant entre 2,4 et 5,2 m environ. Choix de design à trancher par Juan David.
- Reste : caméra, entrées et modèle 3D, choix du héros, VFX et sons, objets génériques, PvP et réseau.
- Relecture AAA (agent neuf) : 7,5/10, puis 8,7/10 après corrections. Reste sous AAA : aucune preuve en moteur (jouer contre un mur, à 30, 60 et 144 images/s) ; tests Unreal écrits mais pas lancés (`BestSlayer.Severe.World.*`).
- Pour qui branche la suite : `RespawnHero(position, invulnérabilité, part de PV)`, `GetHoverHeightCm()` à appliquer au maillage, `OnHeroHurtBP` porte aussi les sons « hurt » et « esquive_lue ».
## 2026-12-21 — Unreal : Demain-9 (branche claude/project-thread-msfbyd → claude/project-thread-4xk2a2, après Sévère)

- Fait : `unreal/.../Hero/Demain9/` : `BSDemain9Config` (JSON du jeu), `BSDemain9Kit` (logique pure 60 Hz : combo et Talon à retardement, Élan et échos, percée, Piqué, Aller-retour et marques, Contre-temps, Paradoxe, Temps volé, ultime, augments et légendaires du kit), `BSDemain9CastCamera` (plan d'ultime), `UBSDemain9KitComponent` (requêtes, coups, gel, secousse, kick, événements Blueprint, augments par source) et `ABSDemain9Character`. Base commune `Hero/Common/` reprise de Sévère sans modification.
- Tests : `bash unreal/tools/cloud-tests/run.sh demain9` → 28/28 ; tout : 210/210. Code moteur vérifié au cloud avec de faux en-têtes seulement : NON compilé par UHT/MSVC (essai demandé au fil mini-version).
- À brancher : `OnDemain9EventBP` (animation, sons, VFX), `OnDemain9HitBP` (chiffres, étincelles), `GetCameraFeedback` et `GetUltimateCamera` (caméra), `Press*` / `SetAttackHeld` / `SetMoveInput` / `SetAimYaw` / `SetAimPitch` (entrées). Les coupures (charge, Piqué, ancre, marques) arrivent aussi hors tick, sur un coup reçu ou une réapparition.
- Réapparition : `RespawnKit(invulnérabilité, part des PV)` ; murs : une zone ne traverse pas le décor (`enemies.json > ai.area_cover`). Un étourdissement coupe la ruée de l'Élan (règle du GDD, Godot la laisse finir).
- Écarts code/GDD ou données : liste dans la PR (demi-angles du combo codés en dur côté Godot, sons de combo muets côté Godot…).
- Reste : personnage jouable (caméra, entrées, modèle), choix du héros, clips, VFX, préparation des boss non lue par le Contre-temps, objets génériques, PvP, réseau.

## 2026-12-22 — Unreal : Brèche (branche claude/project-thread-r54s04 → claude/project-thread-4xk2a2, PR brouillon)

- Fait : kit complet en logique pure (`unreal/.../Hero/Breche/BSBrecheKit.*`, `BSBrecheConfig.*`) : combo des remparts et convergence, garde / parade / riposte, bélier et onde, Mur d'acier et Poussée, bond, chute et faille en ligne, Citadelle, Bastion, augments et objets de stats. Moteur : `UBSBrecheComponent` (60 Hz fixes, collisions, gel, secousse, événements Blueprint) et `ABSBrecheCharacter`. Valeurs lues dans `assets/data/`.
- Tests : `bash unreal/tools/cloud-tests/run.sh breche` → 31/31. Six tests en vrai monde (`BestSlayer.Breche.World.*`) à lancer sur PC. Code moteur jamais compilé avec UHT / MSVC.
- Écarts avec Godot : critique tiré par le composant ; le Bastion détruit l'orbe (`Destroy` + événement) faute de fonction publique ; les œufs du Crapaud bloquent le corps du héros (réglage de l'œuf). Constantes codées en dur dans le GDScript gardées dans `BSBrecheConst`.
- Écart voulu (choix de Juan David, 2026-12-22) : les remparts abîment les cubes du Grand Recycleur. Dans Godot, `_clear_to_enemy` bute sur le cube visé ; non corrigé côté Godot.
- Non porté : PvP, réseau, objets génériques à effet (Dague Phase, Second souffle, Gant de Surcharge, Finisher Explosif, `bulwark_pulse`), pose des boucliers à l'entrée et à la mort.
- Reste : choix du héros, entrées, caméra, modèle, animations, VFX et sons à brancher sur les événements.

## 2026-12-22 — Unreal : objets et forge (branche claude/project-thread-g8knib → claude/project-thread-4xk2a2)

- Fait, logique pure sans moteur (`unreal/.../Items/`, design : `design/gdd/`, référence `src/gameplay/items/` et `run_forge.gd`) : table des stats, budget, Uniques (`FBSUniqueGenerator`), transformations et Éveils, renforts, inventaire du héros, forge d'arme (voies, mutations, renforts, suspension), 24 effets de comportement (`FBSItemEffects`). Tout se charge par `FBSItemsData::Load`.
- S'appuie sur `Progression/` (branche 69o28a) : à fusionner AVANT cette branche.
- Tests : `bash unreal/tools/cloud-tests/run.sh items`. Références produites par le vrai Godot 4.7.2 (`modules/items.golden.gd`) : 166 Uniques, 90 budgets, renforts, prix, forge des 4 héros.
- Attend le PC : aucune compilation MSVC. Rien n'est branché : il manque un point d'entrée dans `FBSHeroBody::ReceiveHit` (Absorb → TrySecondWind → PV → OnDamageTaken) et les appels OnAttackHits, OnFinisher, OnSkillUsed, OnDashStart/End, OnKill, OnHitDealt.
- Écart voulu : une carte de kit déjà possédée ne promet plus l'Éveil (Godot l'annonce à tort).
- Relecture par un agent neuf : 8,3/10 avant corrections (reprise de partie, contrat du Gant, repères visuels et secousses, retours de prise : corrigés). Reste : 4 reculs, anneaux, secousses et 5 couleurs repris de constantes Godot, à déplacer dans `special_params` (clés `knockback`, `ring`, `shake`, `color` déjà lues).
- PvP et réseau exclus.
## 2026-12-22 — Unreal : contrôle du code moteur sans le PC (branche claude/project-thread-msfbyd, PR 474)

- `bash unreal/tools/cloud-tests/check-engine.sh [Source/BestSlayer]` relit tous les .cpp moteur avec clang et g++ contre de
  faux en-têtes Unreal : syntaxe, types, masquages (C4456 à C4459, membres hérités compris), règles d'UHT, `AddDynamic`,
  fonctions sans corps, modules de Build.cs, noms en double entre .cpp. `--selftest` : 35 fautes connues, toutes attrapées.
- Étalonné sur les deux verts du PC (`65860962`, puis `0bd0f86f` le 22/12) : 0 erreur. Il retrouve les deux fautes que MSVC a
  refusées ce matin-là (`5243089b^`) : retour `[[nodiscard]]` ignoré et nom `FFrame` ambigu avec celui d'Unreal.
- Ne prouve ni les vraies signatures d'Unreal, ni l'édition de liens, ni l'exécution : `engine-shim/README.md` et
  `engine-shim/API-SUPPOSEES.md` (première section = noms jamais confirmés par MSVC, à regarder d'abord si le PC est rouge).
## 2026-12-22 — Unreal : objets et forge (branche claude/project-thread-g8knib → claude/project-thread-4xk2a2)

- Fait, logique pure sans moteur (`unreal/.../Items/`, design : `design/gdd/`, référence `src/gameplay/items/` et `run_forge.gd`) : table des stats, budget, Uniques (`FBSUniqueGenerator`), transformations et Éveils, renforts, inventaire du héros, forge d'arme (voies, mutations, renforts, suspension), 24 effets de comportement (`FBSItemEffects`). Tout se charge par `FBSItemsData::Load`.
- S'appuie sur `Progression/` (branche 69o28a) : à fusionner AVANT cette branche.
- Tests : `bash unreal/tools/cloud-tests/run.sh items`. Références produites par le vrai Godot 4.7.2 (`modules/items.golden.gd`) : 166 Uniques, 90 budgets, renforts, prix, forge des 4 héros.
- Coup reçu : `FBSItemHurtHook` (Items/) se branche par `AddHurtHook` (PR 476, à fusionner avant), testé avec le vrai `FBSHeroBody`.
- Avec `Progression/` : à `OnItemTaken`, appeler `FBSHeroInventory::Add(Item, Stats, true)`, car les stats de l'objet sont déjà posées.
- Attend le PC : aucune compilation MSVC. Restent à brancher : OnAttackHits, OnFinisher, OnSkillUsed, OnDashStart/End, OnKill, OnHitDealt.
- Écart voulu : une carte de kit déjà possédée ne promet plus l'Éveil (Godot l'annonce à tort).
- Relecture par un agent neuf : 8,3/10 avant corrections (reprise de partie, contrat du Gant, repères visuels et secousses, retours de prise : corrigés). Reste : 4 reculs, anneaux, secousses et 5 couleurs repris de constantes Godot, à déplacer dans `special_params` (clés `knockback`, `ring`, `shake`, `color` déjà lues).

## 2026-12-22 — Unreal : cartes, stats, butin et mutateurs (branche claude/project-thread-69o28a → claude/project-thread-4xk2a2)

- Fait (`unreal/.../Progression/`, référence `src/gameplay/{progression,economy,items,stats,mutators}` et `match_server.gd`) : hasard à graine identique à Godot, catalogue, offres (affinités, augments de kit, malchance, relances), XP et partage, portefeuille, tables de butin, mutateurs, progression par joueur (`FBSRunProgression`), étal du marchand. Moteur : `UBSProgressionSubsystem` (partie, offres vers l'écran des cartes) et `ABSGroundPickup` (gemmes, or, matériaux).
- ÉTEINT par défaut. Essai : console `bs.Progression 1` avant ou pendant la partie ; branchement définitif en un appel, `StartSlice(Graine, Héros, « fantassin »)`.
- À fusionner AVANT les objets et la forge (g8knib), qui s'appuient dessus.
- Tests : `bash unreal/tools/cloud-tests/run.sh progression`. Références produites par le vrai Godot 4.7.2 (`modules/progression.golden.gd`) : 16 parties de 24 offres, butin, mutateurs, hasard.
- Attend le PC : aucune compilation MSVC, rien n'a été vu en jeu (butin : corps opaque BasicShapeMaterial + facettes M_Orb, à juger sur capture).
- Manque chez les voisins : le combat du Fantassin ne lit pas de stats par nom, donc les cartes n'y changent encore rien (`StatsOf(1)` les donne) ; le HUD n'affiche ni niveau, ni XP, ni or ; l'écran des cartes n'a ni bouton de relance (`RerollShownOffer`) ni « avant → après » (`PreviewShownCard`) ; les Uniques attendent `Run->MakeUnique` branché sur Items/.
- Écarts voulus : sans héros debout, une gemme attend au lieu d'être perdue ; grosses gemmes d'XP cyan pâle et non roses (confusion avec l'épique) ; `StartSlice` tire le mutateur mais ne l'applique pas (ni effet sur les ennemis ni bannière dans la mini-version).
- « Niveaux en réserve » écrit mais éteint (`bHoldLevelOffers`, `OpenPending`, `PendingCount`) : il faut une touche et un repère au HUD. D'ici là, chaque niveau met en pause.
- Relecture par un agent neuf : 5,5/10 avant corrections (règles ≈ 8,5, expérience jouable ≈ 4). Corrigés : bonus restant après une relance, butin figé en fin de partie, silhouette et couleurs du butin, son de prise d'une carte, vagues écoutables hors mini-version. Reste : effets visuels de niveau et de prise de carte (Vfx/), plus les manques ci-dessus.
- PvP et réseau exclus.

## 2026-12-22 — Unreal : Sévère et socle commun des héros (branche claude/project-thread-kamcbt → claude/project-thread-4xk2a2, PR brouillon)

- Fait : kit complet de Sévère en logique pure 60 Hz (`Hero/Severe/BSSevereConfig`, `BSSevereCrescents`, `BSSevereKit`), composant moteur `UBSSevereKitComponent` et personnage `ABSSevereCharacter`. Valeurs lues dans `assets/data/*.json`. Clips et événements déclarés (`OnSevereEvent`), rien dans Presentation/ ni Animation/.
- Socle `Hero/Common/` : `BSHeroBody`, `BSHeroWorld`, `BSKitBolts`, et `UBSRosterKitComponent` (monde réel, 60 Hz, impacts, gel, secousse) réutilisable par Demain-9 et Brèche.
- Tests : `bash unreal/tools/cloud-tests/run.sh severe` (32), tout : 192/192. Code moteur vérifié en syntaxe avec des en-têtes factices, NON compilé par UHT/MSVC : compilation PC à faire.
- Écart à connaître (identique dans Godot) : les croissants ratent une cible immobile droit devant entre 2,4 et 5,2 m environ. Choix de design à trancher par Juan David.
- Reste : caméra, entrées et modèle 3D, choix du héros, VFX et sons, objets génériques, PvP et réseau.
- Relecture AAA (agent neuf) : 7,5/10, puis 8,7/10 après corrections. Reste sous AAA : aucune preuve en moteur (jouer contre un mur, à 30, 60 et 144 images/s) ; tests Unreal écrits mais pas lancés (`BestSlayer.Severe.World.*`).
- Pour qui branche la suite : `RespawnHero(position, invulnérabilité, part de PV)`, `GetHoverHeightCm()` à appliquer au maillage, `OnHeroHurtBP` porte aussi les sons « hurt » et « esquive_lue ».
- Coups reçus, point d'accroche générique (`Hero/Common/BSHeroHurtHooks.h`, `IBSHeroHurtHook`) pour objets, cartes et augments : `ModifyHeroHurt`, `PreventHeroDeath`, `OnHeroHurt`, branché par `AddHurtHook`. Sans effet quand rien n'est branché. Le Fantassin peut réutiliser `FBSHeroHurtHooks::Resolve`. Signaux `OnHeroHitAbsorbedBP` et `OnHeroDeathPreventedBP` : aucun abonné pour l'instant (son et HUD filtrent `Taken > 0`). Relecture : 6,5 puis 8/10. Non compilé avec MSVC.
## 2026-12-22 — Unreal : arène du Radôme (claude/project-thread-enp2qg → claude/project-thread-4xk2a2, PR brouillon)

- Fait : `Arena/Radome/` = `ABSRadomeArenaActor` (mêmes points de jeu que `ABSArenaActor`), disposition et géométrie en logique pure lues dans `arena_radome.json`, `arena_maps.json`, `arena_grade.json` ; réglages de rendu `unreal/BestSlayer/Data/arena_render_radome.json` ; `unreal/tools/arena/radome/build_radome.py` (textures, matières portées des shaders Godot, modules GLB, carte `L_Radome`).
- Vérifié au cloud : `bash unreal/tools/cloud-tests/run.sh radome` (15/15) ; `python3 unreal/tools/arena/radome/check_radome.py` (matières, modules et 37 nœuds HLSL compilés par Slang avec `pip install slangpy`) ; `check-engine.sh` de la branche du matin : 0 erreur une fois 7 déclarations ajoutées aux faux en-têtes (corps absents, API réelles).
- ATTEND LE PC : compilation, `BestSlayer.Arena.Radome.*` (2 tests de moteur en plus), puis `UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/arena/radome/build_radome.py" -unattended -stdout` (rapport `Saved/radome-build.json`) et réglage de l'exposition sur captures. Rendu Unreal jamais vu.
- Branché dans -cloud par `Arena/BSArenaStage` (`-BSMap=radome`).
- Écarts avec Godot : le boss entre par la porte (11,4 ; −12,0) car les boss avancent tout droit et le passage plein nord (3,6 m) coince un corps de 5,1 m ; découpe de la caméra non portée ; décor enrichi (fûts réels, muret, dôme). Au packaging : cuire `/Game/BestSlayer/Arena/Radome` (chargement par chemin).
- Contrôle AAA, tour 1 (écarts R14, R15, R16 ; PR brouillon vers -cloud) : piste plus claire et mate, fissures creusées, photo d'asphalte relue tournée par plaques (plus de répétition à 5 m), flaques du bord agrandies ; ciel avec bancs de nuages bas dorés et relief ; poussière dorée étirée par le vent, visible surtout face au soleil, lue dans `look_<heure> > atmosphere` (`BSRadomeDust`, matière `MI_Radome_Poussiere` animée par le GPU, aucun coût processeur). Tous les réglages : `arena_render_radome.json` > `track`, `sky`, `dust`, `dust_amount_scale`.
  - Méthode : les nœuds HLSL livrés sont calculés hors moteur, éclairés aux valeurs du JSON, puis passés dans une approximation de la courbe filmique d'Unreal. Ce n'est PAS une capture d'Unreal : sans Lumen ni brouillard volumétrique.
  - L'ancien aperçu Blender (celui du tour 1) utilisait un ciel simplifié et une autre courbe : c'est lui qui montrait une piste trop noire et un ciel vide.
  - Relecteur neuf sur aperçu : 6/10. Poussière, nuages, fissures et clarté de piste acceptés ; reste le détachement du héros (liseré des matières de personnages, absent de l'aperçu), les flaques (reflet encore réduit après sa note) et le dôme très clair.
  - R34 (contrôle AAA) : les flaques ne renvoient plus les lumières froides, seulement un reflet ambré du ciel (`track.puddle_sky`, nœud émissif `M_Radome_Piste_reflet`). Reste une lueur pâle près de la barrière de droite sur l'aperçu.
  - ATTEND LE PC : relancer `build_radome.py`, puis juger R14 à R16 sur captures (dos au soleil et face au soleil).
## 2026-12-22 — Unreal : menus d'accueil, pause, victoire, défaite, options et hub (branche claude/project-thread-4wjeqg → PR brouillon vers claude/project-thread-4xk2a2)
- **Fait** : `UI/Menus/` (fichiers neufs seulement). Écrans sans moteur dessinés sur `IBSMenuCanvas` (accueil, choix du héros, réglages, pause, fin, options, crédits, records, guide, étiquettes du hub), donc même code dans le jeu, les tests et les aperçus. Moteur : `UBSMenuSubsystem` (ouvre, ferme, met en pause, compte la partie), `UBSMenuWidget`, `ABSMenuHubActor` / `ABSMenuHubGameMode` (Parvis des Astres, mannequin, stations). Textes lus dans `assets/i18n/fr.po`, données dans `assets/data/`.
- **Éteint par défaut** : `bs.Menu.Auto 1` = accueil au lancement, pause sur Échap / Start, écran de fin. Aperçu sans rien allumer : console `bs.Menu accueil | heros | pause | victoire | defaite | options | credits | records | guide | hub | fermer`.
- **Vérifié au cloud** : `bash unreal/tools/cloud-tests/run.sh` 171/171 ; `check-engine.sh` 0 erreur sur l'arbre du lot du matin. Aperçus : `BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus` puis `python3 unreal/tools/menu_previews.py <dossier> <sortie>`.
- **Attend le PC** : JAMAIS compilé avec MSVC ni vu en jeu. À regarder : `bs.Menu accueil`, `bs.Menu pause`, `bs.Menu victoire`, `bs.Menu hub` (éclairage et matières du parvis, caméra devant le héros à la victoire).
- **À brancher (autres dossiers)** : `ABSGameMode::PickSeed` ne lit pas encore la graine et la difficulté choisies (`UBSMenuSubsystem::GetLaunch()`, `BSMenuSeed::ToRunSeed`) ; niveau et cartes de la partie par `UBSMenuSubsystem::SetBuild` (Progression) ; maîtrise (PM) ; sensibilité de caméra (lignes cachées tant qu'elle n'est pas réglable).
## 2026-12-23 — Unreal : partie complète, tour 1 du contrôle AAA (claude/project-thread-g9h19g → claude/project-thread-4xk2a2-cloud)

- E15 : les cinq mutateurs sont annoncés (`banner_seconds`) et appliqués en entier ; Double Boss et Nuit Néon compris (`Match/BSMatchDirectorBuild`, `BSMatchNight`). Forcer : `-BSMutators=double_boss,nuit_neon` ou `off`. Les deux boss lâchent chacun leur expérience.
- E17, E18 : troisième objet d'une famille = une transformation, une seule fois (annonce, aura, stats) ; tirages, Uniques et stats finales identiques à Godot sur 16 parties × 30 offres (module `match_effets`, référence refaite par `match_effets.golden.gd`).
- U10 : `UBSMenuTransit` (GameInstance) tient le voile de Lancer, Rejouer, Hub et Accueil ; écran de chargement au bout d'une seconde, tout de suite pour Lancer. Un double Slate est donné à MoviePlayer pour rester animé pendant `LoadMap`. Pour ouvrir une carte depuis le jeu, passer par `UBSMenuSubsystem::LeaveMatch`, pas par `OpenLevel`. Nouveau module dans `BestSlayer.Build.cs` : `MoviePlayer`.
- U13 : sous 1600 de large (base 1080), les héros deviennent des vignettes et le portrait tient entre la liste et la fiche ; test géométrique à 1440, 1600, 1728 et 1920.
- `ABSEnemyBase::AttackCooldownScale` (1 par défaut) : récupération et intervalle de tir ; accord du chef d'orchestre le 23/12, test `BestSlayer.Enemies.AttackCooldownScale`.
- Contrôles : `bash unreal/tools/cloud-tests/run.sh` 511/511 (branche cloud fusionnée) ; `check-engine.sh` 258 fichiers, 0 erreur. JAMAIS compilé par MSVC ni vu en jeu.
- Limite de `match_effets` : offres et stats du mode « debordement » seulement ; ni les mutateurs en jeu, ni les relances, ni le Marchand (lus, pas testés).
- E21, E22 : chaque module cloud se lance seul (`match` compris) ; le son d'arrivée du héros part au lever du voile. E23 (partie courte : Entrée en fin de partie recharge sans voile, `Game/BSPlayerController`) laissé au fil d'intégration.
- AZERTY : les `EKeys` de lettres et de chiffres suivent la disposition du clavier, pas la position. `BSMatchPlayerController` pose ZQSD et WASD ensemble, et `& é "` en plus de 1, 2, 3 au Marchand. À essayer sur PC, avec un vrai clavier AZERTY : avancer, aller à gauche, acheter. Même oubli dans `Game/BSPlayerController` (partie courte) et sur l'écran des cartes (`BSOfferScreenWidget`).
- Reste, dans `Presentation/` (signalé au fil d'intégration) : avec deux boss, la gerbe de mort (`BSCombatFx`) et la caméra de combat (`BSBossCamera`) suivent un seul boss. `reveal_after_s` à ajouter à `hud.json > loading_screen` (1 s par défaut dans le code).
- À voir sur PC : signatures de `MoviePlayer.h`, `Containers/Ticker.h`, `SLeafWidget` ; fluidité des quatre trajets en jeu lancé (dans l'éditeur, MoviePlayer est coupé) ; focus clavier et manette après un clic sur le voile ; lisibilité de Nuit Néon et coût de ses lampes.

## 2026-12-22 — Unreal : déroulé de partie (PR 481 → claude/project-thread-4xk2a2-cloud)

- Fait, tout dans `Match/` : règles, vagues, événements, étal, victoire et défaite en logique pure ; partie jouable avec quatre héros (Fantassin, Sévère, Demain-9, Brèche), quatre boss (Contremaître, Mère-Crachat, Grand Recycleur, Astrarique) et deux arènes (Fonderie, Radôme). Les menus du jeu tiennent accueil, pause et fin par `UBSMatchFeed::bMenusInCharge` ; `ABSAutoPilot` joue aussi cette partie.
- HUD (`UBSMatchHudWidget`) : cases de capacité forgées avec icônes et secondes, viseur, dangers hors de l'image, repères d'événement, escorte, série, barre et carte-titre du boss. Tout se fige avec la pause et l'écran des cartes.
- Boss : gel, secousse et éclat à l'arrivée, aux phases et à la mort (`feedback.json > boss_show`, `boss_death`) ; les cartes attendent `offer_delay_s`, l'écran de victoire attend la fin de la chute.
- Lancer : `UnrealEditor.exe "<abs>/BestSlayer.uproject" "L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode" -game -BSHero=severe -BSBoss=crapaud -BSMode=tranche -BSSeed=12 -BSNoMenu` ; plus `-BSMap=radome`, `-BSDifficulty=normal`. Partie automatique : `-BSAutoPlay -BSAutoPlayKeepAlive -BSAutoPlayTimeout=300`, rapport dans `Saved/PlayReport`.
- Contrôles : `bash unreal/tools/cloud-tests/run.sh` 457/457 ; `check-engine.sh` 239 fichiers, 0 erreur, 0 alerte. JAMAIS compilé par MSVC ni vu en jeu depuis la fusion avec -cloud.
- Relecture AAA (agent neuf) : 4,8 au départ, 7,8/10 au dernier passage ; la seule régression qu'il bloquait (pause pendant la chute comptée comme un abandon) est corrigée ensuite, sans nouvelle note. Sous AAA : rien n'est jugé en jeu, valeurs de ressenti encore en dur, pas de test sur l'enchaînement chute, victoire, menus.
- Reste, hors de `Match/` : les menus n'envoient pas `BSBoss`. Compétence boomerang du Fantassin non portée. Repères sans collision.
- À voir sur PC : compilation MSVC, exposition des repères, lisibilité à 60 ennemis, durée des chocs de la dépouille du Contremaître (donnés en part du clip, 2,4 s retenues).
- Plus de cartes de récompense « rare » : comme dans Godot, Faille, autel, convoi et boss ouvrent une offre épique.
## 2026-12-22 (nuit) — Unreal : règles pures du PvP Débordement (claude/nuit-1222-pvp-unreal → claude/project-thread-4xk2a2, PR 483)
- [Fait, PR 483 non fusionnée, JAMAIS compilé sur PC] Claude (tâche de nuit). Portage C++ de la logique pure du
  Débordement, dossier neuf `PvP/` : `BSDebordementRules` (zones, pli, Brèches, F-P9/F-P10, coque d'ouverture, verdicts,
  crans de pression, boss commun), `BSDebordementSends` (contenu des envois, recharges, accord d'un allié, cadeau, point
  d'arrivée, plafond de coups du Fanal), `BSPvpEconomy` (Rancune, prix et taille des envois, rattrapage),
  `BSPvpCombatRules` (dégâts entre héros, amorti par action, plafond par seconde, Ténacité, invulnérabilités).
  Réglages lus dans pvp.json, arena_debordement.json, arena_waves.json (`BSPvpConfig`, `FBSPvpJsonNumbers` côté moteur).
- Preuve : `unreal/tools/pvp_golden.gd` fait tourner les règles GODOT sur les vrais JSON et écrit 715 cas
  (`Private/PvP/Tests/BSPvpGodotGolden.h`) ; `BestSlayer.PvP.GodotGolden` les rejoue en C++ : 0 écart. Cloud : module
  `pvp` 8/8, tous modules 167/167 ; `check-engine.sh` (branche msfbyd) : 0 erreur sur PvP/. À relancer après tout
  changement de ces règles ou de ces JSON : `godot --headless --path . -s unreal/tools/pvp_golden.gd`.
- Piège : le budget des vagues est gardé en double (1,3 en float fait tomber 15 × s(5) = 21,5 à 21 au lieu de 22).
- ATTEND LE PC : compilation MSVC de `PvP/` (dont `BSPvpJsonNumbers.cpp`, seul fichier moteur) et
  `Automation RunTests BestSlayer.PvP`. Rien n'est branché dans Game/ : ni arène ni acteur PvP (étape suivante).

## 2026-12-22 — Unreal : Brèche accepte les modificateurs de coup reçu (branche claude/project-thread-r54s04 → claude/project-thread-4xk2a2, PR brouillon)

- Fait (`Hero/Breche/` seulement) : `AddHurtHook`, `RemoveHurtHook`, `SurviveLethalHit` sur `UBSBrecheComponent`, même contrat que `UBSRosterKitComponent` (objets, cartes : Égide, Second souffle, épines). Signaux `OnHeroHitAbsorbedBP` et `OnHeroDeathPreventedBP`, sans abonné pour l'instant.
- Règles de Godot (`hero_hurt.gd > on_damage`) : la jauge compte les dégâts passés ; en garde, un coup tout absorbé remplit quand même le stock ; une mort annulée ne donne ni stock ni douleur.
- Change même sans objet : une riposte reçue pendant le tick du kit attend la fin de ce tick, et `ReceiveEnemyHit` renvoie les dégâts après l'armure (0 pour une riposte en attente).
- Tests : `bash unreal/tools/cloud-tests/run.sh breche`. ATTEND LE PC : compilation MSVC et `BestSlayer.Breche.World.HurtHooksReachTheKit`.
- Reste : brancher les vrais objets et cartes sur Brèche (Match/ ou Items/).
- Hors de `Hero/Breche/`, une ligne : `BSMatchHeroRig::HandleBrecheHurt` filtre sur `bLanded` (coup tout absorbé hors garde : son et indicateur gardés, comme Godot).
- À savoir : une riposte différée est jugée avec l'état de fin de tick (bélier déjà fini = plus d'esquive), comme chez Sévère. Aucun ennemi C++ ne riposte dans le tick aujourd'hui.
- Relecture par un agent neuf : 7,5/10 avant corrections. Tous les défauts signalés sont corrigés sauf la ligne précédente ; pas renotée.
- Ajout pour le déroulé de partie : `AddStatModifier` et `RemoveStatSource` sur `UBSBrecheComponent` (cartes, niveaux, série, pactes ; pas les objets, déjà posés par `ApplyLootItem`). Test PC : `BestSlayer.Breche.World.StatModifiersReachTheBody`.

## 2026-12-22 — Unreal : journal des décisions de game design (branche claude/project-thread-v0j5bp → claude/project-thread-4xk2a2-cloud)

- `unreal/DECISIONS.md` fait foi quand Godot et le GDD divergent. Section 1 = corrections à coder (D-01 à D-07), dont le minuteur du Contremaître, rallumé par erreur en partie complète.
- CODÉ (D-01, D-02, D-03, D-05, D-07) : minuteur du Contremaître, rareté des offres de la Faille et du Convoi, croissants de Sévère, gel et secousse de Demain-9, contres adaptatifs du Contremaître (`Bosses/BSBossAdaptive`, `BSBossObserver`, module cloud `boss_adaptatif`). Restent D-04 (ennemis) et D-06 (niveaux en réserve).
- Hors dossiers neufs : `BSBossBase` (poids du tirage, commit isolé), `BSMatchHeroRig` (OnDodge), `BSMatchDirector` (SayNow, offres retenues), `BSProgressionSubsystem`.
- Cloud : 474/474, 245 fichiers moteur à 0 erreur. ATTEND LE PC : compilation MSVC et vérification en jeu (liste en section 1 du journal). Aucun test ne crée `ABSMatchDirector`.
- Relecture par un agent neuf : 7,5/10 avant corrections, pas renotée. Reste : Faille, Autel et Convoi s'ouvrent sous « RÉCOMPENSE DU BOSS ! », comme dans Godot.
- Mesure des croissants de Sévère : sonde temporaire sur le kit C++ au cloud, non conservée. Rien vu en jeu.
## 2026-12-23 (nuit) — Unreal : boss comparés au jeu Godot (claude/nuit-1223-boss-golden → claude/project-thread-4xk2a2-cloud, PR 498) [Fait, non fusionnée, JAMAIS compilée sur PC]

- Fait : 1 312 cas calculés par le VRAI jeu Godot sur les vrais bosses.json, refaits en C++ : préparation et récupération de chaque attaque des 4 boss (phases 1 à 3), dégâts, onde à sauter, seuil de déséquilibre en coop, minuteur de phase, coups dans le dos, phases des 4 boss (dégâts plafonnés aux seuils), jauge de déséquilibre (toutes les étiquettes, Étourdi, décroissance), attaques prêtes et poids des 4 boss sur 420 pas (portées, recharges, répétitions), armure à paliers du Contremaître, charge et saut du Contremaître, laser verrouillé de la Mère-Crachat, rouages du Grand Recycleur. Résultat : 0 écart.
- Fichiers neufs seulement : Private/Tests/Golden/BSBossGolden.h (généré), BSBossGoldenTest.cpp (BestSlayer.BossGolden.*), module cloud boss_golden, générateur unreal/tools/cloud-tests/modules/boss_golden.golden.gd + .tscn (scène et non « -s » : contremaitre.gd a besoin de l'autoload Audio). Régénérer : `godot --headless --path . unreal/tools/cloud-tests/modules/boss_golden.tscn`.
- Vérifié : `run.sh boss_golden` 5/5, tous les modules 470/470, check-engine 243 .cpp à 0 erreur ; le test a été vu échouer sur 3 valeurs faussées exprès (puis remises).
- Écarts relevés en lisant le code (non corrigés, hors de ce dossier) : (1) en coop, le boss Unreal garde les PV et le seuil de déséquilibre d'un seul héros (BSBossBase : FBSBossStagger(Common, 1, 0), pas de coop_health_mult ; Godot : × (1 + 1,0 × (N − 1)) pour les deux, bosses.json > coop) → pour le fil réseau et coop ; (2) le tirage des attaques passe par FRandomStream et non par le flux « boss » du GameRng porté : même loi de tirage, mais pas la même suite qu'en Godot pour une graine donnée.
- ATTEND LE PC : compiler, puis `Automation RunTests BestSlayer.BossGolden` (le PC lit bosses.json par le vrai lecteur Unreal, ce qui contrôle aussi le lecteur).
## 2026-12-23 — Unreal : Sévère, contrôle AAA tour 1, H02, H03, H04 (claude/project-thread-kamcbt → claude/project-thread-4xk2a2-cloud, PR brouillon)

- H02, H04 : `UBSMatchBody::DrawKit` (partie Sévère seulement) ne dessine plus les cônes du Sceau, les sphères des éclats ni celles des croissants quand le monde d'effets est là. Sans lui, ces formes reviennent.
- H03 : charge de l'Éventail visible. Début : braises dans la main (cadence et nombre de Godot). Prête : autant d'éclats de feu que l'Éventail en lancera (`FanShards`), serrés au-dessus de la main. Pleine : éventail ouvert qui bat, grande flamme, éclat. Annulée : retombée de braises. Réglages : `Data/vfx.json > severe_charge`.
- Écart avec Godot : l'éventail d'éclats est un ajout (Godot n'a que braises et flamme) ; la grande flamme part de la main, pas de 60 cm plus bas ; la main est à gauche du corps, côté opposé au viseur (caméra décalée à droite).
- Commun : `FBSVfxSim::Hold(FBSVfxTongue)`, flamme tenue une image, qui suit un point mobile.
- Preuve : `production/qa/evidence/unreal-severe-charge-2026-12-22/` (aperçu logiciel, PAS une capture Unreal ; colonnes : début, prête, vient d'être pleine, pleine tenue ; lignes : 2 éclats, départ de la salve, 5 éclats ; caméra de jeu, ennemi à 6 m). Refaire : `bash unreal/tools/vfx-preview/preview.sh <dossier> severe_charge 3`.
- Relecture par un agent neuf : 8/10 (H02 9,5 ; H03 7,5 ; H04 8,5). Ses défauts moyens sont corrigés ensuite, pas renotés.
- ATTEND LE PC : compilation MSVC ; place réelle de la main dans la pose d'incantation ; bloom, viseur et foule ; captures des trois critères.
- Suite du 23/12 (H18 à H22) : croissants au repos sans feu quand le vrai éclat est affiché ; éventail loin du viseur ; au départ, les éclats filent de la main vers l'avant ; formes provisoires gardées si le matériau lumineux manque (`ABSVfxWorld::ShowsFire`) ; charge perdue sans salve quand la partie finit ou que les cartes s'ouvrent (`UBSMatchHeroRig::AbandonCharge`). Relecture neuve : 7,5/10, remarques sur Sévère corrigées ensuite sauf une : le feu d'un croissant s'éteint net à son retour en orbite.
- Même défaut, PAS corrigé ici : clic tenu en fin de partie, Demain-9 et Brèche lancent encore leur coup chargé.

## 2026-12-23 — Unreal : deux écarts du contrôle AAA de Brèche, H15 et H17 (branche claude/project-thread-r54s04 → claude/project-thread-4xk2a2-cloud, PR brouillon)

- H15, H33 : le Bond du bélier laisse un appui au point de départ (`BSVfxRecipes::BrecheLeap`) : un front bas et mince ouvert dans le sens du saut, pierre et poussière derrière, sans écho, éclat ni lumière. Écart voulu avec Godot, qui joue l'onde des coups.
- H17 : la charge du Mur d'acier bat tous les 12 ticks, comme Godot (`ChargePulse`, ratio 0 à 1). Les éclats grossissent, montent et s'écartent avec la charge. Aucune lumière par battement (quota photosensible).
- H34 : ajout par rapport à Godot, le bord des remparts s'allume dès que la charge est prête, sursaute à « prête » et à « pleine », en améthyste puis blanc à pleine charge (`BrecheChargeEdge`, sursauts comptés dans le quota photosensible). Réglages : `unreal/BestSlayer/Data/vfx.json > breche_moves`.
- H36, preuves (rendu approché, pas une capture Unreal ; caméra de jeu, héros en mouvement, ennemi à 2,5 m) : `production/qa/evidence/unreal-breche-aaa-2026-12-23/`. À refaire : `bash unreal/tools/vfx-preview/preview.sh <dossier> breche_leap 2` et `breche_charge 1`.
- Aussi : charge perdue sans coup quand la partie finit ou que les cartes s'ouvrent (`AbandonCharge`, une ligne dans `BSMatchHeroRig`), comme Sévère. Reste Demain-9.
- Tests : `bash unreal/tools/cloud-tests/run.sh breche vfx`. ATTEND LE PC : compilation MSVC et regard en jeu (Bond à 11 m/s à travers son onde, charge en mêlée).
- Relecture par un agent neuf : 7/10 avant corrections, pas renotée.
## 2026-12-23 — Unreal : plus aucun coup qui part tout seul, main de Sévère, contrôle AAA H23 à H27 (claude/project-thread-kamcbt → claude/project-thread-4xk2a2-cloud, PR brouillon)

- H23, H24 (les quatre héros) : quand le jeu relâche le clic à la place du joueur (cartes, menu pause, fin de partie), la charge se perd sans coup : `UBSMatchHeroRig::AbandonCharge`, appelé par `ABSMatchPlayerController::ReleaseHero` et `UBSMenuSubsystem::TakeInput`. Il faut rappuyer pour recharger. Remplace la note « PAS corrigé ici » de l'entrée précédente.
- H27 : en fin de partie, `StandDown` (chaque kit) arrête coup, plongée, charge et ultime en préparation, et oublie les appuis en attente.
- Fantassin et Demain-9 traitent ces demandes au tick suivant (leurs événements d'avant le tick seraient effacés) ; Sévère et Brèche tout de suite.
- H25 : dans le clip de charge de Sévère, les deux bras sont échangés (`presentation.json > charge_pose`, `UBSClipAnimInstance::SetMirrorArms`), et le feu naît sur le vrai os de la main gauche (`ABSVfxWorld::SevereHand`, repli : `vfx.json > severe_charge > hand_*`).
- H26 : au départ, éclat dans la main, puis chaque éclat part de la main et rejoint sa vraie trajectoire en 1,5 m (`launch_join`). Seule l'image change, pas la zone qui touche.
- Écarts avec Godot : une charge tenue ne continue pas à travers la pause ; bras échangés dans le clip de charge.
- Tests : `*.Charge.AbandonThrowsNothing` et fin de partie pour les quatre héros. Cloud 531/531, check-engine 259 fichiers à 0 erreur (arbre fusionné avec -cloud 061ccdac).
- Preuve : `production/qa/evidence/unreal-severe-charge-2026-12-22/` (aperçu logiciel et modèle rendu dans Godot, PAS une capture Unreal).
- ATTEND LE PC : compilation MSVC ; pose de référence du squelette importé en T (le miroir en dépend) ; cartes, pause et fin de partie en pleine charge et en plein ultime, pour les quatre héros.
- Ultime annulé : nouveaux événements `UltCancel` (Fantassin) et `UltimateCancel` (Sévère), pour relâcher la pose et éteindre la couronne ou les lames.
- Relecture par un agent neuf : 7,5/10 (H23 9 ; H24 8,5 ; H25 8 ; H26 6,5 ; H27 6). Ses défauts de code sont corrigés ensuite, pas renotés. Restent : aucun geste où la main gauche s'abat vers l'avant (le clip de lancer part de la poitrine) ; menu pause et `BSMatchHeroRig` sans test automatique (acteurs Unreal).
- Relectures par des agents neufs : 7/10 (H15, H17), 6,5/10 au contrôle AAA, puis 6,5/10 sur H33, H34 et H36 ; ses remarques sont corrigées ensuite, pas renotées. Le branchement dans `ABSVfxWorld` n'a pas de test hors moteur.

## 2026-12-23 — Unreal : fin de partie, pause à l'entraînement, lancer de Sévère, contrôle AAA H37, H38, H40 (claude/project-thread-kamcbt → claude/project-thread-4xk2a2-cloud, PR brouillon)

- H37 : `StandDown` arrête aussi ce qui est déjà parti. Fantassin : lames et Tempête. Sévère : éclats, Couronne, seconde vague, bûchers, Sceau ; les croissants reviennent en orbite sans toucher (`FBSSevereCrescents::Recall`). À l'image : braises à la place d'une lame ou d'un éclat (`BladeFizzle`, `Fizzle`), flammes annoncées éteintes (`StandDown`).
- H38 : `UBSMatchHeroRig::ReleaseAttack` relâche aussi le clic d'un héros sans volant (salle d'entraînement).
- H40 : le clip du relâché part de son début avec un fondu de 0,16 s, la main gauche levée s'abat vers la cible (`presentation.json > charge_pose > release_lead_s, release_blend_s`). Le front de feu naît dans la main, descend et s'ouvre comme les éclats (`vfx.json > severe_charge > launch_blade_*, launch_flame_*`). Écart voulu avec Godot, qui entre dans ce clip bras déjà en croix.
- Commun : `FBSVfxTongue::Group`, groupe de flammes qu'on éteint ensemble sans leur donner la priorité des alertes ennemies ; la couronne de l'ultime l'utilise aussi.
- Tests : fin de partie avec lames, Tempête, éclats, Sceau, Couronne, bûcher et écho en cours. Pause : `BSMenuPauseWorldTest.cpp` (`BestSlayer.Menus.World.*`), qui ne tourne QUE sur le PC et appelle la prise de commandes du menu, pas l'ouverture de l'écran.
- Preuve : `production/qa/evidence/unreal-severe-charge-2026-12-22/` (`geste-lancer.png` : pose simulée dans Godot, dos et profil ; `charge-zoom.png` : aperçu logiciel). PAS une capture Unreal.
- Relecture par un agent neuf : 7/10. Corrigés ensuite, pas renotés : effets qui restaient, disparitions sèches, geste trop bref de dos, front en retard, bûcher non testé.
- H39 (touche de manette tenue pendant la pause ou les cartes) : hors de cette PR, la règle vient de la PR 506 (verrou de touche), posée au branchement par le fil d'intégration.
- ATTEND LE PC : compilation MSVC, les deux tests de pause, victoire en pleine salve, lancer vu en jeu. De dos, les mains passent devant le corps entre 0,1 et 0,3 s : un vrai clip de lancer ferait mieux.

## 2026-12-23 — Unreal : effets AAA, ennemis, reprises du contrôle qualité (claude/project-thread-4xk2a2-cloud, 32a9c4a0)
- Fusionnées : PR 517 (ennemis) et 493 (effets AAA). `run.sh` 684/684, `check-engine.sh` 348 .cpp, 0 erreur. JAMAIS compilé avec MSVC, rien vu en jeu.
- C08 : les orbes se renvoient sur tout l'arc du coup, à chaque tick actif (`FBSHeroCombat::OrbSector`). D-36 : la jauge de déséquilibre des boss lit l'étiquette du coup (`Bosses/BSBossHitTag.h`).
- C46 : un boss qui entre pendant un plan du héros rend la vue au héros. B25 : chaîne du Contremaître accrochée à l'os de la main. B28 : plus de cônes sur la sortie de terre. V25 : la flaque s'étale.
- B27 en partie : seules les cinq plus grosses pièces de l'Astrarique portent une ombre. Reste à préparer de vraies pièces statiques à l'import.
- ATTEND LE PC : `Automation RunTests BestSlayer.HeroSequence.World` (nouveau, C46) ; chaîne dans la main pendant toute la mort ; temps d'image à l'éclatement de l'Astrarique. Si MSVC refuse `GetBoneTransform(FName)` (`BSRecyclerShow.cpp`), prendre `GetSocketTransform` ; si `DSP/…` manque, ajouter `SignalProcessing` à `Build.cs`.
- Ce qui reste à réécrire, dossier par dossier : `unreal/RESTE-A-REECRIRE.md`.

## 2026-12-22 — Unreal : hub, forge en jeu et enchantement (branche claude/project-thread-m6mdkg → claude/project-thread-4xk2a2-cloud, PR brouillon)

- Fait : `Hub/` (forge en partie, enchantement, avis entre les vagues, onde d'entraînement, enchaînements de l'atelier), `UI/Menus/BSMenuHub*` (héros choisi, mannequin, historique rejouable, volumes et réglages appliqués dès l'entrée, manette du jeu). `BSMatchDirector` : `PressInteract` ouvre la forge, `Announce` public. Contrôle AAA : U15, U16, U17, U18, E16.
- Matières du hub : `Data/hub_materials.json` et `Data/hub_textures/` (CC0). `unreal/tools/arena/hub/build_hub.py` crée les instances de `M_ArenaPBR` ; ajouté à `matin.ps1` après `build_fonderie.py`. Sans elles, teintes unies.
- 2026-12-23 : des cartes en réserve ne ferment plus la forge ; Interagir réglé par le joueur ferme la forge (clavier, souris, molette, manette) ; consignes de l'atelier avec les vraies touches ; allée de vasques, enclume, armure, stèle gravée, nuit étoilée dans la Porte. Touches encore écrites en dur hors de ce lot : `BSTutorial::KeyName` et `BSTrainingDraw.cpp`.
- 2026-12-23, relecture 5 : repères d'enchaînement au hub (`Hub/BSHubComboCue`), noms des enchaînements au mannequin, feux animés, foyer de forge, fermeture douce de la forge, prix manquants sur les lignes.
- 2026-12-23, relecture 6 : nuit propre au hub (`Hub/BSHubNight`), lignes fermées sans prix, renfort sans effet refusé, annonce d'ouverture des mutations, flashs réduits respectés, Interagir referme les stations, arrivée du héros au vestiaire. Textes nouveaux écrits en dur (`fr.po` est commun avec Godot, hors de ce lot).
- 2026-12-23, relecture 7 (8/10) : forge gardée par « Suspendre et quitter » ; elle se referme si une vague part ; onde de Brèche au rythme de Godot ; draps du hub bleu ardoise. Reste sous AAA : meubles du hub en volumes simples (vrais modèles à faire), coop (la vague n'attend pas le joueur qui forge, l'invité n'a pas de forge).
- Aperçus sans Unreal : `BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus`, puis `unreal/tools/menu_previews.py <dossier> <sortie>` (écrans) ou `unreal/tools/hub_preview.py <dossier>/hub_scene.txt <image> mannequin` (hub, Python avec bpy).
- Essayer : `bs.Menu hub` (hub), `bs.Forge` ou `bs.Forge riche` (forge en partie).
- ATTEND LE PC : compilation MSVC, `matin.ps1` (matières), manette en main, sons, échange de héros sur place, forge ouverte pendant une vraie partie.
- Reste : titre de maîtrise (la méta n'est pas portée).
## 2026-12-23 — Unreal : cônes des Tanks et Tempête (E30, E36, E37, C42)
- Cône du Tank : voile et remplissage en un seul maillage, rampes dessinées d'un tenant, coins jamais relus. Mesuré hors moteur : 0,02 ms à plat, 0,13 ms au bord d'un socle, 0,09 ms devant un bloc (avant : 0,6 à 1,5 ms).
- Plusieurs Tanks : le prochain coup garde toute sa force, les autres s'effacent, les voiles ne s'additionnent plus (`BSEnemyFx::ShareCones`). Front rouge, moins vif.
- Tempête et Moulinet du Fantassin : étincelles vers le dehors, plus de gerbe blanche sur la tête.
- `enemy-fx-preview/preview.sh` se construit de nouveau. Images : `production/qa/evidence/unreal-integration-2026-12-23/`.
- ATTEND LE PC : temps d'image avec 60 ennemis dont 8 Tanks près d'un îlot ; rouge des cônes sous l'éclairage de l'arène.

## 2026-12-23 — Unreal : mort de l'Astrarique, vraies pièces (B27)
- `unreal/tools/glb_shatter_pieces.py` découpe les 21 pièces de l'Astrarique dans son GLB (37 285 triangles en tout, au lieu de 21 copies du boss entier). `prepare-models.ps1` la lance (modèle `astrarique_pieces` de `models.json`), `import_models.py` les importe, `BSBossRemains` les charge une par image pendant l'agonie et leur donne le matériau du boss. Sans elles, l'ancienne copie sert de repli.
- `check_models.py` vérifie que chaque pièce tombe dans sa boîte de `depouilles.json`.
- ATTEND LE PC : `prepare-models.ps1` puis `import_models.py` (dans `matin.ps1 -Retour`) ; à la mort de l'Astrarique, pièces à leur place au premier instant, pas d'image au-delà de 16,6 ms.

## 2026-12-23 — Unreal : sons n° 3 (PR 518) et accueil sans la forge (S33)
- PR 518 fusionnée : sons propres de la Mère-Crachat, du Soigneur et du Volant ; le renvoi d'une orbe est joué par l'orbe elle-même (`ABSEnemyProjectile::ReceiveHeroHit`), plus par les héros.
- S33 : l'accueil partage le monde de la partie ; l'ambiance et la réverbération de l'arène attendent que la partie commence (`FBSAudioRules::ArenaSounds`, `UBSAudioSubsystem::SoundArena`).
- ATTEND LE PC : relancer `import_audio.py` ; à l'accueil, seule la musique du menu ; au départ de la partie, la Fonderie monte en fondu.

## 2026-12-24 — Unreal : corps des ennemis comme dans Godot (R69, R70, R71)
- `Animation/BSEnemyBodyFx` (logique pure) : bascule et recul au coup (`hit_react`, `hit_common > recoil`, lourd = crit, renforcé ou `impact > heavy_tags`), quatre morts tirées par l'identifiant (`crowd_variety > death`, `death_styles`), trois variantes par type et ±5 % de taille (`looks`), sauf Élites. Lu par `BSAnimationData > AnimReadBody`, branché dans `BSModelPresenter` (modèle seul, capsule immobile).
- Ajouts Unreal : la dépouille tourne vers le coup en 0,1 s (`death > turn_in_s`) et la bascule en cours fond en 0,12 s (`settle_s`), au lieu de sauter.
- Tests : `bash unreal/tools/cloud-tests/run.sh corps` (golden écrit par le vrai Godot 4.7.2 via `modules/corps.golden.gd`). Planches Blender : `unreal/tools/body-preview/preview.sh`, images dans `production/qa/evidence/unreal-corps-ennemis-2026-12-24/`.
- ATTEND LE PC : relancer `setup_materials.py` (nouveau paramètre `RoughnessAdd` des maîtres, sinon la rugosité des variantes est sans effet) ; capture en jeu d'un coup léger, d'un finisher, des quatre morts et d'une vague mêlée vues de la caméra d'épaule.

## 2026-12-24 — Unreal : forge du Débordement, coop et effets réunis (PR 555, 546, 556)
- Une seule règle de partage du butin : `FBSRunProgression::LootHeroes()`. La coop y met les joueurs de la vague, le Débordement la taille d'équipe, par `ShareLootBy(...)` ; `LootParty` a disparu.
- `check-engine.sh` refuse une classe exportée qui garde un `TArray<TUniquePtr>` sans interdire sa copie (C2280 chez MSVC).
- Contrôle AAA : 7/10 pour les trois, plafond sans image d'Unreal. Ouverts : E100 à E103, H64, V97, R76, S46, U105 à U107.
- ATTEND LE PC : compilation MSVC ; relancer `build_fonderie.py` (sol du Débordement, sinon l'ancien décor sert) ; coop à deux PC, tombes, sons et effets d'un allié.
## 2026-12-24 (nuit) — Unreal : combat, héros, visée, événements et boss adaptatif comparés à Godot (claude/nuit-1224-combat-golden → claude/project-thread-4xk2a2-cloud) [Fait, non fusionnée, JAMAIS compilée sur PC]

Même méthode que la PR 498 : le jeu Godot calcule sur les vrais JSON, le C++ doit retrouver les mêmes nombres.
- Générateur : `unreal/tools/cloud-tests/modules/combat_golden.golden.gd`, lancé par `godot --headless --path . unreal/tools/cloud-tests/modules/combat_golden.tscn` ; écrit `Private/Tests/Golden/BSCombatGolden.h` (963 cas).
- Couvert : combat_math (dégâts F1, chaîne, durées d'attaque, recul, interruption, micro-pause), stat_formulas (armure, PV effectifs, dégâts attendus, PV max), jauge d'ultime des 4 héros (gains, tags, dégâts subis, consommer, remettre), visée (angles, direction, aide manette : choix de cible, ralenti, attraction, erreur), événements (fenêtres, autel, marchand, convoi, faille, 60 tirages par graine), boss adaptatifs (habitudes, oubli, profils, poids du Contremaître).
- Tests `BestSlayer.CombatGolden.*` (4) ; cloud : `bash unreal/tools/cloud-tests/run.sh combat_golden`.
- **Vrai écart trouvé et corrigé** : `BSCombatMath::ResolveDamage` calculait en float 32 bits ; aux arrondis pile sur ,5 il donnait 1 de moins que Godot (12,5 × crit 1,8 = 22 au lieu de 23 ; 7 × 0,75 × armure 50 = 3 au lieu de 4). Calcul et paramètres passés en double (appelants inchangés, float → double implicite). Seule modification hors fichiers neufs, avec `FMath::RoundToDouble` ajouté au faux CoreMinimal du cloud (fonction réelle d'UE).
- Vérifié : combat_golden 4/4 ; test vu en échec avec 3 valeurs falsifiées (1/4) puis restauré ; tous les modules cloud 848/848 ; check-engine 465 .cpp à 0 erreur.
- Reste sur PC : compiler (MSVC), lancer `Automation RunTests BestSlayer.CombatGolden`.

## 2026-12-25 (nuit) — Unreal : ressenti des coups, partie, relances, XP, ennemis et entrées comparés à Godot (claude/nuit-1225-ressenti-golden → claude/project-thread-4xk2a2-cloud) [Fait, non fusionnée, JAMAIS compilée sur PC]

Même méthode que les PR 498 et 542 : le jeu Godot calcule sur les vrais JSON, le C++ doit retrouver les mêmes nombres.
- Générateur : `unreal/tools/cloud-tests/modules/ressenti_golden.golden.gd`, lancé par `godot --headless --path . unreal/tools/cloud-tests/modules/ressenti_golden.tscn` ; écrit `Private/Tests/Golden/BSRessentiGolden.h` (1 065 cas : 418 fonctions pures, 647 pas de modèles à état).
- Couvert, jamais comparé jusqu'ici : arrêt sur image (budget glissant, prolongation), secousse d'écran (trauma, bruit, réglage), coup de caméra (enveloppe, le plus fort l'emporte), budget de lisibilité (niveaux 0 à 2, hystérésis), vibrations (impulsions, cumul) ; délais de réapparition solo et coop par difficulté (MatchServer réel), rage par mode, série, point de réapparition sûr ; réanimation (sauveteur, coups reçus, verrou de phase) ; courbe d'XP, paliers des gemmes, gain de niveaux, partage en coop ; bouclier du Tank, Pétard, crédit d'explosion, projection contre le décor ; courbes des entrées en scène.
- Tests `BestSlayer.RessentiGolden.*` (2) ; cloud : `bash unreal/tools/cloud-tests/run.sh ressenti_golden`.
- **Aucun écart réel.** Trois différences vues au premier passage venaient de cas tombant pile sur une égalité (45° exacts du bouclier, fin d'effet à la même milliseconde, coup de caméra de force égale) : float côté Unreal, double côté Godot ; le générateur évite désormais ces égalités. Le bouclier du Tank attend sa direction en centimètres (comme BSEnemyBase la donne).
- Vérifié : ressenti_golden 2/2 ; vu en échec avec 2 valeurs falsifiées (0/2) puis restauré ; tous les modules cloud 976/976 ; check-engine 517 .cpp à 0 erreur ; module rejoué aussi sur la tête de la PR 567 : 2/2.
- Reste sur PC : compiler (MSVC), lancer `Automation RunTests BestSlayer.RessentiGolden`. À surveiller : la PR 567 (corrections de l'audit) change l'arrêt sur image (paliers) et la secousse (axe du coup) ; leurs valeurs par défaut gardent le comportement Godot (vérifié : 2/2 sur sa tête) ; ses réglages propres à Unreal (`Data/reglages/`) ne sont pas lus par ce module.

## 2026-12-26 (nuit) — Unreal : musique, voix, plans des séquences, tutoriel et pertes réseau comparés à Godot (PR 574, claude/nuit-1226-golden → claude/project-thread-4xk2a2-cloud) [Fait, non fusionnée, JAMAIS compilée sur PC]

Même méthode que les PR 498, 542 et 569 : le jeu Godot calcule sur les vrais JSON, le C++ doit retrouver les mêmes nombres. Nouveau module cloud `ecoute_golden` (générateur `unreal/tools/cloud-tests/modules/ecoute_golden.golden.gd`, test `Private/Tests/Golden/BSEcouteGoldenTest.cpp`), 11 551 cas : music_model (intensité, couches, thèmes tournants des cartes, boss, fin, tempo, mesure, Débordement), audio_voice_model (limites, vol, doublons, ducking, atténuation), shot_rules (plans d'arrivée, de mort, de réapparition et de relève des quatre héros, complet, réduit et coop ; secousse, orbite, cible, raccord, allié dans le cadre), tutorial_model (checklist, exercice de la zone rouge, esquive) et loss_model (pertes simulées). Fichiers neufs seulement.
- **Aucun écart réel.** La musique est comparée avec les réglages de Godot, écrits dans `BSEcouteGolden.h` (`GodotMusic`), pas avec ceux propres à Unreal (`audio_cues.json > audio_overlay > music_score`, et sur la PR 567 tempos, gains et thèmes de fin `bs_*`) qui changent exprès le son.
- Vérifié : ecoute_golden 3/3 ; vu en échec avec des valeurs faussées (musique, plan, tutoriel, pertes : 0/3), puis restauré ; tous les modules cloud 979/979 ; check-engine 518 .cpp à 0 erreur ; rejoué sur la tête de la PR 567 : 20/20 avec le module tutoriel ; GdUnit4 (Godot non modifié) 4 306 cas, 0 échec.
- À savoir pour la PR 567 : sur sa tête, `BSTutorialModel.cpp` dépend de `BSKeyGlyph` et du dessin des menus ; le module seul ne se lie plus (`run.sh ecoute_golden`), il se lie avec `tutoriel` ou dans la suite complète. À l'intégration de la 567, ajouter à `ecoute_golden.txt` les fichiers du module tutoriel qu'elle ajoute.
- Reste sur PC : compiler (MSVC), lancer `Automation RunTests BestSlayer.EcouteGolden`.

## 2026-12-27 (nuit) — Unreal : modèles d'interface (HUD de combat, barre de boss, cartes, HUD du Débordement, écran de fin, indicateur de sauvegarde) comparés à Godot (claude/nuit-1227-golden → claude/project-thread-4xk2a2-cloud, PR 576) [Fait, Claude]

Même méthode que les PR 498, 542, 569 et 574 : le jeu Godot calcule, le C++ doit retrouver les mêmes nombres et les mêmes textes.

**Fait**
- `unreal/tools/cloud-tests/modules/interface_golden.golden.gd` (+ `.tscn`, `.txt`) écrit `Private/Tests/Golden/BSInterfaceGolden.h` : 8 524 cas (6 720 fonctions, 1 804 pas). Régénérer : `godot --headless --path . unreal/tools/cloud-tests/modules/interface_golden.tscn`.
- `BSInterfaceGoldenTest.cpp`, 3 tests `BestSlayer.InterfaceGolden.*` : HUD de combat (bande et chiffres de vie, traînée, pulsation, éclats, secondes de recharge, réglages bornés), barre de boss (marques de phase, remplissage d'entrée, romains), cartes (rareté, verrou anti-clic, stick dans la bande, pas à pas), HUD du Débordement (horloge, prochain envoi et voile d'attente, part du boss, curseur, motifs de refus, ligne de débordement, pastilles, repères des héros), écran de fin (titre qui tombe, flash d'or), indicateur de sauvegarde (pas à pas).
- **Un écart réel corrigé** : `FBSSaveNotice::Say` gardait un message fait de blancs (bandeau vide 5 s, qui retardait les vrais messages) ; Godot l'écarte (`strip_edges`). Test vu rouge avant la correction.
- Hors comparaison, exprès : placement des chiffres de dégâts (Unreal choisit au moindre coût avec plus de places, écart AAA V99) ; textes traduits du HUD (FBSMenuTexts côté Unreal) ; forge (textes).

**Vérifié** : module 3/3 ; 32 familles de valeurs faussées → 32 écarts vus ; tous les modules cloud 982/982 ; check-engine 519 .cpp, 0 erreur ; tête de la PR 567 : 3/3 avec la liste de sources de ses modules pvp, menus et core.

**À l'intégration de la PR 567** : `interface_golden.txt` reprend les sources (hors tests) de pvp.txt, menus.txt et core.txt ; la PR 567 en ajoute (BSHearth, BSKeyGlyph, Hud/…) : refaire la liste avec la même commande (en tête du fichier), sinon l'édition des liens échoue.

**Attend le PC** : `Automation RunTests BestSlayer.InterfaceGolden` (jamais compilé avec MSVC).

## 2026-12-30 (nuit) — Unreal : codes de graine, champ de graine, clips d'animation des ennemis et des boss, chiffres de dégâts comparés à Godot (claude/nuit-1230-golden → claude/project-thread-4xk2a2-cloud) [Fait, Claude]

Même méthode que les PR 498, 542, 569, 574 et 576 : le jeu Godot calcule, le C++ doit retrouver les mêmes résultats.

**Fait**
- `unreal/tools/cloud-tests/modules/lecture_golden.golden.gd` (+ `.tscn`, `.txt`) écrit `Private/Tests/Golden/BSLectureGolden.h` : 9 290 cas (7 785 fonctions, 1 505 pas). Régénérer : `godot --headless --path . unreal/tools/cloud-tests/modules/lecture_golden.tscn`.
- `BSLectureGoldenTest.cpp`, 3 tests `BestSlayer.LectureGolden.*` : codes de graine (encodage, lecture, codes recopiés de travers : minuscules, espaces, O/I/L, fautes, longueur) et champ de graine du lancement (mots libres, accents, émojis, bords) ; clips des ennemis et des boss (tous les états, vitesses, clips présents ou non), coups permis, cadence de course ; plafond et regroupement des chiffres de dégâts (pas à pas).
- **Écart réel corrigé (vu rouge, 26 cas)** : `BSMenuSeed::Parse` ne retirait aux bords que l'espace et la tabulation, et hachait le texte par unité de code. Un mot collé avec un retour à la ligne (« graine⏎ ») ou un mot accentué (« été », « Fantassin vs Sévère ») ouvrait donc une autre partie que sous Godot. Désormais : bords ≤ 32 retirés comme `strip_edges`, hachage par point de code Unicode (UTF-16 sous Unreal, UTF-8 au cloud).
- **Petit écart aligné (vu rouge, 252 cas)** : `BSClipRules::BossClip` renvoyait « » au lieu de « idle » pour un boss immobile au choix ou au repositionnement dont le modèle n'a pas de clip `idle`. Aucun effet visible (les deux animateurs ne jouent rien si le clip manque) ; le test `BossClipFollowsState` a été ajusté au comportement de Godot.

**Vérifié** : module 3/3 ; 9 familles de valeurs faussées → 9 écarts vus ; tous les modules cloud 985/985 ; check-engine 520 .cpp, 0 erreur ; tête de la PR 567 : lecture_golden, menus et animation 77/77.

**Attend le PC** : `Automation RunTests BestSlayer.LectureGolden` (jamais compilé avec MSVC) ; dans le jeu, taper « été » dans le champ de graine des deux versions doit donner la même partie.
