# PR 562 : dix écarts du Débordement, relecture (tête 6b9407b3, base f930d03a)

**Verdict : fusion conseillée.** Les dix écarts sont tenus dans le code. Aucun P0 ni P1. Quatre écarts nouveaux : 1 P2 (U111) et 3 P3 (H65 à E106). Seul U111 vient de cette PR, et il ne touche qu'un réglage de touche rare.

Méthode : diff lu en entier, comparé à Godot. **Rien n'a été vu dans Unreal : notes plafonnées à 7.** Tests relancés, tous verts : pvp 75/75, vagues_elites 25/25, hub_forge 22/22, fonderie 5/5, breche 39/39.

## Suivi

Chemins sous `unreal/BestSlayer/Source/BestSlayer/Private`.

| Écart | État | Preuve et critère d'origine |
|---|---|---|
| E100 (U111), explosion d'un envoi | **tenu** | `Enemies/BSEnemyBase.cpp:646`, `Blast` : `SparesFromBlast` saute les héros de l'envoyeur ; posé par `BSPvpHeroes::SpareSender` dans `SpawnMonster` (`PvP/BSPvpDirector.cpp:986`) quand `bSent` est vrai. Le test du critère (Rouge garde ses PV, Bleu en perd) existe : `PvP.World.ExplosionEpargneEnvoyeur`. Il demande le moteur : pas lancé ici. |
| E101 (H65), XP à deux | **tenu** | `PvP/BSPvpDirector.cpp:974` appelle `BSWaveSchedule::XpScale` avec la taille de l'équipe. Test : 1 seul, 0,625 à deux. |
| H64 (U112), « Acier résonant » | **tenu** | `WeighDuel` (`PvP/BSPvpDirector.cpp:662-665`) ajoute `ArmorPowerBonus()` de Brèche avant `PowerFactor`. Test : +0,2 donne le facteur de Godot. Vaut 0 pour les autres héros. |
| V97 (E106), couleur d'arrivée | **tenu dans le code**, capture à faire | `PvP/BSPvpDirector.cpp:837-850` : `Crest` puis `Tint` à la couleur relative de l'envoyeur, seulement pour les envois. `bNoPool` est lu : aucune marque sous le mini-boss. Il reste la capture d'une Meute adverse à côté d'une vague. |
| R76 (K5), vapeur et feux | **tenu dans le code**, capture à faire | `Quiets` et `CalmFonderie` (`PvP/BSPvpArenaActor.cpp:161`). Test sur le vrai plan : aucune vapeur à moins de 48 m, aucune flamme à moins de 34 m ; 16 vapeurs coupées et 2 gardées, 2 flammes coupées et 3 gardées. |
| E102 (K6), fosse | **tenu** | `Sees` remplace le signe de X dans la liste des héros visés et à l'apparition (`PvP/BSPvpDirector.cpp:377` et `:963`). Test en (3, 0) et (−3, 0). Le boss, sans fiche de monstre, voit toujours tout le monde. |
| S46 (K7), son du cadeau | **tenu** | `PvP/BSPvpDirector.cpp:891-897` lit `sound_gold` de `currencies.json` ; rien pour les Pétards. |
| U105, flèches de danger | **tenu** | `ThreatAt` (`PvP/BSPvpVitals.cpp:507`) s'arrête 34 px avant la forge. La plus grande flèche dépasse de 26 px. Test sur 64 directions, `DrawWorld` compris. |
| U106, achat au clic molette | **tenu**, voir U111 | `Buy` n'est plus appelé que par l'appui tenu (`PvP/BSPvpForgeBand.cpp:374-381`). Un chiffre choisit sa carte et annule l'appui en cours. |
| U107, touches du héros | **tenu** | `IsHeroKey` (`PvP/BSPvpForgeRules.cpp`, appelé en `PvP/BSPvpScreens.cpp:374`) lit les vrais réglages, AZERTY compris. Flèches, chiffres, croix et clic molette réglés sur le héros lui reviennent. |

## E100 en détail

- **Cadeau empoisonné** : ses Pétards portent `bSent` et l'envoyeur (`PvP/BSPvpMatch.cpp:1085-1092`), donc ils épargnent son équipe. Le cadeau qui saute seul ne blessait déjà que l'équipe visée.
- **`bHurtEnemies`** : inchangé, les monstres touchés restent les mêmes. Dans Godot, la même requête voit aussi les héros et les épargne : même résultat.
- **Réactions en chaîne** : chaque Pétard garde son propre envoyeur. Un Pétard de vague allumé par un envoi blesse tout le monde, comme dans Godot.
- **Sans envoyeur, solo et coop** : la fonction reste vide, la condition ne change rien. Un seul appel de `Blast` dans tout le jeu, celui du Pétard.
- **Éclat « Instable » du mini-boss** : il blesse les deux équipes, comme dans Godot.

## Achats et touches de la forge

- Aucune action de héros n'achète : Interagir ne peut pas partager sa touche avec un déplacement, un coup ou la caméra (`FindConflict` échange les touches).
- L'appui tenu pendant le verrou d'un achat compte dès la fin du verrou. Il ne ferme plus la forge s'il a été long. Aucun double achat trouvé.
- Un seul achat bloqué trouvé : U111.

## Nouveaux écarts

- [P2][certain] **U111 — Interagir réglé sur la molette : plus aucun achat au clavier** — le joueur ouvre la forge, choisit sa carte et ne peut rien acheter, alors que l'aide lui dit de tenir la molette. Avant cette PR, le clic molette et les chiffres le dépannaient. Preuve : `BSSettingsModel::CanServe` (`Core/BSSettingsModel.cpp:384`) accepte la molette pour Interagir ; `TakeForgeKey` (`PvP/BSPvpScreens.cpp:370-373`) exclut la molette de `bHand`, seul chemin vers l'appui tenu. Réglage rare. Godot : sans équivalent. Correction attendue : refuser la molette pour Interagir dans `CanServe`, comme pour « Relancer », avec reprise des réglages déjà enregistrés ; sinon une touche de secours affichée. Critère de réussite : quel que soit le réglage accepté, une carte payable s'achète, et l'aide montre la bonne touche.
- [P3][certain] **H65 — Un bouclier d'objet remplit quand même l'ultime** — un héros frappé par un adversaire gagne de la jauge pour des dégâts que son bouclier a absorbés. Déjà là avant la PR. Preuve : `UBSPvpHeroTag::Take` (`PvP/BSPvpHeroes.cpp:150`) ajoute `UltShareTaken` sur `Outcome.Damage` avant `ReceiveEnemyHit`, où le bouclier agit. Godot : `src/gameplay/player/hero_hurt.gd:288-305`, retire le bouclier puis compte la jauge. La jauge de l'attaquant est juste : Godot la compte avant le bouclier. Correction attendue : compter la part subie sur les dégâts passés après le bouclier. Critère de réussite : coup absorbé en entier, jauge de la victime inchangée.
- [P3][certain] **U112 — Entrée réglée sur le héros commande un envoi** — menu d'envois ouvert, un joueur qui a mis un coup ou un saut sur Entrée achète l'envoi choisi au lieu d'agir. Preuve : `TakeKey` (`PvP/BSPvpScreens.cpp:286`) teste `IsAccept` sans `IsHeroKey`, alors que V-68 annonce la même règle pour ce menu et ne cite que la croix comme exception. Déjà là avant la PR. Correction attendue : appliquer la même garde à Entrée, avec une autre touche de validation, ou écrire l'exception. Critère de réussite : Entrée réglée sur le saut, menu ouvert, le héros saute et la Rancune ne bouge pas.
- [P3][probable] **E106 — Un monstre sorti par le côté n'est jamais ramené** — s'il passe derrière un mur, il compte dans le débordement de sa moitié et retient sa vague sans pouvoir être tué. Déjà là avant la PR. Preuve : `ReadMonsters` (`PvP/BSPvpDirector.cpp:571`) ne regarde que la chute de 8 m sous le sol ; le solo Unreal a bien ce filet (`Waves/BSWaveDirector.cpp:656-679`). Godot : `wave_manager.gd:1628`, retour après 2 s dehors, actif en Débordement. Je n'ai pas trouvé de sortie réelle par un mur. Correction attendue : reprendre ce filet avec la taille de la cour du Débordement. Critère de réussite : monstre placé à 5 m derrière le mur, revenu dans sa moitié en moins de 3 s.

## Décisions nouvelles

- **V-67** : juste, sauf le cas U111, qu'elle ne mentionne pas.
- **V-68** : juste pour les flèches, chiffres et croix ; Entrée n'est pas couverte (U112).
- **V-69** : fidèle pour la couleur ; le signe flottant est un ajout, à juger sur capture en foule.
- **V-70** : fidèle pour les rayons. Elle va plus loin que Godot : les machines à braise de ce rayon passent aussi au charbon froid. Le haut-fourneau, plus loin, reste allumé.

## Points repris de la première comparaison

- **Garde de Sévère en duel : fidèle.** Attaque en dash vulnérable, début d'ultime borné, dégâts subis et armure comptés.
- **Garde du Fantassin en duel : fidèle.** Mêmes règles, et les premiers instants de l'Estoc chargé restent protégés.
- **Ultime et boucliers** : écart confirmé côté victime (H65).
- **Monstres hors de l'arène** : filet manquant confirmé (E106), sortie réelle non démontrée.

## Régressions

Aucune trouvée dans le solo ni en coop. Hors du PvP, la PR n'ajoute que `SparesFromBlast`, vide, et `Crest`, jamais appelé. Le son, la montée et la disparition des autres repères ne changent pas.

## Notes

- **Règles et duel : 7/10** (lu et testé hors moteur).
- **Forge et touches : 6,5/10** (lu et testé hors moteur). U111 et U112.
- **Arrivées d'envois : 6,5/10** (lu dans le code). Le signe n'a pas été vu en jeu.
- **Décor autour des Fanaux : 7/10** (lu et testé hors moteur).

## Non vérifié

- Compilation MSVC et tout rendu dans Unreal, dont le signe d'équipe à quatre envois ou plus et le remplacement des matières.
- `PvP.World.ExplosionEpargneEnvoyeur` : à lancer sur le PC.
- La matière `TubeCalme` n'existe qu'après `build_fonderie.py`. Sans elle, les néons ambre restent et le journal le signale.
- Partie en réseau : la couleur d'arrivée et l'épargne chez l'invité relèvent du fil réseau (U108).

## Suite : PR 564 (`bc61bd0b`), les quatre restes revérifiés

Diff lu en entier ; tests relancés : core 73/73, pvp 77/77, tutoriel 11/11, menus 27/27.

- **U111 tenu.** La molette est refusée pour Interagir, les anciens réglages sont repris, et Interagir garde toujours une touche au clavier (`BSSettingsModel.cpp`, `CanServe`, `SpareFor`, `ReadBindings`). Réglé sur B, il achète au lieu de fermer.
- **H65 tenu.** La jauge de la victime ne compte que les dégâts passés après les boucliers d'objets (`FBSPvpHurtMeter`) ; celle de l'attaquant reste sur le coup entier, comme Godot.
- **U112 tenu.** Si Entrée sert au héros, l'envoi se valide par une touche libre, affichée à l'écran.
- **E106 tenu.** Un monstre sorti de la cour depuis 2 s revient dans sa moitié, à une place libre.
- À voir en jeu : la touche de secours du menu d'envois et le retour du monstre, sans test automatique.
