# Tour 12 : corrections de la Fonderie et des modèles d'événement

Relues par le fil de contrôle dans le code et sur les images Blender. Rien vu dans Unreal : plafond 7.

## Fonderie, PR 529, tête c352c588 : fusion conseillée
- R36 tenu : ciel, château et cheminée étiquetés « LueurDeNuit », leur part de jour baisse avec Nuit Néon et remonte à la fin ; la capture du ciel suit.
- R37 tenu : le Fissureur prend une pierre calculée comme celle du sol ; pierre unie en secours si elle manque.
- Aucune image de ces deux corrections : à voir sur le PC (Nuit Néon à la Fonderie, dalles levées).
- Conflit de fusion : `production/HANDOFF.md` seul.

## Modèles d'événement, PR 530, tête bff4818e : fusion conseillée
Tests : match 34/34, check_models 0 écart.
- E45 tenu : boîtes pleines pour les héros seuls ; ennemis, coups, caméra et navigation les ignorent.
- E46 partiel, Marchand 6 : penché sur sa malle et masque éclairé, mais le bras de la balance monte par-dessus le chapeau et se lit mal de face, et le buste reste une masse lisse.
- E47 tenu, coffre 6,5 : tracés différents et effilés ; encore fins à 15 m.
- E61 (P3, certain) : l'épave du convoi n'arrête pas le héros. Attendu : mêmes boîtes simples. Réussite : le héros la contourne, les ennemis la traversent.

## Suite, tête abed6dbd (après la fusion de la PR 530)
- E46 tenu, Marchand 6,5 : le coude passe devant le buste, main et balance se lisent de face et à 15 m. Les plis du manteau se voient à peine : sans numéro, à juger sur PC.
- E61 tenu : l'épave du convoi arrête le héros. Match 34/34, check_models 0 écart.
- Ce commit est arrivé après la fusion : il lui faut une nouvelle PR.
