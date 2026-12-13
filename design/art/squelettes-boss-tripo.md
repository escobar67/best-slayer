# Squelettes des 3 boss Tripo

Fil « Ajouter des squelettes aux 3 boss » du 2026-12-09. Demande de Juan David : refaire complètement les squelettes des
boss, chacun adapté à ses attaques. Il veut aussi savoir si le Crapaud peut fermer la bouche.

État (2026-12-10) : **branchés**. Les GLB ont leurs clips (`tools/blender/anime_boss_tripo.py`) et
`bosses.json > model > scene` pointe vers eux ; `scene_repli` garde l'ancien `*_rig.glb`, chargé si le nouveau manque.
Les PV et la logique des boss ne changent pas.

| Brut (fichiers du projet) | Boss en jeu | GLB rigué | Os | Hauteur |
|---|---|---|---|---|
| `Boss Arcanique.glb` | L'Astrarique (`astrarique`) | `assets/models/bosses/bos_astrarique_tripo.glb` | 30 | 2,78 m |
| `boss-tripo/Boss Crapaud brut.glb` | La Mère-Crachat (`mere_crachat`) | `assets/models/bosses/bos_mere_crachat_tripo.glb` | 23 | 2,74 m |
| `boss-tripo/Boss Rouages brut.glb` | Le Grand Recycleur (`grand_recycleur`) | `assets/models/bosses/bos_grand_recycleur_tripo.glb` | 24 | 3,32 m |

Les hauteurs sont celles des anciens GLB, donc `bosses.json > scale` reste valable (×2,4, ×1,75 et ×2,1).
Pour les reproduire : `python3 tools/blender/rig_boss_tripo.py -- <arcanique|crapaud|rouages> <brut.glb> <sortie.glb>` (bpy 5.3
installé par pip). Test de pose : `tools/blender/pose_test_boss_tripo.py`. Planches :
`production/qa/evidence/squelettes-boss-tripo-2026-12-09/`. Test : `tests/integration/bosses/boss_tripo_rigs_test.gd`.

## Défauts des bruts

Ces défauts sont communs aux trois bruts :
- un seul maillage, sans os ni animation ;
- une hauteur normalisée à 1 m ;
- des textures 4K, dont une carte rugosité/métal en PNG de 13 à 22 Mo ;
- des extensions `KHR_materials_volume` et `specular`.

Le script les corrige comme suit : remise à l'échelle, textures 2K en JPEG, volume retiré. Le pivot au sol et l'avant
en +Z (glTF) sont déjà corrects.

- **Arcanique** : 206 pièces détachées (pétales, plaques, lunes, anneau). C'est idéal, car chaque pièce est rigide
  sur son os.
- **Crapaud** : les pattes avant sont soudées au corps, et les pattes arrière forment des pièces à part. La gueule
  est modelée **ouverte**, avec des filets de bave entre les deux mâchoires. Le canon traverse la gueule.
- **Rouages** : les bras et les pinces sont soudés au torse, en une seule pièce avec lui. La façade du fourneau
  (presse) l'est aussi. Les jambes et les scies sont des pièces à part. Son corps est **bipède**, alors que le GDD
  décrit des chenilles.

Poids : un sommet est pesé par sa distance à chaque os, sur 3 os au plus. Une pièce à 60 % ou plus sur un os devient
rigide sur cet os (métal). Trois règles mesurées sur le brut s'y ajoutent : la mâchoire du Crapaud, la façade du
Recycleur et l'anneau de l'Astrarique.

## Os et attaques

**Astrarique** (orbites, pendule, alignement, cadran, fermée puis ouverte) :
- `hover` porte la lévitation.
- `core` (tige et cristal) sert à l'Alignement : le rayon part du cristal.
- Les 10 pétales (`petal_1` à `petal_10`) s'ouvrent pendant la récupération, quand elle devient vulnérable. Fermés,
  ils montrent qu'elle est intouchable.
- `arm_up/low_L/R` et `plate_up/low_L/R` : les 4 plaques se couchent vers le sol pour le Cadran.
- `chain_1`, `chain_2` et `weight` servent au Pendule.
- `ring` et `moon_F/B/L/R` servent aux Orbites : l'anneau et les 4 lunes tournent.
- `crown` est la pointe du sommet.

**Mère-Crachat** (mortier, jet, couvée, gorgée, bond) :
- `jaw` : la gueule s'ouvre en grand pour le Jet et **se ferme** pour la Gorgée.
- `canon` rentre de 55 cm quand la gueule se ferme, et sort pour le Jet.
- `throat` gonfle pendant la Gorgée.
- `head` balaie pendant le Jet.
- `stack_1` à `stack_3` (les cheminées) reculent au Mortier : les crachats en sortent.
- `shell` (la carapace) se soulève pour la Couvée.
- 4 pattes de 3 os chacune, plus `pelvis` et `spine`, servent à la marche et au bond de la phase 2.

**Bouche fermée : faisable**, testée en pose (fermeture d'environ 30°, de quoi joindre les lèvres). Deux conditions :
le canon doit rentrer avant la fermeture, sinon il traverse la lèvre, et les filets de bave se tassent (à juger en
mouvement). Les attaques qui s'en servent :
- la Gorgée : elle aspire, ferme, gonfle la gorge puis rouvre pour recracher ;
- la Couvée : bouche fermée pendant la ponte par le dos ;
- la marche et l'attente : elle ouvre et ferme la bouche de temps en temps, pour respirer.

**Grand Recycleur** (griffes, presse, compactage, scies, aimant, fonte) :
- `shoulder`, `arm`, `fore`, `claw_up` et `claw_low` (×2) servent aux Griffes : deux mâchoires par pince.
- `press` (la façade du fourneau) s'abat pour la Presse et s'ouvre pour recracher les cubes du Compactage.
- `saw_L/R` tournent dans leur axe et partent pour les Scies.
- `magnet` (le fer à cheval du ventre) et `crane` (la grue du dos) servent à l'Aimant.
- `chest` se cabre pendant la Fonte.
- `hips`, `thigh`, `shin` et `foot` servent à la marche et aux impacts au sol.

## Mère-Crachat : attaques à revoir (noté, pas changé)

Juan David trouve qu'elle tire trop de projectiles. Voici l'inventaire actuel (`bosses.json > mere_crachat > attacks`) :
- **Mortier** : 5 crachats, 8 en phase 2, chacun avec une flaque d'acide (10 au plus, 6 s). C'est l'attaque la plus
  fréquente (poids 3). En coop, il y a 8 crachats **par héros**, donc 32 à 4 joueurs.
- **Jet** : un balayage continu de 16 m.
- **Couvée** : 3 œufs. Ceux qui ne sont pas brisés éclosent en **Tireurs**, qui tirent à leur tour.
- **Gorgée** (phase 2) : elle recrache 1 à 4 gros orbes.

Pistes à décider plus tard :
1. Moins de crachats au Mortier (par exemple 3, puis 5), tirés par les cheminées.
2. Remplacer une attaque à distance par une attaque de corps à corps que le nouveau modèle permet : un coup de
   langue, un plaquage en bond ou une morsure gueule fermée.
3. Faire éclore les œufs en ennemis de corps à corps plutôt qu'en Tireurs.
4. Plafonner le Mortier en coop.

Écart à signaler : ses dégâts sont de type `faille` (violet) alors que son télégraphe est vert acide, la couleur
réservée aux tirs.

## Astrarique en giga boss final : écart avec le GDD

Aujourd'hui, l'Astrarique n'existe que dans la scène de test de la Cour des astres morts, avec 850 PV. Le boss final
de la partie complète est le Grand Recycleur, après la vague 20 (`arena_waves.json > modes > complete > final_boss`,
GDD boss-scriptes.md, CA-10). En faire le giga boss final contredit donc le GDD. Le choix est posé à Juan David sur
une carte. Rien ne change dans le jeu tant qu'il n'a pas répondu.

## Reste à faire

1. Juan David vérifie les déformations au PC, surtout la mâchoire du Crapaud, les épaules et la presse du Recycleur.
2. Fait le 2026-12-10 : clips posés par images clés (`python3 tools/blender/anime_boss_tripo.py -- <crapaud|rouages|arcanique>
   <rig.glb> <sortie.glb>`, mêmes noms que les anciens clips, textures réécrites en WEBP car le JPEG de Blender ne
   s'ouvrait pas dans Godot 4.7.2 : la couleur manquait). Premier jet, à juger en jeu par Juan David.
3. Les matériaux (`bosses.json > materials`, `glow`) sont à refaire pour les textures Tripo, qui n'ont pas de carte de
   lueur.

## Contremaître robot (2026-12-10)

Le robot steampunk (PR 286) est branché : 15 clips posés par `anime_boss_tripo.py -- robot` sur le squelette Mixamo
(pose de repos bras baissés, Pilon à la main droite, Grappin et Chaîne à la main gauche). Les 5 os de la chaîne ne
sont pas animés : `chaine_vivante.gd` les simule. Source sans clips : `/mnt/project-files/robot-steampunk/bos_contremaitre_robot.glb`.

