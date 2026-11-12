# Cohérence des augments par kit — 2026-11-12

> **Périmètre** : lot non commité `/tmp/augments.diff` (8 familles, 15 cartes, règle `ensure_kit_card`, `kit_bolts.gd`).
> **Méthode** : lecture seule, jeu non lancé, aucun test exécuté, pas d'outil de recherche (fichiers lus un par un).
> **Lu** : le diff entier, `loot_items.json`, `stats.json`, les 4 fiches de héros, `roster_kit.gd`, `kit_bolts.gd`,
> `severe_crescents.gd`, `rust_marks.gd`, `hero_kit.gd`, `loot_offer.gd`, `item_database.gd`, `match_server.gd` (l. 1-580),
> `hud_model.gd`, `levelup_card.gd`, `levelup_model.gd`, `fx.gd`, `player.gd` (sauf l. 480-740), GDD Héros, Objets, Écran
> d'amélioration, art bible, audit `gameplay.md`.
> **Non vérifié** : recul réel des ennemis (`enemy_base.gd` non lu), réplication réseau, hauteur des obstacles de l'arène.
> **Hors périmètre** : tout chiffrage d'équilibrage (autre agent). Les sommes ci-dessous ne comparent que carte et plafond.

## 0. Verdict

Le lot répond à la demande (projectiles pour Sévère, armure → puissance pour Brèche, une carte par pièce de kit sauf le
passif de Sévère). Le code est déterministe et les valeurs principales sont dans les données. **Quatre défauts bloquent
la livraison** : cartes mortes proposées (et forcées par la carte de kit), étiquettes de carte fausses ou absentes,
seconde Couronne qui risque de frapper dans le vide, règle « F2 bis » citée par le code mais absente du GDD.

## 1. La carte dit-elle ce que fait le code ?

| Augment | Carte | Code | Écart |
|---|---|---|---|
| Flammèches (R 1 / É 2) | « vers l'ennemi le plus proche » | Tête chercheuse, **d'abord les ennemis hors du sceau**, classés par distance au centre du sceau, dans 10 m ; boucle sur la même cible s'il manque des ennemis | Texte imprécis : un ennemi dans le sceau est visé en dernier. Portée de 10 m non dite |
| Gerbe de tessons (R 2 / É 5) | « le finisher projette N tessons en éventail » | Partent **du point de séparation des croissants** (≈ 6,4 m devant elle), vers la visée, sur 7 m | Conforme. Rien ne touche entre elle et les croissants : à dire dans le texte |
| Double couronne (SR 30 % / L 80 %) | « frappe une seconde fois, à 30 % » | Second cône 0,5 s après, **direction figée au lancer, origine à sa position du moment**, recul complet (24) | Délai et recul non dits. Risque de coup dans le vide (voir §3) |
| Acier vivant (R +30 % / É +70 %) | « l'armure gagnée donne plus de dégâts, plafond relevé d'autant » | Taux **et** plafond × facteur | Conforme. **Ne fait rien sans armure au-dessus de la base (32)** et la carte ne le montre pas |
| Blindage réactif (R +2, max 20 / É +4, max 40) | « chaque coup encaissé en garde » | +pas × niveau par appel de `store_impact`, y compris les ticks de zone ; conservé à la mort, sauvegardé | Conforme. Les nombres de la carte recopient `breche.json` (deux sources) |
| Allonge du vétéran (R +15 % / É +35 %) | « portée du combo d'épée » | Combo, renvoi d'orbes et arc visuel ; ni percée ni plongeon | Conforme |
| Rouille profonde (SR +1) | « +1 marque par ennemi » | Maximum 3 → 4 ; l'éclat part toujours à 3 (`rust_rip` lit `passive.max_marks`) | Conforme pour les dégâts. Affichage faux (voir §3) |
| Tempo volé (R 0,2 s / É 0,45 s) | « chaque coup de Contretemps qui touche » | Une réduction par coup, quel que soit le nombre de cibles | Conforme |

**Exemplaires inutiles** : `max_stacks` 2 par carte, mais le plafond de la stat est atteint avant.

| Stat | Plafond | Somme possible | Conséquence |
|---|---|---|---|
| `ember_count_add` | 3 | 6 | 2e épique : +1 au lieu de +2 ; au-delà de 3 : carte sans effet |
| `shard_count_add` | 8 | 14 | 2e épique : +3 au lieu de +5 |
| `couronne_echo_mult` | 1,0 | 2,2 | 2e légendaire : +20 % au lieu de +80 % |
| `armor_power_mult` | 2,5 | 3,0 | 4e carte : +10 % au lieu de +30 % |
| `guard_armor_add` | 3 | 6 | 2 épiques : niveau 3, pas 4 ; au-delà : sans effet |
| `sword_reach_mult` | 1,6 | 2,0 | Après 2 épiques, les 2 rares ne font rien |
| `kick_cooldown_cut` | 1,0 | 1,3 | Dernière rare sans effet |
| `rust_marks_add` | 2 | 2 | Cohérent |

`match_server.gd` > `_roll_offer` n'exclut que `crescent_count_add` au plafond. Une carte au plafond reste donc dans le
tirage, s'affiche « inchangé », et **`ensure_kit_card` peut la mettre à la place d'une carte utile**.

**Autres cas sans effet** : Flammèches perdues dès que le sceau détone (la détonation annule les pulsations) ; armure
au-delà de 150 (plafond de `armor`) ; Tempo volé quand la compétence est prête.

## 2. Fantaisie du héros

- **Sévère** : Flammèches et Gerbe de tessons servent bien « arcaniste à projectiles ». Deux réserves. (a) Les
  flammèches passent par `_hit`, recul 5 depuis le sceau : elles **repoussent hors du sceau** les cibles qu'elles
  visent en priorité. (b) Elles récompensent de laisser pulser le sceau, donc de ne pas détoner : même inversion que
  celle relevée dans l'audit (S-A « Sceau armé » la réglerait).
- **Brèche** : Blindage réactif crée enfin le lien garde → armure → dégâts qui manquait au passif (« encaisse puis
  frappe »). Mais ce lien n'existe que si la carte tombe. **Point à trancher** : Acier vivant multiplie le taux et le
  plafond par le même facteur, donc le plafond reste atteint à la même quantité d'armure. « Plus il a d'armure, plus il
  devient puissant » s'arrête au même seuil, avec ou sans l'augment. Relever seulement le plafond tiendrait mieux la
  promesse.
- **Fantassin** : Rouille profonde est dans le sujet. Allonge du vétéran est une stat pure, sans décision de jeu.
- **Demain-9** : Tempo volé sert le rythme. Il reproduit la boucle « coups → recharge de compétence » du passif du
  Fantassin : acceptable, à surveiller pour l'identité.
- **Redondances** : Blindage réactif recoupe « Plaques de blindage » (armure), en conditionnel. Gerbe de tessons et
  « Finisher Explosif » se déclenchent au même instant et au même point (deux effets orange superposés).

## 3. Lisibilité en combat

| Augment | Retour visuel | Son | Manque |
|---|---|---|---|
| Flammèches | Sphère orange, traînée de flammes, flamme à l'impact | Aucun | Son de départ ou d'impact |
| Gerbe de tessons | Idem | Celui du finisher | Rien qui distingue la gerbe du finisher nu |
| Double couronne | Second cône, secousse 0,35 | `severe_couronne` rejoué | Suffisant |
| Acier vivant | Aucun en combat (ligne de fiche) | Aucun | Acceptable pour un passif |
| Blindage réactif | Anneau violet 1,1 m | `shield_block` déjà joué | Ni compteur ni signal au plafond |
| Allonge du vétéran | Arc d'épée agrandi | — | Suffisant |
| Rouille profonde | 4e losange | — | Le losange passe au blanc chaud à 4 marques alors que l'éclat part à 3 |
| Tempo volé | **Aucun** | **Aucun** | Seule l'icône de compétence bouge |

- **Couleurs** : projectiles en orange `(1,0 ; 0,45 ; 0,12)`, conforme au feu. Anneau de Blindage en violet (Faille),
  conforme aux dégâts de Brèche. Aucun vert : pas de confusion avec les tirs ennemis.
- **Risque** : petite sphère orange = même famille que le Pétard et les explosions. Taille 0,32 m et vitesse 18 à
  22 m/s limitent la confusion ; à valider depuis la caméra de jeu avec 8 tessons et 9 flammèches.
- **Budget de lisibilité** : `Fx.flame` n'y est pas soumis (seul `Fx.impact` l'est). Une gerbe de 8 tessons pose une
  flamme toutes les 0,05 s par tesson.
- **Seconde Couronne** : si le recul ennemi suit la règle F5 du héros (décélération 30 m/s²), une cible repoussée à 24
  est sortie du cône de 10,5 m avant les 0,5 s. La seconde vague ne toucherait que les cibles résistantes au recul.
  À vérifier en jeu avant tout réglage.
- **Flammèches et obstacles** : elles partent à 0,7 m de haut et meurent au premier mur. À vérifier contre les
  obstacles bas du centre de La Fonderie.
- **Cartes** : `levelup_model.gd` > `tags_for` déduit les étiquettes des clés de stat. Résultat : Double couronne
  affiche **« Faille »** (jeton `echo`), Acier vivant affiche « Défense », et 5 augments n'ont aucune étiquette
  (Flammèches, Gerbe, Rouille profonde, Allonge, Tempo volé). Aucune carte n'indique la pièce de kit visée.
- **Fiche Tab** : la ligne Armure liste la source brute `kit:blindage_reactif`.

## 4. Règles du projet

**Constantes en dur ajoutées par le lot**
- `kit_bolts.gd` : `HIT_RADIUS` 0,45 et hauteur de visée 0,65 (jeu) ; portée par défaut 6,0 ; `TRAIL_STEP`, `COLOR`,
  rayon 0,16 (visuel).
- `roster_kit.gd` : recul 2,0 des tessons (`_bolt_hit`) ; portée de vol `reach * 1.5` et hauteur 0,7
  (`_launch_embers`) ; secousse 0,35 (`_release_crown_echo`) ; anneau 1,1 m / 0,25 s (`store_impact`) ; valeurs de
  repli recopiées du JSON (10 / 18 / 9, 12 / 50 / 7 / 22 / 8, 0,5).
- `hud_model.gd` : 8 libellés et `ARMOR_POWER_LABEL` en dur (comme les lignes existantes, hors localisation).
- `loot_items.json` : les textes de Blindage réactif recopient `guard_armor_step` et `guard_armor_cap`.
- `budget.unit` : 8 unités ajoutées sans justification écrite (à reprendre par l'agent d'équilibrage).

| Règle | État |
|---|---|
| Autorité serveur | Conforme : dégâts par `Combat.hit`, armure de garde posée depuis `on_damage`, réduction de Tempo volé conditionnée à une touche validée |
| Déterminisme | Conforme : aucun tirage dans `kit_bolts.gd` ; cibles triées ; `ensure_kit_card` tire dans le flux de l'offre. **Effet de bord** : un tirage de plus par offre, donc les anciennes graines ne redonnent plus les mêmes offres (`data_version` 6) |
| Multijoueur | Projectiles simulés et affichés dans le même objet local, comme les remparts : rien n'est répliqué (dette existante). Marques de rouille : une seule étiquette par ennemi, dont le maximum change selon le dernier Fantassin qui frappe |
| Sauvegarde | `guard_armor` enregistré et restauré après les objets : correct. Projectiles et seconde Couronne non sauvés : sans objet, la suspension a lieu entre deux vagues |
| Tests | **Aucun fichier sous `tests/` dans le diff** alors que 6 fonctions pures sont ajoutées |
| Documentation | Le code cite « GDD Objets & raretés, F2 bis » : ce paragraphe n'existe pas. GDD Héros R8 ne liste pas les nouvelles stats |

## 5. Couverture

| Héros | attack | skill | ultimate | passive |
|---|---|---|---|---|
| Fantassin | **Allonge du vétéran** R/É | Boomerang Jumeau SR, Lame voyageuse R/É, Rappel fulgurant R/É, Lame en résonance R/É | Tempête élargie É | **Rouille profonde** SR |
| Brèche | Arches télescopiques R/É, Bélier résonant R/É | Tank résonant R/É, **Blindage réactif** R/É | Faille profonde SR/L | **Acier vivant** R/É |
| Sévère | Éclat d'obsidienne É, **Gerbe de tessons** R/É | Braises rampantes R/É, Cœur de fournaise SR/L, Soufflet ardent R/É, **Flammèches** R/É | **Double couronne** SR/L | — |
| Demain-9 | **Tempo volé** R/É | Seconde suspendue R/É, Nouvel appui SR/L | Paradoxe amplifié SR/L | Rythme vital R/É |

- **Trous** : passif de Sévère (le passif lui-même n'existe pas). À l'intérieur des pièces : percée et plongeon du
  Fantassin, plongeon de Brèche, attaque aérienne et braise de dash de Sévère, marque et coup de pied en dash de Demain-9.
- **Raretés** : les augments demandés (projectiles, armure → puissance) sont en rare / épique pour les deux héros :
  cohérent. Écarts : l'ultime du Fantassin est en épique seul quand les trois autres sont en super rare / légendaire ;
  son passif est en super rare seul. Le Fantassin n'a aucun augment légendaire. Aucun héros n'a d'augment commun.
- **Noms** : « Tempo volé » (attaque) contre « Temps volé » (passif du même héros) : à renommer. « Éclat
  d'obsidienne » ajoute un croissant alors que « Gerbe de tessons » lance des éclats : sens inversé. « Blindage
  réactif » contre « Plaques de blindage ». Hors lot : « Tank résonant » alors que Tank est un ennemi.

## 6. Règle de carte de kit

Cohérente avec F1 et F3 : la rareté de la carte remplacée est conservée, une seule variante par famille, `max_stacks`
respecté, Unique jamais remplacée, même flux que l'offre. Elle s'applique aussi aux relances et aux offres de boss.

Limites à écrire ou à corriger :
- Aucun augment commun : une offre entièrement commune ne reçoit jamais de carte de kit. Le taux réel est donc
  inférieur à 60 %.
- La carte remplacée est la première éligible de gauche à droite, même un effet légendaire (Cape du Dernier Souffle).
- Les cartes au plafond de stat sont éligibles (§1).
- R4 du GDD dit « objet uniforme parmi ceux de cette rareté » : ce n'est plus vrai pour la carte remplacée.

**Paragraphe proposé pour `design/gdd/objets-et-raretes.md`, après F2 :**

> **F2 bis — Carte de kit.** Un *augment de kit* est un objet qui porte `hero` et `kit`. Après F2, si l'offre n'en
> contient aucun, on tire `kit_offer_chance` (0,6, `progression.json`) dans le flux de l'offre. En cas de succès, la
> première carte dont la rareté possède un augment de kit disponible pour ce héros (exemplaires < `max_stacks`,
> famille absente de l'offre, stat sous son plafond) est remplacée par un augment de même rareté, tiré uniformément
> (trié par `id`). La rareté ne change jamais : F1 et F3 restent vrais. Il n'existe pas d'augment commun : une offre
> entièrement commune reste telle quelle. Vaut pour les offres de niveau, de boss et les relances ; jamais pour l'Unique.

## Corrections à faire avant de livrer

1. `src/gameplay/match/match_server.gd` > `_roll_offer` : remplacer le cas particulier de Sévère par une boucle sur
   toutes les stats d'augment (`crescent_count_add` et les 8 nouvelles) ; ajouter à `excluded` chaque clé dont
   `stat_block.get_breakdown(clé)["at_cap"]` est vrai.
2. `src/ui/levelup_model.gd` > `tags_for` : si l'objet porte un champ `tags`, le renvoyer tel quel ; ajouter
   `"tags"` aux 15 cartes de `loot_items.json` (ex. Double couronne `["Feu", "Ultime"]`, Flammèches
   `["Feu", "Compétence"]`, Acier vivant `["Passif", "Attaque"]`). Supprime « Faille » sur Double couronne.
3. `src/gameplay/player/roster_kit.gd` > `_release_crown_echo` : tester en jeu que la seconde vague touche. Sinon,
   viser avec la caméra au moment de l'écho au lieu de `_crown_echo_dir`, et lire le recul de l'écho dans
   `severe.json` > `ultimate.echo_knockback` (branche `ULTIMATE_HIT` de `_crescent_hit`).
4. `design/gdd/objets-et-raretes.md` : ajouter le paragraphe F2 bis ci-dessus ; `heros-et-competences.md` R8 : lister
   les 8 stats et leur pièce.
5. `tests/unit/` : ajouter les tests de `LootOffer.ensure_kit_card` (offre avec augment, chance 0, chance 1, aucune
   rareté éligible), `KitBolts.ember_targets` / `fan` / `fan_spread`, `HeroKit.armor_power` / `guard_armor_after`.
6. `assets/data/loot_items.json` > `ember_count_add_*.description` : « …projette N flammèche(s) à tête chercheuse vers
   les ennemis proches du sceau, d'abord ceux qui sont dehors. » ; `roster_kit.gd` > `_bolt_hit` : recul des
   flammèches lu dans `severe.json` > `skill.ember_knockback` (0 conseillé) au lieu du 5,0 de `_hit`.
7. `roster_kit.gd` > `_bolt_hit` et `_launch_embers`, `kit_bolts.gd` > `HIT_RADIUS` : sortir vers `severe.json`
   `attack.shard_knockback`, `attack.shard_radius`, `skill.ember_radius`, `skill.ember_flight_range`.
8. `src/gameplay/player/rust_marks.gd` > `add_mark` et `_refresh` : recevoir le seuil d'éclat (`passive.max_marks`)
   en second paramètre et passer au blanc chaud à `count >= seuil`, pas à `max_marks`.
9. `src/gameplay/player/player.gd` > `_deal_attack_hits` (bloc Tempo volé) : si la réduction est > 0 et que la
   recharge restait > 0, émettre `combo_cue.emit("tempo_cut")` et un flash court ; `loot_items.json` >
   `kick_cooldown_cut_*.name` : renommer (proposition : « Mesure d'avance »).
10. `src/ui/hud_model.gd` : `item_preview` affiche toujours la ligne `ARMOR_POWER_LABEL` pour un objet qui porte
    `armor_power_mult`, même inchangée ; `source_label` : `"kit:blindage_reactif"` → « Blindage réactif ».
    **Décision du créateur** : Acier vivant relève-t-il le taux et le plafond (actuel) ou le plafond seul ?

## Idées pour plus tard

1. **Passif jouable pour Sévère — « Braise royale »** : chaque touche de feu (croissant, pulsation, flammèche, tesson)
   pose une Braise sur l'ennemi (maximum 3, durée courte). La détonation du sceau et la Couronne consomment les
   Braises : dégâts en plus par Braise, et chaque ennemi consommé renvoie une flammèche vers la cible embrasée la plus
   proche. Lie attaque, compétence et ultime (règle 5 du GDD) et réutilise `kit_bolts.gd`. **Augment « Sacre de
   braise »** (passive, rare / épique) : +1 Braise maximum, et une flammèche de plus par ennemi consommé. Valeurs à
   fixer par l'agent d'équilibrage.
2. **Brèche** : donner au kit de base une version faible du lien garde → armure, pour que le passif ne dépende plus
   d'une carte ; compteur d'armure de garde sur l'icône de compétence.
3. **Carte de kit** : remplacer la carte éligible de plus basse rareté et jamais un effet légendaire ; créer un
   augment commun par héros pour que les offres communes soient éligibles.
4. **Trous à combler** : plongeon de Brèche, attaque aérienne de Sévère, marque de Demain-9 (durée, bonus), percée du
   Fantassin ; aligner l'ultime et le passif du Fantassin sur les raretés des autres héros.
5. **Noms** : « Éclat d'obsidienne » → « Troisième croissant » ; « Tank résonant » → « Garde résonante ».
