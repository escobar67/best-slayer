---
status: designed
source: (aucun code — seule la relance de partie existe dans src/ui/hud.gd)
date: 2026-11-08
verified-by: Juan David
---

# Menus & interface du hub

> **Status**: Approved
> **Author**: Juan David + Claude (mode lean — décisions par défaut, à valider en Questions ouvertes)
> **Last Updated**: 2026-11-08
> **Last Verified**: 2026-11-08
> **Implements Pillar**: Pilier 1 — Facile à prendre en main ; ton sérieux et sarcastique du jeu

## Summary

Entre deux parties, le joueur est dans un **hub 3D où l'on se déplace** avec le même héros et les mêmes contrôles qu'en
partie (inspiré de la maison d'*Hades*). Quatre **stations** remplacent les menus : la **Porte de l'Arène** (lancer une
partie, mode, graine), le **Vestiaire** (héros, cosmétiques), le **Tableau des records** (stats, historique) et un
**Mannequin d'entraînement** pour tester ses combos. Autour : écran titre, menu pause, options complètes (dont remappage et
accessibilité) et écrans de fin. Objectif : de l'écran titre à la première vague en **moins de 20 secondes**.

## Overview

Le système couvre toutes les interfaces hors combat : écran titre, hub, stations, pause, options, écrans de chargement et
de fin, confirmations. Il lit le Profil (héros débloqués, stats, partie suspendue) et lance les parties via Gestion de
partie (mode, héros, graine). Les PNJ sarcastiques du hub (29) arrivent en Vertical Slice.

## Player Fantasy

« Je suis chez moi entre deux carnages. » On marche dans un atelier rouillé, on tape le mannequin pour se chauffer, on
pousse la porte de l'arène. Pas de menus empilés : on se promène.

## Detailed Design

### Core Rules

1. **Écran titre** : Jouer (→ hub, ou « Reprendre la partie » mis en avant si une partie solo est suspendue), Options,
   Quitter. Un appui sur une touche passe l'écran de logo.
1b. **Lancer une partie** *(implémenté 2026-11-12)* : depuis le titre, « Lancer une partie » ouvre un seul écran où l'on
   choisit **dans l'ordre visuel** le héros (liste + aperçu 3D), le mode, la **difficulté** (Normal · Difficile ·
   Cauchemar, avec sa phrase d'effet) et la graine facultative, puis « Lancer — <héros> · <difficulté> ». Le choix retenu
   est marqué d'un losange et d'un texte doré (pas la couleur seule). La Porte de l'Arène du hub propose aussi la difficulté.
   **Refait le 2026-11-15** (demande du créateur : « voir en plus grand les persos pour mieux apprécier les chara
   design », « une légère description, quel genre de combattant c'est ») : à gauche les héros puis le mode, la
   difficulté et la graine ; **au centre le modèle 3D du héros en pied, en grand** (pose de repos du jeu, socle à sa
   couleur, glisser pour le tourner, planche 2D en option) ; **à droite sa fiche** : nom, rôle, style de combat, prise en
   main (1 à 3 losanges, `selection.difficulty` de la fiche JSON), présentation en deux phrases, barres PV / vitesse /
   armure rapportées au héros le mieux doté du roster, et les 4 pièces du kit avec une phrase chacune (textes
   `hero.<id>.*` de `assets/i18n/fr.po`, `src/ui/hero_sheet_model.gd`). « Lancer » en bas, sous le héros. À grande
   taille d'interface, les colonnes défilent et les textes passent à la ligne. Statut : implémenté, à valider.
1c. **Base d'écran et taille de l'interface** *(2026-11-12, demande du créateur)* : l'interface est conçue sur une base
   **1920×1080** (avant : 1152×648, valeur par défaut de Godot, d'où des boutons énormes en plein écran), la fenêtre
   s'ouvre en 1600×900. Le réglage « Taille de l'interface » (Options > Jeu, 90 à 160 %, défaut 125 %, ADR-0014)
   agrandit ou réduit tout le 2D. Caméra de jeu plus reculée (6,2 m, rapprochée à 3,9 m à l'épaule le 2026-11-23, `hero_controller.json` > `camera`) et champ de
   vision appliqué depuis Options > Vidéo (80° par défaut ; un ancien réglage resté à 75° passe à 80°).
1d. **Plein écran Full HD** *(2026-11-15, demande du créateur pour les testeurs)* : le jeu démarre **en plein écran**
   (Options > Vidéo > Mode d'affichage : Fenêtré / Plein écran / Plein écran fenêtré ; un ancien réglage resté en
   fenêtre passe en plein écran). **F11 ou Alt+Entrée** bascule plein écran ⇄ fenêtre (F11 n'est pas assignable). La
   3D est calculée en **1920×1080 au plus** : sur un écran 1440p ou 4K elle est agrandie (FSR en Forward+), l'interface
   reste nette à la taille de l'écran ; l'« Échelle 3D » des options se cumule. Code : `settings_model.gd`
   (`RENDER_HEIGHT`, `effective_scale_3d`), `settings_service.gd`.
1e. **Build alpha testeurs** *(2026-11-16)* : l'écran titre affiche en bas à gauche « Alpha <version> · build <n> ·
   données v<data_version> » (`assets/data/alpha.json` > `version`, `build` ; `data_manifest.json` > `data_version`).
   Un bouton **« Signaler un bug »** (titre et menu Échap) ouvre `alpha.json` > `bug_report_url` dans le navigateur,
   avec l'identifiant `<version>-b<build>-d<data_version>` en paramètre (`bug_report_version_param`, `version` par
   défaut, `entry.XXXX` pour un Google Form prérempli) ; **URL vide = bouton absent**. En partie, le menu Échap propose
   aussi **« Retour à l'accueil »** (confirmation ; la partie compte comme une défaite, comme « Retour au hub »).
   Code : `src/core/build_info.gd`, `main_menu.gd`, `pause_menu.gd` ; build : `tools/release/build_alpha.sh`.
2. **Hub 3D** : petite zone fermée (≈ 30 × 20 m), même Contrôleur qu'en partie (déplacement, saut, dash), **pas de dégâts
   subis**. Les stations s'utilisent avec `interact` (E par défaut en hub — en partie E reste l'ultime ; touche à confirmer)
   quand on est à moins de 2 m (bulle « [E] Porte de l'Arène »).
3. **Porte de l'Arène** : choix du mode (MVP : Arène – Solo ; Coop et PVP grisés avec « Bientôt »), champ **graine**
   facultatif (vide = aléatoire ; on peut coller une graine partagée), bouton **Lancer**. Mémorise le dernier choix.
   **Carte** (2026-11-25, écran « Nouvelle partie » du menu) : Cour des Astres · nuit, Cour des Astres · jour
   (2026-12-02) ou Radôme 12 · jour (`assets/data/arena_maps.json`). **Le moment de la journée dépend de la carte**
   (décision de Juan David du 2026-11-23 : « le jour et la nuit doivent être inclus dans le jeu, ça va dépendre de la
   map qu'on choisit avant chaque game ») : champ `time` de la carte, qui choisit l'éclairage (`arena_look.gd`,
   `arena_layout.json > lighting_jour`, `lighting_peint_jour` ; référence `design/art/concepts/ambiance_jour_v1.png`).
   L'écran de chargement affiche la carte et son moment. La carte retenue vaut aussi pour un lancement depuis le hub,
   et une partie suspendue reprend sur sa carte. Coop en ligne : Cour de nuit tant que les autres cartes ne sont pas
   transmises aux invités.
4. **Vestiaire** : liste des héros (débloqués / verrouillés avec la condition), fiche du héros (rôle, barres de stats
   relatives, les 4 pièces du kit en une phrase chacune), cosmétiques (VS). Le héros choisi devient le héros du hub.
5. **Tableau des records** : stats globales et par héros, meilleurs temps, historique des 20 dernières parties (graine
   copiable pour la rejouer).
6. **Mannequin d'entraînement** : cible immortelle qui affiche les dégâts par seconde sur 5 s ; un deuxième mannequin
   lance un orbe lent toutes les 3 s (pour apprendre le renvoi) et un troisième prépare un bond (pour l'esquive et
   l'interruption).
7. **Menu pause** (Échap) : Reprendre, Options, Suspendre et quitter (solo, entre deux vagues — Profil R10), Abandonner
   (confirmation : « compte comme une défaite »). Solo : le jeu est en pause ; multijoueur : il continue.
8. **Options** (accessibles partout, enregistrées dans `settings.cfg`) : *Audio* (général, musique, effets, voix) ;
   *Vidéo* (mode fenêtre, résolution, limite d'images/s, V-sync, qualité) ; *Contrôles* (remappage de **toutes** les
   actions, sensibilité, inversion Y, restaurer par défaut) ; *Accessibilité* (secousse, arrêt sur image, photosensibilité,
   taille des chiffres et du HUD) ; *Langue* (français au MVP, structure prête pour d'autres langues).
9. **Remappage** : appui sur l'action puis sur la nouvelle touche ; un conflit propose d'**échanger** les deux touches ; Échap annule.
10. **Écrans de fin** : décrits dans le HUD (25) ; « Hub » ramène au hub, « Rejouer » relance avec le même héros et une
    nouvelle graine (ou la même si l'option « même graine » est cochée).
11. **Temps de chargement** : écran avec astuce de jeu et phrase sarcastique ; objectif < 5 s sur la machine cible.
    *Implémenté le 2026-11-25* : `src/ui/loading_screen.gd`, une carte par joueur, barre de progression réelle, 9 astuces tournantes ; en coop l'écran reste jusqu'à ce que tous les joueurs soient prêts. Réglages : `hud.json > loading_screen`. Sélection des héros en coop : écran `lobby_select_screen.gd` (équipe à gauche, héros 3D au centre, fiche à droite, tuiles en bas).
12. **Navigation complète** souris, clavier et manette ; focus visible.
13. **Textes** : tous dans des fichiers de traduction (aucune chaîne en dur), pour la localisation future.

### Interactions with Other Systems

| Système | Ce qui passe | Sens |
|---|---|---|
| Profil & sauvegarde (21) | Héros débloqués, stats, historique, partie suspendue, options | ↔ |
| Gestion de partie (6) | Lancement (mode, héros, graine), abandon, fin de partie → retour | ↔ |
| Contrôleur (3) | Déplacement dans le hub, remappage | ↔ |
| Héros (9) | Fiches des héros | → Menus |
| Feedback (24), Sons (28) | Réglages d'accessibilité et audio ; musique du hub | ↔ |
| PNJ du hub (29, VS), Méta-progression (18, VS) | Dialogues, déblocages, cosmétiques | → Hub |

## Formulas

**F1 — Graine saisie** : texte libre → si c'est un code de graine valide (Hasard à graine, caractère de contrôle), il est
utilisé tel quel ; sinon le texte est haché en graine (même texte → même partie). Le code affiché est toujours le code
canonique.

## Edge Cases

- **Graine invalide (caractère de contrôle faux)** : message « Code incomplet ou mal recopié » ; on ne lance pas.
- **Partie suspendue + Lancer une nouvelle partie** : confirmation (Profil R12).
- **Remappage qui laisse une action sans touche** : interdit ; l'échange est proposé.
- **Manette débranchée en plein menu** : bascule automatique sur souris/clavier.
- **Profil en lecture seule** (Profil R7) : bannière d'avertissement dans le hub ; le jeu reste jouable sans sauvegarde.
- **Écarts avec le code actuel** : le jeu démarre directement dans l'arène ; seuls existent les écrans de fin et la relance
  (Entrée). Tout le reste est à créer.

## Dependencies

**Amont (GDD écrits)** : Profil (21), Gestion de partie (6), Contrôleur (3), Héros (9), Hasard à graine (2), Feedback (24).
**Aval** : PNJ du hub (29), Méta-progression (18), Tutoriel & accessibilité (VS), Sessions & classement (32).

## Tuning Knobs

| Réglage | Valeur |
|---|---|
| Taille du hub | ≈ 30 × 20 m |
| Distance d'interaction | 2 m |
| Fenêtre de DPS du mannequin | 5 s |
| Objectif titre → 1ʳᵉ vague | < 20 s |
| Objectif de chargement | < 5 s |

## Visual/Audio Requirements

Hub : **Parvis des Astres** (décision de Juan David du 2026-11-15, « le jeu commence à être beau et on a encore cet
espace en briques » ; référence qui fait foi : `design/art/PNG/hub_concept.png`, qui remplace l'ancienne direction
« atelier post-apocalyptique orangé »). Parvis gothique de nuit, même monde que la Cour des Astres Morts : dalles
sombres et mouillées parcourues de fêlures froides, galeries à arcades, grand escalier vers un portail circulaire
brisé (la Porte de l'Arène), bannières rouge sombre, lanternes et bougies chaudes, coin d'entraînement sous un auvent
(mannequins, cibles, râtelier), astrolabe et îles flottantes au loin. Chaque station a son meuble (portail, armoire,
stèle des records, établi, lutrin) et un cercle discret au sol à sa couleur. Code : `src/levels/hub/hub_decor.gd`
(kit de la Cour) ; l'aire de jeu et les positions des stations ne changent pas. Musique du hub orchestrale calme. Menus : panneaux de métal peint, typographie forte et lisible.

## Game Feel

Le hub doit être agréable à parcourir quelques secondes, jamais un détour obligatoire : la Porte de l'Arène est à 5 m du
point d'apparition.

## UI Requirements

Ce document est l'exigence ; maquettes des stations, de la pause et des options à produire (UX).

## Cross-References

`design/gdd/profil-et-sauvegarde.md`, `design/gdd/gestion-de-partie.md`, `design/gdd/controleur-du-heros.md` (remappage),
`design/gdd/hud-de-combat.md` (écrans de fin), `design/gdd/feedback-et-juice.md` (accessibilité).

## Acceptance Criteria

| # | Couvre | Critère (**Étant donné** / **Quand** / **Alors**) | Type de test |
|---|---|---|---|
| CA-01 | R1, R3 | **Étant donné** un joueur au titre, **quand** il fait Jouer → Porte de l'Arène → Lancer sans rien changer, **alors** la première vague démarre en moins de 20 s sur la machine cible. | Intégration — chronométrage |
| CA-02 | R1 | **Étant donné** une partie suspendue, **quand** l'écran titre s'affiche, **alors** « Reprendre la partie » est en tête. | Intégration — `test_title_resume.gd` |
| CA-03 | R3, F1 | **Étant donné** une graine collée depuis l'historique, **quand** on lance, **alors** l'arène et la première offre sont identiques à la partie d'origine ; un code mal recopié est refusé avec un message. | Intégration — `test_seed_entry.gd` |
| CA-04 | R4 | **Étant donné** un héros verrouillé, **quand** on le sélectionne au Vestiaire, **alors** la condition de déblocage s'affiche et il ne peut pas être choisi. | Logique — `test_locker.gd` |
| CA-05 | R6 | **Étant donné** le mannequin, **quand** on le frappe 5 s, **alors** le DPS affiché correspond aux dégâts infligés / 5 (± 1) et il ne meurt jamais. | Logique — `test_dummy_dps.gd` |
| CA-06 | R7 | **Étant donné** une partie solo en pleine vague, **quand** on ouvre la pause, **alors** le jeu est figé, « Suspendre » est grisé et « Abandonner » demande confirmation. | Intégration — `test_pause_menu.gd` |
| CA-07 | R9 | **Étant donné** dash sur Maj et saut sur Espace, **quand** on remappe dash sur Espace, **alors** l'échange est proposé et, accepté, saut passe sur Maj ; le réglage est gardé au redémarrage. | Intégration — `test_rebind_swap.gd` |
| CA-08 | R12 | **Étant donné** une manette seule, **quand** on navigue du titre au lancement, **alors** tout est atteignable sans souris ni clavier. | Intégration — `test_gamepad_nav.gd` |
| CA-09 | R13 | **Étant donné** le lint des chaînes, **quand** il analyse `src/ui/`, **alors** aucune chaîne affichée n'est en dur. | Logique — lint |

## Historique des réglages de `assets/data/alpha.json` (2026-12-10, audit AAA constat 25)

Les champs `_doc` / `_<clé>` de ces fichiers ne gardent qu'une ligne par réglage (ce que c'est, l'unité, le sens). Le texte long d'avant, qui mêlait explication et historique des audits, est conservé ici tel quel, à raison d'une entrée par champ (fichier et chemin dans le JSON, puis l'ancien texte). Aucune valeur de réglage n'a changé.

- **`alpha.json` `_doc`** : Build alpha testeurs. version + build s'affichent au menu titre avec data_version (data_manifest.json). bug_report_url vide = bouton « Signaler un bug » masqué. La version est ajoutée à l'URL sous le nom bug_report_version_param (pour un Google Form prérempli : entry.XXXXXXX). Historique : 0.1.0 b1-b3 = alpha solo (2026-11-16) ; 0.2.0 b1 = alpha coop en ligne (2026-11-22) ; 0.2.0 b2 = contours de couleur, retour après plantage, marques et mutateurs chez l'invité (2026-11-22, protocole 3, données v40 ; avec les effets de Sévère, Brèche et Demain-9 de la PR #69) ; 0.2.0 b3 = éliminations créditées au joueur qui tue (2026-11-22) ; 0.2.0 b4 = retours du premier test entre amis : pause entre les vagues plus longue en coop qui attend les joueurs à la forge ou devant une offre, « Rejouer ensemble » (retour au salon), musique de test à côté de l'exe (protocole 4, données v41). Procédure : design/multijoueur/deploiement.md.

## Open Questions

1. Touche d'interaction du hub : E (comme l'ultime, mais sans conflit puisqu'il n'y a pas de combat au hub) ou F ?
2. Hub 3D dès le MVP ou menu 2D simple d'abord (plus rapide à produire) ? Proposition : menu 2D pour la première version
   jouable, hub 3D avant la Vertical Slice.
3. Le mannequin doit-il pouvoir simuler des résistances (tester les types de dégâts) ?
