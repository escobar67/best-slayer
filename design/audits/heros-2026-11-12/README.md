# Audit des 4 héros — synthèse (2026-11-12)

Audit demandé par Juan David : visuels, actions, combos, sons. Trois agents ont lu le code et les données, sans lancer
le jeu. Détail dans ce dossier :

| Fichier | Contenu |
|---|---|
| `gameplay.md` | Ce que chaque kit fait vraiment, écarts code / données / GDD, combos proposés, couverture des augments |
| `visuels.md` | Animation et effet de chaque action, problèmes de fiabilité, plan d'amélioration |
| `son.md` | Son de chaque action, problèmes de fiabilité, plan de câblage avec la banque actuelle |
| `augments-coherence.md`, `augments-equilibrage.md` | Relecture du lot d'augments par kit livré le même jour |

Statut : **constats et propositions**. Rien ici n'est une décision validée tant que Juan David ne l'a pas dit.

## Constat commun aux quatre héros

1. **Les combos existent déjà en partie, mais on ne les voit pas.** Six enchaînements sont codés (reprise après la percée,
   finisher après le plongeon, tranche chargée après le rappel de la lame, marques…). Hors du hub, aucun texte, son ou
   effet ne dit au joueur qu'il vient d'en réussir un.
2. **Les clics sont avalés pendant les récupérations.** La mémoire d'entrée de 0,12 s prévue par le GDD n'est pas codée.
   C'est la première cause de commandes « pas fiables ».
3. **Les coups à distance n'ont pas d'impact.** Les remparts de Brèche, les croissants de Sévère et le retour de Demain-9
   touchent sans arrêt sur image ni secousse. L'arrêt sur image lui-même déplace le corps du héros (saut visuel).
4. **Le son est le poste le plus en retard.** 2 à 5 actions par héros sont muettes, « ultime prête » et la mort ne
   sonnent pour personne, et un son de boss (`boss_slam`) est joué par les héros en baissant la musique.
5. **Les couleurs des héros empiètent sur le code couleur des dangers** (anneaux de Sévère proches de la frappe du Tank,
   vert de Demain-9 proche des tirs, Brèche et Demain-9 du même violet).

## Par héros

### Fantassin Rouillé — le plus complet, le moins récompensé
- Points forts : kit lisible, la lame boomerang et les marques de rouille se répondent.
- À améliorer : la tranche chargée ne rapporte que +6 dégâts ; l'ultime ne dialogue avec rien ; préparation du
  finisher longue sans mémoire d'entrée. 5 actions sans son.
- Écart à trancher : finisher à 34 dans les données, 22 dans le GDD.
- Combo recommandé : **« Lame relais »** (un coup d'épée renvoie la lame en retour, plus fort).

### Brèche — puissante, mais son bouton de garde ne vaut pas le risque
- Points forts : identité de rempart claire, remparts à distance agréables.
- À améliorer : remplir le stock de garde demande trop de dégâts encaissés, donc appuyer deux fois de suite est aussi
  bon et plus sûr ; quatre attaques sont des « ondes qui repoussent » et éjectent les cibles au lieu de préparer la
  suite ; le passif d'armure valait 0 sans objet et ne se voyait nulle part ; son arc d'attaque et sa flambée d'aura ne
  s'affichent jamais (branche de code jamais atteinte).
- Déjà connu : score de puissance ≈ 1,36 pour une fenêtre de 0,95 à 1,05 (hors bande, arbitrage en attente).
- Combo recommandé : **« Parade parfaite »** (garde posée juste avant l'impact = stock plein).

### Sévère — la plus belle idée, la récompense à l'envers
- Points forts : flotter, lancer puis fendre les croissants, attaque aérienne : c'est le kit le plus original.
- À améliorer : faire détoner le sceau tôt fait PERDRE des dégâts (les pulsations restantes sont annulées) ; le
  passif « Braise royale » n'est qu'un nom ; l'attaque en dash est une charge au corps à corps hors sujet pour une
  héroïne à 83 PV ; clics avalés pendant le retour des croissants.
- Combo recommandé : **« Sceau armé »** (le sceau reste détonable plus longtemps et garde ses pulsations).

### Demain-9 — rapide, mais on joue à l'aveugle
- Points forts : mobilité, aller-retour, vol de vie au contact.
- À améliorer : on ne voit ni qui est marqué ni pour combien de temps ; la compétence seule fait moins qu'un coup de
  talon ; l'ultime plafonne à 36 dégâts par cible ; le soin du passif n'a aucun retour. Modèle à 421 850 triangles
  pour une norme de 15 à 25 000.
- Combo recommandé : **« Boucle temporelle »** (marque visible, et le retour sur une cible marquée rouvre le talon).

## Ordre de travail proposé

| Étape | Contenu | Statut |
|---|---|---|
| 1 | Augments par kit (projectiles de Sévère, armure → puissance de Brèche, carte de kit dans les offres) | Livré avec cet audit |
| 2 | Combos : signaler en arène les 6 combos existants, puis un combo par héros (ci-dessus) + mémoire d'entrée | À faire |
| 3 | Sons : 5 correctifs du service puis les 20 câblages faisables avec la banque actuelle | À faire |
| 4 | Effets : impact des coups à distance, arrêt sur image refait, couleurs propres aux héros, traînées d'armes | À faire |
| 5 | Nouveaux fichiers son (13 lots) et animations manquantes (3 par héros) | Demande des assets : à décider |

## Décisions qui reviennent à Juan David

- Dégâts du finisher du Fantassin : 34 (jeu actuel) ou 22 (GDD) ?
- Brèche est au-dessus de la bande de puissance : on baisse une valeur de base, ou on assume un tank plus fort ?
- Teintes propres à chaque héros pour ne plus toucher au code couleur des dangers (proposition dans `visuels.md`).
- Passif de Sévère : lequel (une piste figure dans `augments-coherence.md`) ?
- Modèles de Demain-9 et de Brèche à alléger (touche `assets/models/`, accord nécessaire).
