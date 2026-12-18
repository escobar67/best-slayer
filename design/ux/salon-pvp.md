# Salon PvP « Débordement » : direction de la refonte (2026-12-18)

> **Statut : option A choisie par Juan David (2026-12-18, 16 h 46 UTC) et codée** (voir « Réalisation » en fin de
> page). Musique A en place, à confirmer à l'écoute. Écran visé : `src/ui/pvp_lobby_screen.gd` (salon 2v2
> ouvert depuis l'accueil). Rien ne change dans les règles : mêmes emplacements, mêmes bots « aléatoires », même
> `launch_requested(players, choices)`. Le HUD solo et les arènes ne sont pas touchés.

## Ce qui ne va pas aujourd'hui (retour de Juan David)

- Aucune sensation de combat : on règle un formulaire, on ne se prépare pas à se battre.
- Pas de musique épique.
- Écran trop simple : deux cadres, quatre cartes, deux boutons.
- Boutons et légende des touches laids (« Changer de héros », « Entrée », « Lancer », « Échap », « Retour ») : boîtes
  plates, pastilles blanches façon appli web.

Le défaut à éviter : un « salon façon LoL » (deux colonnes de portraits, un VS au centre, rouge contre bleu). C'est ce
que tout PvP fait, et le rouge est réservé au corps à corps dans ce jeu.

## Option A : « Veillée d'armes » (recommandée)

Le salon se passe **dans l'arène**, la nuit d'avant le combat. Caméra basse derrière mon équipe, au pied de mon Fanal
(froid, `#BCD0E6`), longue focale vers le Fanal adverse (cuivre, `#E8A25A`) qui paraît proche et menaçant. Mes deux
héros sont les vrais modèles 3D, de dos trois-quarts, face à l'ennemi. Les adversaires attendent dans la lueur de leur
Fanal ; un bot « aléatoire » reste une silhouette sombre jusqu'au lancement.

- Changer de héros : le modèle se retourne vers la caméra, effet de verrouillage (`hero_lock_fx.gd`), puis se remet face
  à l'ennemi. Bande de 5 bustes (4 héros + « ? ») sous le nom.
- Lancer : on **maintient** la touche (≈ 0,8 s). Une mèche de lumière froide court de mon Fanal vers le leur ; au bout,
  coup de cor, flash, la caméra plonge vers la fosse et l'écran de chargement prend le relais. Relâcher annule.
- Retour : simple invite en bas à droite, sans gros bouton.
- Touches : vraies touches dessinées (clavier) ou boutons de manette selon l'appareil utilisé.

Pourquoi : le Fanal est l'identité du mode (« défendez votre Fanal, détruisez celui d'en face ») ; le montrer avant la
partie donne l'enjeu sans texte. Les modèles 3D et l'arène existent déjà.

Coût : le plus élevé. Charger une version légère de l'arène dans le menu ; vérifier le temps d'ouverture.

## Option B : « Affiche de duel »

Écran 2D en deux moitiés déchirées en diagonale : la mienne froide, l'adverse cuivre, une fêlure de lumière entre les
deux. Quatre héros en pied (rendus 3D), grands noms en Cormorant, adversaires « aléatoires » en silhouettes avec « ? ».
Trois boutons en lame : « Héros », « Lancer la partie » (cuivre), « Retour ».

Pourquoi : plus lisible et moins coûteux. C'est la piste sûre, plus proche de ce qu'on voit ailleurs.

## Commun aux deux options

- **Musique** : vraie piste CC0, jamais générée. Proposée : « Epic Endgame Cinematic » (cynicmusic, OpenGameArt, CC0 ;
  chœurs féminins, cors, basses, 91 s). À écouter par Juan David avant intégration. Elle monte d'un cran pendant le
  maintien de « Lancer », coup de cor au lancement. Dans l'éditeur, la piste locale `hero_select.wav` reste possible.
- **Sons** : changement de héros, verrouillage, mèche, lancement : événements du système audio existant.
- **Polices** : Cormorant (noms, titre), Source Sans 3 (le reste). Couleurs d'équipe relatives de `pvp.json > colors`.
- Clavier, souris et manette ; toutes les animations passables ; textes ≥ 18 px.

Maquettes : `/mnt/project-files/salon-pvp/` (capture du jeu + calque d'interface ; ce n'est pas encore le jeu).

## Réalisation (option A, 2026-12-18)

- Décor : `src/ui/pvp/pvp_lobby_stage.gd` (vraie cour du Débordement dans un SubViewport, sans règle ni monstre).
  Caméra basse au pied de mon Fanal, visée sur le Fanal adverse derrière la herse de la fosse ; mes héros posent au
  premier plan, tournés vers la caméra (`turn_mine`), liseré cuivre venu d'en face (`rim_light`) ; les adversaires,
  petits, devant leur Fanal. Bot « aléatoire » : ombre plate au bord éclairé de la couleur d'équipe.
- Écart avec la maquette : les héros sont tournés vers la caméra (de dos, ils ne se lisaient pas), et le changement
  de héros fait un « pop » (échelle + éclat de lumière) au lieu de `hero_lock_fx.gd`.
- Interface : `pvp_lobby_screen.gd` (plaques sans cadre, chevrons et bustes au focus), `pvp_keycap.gd` (touches
  dessinées, clavier ou manette), `pvp_fuse.gd` (mèche). Réglages : `hud.json > pvp_menus > lobby` (dont `plates`,
  `stage`).
- Lancer : maintien `hold_s` (0,8 s) d'Entrée, de Start ou du clic ; relâcher fait retomber la mèche. Au bout : cor,
  flash (coupé en mode photosensible), herses qui s'enfoncent, caméra qui fonce (`dive`, coupée si cinématiques « off »).
- Sons : `audio.json > events > pvp_lobby_swap / pvp_lobby_fuse / pvp_lobby_horn` ; musique `music/pvp_lobby.ogg`
  (thème `pvp_lobby`, `main_menu.audio_menu_theme`) ; crédits dans `assets/audio/CREDITS.md`.
- Captures : `tools/qa/capture_salon_pvp.gd` → `production/qa/evidence/salon-pvp/`.
