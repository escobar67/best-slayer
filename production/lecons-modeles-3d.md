# Leçons détaillées — modèles 3D des héros

Détail déplacé de `production/lecons.md` le 2026-11-24 (ce fichier devait rester sous 150 lignes). À relire en
entier avant toute retouche d'un modèle de héros.

## Modèles 3D des héros (refonte du 2026-11-17 au 2026-11-20)

### Ce que Juan David a refusé
- **Fantassin, retouches de l'ancien maillage** : deux versions retouchées ont été refusées. « Par pitié, regarde le splash art.
  Est-ce que ça y ressemble ? Recommence le modèle 3D pour ne pas te baser sur tes erreurs actuelles. »
- « C'est horrible mais par pitié regarde ce que tu fais » : jugé sur la seule planche face/dos, sans qu'il ait besoin d'ouvrir
  le jeu. Une planche de contrôle doit donc déjà être juste.
- Fantassin, après refonte : « Tu as très bien réussi pour les habits, mais les mains, la cape, l'épaulière et le visage ça va
  pas du tout. » Cape bleue : « un amas de texture » au lieu d'une cape. Cheveux à retravailler, pieds « un peu tordus ».
- « Ne t'arrête pas au strict minimum : s'il y a un visage avec un nez, le modèle doit en avoir un ; si tu vois des cheveux,
  il y a des cheveux à modéliser. »
- Épée du Fantassin : fine comme sur le splash art de référence, pas énorme comme sur un PNG ; arme et boomerang séparés du
  personnage (« pour qu'il puisse le lancer sans bugs »).
- Brèche, Sévère, Demain-9 : « les visages et coupes de cheveux ne ressemblent même pas aux splash arts », « ce ne sont pas les
  mêmes coupes ». « On est bien d'accord que tu reprends leurs modèles depuis 0 ? Ne repars pas sur tes anciennes erreurs. »
- Brèche : « un crâne LOOOONG », puis « est-ce que c'est un crâne humain, ça ? », « sa tenue a un problème, elle ne ressemble
  pas ». Ses cheveux vus de côté : « ça ne ressemble pas à des cheveux, ça ressemble à une proéminence du crâne », puis
  « ils flottent sur la tête, on dirait un chapeau ».
- Sévère : « elle a toujours un problème aux oreilles : elles sont super tombantes, parce que sur le splash art elle regarde
  d'un air hautain […] ses oreilles sont censées être plus hautes ». Pics « plutôt collés à son outfit, pas en lévitation ».
- Demain-9 : « le cou est retiré quand je regarde le profil, il est mis en arrière » ; cheveux « légèrement plus flottants
  comme sur le splash art » ; baskets à prendre dans le dossier des concepts.
- « Donc là, il n'y a aucun problème pour toi ? » : j'avais livré sans voir des défauts évidents. Ne jamais présenter un
  modèle comme réussi sans l'avoir contrôlé sous tous les angles.

### Pourquoi ces erreurs
- Je comparais seulement la vue de face au dessin. De face tout collait ; de profil et de dos, rien ne tenait.
- Les dessins montrent les têtes **menton levé** (Brèche, Sévère). Caler la tête sur ce dessin écrase le crâne, descend les
  oreilles et aplatit le visage. Il faut caler le visage dans la pose du dessin, puis remettre la tête droite.
- J'empilais des retouches locales (hauteur du crâne forcée, élargissement par rangées, oreilles déplacées) : chacune
  déformait un peu plus une tête humaine. Résultat : crâne carré, oreilles tombantes.
- Je jugeais avec la texture : elle cachait un visage plat comme un masque et des plis entre joue et oreille.
- Cheveux : épaisseur calculée dans la tête penchée au lieu de la tête droite, bord décollé du crâne de 4 à 6 mm,
  d'où l'effet « chapeau ».

### Ce qui marche (approuvé : « c'est quasiment parfait »)
- Repartir de zéro, jamais d'un ancien maillage. Tête MakeHuman (CC0) + 478 repères MediaPipe sur la référence HD
  (`design/art/trellis/<héros>_tpose_face.png`).
- Visage calé dans la pose du dessin, tête entière étirée **d'un seul bloc**, puis remise droite. Crâne et oreilles restent
  ceux d'une tête humaine ; seulement un léger agrandissement des oreilles si le dessin les montre grandes.
- Cheveux courts : coque qui suit le crâne, épaisseur nulle à la lisière, bord collé à la peau, cheveux courts peints sur la
  peau sous le bord, matière mate. Cheveux longs : coque + mèches (cartes alpha) arrêtées sur la silhouette du dessin.
- Corps texturé depuis la référence T-pose HD (recalage SIFT + plaque mince), dos depuis la planche de poses.
- Chaussures modélisées pour de vrai (semelle, empeigne) d'après les concepts, cape modélisée (pas une texture plaquée).
- Habits du Fantassin : réussis du premier coup (projection face/dos de la planche sur un corps en anneaux).

### Méthode pour les héros suivants
1. Lire la planche de poses, la référence HD et les scènes d'attaque (`vfx_*`, `wpn_*`) avant de modéliser.
2. Repartir de zéro ; réutiliser seulement le squelette et les animations du jeu (mêmes noms de nœuds).
3. Contrôler à chaque version : planche référence | face | 3/4 | profil | dos, **plus la géométrie sans texture**.
4. Se poser la question « est-ce une tête humaine ? » de profil et de dos avant d'envoyer quoi que ce soit.
5. Lister honnêtement ce qui ne va pas encore dans le compte rendu.
6. Intégration : mêmes noms de nœuds que l'ancien GLB, tests `tests/integration/heroes/` verts, captures depuis la caméra de jeu.
Outils : `tools/blender/heros_splash/` (voir son README).

### Articulations (2026-11-22)
- Refusé : « de sérieux problèmes d'articulations, bras, coudes, épaules », « je n'ai pas ce ressenti sur les personnages ».
  Les trois héros avaient été validés en T-pose seulement ; dans le jeu, chaque membre était un tube qui tournait d'un bloc.
- Cause : poids de peau calculés à la main le long de chaque tube, et aucun contrôle dans les poses du jeu avant l'intégration.
- Méthode : `tools/blender/heros_splash/README.md`, « Articulations » (poids repris du corps MakeHuman, plaques sur un seul os,
  planche de contrôle dans les vraies poses du jeu). Un héros ne s'intègre plus sans cette planche, comparée aux vues bras
  baissés de sa planche de référence. Une T-pose réussie ne prouve rien sur le héros en mouvement.

### Corps des héros refait (2026-11-22, soir)
- Refusé : après la reprise des poids, « je ne vois aucune diff », « répare les modèles pour qu'ils soient comme il se doit ».
  J'avais livré une correction invisible en jeu et renvoyé vers des fichiers. Une correction se juge dans le jeu, et se
  montre par une capture avant / après depuis la caméra de jeu, pas par un diff.
- Cause de fond : le corps était un assemblage de tubes. Refaire les poids d'une forme fausse ne suffit pas.
- Ce qui marche : corps MakeHuman mis aux mesures du squelette, habillé à la largeur du dessin, lié bras baissés
  (`tools/blender/heros_splash/README.md`, « Le corps »). Plaques sur un seul os, jamais allégées après coup.
- Pièges rencontrés : le dessin n'est ni symétrique ni aux proportions du squelette (repères de hauteur, corps centré
  sur les os) ; redresser la colonne os par os donne un ventre rond (tronc d'un bloc) ; le squelette de Sévère avait
  les épaules 11 cm trop larges (`os_x`) ; les cibles « race » de MakeHuman sont le corps entier, les cibles
  « universal … averageweight » sont vides.
- Blender tourne dans le cloud (module `bpy`) : pas besoin du PC de Juan David ni du MCP pour construire et contrôler.

### Silhouette comparée à la planche (2026-11-23)
- Refusé : « proportions difformes » (Demain-9), « bras en caoutchouc » (Sévère). Le corps du 22 avait été contrôlé en
  argile et dans les poses du jeu, jamais posé à côté de la planche. Toute livraison de personnage passe par
  `comparer_planche.py` : modèle et planche côte à côte, même pose, même hauteur.
- Causes : squelette qui n'a pas les proportions du dessin (bassin trop bas, axe pris au milieu des mains alors qu'un
  bras est dessiné plus long) ; gabarits tracés à la main, faux de 10 à 40 % (bras de Sévère 10 cm au lieu de 6,5, jambes
  de Demain-9 trop fines) ; membre qui prend le profil lisse du gabarit ; main posée dans une manchette ouverte ;
  texture lue sur le fond du dessin.
- Ce qui marche : mesurer les membres sur le dessin lui-même, ne suivre le dessin que dans ses grandes lignes pour garder
  muscles, coude et genou du corps, raccorder la main au même maillage. Une cible musculaire MakeHuman à 0,9 ne se voit
  pas ; il faut 1,3 et plus pour un corps sec.
- Un rendu Cycles surexposé ne dit rien de la peau en jeu : le jeu a son propre éclairage. Juger la matière sur la capture
  en jeu, la forme sur l'argile et la planche.

### Retour point par point sur Demain-9 et Sévère (2026-11-23, soir)
- Refusé : jambes « ultra fines », chevilles pas attachées aux chaussures, chaussures différentes, bras de la manche
  « énorme », gant qui suit la manche et pas le bras, cheveux ; pour Sévère, pieds, couleurs de la cape sur les jambes,
  cornes « enlevées », cape « bizarre sur les côtés ».
- Une comparaison d'ensemble ne suffit pas : après la silhouette, comparer chaque partie en gros plan (pieds, mains,
  tête, accessoires) à la planche, et chercher s'il existe une planche dédiée (`wpn_demain_9_sneakers_v1.png` existait).
- L'outil de contrôle ne dessinait pas les pièces attachées à un os : les cornes de Sévère étaient dans le jeu mais
  absentes de l'image envoyée. Une image de preuve qui omet une pièce passe pour une régression.
- Causes : gabarit des jambes relevé trop étroit sous les lames ; épaisseur du bras mise au facteur de sa hauteur (un
  avant-bras montre son petit côté de face) ; manche mesurée bras en croix, quand elle pend ; cape en cône au lieu de la
  silhouette de la planche ; jambes cachées par la robe texturées avec le tissu ; pieds à plat alors qu'elle flotte.
- Les planches ne sont pas cohérentes entre elles (avant-bras droit de Demain-9 : jaune bras en croix, ganté de noir bras
  baissés). Quand deux vues divergent, suivre celle que Juan David cite.

