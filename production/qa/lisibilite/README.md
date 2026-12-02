# Couverture du héros par ses propres effets (feuille de route M1)

Critère : le héros n'est jamais couvert à plus de 50 % par ses propres effets, sur 10 captures à 30 ennemis.
Outil : `tools/qa/mesure_couverture_heros.gd` (méthode et commande en tête du script).

| Héros | Pire capture | Rendu | Verdict | Rapport |
|---|---|---|---|---|
| Sévère, avant correctif | 63 % (attaque après dash : chiffre critique sur elle) | Forward+ | dépassé | `couverture-severe-vk-avant.md` |
| Sévère, après correctif | 24 % | Forward+ | tenu | `couverture-severe-vk.md` |
| Fantassin, avant correctif | 77 % (dash : images rémanentes et leur lueur) | Forward+ | dépassé | `couverture-fantassin-vk.md` |
| Fantassin, après correctif | 36 % (dash) | Forward+ | tenu | `couverture-fantassin-vk-apres.md` |
| Brèche | 24 % (dash) | Compatibilité* | tenu | `couverture-breche-v2.md` |
| Demain-9 | 32 % (dash) | Compatibilité* | tenu | `couverture-demain_9-v2.md` |

\* Mesurés en rendu de compatibilité, qui surestime la couverture (chiffres de dégâts non transparents) : en Forward+
ils seraient au plus aussi bas.

Correctif livré (2026-12-02) : un chiffre de dégâts qui recouvre le héros local devient transparent à 80 %
(`feedback.json > hero_readability > numbers > over_hero_transparency`).

Dash du Fantassin (2026-12-02, choix laissé à Claude par Juan David) : images rémanentes et sillon au sol s'effacent à
moins de 2 m du héros, invisibles sous 0,9 m, y compris à leur première image (`dash_trail.gd > near_fade_from/to`).
La traînée reste visible derrière lui.

L'outil donne aussi, au-dessus du seuil, la part de chaque groupe d'effets affiché seul : il nomme le coupable.

Non mesuré : « héros repérable en moins d'une seconde » (temps de perception : à juger par des joueurs).
