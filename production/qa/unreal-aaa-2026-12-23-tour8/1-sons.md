# Relecture des sons, PR 518 (tête 886bfaeb)

**Personne n'a écouté ces sons.** Je n'ai fait que lire le code et mesurer les fichiers. Rien n'est compilé ni joué dans Unreal : la note est plafonnée à 7.

Tests relancés : `run.sh audio` 20/20 verts ; `check-engine.sh` 333 fichiers .cpp, 0 erreur, 0 alerte. Attention : la fusion des sons propres à Unreal (`ApplyOverlay`) n'est pas testée en C++. Le banc d'essai la refait en Python (`audio.fixture.sh:32-37`). Je l'ai relue ligne à ligne, elle est juste.

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/Private/`, sauf mention contraire.

## Verdict par numéro

| N° | Verdict | Preuve, jusqu'à la partie réelle |
|---|---|---|
| S19 | **tenu** | `Presentation/BSBossStage.cpp:361-368` : partie finie (`UBSMatchFeed::IsOver`), donc `Silence` à la place de `TickSaws`. Le sifflement s'éteint en 0,4 s et n'est pas relancé ; les crépitements partent de `TickSaws`, donc s'arrêtent aussi. Boss retiré sans mourir : `:174-178`. Les autres boucles s'éteignent (`Audio/BSAudioSubsystem.cpp:1198-1206`), toujours au rythme du ralenti (environ 2,5 s réelles). |
| S22 | **tenu** | Drapeau séparé `bSoundDeathPlayed` (`Presentation/BSModelPresenter.cpp:1213-1217`) ; `TickBoss` garde le sien et lance « death ». Ne concerne que le réglage de secours. |
| S23 | **tenu dans le code, effet à l'oreille douteux** | Les quatre appels existent : départ `Bosses/BSCrapaud.cpp:166`, chutes `:319`, verrou `:453`, crachat `:652`. Aucun doublon : les événements `BP_On…` n'ont pas d'abonné C++. Mais le verrou est couvert par la charge du laser (S30) et les chutes suivantes par la première (S31). |
| S24 | **tenu** | `Bosses/BSContremaitre.cpp:707`. L'état reste « Active », donc `PollBosses` ne rejoue pas : une annonce par charge, comme `contremaitre.gd:599`. |
| S25 | **tenu, avec un effet de bord** | `Presentation/BSBossStage.cpp:738, 811-815` : maximum, plus d'addition. Le même canal sert aux ennemis et aux objets : S32. |
| S26 | **tenu** | Refus en partie `Match/BSMatchDirector.cpp:135` (appelé en `:1307` et `:1317`), carte trop tôt `UI/BSOfferScreenWidget.cpp:139`, relance refusée `:269`, menus `UI/Menus/BSMenuSubsystem.cpp:893`, tutoriel et entraînement `Tutorial/BSTrainingController.cpp:414`. Bus Interface, délai de 0,25 s. Le délai est lu en temps réel, donc il marche en pause. Reste mineur : S35. |
| S27 | **tenu pour le hub** | `Audio/BSAudioSubsystem.cpp:154, 172-179, 213`. L'accueil, lui, garde le bruit de la forge : S33. |
| S28 | **ouvert** (annoncé comme tel) | `Audio/BSAudioSubsystem.cpp:425-431` : un son aux pieds du héros, quel que soit le nombre d'orbes. |
| S29 | **tenu** | `Audio/README.md:97` corrigé. |
| E27 | **partiel** | Les sons de récompense et la voix de la Mère-Crachat ont disparu ; voix, coups, morts et annonces existent et sont branchés en partie (`Enemies/BSEnemyBase.cpp:248` → `HandleEnemyPhase`, `BSEnemySpecials.cpp:434`). Le critère est une écoute en aveugle : elle n'a pas eu lieu. Les voix, coups et morts du Volant sont les prises du Faucheur accélérées (ressemblance 0,87 à 0,99 à hauteur égale, sauf les coups sourds, 0,63 à 0,88). Ceux du Soigneur viennent du Tireur et du Tank (0,66 à 0,99). |
| S08 | **ouvert** (annoncé comme tel) | `assets/audio/music` ne contient aucune piste en couches (`<thème>_0/1/2`) : la musique ne monte pas. |

## Régressions cherchées

- **Son joué deux fois** : aucun trouvé. Délai anti-doublon de 40 ms et délai du refus vérifiés.
- **Alerte vitale coupée** : non. Une alerte P1 n'est jamais volée par un autre son (`Audio/BSVoiceModel.cpp`, `StealCandidate`) ; seule une cinquième copie du même son coupe la plus ancienne, comme dans Godot. L'annonce du Soigneur passe de P1 à P2 : elle peut être coupée et n'a plus de volume plancher au loin. Choix acceptable, il n'attaque pas.
- **Voix volée** : fondu de 25 ms au lieu d'une coupure nette, c'est mieux. Quelques voix de plus dans le moteur pendant ce temps.
- **Boucles** : mort, pause, fin de partie, changement de boss : toutes s'arrêtent ou se figent dans le code. Les chutes différées sont figées en pause.
- **Fichiers** : les 29 fichiers neufs existent, sont tous cités, aucun nom faux dans la table ; `import_audio.py` lit bien `unreal/BestSlayer/Audio/sfx` et la table ajoutée. Pas testé dans l'éditeur.
- **Partie, tutoriel, entraînement** : même sous-système, mêmes sons.
- **Données Godot** : aucune touchée, tout le changement est sous `unreal/`.

## Mesures

« Niveau en jeu » = sonie du fichier (LUFS) + réglage de l'événement + bus. Tous les fichiers neufs sont en 48 kHz mono, finissent à zéro, sans décalage continu. Aucune boucle neuve.

| Son neuf | Durée | Crête | Niveau en jeu | Même famille |
|---|---|---|---|---|
| Refus | 0,36 s | −3 | −28,8 | choix de carte −28,7, validation −29,3 |
| Annonce Soigneur | 0,70 s | −7 | −25,0 | Tireur −24/−25,5, Fissureur −27,3, Pétard −32 |
| Soin | 0,74 s | −3,5 | −22,0 | ancien −30,6 |
| Voix Soigneur | 0,56 s | −1,7 | −28 | Tireur −32, Tank −21/−25 |
| Coups Soigneur (claque / masse) | 0,39 s | −1,3 | −27,5 à −30 / −32 à −34 | Tank −26 à −32 / −32 à −38 |
| Mort Soigneur | 1,48 s | **0,0** (n° 2) | −25/−26 | Tireur −26/−32, Tank −23/−25 |
| Annonce Volant | 0,33 s | −4,5 | −17,0 | Faucheur −17,3, Tank −18 |
| Voix Volant | 0,35 à 0,43 s | −1,5 | −29 | Faucheur −28/−31 |
| Coups Volant (claque / masse) | 0,19 s | −1,5 | −34 à −35,5 / −36 | Faucheur −32 à −37 / −33 à −35 |
| Mort Volant | 0,67 s | −1,6 | −28 | Faucheur −25/−28 |

Silence de tête : nul ou sous 10 ms, sauf voix 1 et 2 du Volant (33 et 36 ms, sans gravité). Les attaques des annonces durent moins de 15 ms.
Variantes : les prises diffèrent bien entre elles (0,01 à 0,43), mais les deux annonces du Volant ont le même spectre (0,99) : on entendra à peu près le même cri.

## Sons des boss : 6/10 (lu dans le code et mesuré)
Tous les appels manquants sont là, au bon moment, sans doublon, et la fin de partie est silencieuse.
Mais deux des sons ajoutés risquent de ne pas s'entendre, dont le seul qui dit quand sortir du laser.

- [P2][probable] S30. Verrou du laser couvert par la charge — le joueur a 0,8 s pour sortir du couloir et n'entendra sans doute pas le signal. Preuve : à 2,2 s, la charge (`bos_mere_crachat_windup_jet`, 3 s, −13 en jeu) joue encore à plein. Le verrou sort à −30 et passe sous la charge dans chaque octave de 60 Hz à 16 kHz, d'environ 18 à 28 dB au-dessus de 1 kHz. L'atténuation prévue ne baisse que les sons P4 et la musique, pas la charge (`Audio/BSAudioRules.cpp:262-271`). Godot : mêmes niveaux, donc même défaut. Correction attendue : relever le verrou dans `audio_overlay` (sans toucher Godot), le poser au-dessus des fréquences de la charge, ou baisser la charge au moment du verrou. Critère de réussite : verrou au moins 3 dB au-dessus de la charge dans une bande utile (2 à 8 kHz), et reconnu à l'écoute sans regarder.
- [P2][probable] S31. Salve du mortier : on entend un seul coup — cinq ou huit crachats tombent, un seul se distingue. Preuve : les suivants sortent à −18 dB au lieu de −9 (`Data/audio_cues.json:172-180`), avec les mêmes prises graves de 1,2 s (98 % sous 250 Hz) toutes les 45 ms. Dans mon mélange simulé, la salve de cinq n'ajoute que 2 dB au premier coup, contre 6,7 dB aux niveaux de Godot. Godot : `mere_crachat.gd:298`, même son plein pour chacun. L'intention (ne pas saturer) est bonne : aux niveaux de Godot la crête dépasse 1,0. Correction attendue : pour les suivants, une prise plus courte et plus claire (éclaboussure de 0,3 s, 500 Hz à 3 kHz), vers −13 dB. Critère de réussite : on compte les impacts à l'oreille, sans saturation.
- [P3][certain] S32. Secousses des ennemis et des objets devenues un plancher — deux Pétards qui explosent ensemble ne secouent plus que comme un. Preuve : `HandleFelt` (`Presentation/BSBossStage.cpp:735-738`) reçoit aussi `Enemies/BSEnemyCues.cpp:30` et `Items/BSHeroItemsComponent.cpp:515`, plus seulement les boss. Godot : ces chocs passent par `add_shake` (`feedback_service.gd:607-615`), qui additionne ; seuls les impacts de boss utilisent le plancher. Régression de ce lot. Correction attendue : plancher pour les seuls impacts de boss, addition pour les autres. Critère de réussite : trois pilons donnent trois secousses égales ; deux explosions proches secouent plus qu'une.

Ce qui est déjà bon : annonce de la seconde charge ; silence complet du Recycleur en fin de partie ; aucun doublon avec l'animation.

## Sons des ennemis : 6/10 (lu dans le code et mesuré)
Le Soigneur ne sonne plus comme une récompense, le Volant n'emprunte plus la voix d'un boss, et les niveaux sont dans la bonne famille.
Mais voix, coups et morts restent des prises d'autres ennemis transposées, et la voix du Soigneur est presque toute en dessous de 250 Hz.

- [P2][probable] S34. Voix et mort du Soigneur trop graves — sur un portable ou une petite enceinte, le joueur n'entend presque rien. Preuve : 87 à 97 % de l'énergie sous 250 Hz pour `ue_soigneur_voc_1..3` et 95-96 % pour les morts ; au-dessus de 2 kHz, la voix est à −82 dB. Le soin lui-même est correct (62-65 % entre 300 Hz et 3 kHz). Correction attendue : ajouter une couche de 400 Hz à 2 kHz (râle, souffle). Critère de réussite : au moins 30 % d'énergie entre 300 Hz et 3 kHz, voix reconnue sur haut-parleurs de portable.
- [P3][certain] S36. Mort n° 2 du Soigneur écrêtée — léger grésillement possible. Preuve : `ue_soigneur_death_2.wav`, 47 échantillons au maximum, crête à 0,0 dB. Le limiteur de `unreal/tools/derive_sounds.sh` (fonction `lufs`) passe avant un filtre qui refait monter la crête. Correction attendue : filtre avant limiteur, puis régénérer. Critère de réussite : crête à −1 dB ou moins, zéro échantillon au maximum sur les 29 fichiers.
- [P3][certain pour les mesures, probable pour la gêne] S37. Hiérarchie du Soigneur à l'envers de ce qui est annoncé — un soin, qui ne menace pas, passe devant des annonces d'attaque. Preuve : le soin sort à −22, plus fort que le Tireur (−24/−25,5) et le Fissureur (−27) ; l'annonce de soin à −25 dépasse le Fissureur et le Pétard (−32), alors que la note de `Data/audio_cues.json:93-100` la dit « sous toutes les annonces d'attaque ». Correction attendue : soin vers −26, annonce vers −28, ou corriger la note si c'est voulu après écoute. Critère de réussite : dans une vague mixte, l'annonce du Fissureur s'entend pendant un soin.

Ce qui est déjà bon : annonce du Volant nette (2 ms d'attaque) et au niveau du Faucheur ; fins propres ; prises différentes entre elles.

## Interface sonore : 7/10 (lu dans le code et mesuré)
Un seul « non », court, au même niveau que le choix d'une carte, réglé par le curseur Interface, sans empilement.
Plafond atteint : rien n'a été entendu.

- [P3][certain] S33. L'accueil entend la forge — le grondement de la Fonderie tourne sous la musique du menu. Preuve : l'accueil s'ouvre dans `BSMatchGameMode` (`Config/DefaultEngine.ini:5`, `UI/Menus/BSMenuTravel.cpp:55-58`), or le silence n'est prévu que pour `ABSMenuHubGameMode` (`Audio/BSAudioSubsystem.cpp:154, 172-175`). Ancien défaut, non couvert par S27. Godot : l'accueil est une scène à part (`project.godot:15`), l'ambiance ne démarre qu'avec les vagues (`wave_manager.gd:206`). Correction attendue : lancer l'ambiance quand la partie est vivante (`Feed->IsLive()`). Critère de réussite : accueil avec sa seule musique, ambiance au début de la partie.
- [P3][certain] S35. Relance demandée trop tôt : toujours muette — sur l'écran des cartes verrouillé, choisir une carte dit « non », demander une relance ne dit rien. Preuve : `UI/BSOfferScreenWidget.cpp:259-263`. Correction attendue : même refus qu'en `:139`. Critère de réussite : même « non » pour les deux gestes.

Ce qui est déjà bon : refus distinct de la validation ; audible en pause ; identique au menu, en partie et à l'entraînement.

## Fusion
**Bloquant : non.** Aucun P0 ni P1. À corriger de préférence avant : S32 (seule régression de ce lot) et S36 (un fichier). À écouter en premier sur le PC : le verrou du laser (S30), la salve du mortier (S31), le soin dans une vague pleine (S34, S37).
