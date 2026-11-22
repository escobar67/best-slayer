# Multijoueur : déployer l'alpha coop gratuitement

> **Statut** : procédure de release, rédigée par Claude le 2026-11-22 (branche `claude/2026-11-22-deploiement-alpha-coop`,
> partie de `main` à `f819056`). Elle met en œuvre l'étape E29 du plan (`plan-de-realisation.md`, J3) et son protocole
> de test (section 5.3). **Aucune décision de jeu n'est prise ici.**
>
> **État au 2026-11-22 (nuit)** : la version **0.2.0 build 4** (données v41, protocole réseau 4) répond aux retours du
> premier test entre amis : pause entre les vagues plus longue en coop (elle attend les joueurs à la forge, au Marchand
> ou devant une offre), « Rejouer ensemble » (retour au salon sans reconnecter), musique de test à côté de l'exe. Elle
> est construite et vérifiée dans la VM de Claude, **exe Windows compris** (lancé sous Wine, § 1 bis). C'est une
> **build de test** : son zip contient `musique-test.mp3` (morceau sous droits), à ne publier que sur la page itch.io
> « Restricted ». Une build 1, 2, 3 et 4 ne peuvent pas jouer ensemble (« Refusé : version du jeu différente »).
> Build 3 (avant) : éliminations par joueur ; build 2 : contours à la couleur du joueur, retour après un plantage,
> marques de Rouille et mutateurs chez l'invité.
> La GitHub Release et la page itch.io restent **à faire par Juan David**. La session de Claude n'a pas le droit de
> créer une release : GitHub répond « Creating, editing, or deleting releases is not permitted for this session type »
> (HTTP 403). itch.io n'est pas joignable depuis la VM.

## 1. Ce qui est prêt

| Fichier (dans `build/`, ignoré par Git) | Taille | SHA-256 |
|---|---|---|
| `BestSlayer-alpha-0.2.0-b4-musique-test-windows.zip` (exe Windows 64 bits, pck intégré, `README-testeurs.txt` en CRLF, `musique-test.mp3`) | 169 138 416 o (exe : 404 Mo) | `903b9581e85d6e2988d459ca8dc42b0a77a40b8a151d075b3e258566fec465be` |
| `BestSlayer-alpha-0.2.0-b4-musique-test-linux.zip` (même jeu, Linux x86_64) | 159 175 796 o | `07bacaa960ec14bbc729b87e004959e868fc875061fefeb9abc58974633a1e65` |
| `SHA256SUMS.txt`, `notes-github.md` (texte de la release) | — | — |

Chaque construction change les dates internes du zip, donc son SHA-256 change aussi : les empreintes ci-dessus sont
celles du build vérifié le 2026-11-22 à 20 h 09 (`build_alpha.sh --verif --musique-test`). Avant d'envoyer un zip, comparez-le à `build/SHA256SUMS.txt` :
`publish_itch.sh` le fait tout seul.

Ce qui a été vérifié avant publication (`tools/release/build_alpha.sh --verif`) :
- **Exports sans erreur** des presets « Windows Desktop » et « Linux ». L'exe porte la version 0.2.0.3 et le nom
  « Best Slayer (alpha testeurs) » (Propriétés > Détails).
- **Contenu du pck** (`tools/release/check_pck.py`) : présents, le manifeste et les 24 fichiers de données (dont
  `net.json` et `alpha.json`, identiques au dépôt), `fr.po` et les 24 scripts de `src/net/`. Absents : `tests/`,
  `tools/`, `production/`, `design/`, `docs/`, `addons/gdUnit4/`, la musique sous droits
  `assets/audio/music/_local/` et les sources brutes `assets/models/characters/source/`, qu'aucune scène ni aucun
  script ne charge.
  Avant le 2026-11-22, le filtre d'export embarquait les deux derniers dossiers (dont `override.mp3`, 6 Mo). Leur
  exclusion fait passer le pck de 587 à 295 Mo.
- **Réseau, export debug** du preset Linux (même pck ; la sonde NETPROBE n'existe qu'en debug) :
  `tools/net/run_two.sh connect 10` et `match 30` avec `GODOT_BIN=build/verif/BestSlayer-debug.x86_64`. Les deux
  donnent OK : invité accepté, mêmes héros, 29 empreintes identiques sur 29, 60 ennemis de charge plus le
  Contremaître, 24 ko/s descendants.
- **Réseau, build release distribué** (`tools/release/smoke_net_release.py build/BestSlayer.x86_64 40`) : un vrai hôte
  et un vrai invité, l'invité passant par un relais UDP qui compte le trafic. La partie démarre vers 5 s, puis le
  trafic de partie reste stable (≈ 70 paquets/s montants, ≈ 50 descendants). Le journal réseau de chaque profil donne
  33 empreintes identiques et 0 différente, et 19 éliminations. Ce journal, `user://logs/net_host_…` ou
  `net_guest_…`, est aussi écrit en release.
- **Retour après un plantage, vrais processus** (`tools/net/rejoin_after_crash.py 15 10`) : l'invité est tué
  (SIGKILL) en pleine partie, relancé 10 s après que l'hôte a vu la coupure, avec le même profil. Il reprend
  l'emplacement 2 avec son héros (Brèche, même relancé avec un autre héros au menu), recharge l'arène et joue :
  29 empreintes identiques sur 29, aucune erreur de script.
- **Build 4** : « Rejouer ensemble » avec deux vrais processus (`tools/net/run_two.sh replay 15` : défaite, « Rejouer »,
  salon, invité prêt, seconde partie sans nouvelle connexion : OK) ; reconnexion (`reconnect 40` : 33 / 0) ; exe
  Windows sous Wine en hôte contre un invité Linux (33 empreintes identiques, 0 différente) ; musique posée à côté de
  l'exécutable chargée et jouée (257 s, lecture en cours), le pck n'en contient rien (`check_pck.py`).
- **Non vérifié ici** : l'exe sous un VRAI Windows (seulement sous Wine, § 1 bis), l'UPnP d'une vraie box, Tailscale
  et le pare-feu Windows. Le premier vrai test est la séance « connexion seule » (§ 7).

## 1 bis. L'exe Windows contrôlé sous Wine (2026-11-22)

La VM de Claude n'a pas de Windows : l'exe exporté y est lancé sous **Wine 9.0** (paquet `wine64` d'Ubuntu), par
`tools/release/wine_run.sh`, qui s'utilise comme un binaire.

| Contrôle | Résultat |
|---|---|
| `tools/release/wine_run.sh --headless --version` | `4.7.2.stable.official.ed1daf0bf` |
| Avec écran (Xvfb, rendu OpenGL logiciel) : accueil, salon « Coop en ligne : hôte », partie lancée | Captures `production/qa/evidence/windows-wine-menu-2026-11-22.png`, `windows-wine-salon-hote-2026-11-22.png`, `windows-wine-partie-2026-11-22.png` |
| Réseau : hôte Windows, invité Linux (`smoke_net_release.py tools/release/wine_run.sh 45 --guest=build/BestSlayer.x86_64 --startup=15`) | OK : 34 empreintes identiques, 0 différente |
| Réseau : hôte Linux, invité Windows (`smoke_net_release.py build/BestSlayer.x86_64 45 --guest=tools/release/wine_run.sh`) | OK : 34 / 0 |
| Réseau : hôte et invité Windows (`smoke_net_release.py tools/release/wine_run.sh 45 --startup=15`) | OK : 33 / 0 (et 51 / 0 sur 60 s avec la build 1) |
| Build 3 : hôte Windows, invité Linux | OK : 34 / 0 |

Trois réglages de `wine_run.sh`, chacun pour un problème constaté :
- **Environnement vidé** (`env -i`) : avec l'environnement complet de la session, Wine 9.0 s'arrête avant le jeu
  (« free(): invalid pointer » dans `ntdll.so`).
- **`dinput8` désactivé** (`WINEDLLOVERRIDES=dinput8=d`) : au démarrage, le moteur officiel 4.7.2 modifie la table
  d'imports de `dinput8.dll` ; le second `VirtualProtect` (ancien droit NULL) lève une violation d'accès sous Wine 9.0,
  là où Windows renvoie une simple erreur. Conséquence sous Wine seulement : pas de manette DirectInput.
- **Un préfixe Wine par profil**, recopié en liens durs d'un modèle : `user://` est dans le préfixe
  (`AppData/Roaming/Godot/app_userdata/BestSlayer`), donc deux postes ont deux profils.

Ce que Wine ne prouve pas : le rendu D3D12 par défaut sous Windows (ici OpenGL logiciel), le pare-feu, SmartScreen,
l'UPnP. Le Forward+ du jeu a été vérifié à part sous Vulkan logiciel (capture
`production/qa/evidence/coop-contours-forward-2026-11-22.png`).

## 2. Les voies gratuites comparées

| Voie | Accès des amis | Mises à jour | Limites | Usage retenu |
|---|---|---|---|---|
| **GitHub Release** (pré-version) sur `escobar67/best-slayer` | **Aucun** : le dépôt est privé. Il faudrait les ajouter comme collaborateurs, ce qui leur ouvre aussi le code source. | Une release par build, avec le tag `alpha-<version>-b<build>` | 2 Go par fichier ; Juan David télécharge le zip puis l'envoie lui-même | **Archive** de chaque build distribué (le zip exact, son SHA-256, le commit) |
| **itch.io, page « Restricted »** avec mot de passe | Un lien et un mot de passe ; téléchargement direct, sans compte pour les amis | `publish_itch.sh` (butler) : un envoi par build ; butler n'envoie que les différences | Compte gratuit et page à créer une fois ; itch.io affiche « Windows » d'après le nom du canal | **Distribution aux amis** (recommandée) |
| **Lien direct de fichier** (Google Drive, OneDrive, WeTransfer) | Un lien | Un nouveau lien à chaque build | Pas d'historique ; avertissement « impossible d'analyser ce fichier » au-delà d'environ 100 Mo sur Drive ; WeTransfer expire | Dépannage (itch.io en panne, ami pressé) |
| **Steam** (plus tard) | Clés Steam ou playtest | Automatiques | **100 $** par jeu (Steam Direct), page à faire valider | Après l'alpha ; le relais Steam supprime aussi les soucis de NAT (`technique.md`, J4) |

**Ce qui a été tenté depuis la session cloud (2026-11-22)** : aucune voie ne permet d'y mettre le zip en ligne.
- GitHub Release : refusée à ce type de session (HTTP 403).
- itch.io : `broth.itch.zone` (butler) est bloqué par le proxy.
- Google Drive : envoi limité à 10 Mo depuis la session (le zip en fait 163) ; le partage du dossier par lien a été
  refusé à la session (il reste à faire par Juan David).
- Page claude.ai (Artifact) : elle ne sert pas d'archive `.zip`, sous aucun type.

Ce qui est en place : le zip **0.2.0 b4 (build de test) remis dans la conversation** et une **page du jeu pour les amis** publiée sur
claude.ai (« Best Slayer alpha coop », privée tant que Juan David ne la partage pas, menu Partager de la page) :
version, SHA-256, installation, coop pas à pas, couleurs des joueurs, retour après plantage, formulaire de bug. Source :
`tools/release/page_alpha/`.

**Décision de Juan David (2026-11-22)** : pas de dossier Drive ; secours par **WeTransfer** (gratuit, lien qui expire :
les amis le téléchargent tout de suite). **Page itch.io créée par Juan David le 2026-11-22 :
https://stater67.itch.io/best-slayer** (`ITCH_USER=stater67`). Elle n'est pas lisible depuis la session cloud
(attendu pour une page Restricted) : la vérification se fait dans une fenêtre privée (§ 4, « Par le site »).

## 3. itch.io : étapes à faire une seule fois (Juan David, environ 15 min)

1. **Compte gratuit** : https://itch.io/register. Le nom d'utilisateur choisi devient `ITCH_USER` et donne l'adresse
   `https://<utilisateur>.itch.io`.
2. **Page du jeu** : https://itch.io/game/new
   - *Title* : `Best Slayer`. *Project URL* : `best-slayer` (sinon, donner `ITCH_GAME=<adresse>` au script).
   - *Kind of project* : **Downloadable**. *Classification* : **Games**. *Pricing* : **No payments**.
   - *Uploads* : **Upload files**, le zip Windows, case **Windows** cochée sous le fichier (ou rien, si butler s'en
     charge, § 4).
   - *Description* : le texte du § 5.
   - *Visibility & access* : **Restricted**, puis cocher **« Also allow a password to view page »** et choisir le mot
     de passe : c'est lui que vous donnerez aux amis avec le lien (libellé de la documentation d'itch.io,
     https://itch.io/docs/creators/access-control).
   - **Save**. La page reste invisible du public et des moteurs de recherche.
3. **Clé API** : https://itch.io/user/settings/api-keys > *Generate new API key*. Gardez-la secrète, dans un
   gestionnaire de mots de passe. Ne la mettez **jamais** dans un fichier du dépôt ni dans un message.

## 4. Publier une version

### Par le site (le plus simple, sans outil)

Sur `https://itch.io/dashboard` > la page du jeu > **Edit game** > **Uploads** : **Upload files**, choisir
`BestSlayer-alpha-0.2.0-b4-musique-test-windows.zip` (build de test, page Restricted seulement), puis cocher **Windows** sous le fichier (c'est ce qui affiche le bon système
et le bouton de téléchargement). Supprimer le zip de la version précédente (corbeille à côté du fichier). **Save**.

**Zip à publier** : celui que Claude a construit et vérifié dans `build/` (il vous l'envoie, comme pour la 0.1.0 b2),
ou celui que vous reconstruisez sur votre PC avec `tools/release/build_alpha.sh`. Ce script demande Git Bash, Python 3
et les modèles d'export 4.7.2, installés dans l'éditeur par *Éditeur > Gérer les modèles d'export*.

### Par butler (pour les versions suivantes : n'envoie que les différences)

Dans Git Bash, depuis le dossier du projet (le zip dans `build/`, sinon `ITCH_ZIP=<chemin du zip>`) :

```bash
read -rs BUTLER_API_KEY && export BUTLER_API_KEY     # coller la clé puis Entrée : rien ne s'affiche
ITCH_USER=<utilisateur> tools/release/publish_itch.sh --dry-run   # vérifie le zip, son SHA-256 et la cible
ITCH_USER=<utilisateur> tools/release/publish_itch.sh
```

Build de test avec la musique (`build_alpha.sh --musique-test`) : `ITCH_ZIP=build/BestSlayer-alpha-0.2.0-b4-musique-test-windows.zip`
et l'option `--avec-musique-test`, sans laquelle le script refuse un zip qui contient le morceau sous droits.

Le script télécharge butler depuis le site officiel (`broth.itch.zone`), puis envoie
`build/BestSlayer-alpha-0.2.0-b4-windows.zip` vers `<utilisateur>/best-slayer:windows-alpha` avec la version
`0.2.0-b4`. Ensuite, ouvrez `https://<utilisateur>.itch.io/best-slayer` dans une fenêtre privée, saisissez le mot de
passe et téléchargez le zip : il doit porter la version 0.2.0-b4. Enfin, envoyez **le lien et le mot de passe** aux
amis.

### GitHub Release (archive privée)

Après la fusion de la branche dans `main`, sur https://github.com/escobar67/best-slayer/releases/new :
1. *Choose a tag* : `alpha-0.2.0-b4` (*Create new tag on publish*), *Target* : `main`, c'est-à-dire le commit qui
   contient `alpha.json` 0.2.0 b4.
2. *Title* : `Best Slayer alpha coop 0.2.0 (build 4)`. *Description* : le contenu de `build/notes-github.md`.
3. Glissez les deux zips, cochez **Set as a pre-release**, puis *Publish release*.

Avec `gh` installé et connecté, la même chose tient en une commande :

```bash
gh release create alpha-0.2.0-b4 --repo escobar67/best-slayer --prerelease --target main \
  --title "Best Slayer alpha coop 0.2.0 (build 4)" --notes-file build/notes-github.md \
  build/BestSlayer-alpha-0.2.0-b4-windows.zip build/BestSlayer-alpha-0.2.0-b4-linux.zip
```

**Partage** : le dépôt est privé, donc les amis ne voient pas la release. Donnez-leur le lien itch.io. À défaut,
téléchargez le zip depuis la release et envoyez-le (lien Google Drive ou OneDrive).

## 5. Texte de la page itch.io

> **Best Slayer, alpha coop (accès réservé)**
>
> Un rogue-like d'action à la troisième personne : une arène, des vagues de machines, et quatre héros qui ne
> demandaient rien à personne. Chaque niveau vous propose des objets qui changent votre façon de frapper. Facile à
> prendre en main, beaucoup moins facile à survivre.
>
> **Coop en ligne de 2 à 4 joueurs** : un hôte héberge, ses amis le rejoignent avec son adresse.
>
> C'est une alpha : ça casse parfois. Justement, dites-nous où.
>
> **Installer** : téléchargez le zip, clic droit > « Extraire tout », lancez `BestSlayer.exe`. La notice
> `README-testeurs.txt` explique la coop pas à pas (pare-feu, box, Tailscale).
> **Tout le monde doit avoir la même version.** Un bug ? Bouton « Signaler un bug » sur l'écran titre.

## 6. Refaire une version

1. Partir de `main` à jour (`AGENTS.md` § 1), sur une branche `claude/<date>-version-<x>`.
2. Dans `assets/data/alpha.json`, ajouter 1 à `build`. Pour une nouvelle étape visible (exemple : 0.3.0 = PVP),
   monter `version` et remettre `build` à 1. Ne toucher `data_manifest.json > data_version` que si des données de jeu
   changent : alors +1, et le test épinglé `tests/integration/match_server_test.gd` suit.
3. `tools/release/build_alpha.sh --verif` (environ 2 min 30 ; `--musique-test` pour une build de test entre amis, avec
   `musique-test.mp3` à côté de l'exe, zips suffixés `-musique-test` ; jamais pour une build publique) : il exporte les deux presets en release, contrôle les
   deux pck, crée les zips, `SHA256SUMS.txt` et `notes-github.md`. Il lance ensuite le harnais réseau sur l'export debug
   et le contrôle réseau du build release. Il doit se terminer sans « ÉCHEC ». Il recopie aussi `version.build` dans les
   propriétés de l'exe (`export_presets.cfg`), à commiter avec `alpha.json`.
4. Lancer la suite ciblée, qui doit être verte :
   `godot --headless -s -d --remote-debug tcp://127.0.0.1:0 res://addons/gdUnit4/bin/GdUnitCmdTool.gd -a res://tests/integration/menus -a res://tests/unit/ui -a res://tests/integration/net -a res://tests/integration/match_server_test.gd --ignoreHeadlessMode`
   La suite complète de `AGENTS.md` doit aussi être verte avant la fusion dans `main`.
   Sans Windows sous la main (VM Linux) : `WINE_TEMPLATE=<préfixe Wine déjà prêt>` puis
   `python3 tools/release/smoke_net_release.py tools/release/wine_run.sh 45 --guest=build/BestSlayer.x86_64 --startup=15`
   (exe Windows en hôte) et `python3 tools/net/rejoin_after_crash.py 15 10` (retour après plantage, vrais processus).
   « Rejouer ensemble » avec deux vrais processus : `tools/net/run_two.sh replay 15`.
5. Commiter, fusionner dans `main`, puis publier : itch.io (§ 4), puis la GitHub Release avec le tag
   `alpha-<version>-b<build>` sur ce commit de `main`.
6. Prévenir les amis : **tous** mettent à jour, sinon l'hôte refuse (« Refusé : version du jeu différente »).
7. Noter la version, les SHA-256 et l'état de la publication dans `production/HANDOFF.md`.

Pour ajouter un dossier à ne jamais distribuer, il faut l'écrire dans le `exclude_filter` des **deux** presets
(`export_presets.cfg`), puis dans `FORBIDDEN_SOURCE_DIRS` de `check_pck.py`.

## 7. Protocole de test avec des amis

Ce protocole est la version pratique de la section 5.3 du plan (critères C1 et C6 à C8).

**Séance « connexion seule »** : 30 min avec **chaque** ami, en appel vocal, avant toute partie.
1. (5 min) Chacun télécharge le zip, l'extrait, passe SmartScreen et compare la version de l'écran titre.
2. (10 min) Juan David héberge. L'ami rejoint avec l'adresse « (Internet) » si le salon affiche « Port ouvert sur ta
   box (UPnP) » ; sinon, passez à l'étape 3.
3. (10 min, si besoin) Tailscale : tous l'installent, l'hôte partage son PC, l'ami rejoint avec l'adresse 100.x.
4. (5 min) Deux minutes de partie : F3 pour lire le ping, la perte et les empreintes. Ensuite, l'ami coupe son Wi-Fi
   10 s : il doit revenir à sa place en moins de 60 s. Puis il **tue le jeu** (Gestionnaire des tâches > Fin de
   tâche), le relance et rejoint la même adresse : il doit reprendre sa place, avec son héros et ses objets (si
   « Ta place t'attend encore » s'affiche, réessayer quelques secondes plus tard). Il envoie enfin un rapport de bug
   d'essai.

**À noter à chaque séance** (une ligne par ami) : date et version, rôle (hôte ou invité), box ou opérateur de chacun,
voie qui a marché (même réseau, UPnP, port ouvert à la main, Tailscale) et temps pour se connecter (objectif C6 :
moins de 5 min), message affiché en cas d'échec, ping et perte lus avec F3 (valeur habituelle et pointes),
saccades, réussite de la reconnexion, plantages. Ajoutez le journal `net_host_…` ou `net_guest_…` de
`%APPDATA%\Godot\app_userdata\BestSlayer\logs\`. Ce chemin est déduit du chemin vérifié sous Linux
(`app_userdata/BestSlayer/logs/`), avec un journal par partie.

**Ensuite, les parties** : 2 joueurs en « Tranche rapide », puis une partie normale de 30 min, puis 3 à 4 joueurs.
Les scénarios S1 à S9 de la section 5.3 sont à piocher selon le temps.
- **Réussite** : 30 min ensemble, avec 0 empreinte différente dans F3 ou dans le journal de l'invité, et aucun
  plantage.
- **À noter** : ennemis qui sautent, coups non comptés, fps de l'hôte, fin de partie (bilan, gains), départ de l'hôte.

## 8. Risques connus

- **Exe non signé** : SmartScreen s'affiche au premier lancement (la notice l'explique), et un antivirus peut signaler
  à tort un exe Godot non signé. Une signature de code est payante : on l'écarte pour l'alpha.
- **CGNAT** (box 4G ou 5G, certains opérateurs) : aucune connexion directe possible, Tailscale devient obligatoire.
- **Pare-feu refusé par erreur** : la réparation est dans la notice (« Autoriser une application… »). Si l'exe change
  de dossier, Windows peut reposer la question.
- **Taille** : 163 Mo à télécharger, 404 Mo une fois décompressé.
- **Sans écran**, l'hôte écrit quelques « Parameter "material" is null ». Le message vient du rendu factice de Godot
  (`servers/rendering/dummy`), utilisé seulement en mode sans écran ; la partie continue. Le contrôle l'ignore.
- **Tailscale** : le partage d'un PC et l'offre gratuite n'ont pas été essayés depuis la VM. Les noms de menus de la
  notice (« Share… ») sont à confirmer à la première séance.
- **Deux jeux sur le même PC** (essai à deux fenêtres) : la seconde instance a un profil en lecture seule et ne garde
  pas de billet de retour ; elle ne peut donc pas reprendre sa place après un plantage. Sans effet entre amis.
