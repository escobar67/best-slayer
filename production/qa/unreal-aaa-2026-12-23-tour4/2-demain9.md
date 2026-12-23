# Tour 4 — Demain-9 : H28 à H32 (commit 300ccf4a, base 061ccdac)

Méthode : chemins relus du kit jusqu'à l'affichage en partie complète, les deux planches regardées et agrandies, comparaison à Godot. Tests hors moteur relancés (`run.sh vfx demain9`) : 51/51 verts. **Rien n'a été vu dans Unreal.** Les planches sont un rendu logiciel, avec des mannequins en boîtes, et ne montrent ni l'impact commun de la partie, ni l'arrêt sur image, ni le recul, ni les chiffres de dégâts. `Private/` = `unreal/BestSlayer/Source/BestSlayer/Private/`.

## Verdicts

- **H28 : `corrigé dans le code`.** `Private/Match/BSMatchBody.cpp:264` teste maintenant `ShowsFire()` et `Follows(Body)`. `ShowsFire` est faux seulement si `M_VfxGlow` et son repli manquent (`Private/Vfx/BSVfxWorld.cpp`, `Dress` puis `bFireShown`). Le sablier revient alors ; sinon il reste caché. Pas de test automatique sur ce cas.
- **H29 : `corrigé dans le code`.** L'étoile ne part plus de `LungeEnd`, mais de `OnDemainHit` (`BSVfxWorld.cpp:944`), branché et débranché avec le héros. Cas cherchés :
  - raté ou cible invulnérable : `Land` n'enregistre pas un coup à 0 dégât (`BSDemain9Kit.cpp:308`), donc pas d'étoile ;
  - cible tuée au contact : l'acteur est encore lu dans le même tick, l'étoile sort ;
  - plusieurs cibles : une étoile, puis des éclats ;
  - coup interrompu : `bStruck` est remis à faux (`BSDemainFx.cpp`, `Step`) ;
  - écho : étiquettes `elan_echo`, `elan_inverse`, `paradoxe`, donc filtrées.
  La fausse étoile a disparu. La lecture du touché vu de dos reste faible : voir H43.
- **H30 : `corrigé dans le code`, pose à voir en jeu.** La pointe finit à 25 cm de l'axe et à 1 m de haut (`vfx.json > demain_9 > lunge`, `BSDemainFx.cpp`, `Foot` et `Lances`). Planche `demain_percee_touche` : pointe sur l'ennemi, corps lisible. L'accord avec le pied animé n'est pas prouvé. Sur les grands boss, l'étoile quitte la pointe : H41.
- **H31 : `corrigé dans le code`.** Le rayon vient du kit (`BSVfxWorld.cpp:378`) et le flanc des lances de bord tombe dessus : 90 cm et 120 cm, à 1 cm près dans le test. Un mur les resserre, ce qui est voulu. Le bord lumineux s'éteint en fondu, donc la limite perçue est un peu en dedans, mais sous les 10 cm du critère (demi-largeur de 6 à 8 cm).
- **H32 : `corrigé dans le code`.** L'écho passe par la même fonction `Lances`, même côté (`HeavyHand`), même hauteur, force 0,55. L'Élan inversé remesure les murs sur son propre trajet. Planches `demain_elan` et `demain_elan_echo` superposables. Restent ses éclats, mal placés : H44.

## Nouveaux défauts

- [P2][certain] H41. Étoile bien au-dessus du coup sur les grands boss — le pied frappe à 1 m, l'étoile et sa lumière éclatent à mi-hauteur du boss : 3,9 m sur le Contremaître, 3 m sur l'Astrarique, 2,8 m sur le Grand Recycleur, 1,7 m sur la Mère Crachat. Le joueur ne relie plus l'éclat à son coup. Preuve : `BSVfxWorld.cpp:953` prend `Hit.ImpactPoint` tel quel, calculé à `Shape.Height * 0.5` (`Private/Hero/Demain9/BSDemain9KitComponent.cpp:405`) ; hauteurs dans `presentation.json > models > body`. L'impact commun est déjà ramené vers la hauteur du héros (`Private/Match/BSMatchFx.cpp:140`). Godot : la lance de l'Élan et ses éclats restent à 1 m (`src/vfx/demain_fx.gd:354-366`). Correction attendue : même bornage que `BSMatchFx.cpp:140`, à hauteur du pied. Critère de réussite : percée sur le Contremaître, étoile à moins de 60 cm de la pointe.
- [P2][certain pour le doublon, probable pour l'excès de blanc] H42. Deux impacts pour une seule touche — en partie complète, `ABSMatchFx::ShowHit` pose déjà éclat, étincelles et lumière sur chaque coup (`BSMatchFx.cpp:122-147`, créé par `BSMatchGameMode.cpp:138`). La nouvelle étoile de 1,1 m et sa lumière s'y ajoutent, à un autre point et une autre hauteur : risque de tache blanche sur la cible. La planche ne le montre pas. Godot : un seul éclat en étoile par touche (`src/core/feedback_service.gd:293`), l'Élan n'ajoutant que des éclats de temps et une lumière. Correction attendue : un seul point et une seule lumière, l'étoile de temps remplaçant l'éclat commun pour `dash_attack` et `elan`. Critère de réussite : capture au contact, une seule étoile, silhouette de l'ennemi lisible.
- [P2][probable] H43. Étoile de touche cachée par l'héroïne, vue de dos — c'est la vue la plus courante. Planche `demain_percee_touche`, 3e image : aucune étoile visible, seulement le sol éclairé ; à la 4e, trois petits éclats. De profil, elle se lit bien. Cause : elle naît sur la face avant de l'ennemi, dans l'axe, derrière le buste, et ne vit que 0,16 s. En jeu, le chiffre de dégâts, le recul et l'impact commun aident, donc touché et raté restent sans doute distincts, mais pas grâce à cette étoile. Correction attendue : la décaler du côté de la lance, ou la rapprocher de l'œil. Critère de réussite : deux captures de dos, touché et raté, qu'on distingue en cachant les chiffres.
- [P3][certain] H44. Éclats de l'écho loin de la cible touchée — quand l'écho de l'Élan touche, ses quatre éclats sortent au bout du trajet, à 25 cm de l'axe, même si l'ennemi est au milieu. Avec l'Élan inversé, l'écart peut atteindre plusieurs mètres. Preuve : `BSDemainFx.cpp`, `Echo`, `Sim.TimeShards(Ghost.Foot(Cfg, To), …)` ; les vrais points de touche sont reçus puis écartés par le filtre d'étiquette (`BSVfxWorld.cpp:947`). Correction attendue : éclats posés par `OnDemainHit` pour les étiquettes d'écho. Critère de réussite : ennemi à mi-trajet, éclats sur lui.
- [P3][probable] H45. La lance de l'Élan couvre l'ennemi visé — de dos, au contact, la lance de 42 cm et son écho blanchissent presque tout le corps ; il ne reste que la tête et une épaule. Preuve : planche `demain_elan`, 2e à 4e image. La percée, plus fine, laisse voir l'ennemi. Correction attendue : pointe plus fine ou moins forte sur le dernier mètre. Critère de réussite : au moins la moitié de la silhouette lisible au contact.

Déjà connu, toujours ouvert pour elle : **H23**. `UBSMatchHeroRig::AbandonCharge` traite Sévère et Brèche, pas Demain-9 (`Private/Match/BSMatchHeroRig.cpp:223-227`). Aux cartes, `ReleaseHero` relâche l'attaque et l'Élan part seul.

## Lisibilité et régressions
- Lances de bord : elles disent la largeur sans charger l'image. Vues de dos, la perspective les rend inégales (gauche épaisse, droite fine) ; elles s'arrêtent au corps, la portée devant n'étant dite que par la pointe.
- Trop de blanc : non pour la percée, limite pour l'Élan au contact (H42, H45).
- Mur : pointe et bords s'arrêtent devant la pierre, côté rechangé si la place manque ; vérifié dans le code et les tests, sans image.
- Sévère, Brèche, Fantassin : aucune régression trouvée. Le lot ne touche que la branche Demain-9 et ses réglages ; `DemainThrust`, retiré, n'a plus d'appelant.

## Demain-9 : 7/10 (aperçu hors moteur et lu dans le code)
Les cinq écarts sont corrigés, y compris sur raté, cible invulnérable, cible tuée, plusieurs cibles et coup coupé.
Plafond de 7 sans image du moteur ; restent l'étoile mal placée sur les boss, l'impact en double et H23.

Ce qui est déjà bon : pointe sur la cible, largeur honnête tirée du kit, écho qui rejoue vraiment le même geste.
