---
name: "bs-team-multijoueur"
description: "Équipe Multijoueur Best Slayer : avance le réseau par étapes (prototype 2 joueurs, poignée de main, instantanés, prédiction, compensation) sur le serveur autoritaire. À utiliser pour « multijoueur », « coop », « réseau », « PVP », « lobby »."
argument-hint: "[sujet]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion
---

# Équipe Multijoueur — Best Slayer

Charge d'abord le skill `bs-studio` (protocole commun, roster, portes G1-G8) et applique-le. Réponds en français. Aucun commit sans demande explicite. Le réseau est risqué : une étape à la fois, approbation entre chaque.

## Fondations déjà décidées
- **ADR-0006 (Accepted)** : simulation à tick fixe 60 Hz dans `_physics_process`, `MatchServer` autoritaire (local en solo, même processus), clients qui envoient des entrées horodatées, prédiction du héros local, interpolation du reste. Un client ne tire jamais de hasard de gameplay et ne valide jamais une action. Durées de gameplay en ticks.
- **ADR-0015 (Proposed)** : hôte-joueur d'abord (le serveur dédié reste compatible), poignée de main qui refuse si `data_version`, `content_hash` ou `gen_version` diffèrent, instantanés d'état avec interpolation, prédiction du héros, compensation de latence (historique de positions 250 ms), fonctions de mouvement pures partagées client/serveur, tout RPC porte un tick ou un numéro de séquence. Budgets visés : < 40 ko/s descendants et < 6 ko/s montants par client, paquets sous ≈ 1 200 octets ou fragmentés. **Cet ADR n'est pas validé** : ne le fige pas avant le prototype ; il ne passe `Accepted` que par Juan David ou `technical-director` sur sa confirmation explicite.
- Limites connues : l'hôte a un avantage de latence et peut tricher (acceptable en coop entre amis ; le PVP classé exigera un serveur dédié). NAT et relais (Steam ou redirection de port) dépendent du modèle économique : question pour Juan David, ne la tranche pas seul.

## Plan en 6 étapes (ADR-0015)
1. Prototype à 2 joueurs en local (mouvement + 1 ennemi) pour vérifier l'API réseau de Godot 4.7 (`docs/engine-reference/godot/modules/networking.md`).
2. Extraire `LocalInput` / `InputFrame` (ADR-0010).
3. Poignée de main + graine partagée.
4. Instantanés + interpolation.
5. Prédiction du héros local et réconciliation.
6. Compensation de latence et filtrage de pertinence.
Demande à Juan David quelle étape traiter (AskUserQuestion, 2 à 4 options selon l'état réel du code) ; relève d'abord ce qui existe déjà.

## Règles non négociables
Le serveur ne fait jamais confiance à une valeur du client ; aucun flux `Rng.stream` n'avance côté client ; aucune logique de gameplay dans `_process` ; tout le code de gameplay fonctionne avec N héros ; les effets visuels et sonores restent locaux et ne modifient jamais la simulation (ADR-0005) ; l'arrêt sur image ne touche pas `Engine.time_scale` ; en multijoueur il n'y a pas de pause.

## Phases pour chaque étape
- **Cadrage** : lis ADR-0006, ADR-0010, ADR-0011, ADR-0015, `design/gdd/gestion-de-partie.md` et `controleur-du-heros.md` ; écarts entre code et ADR signalés.
- **Prototype jetable** (`prototyper`, hors `src/`) : question précise, résultat en un court rapport (ce qui marche, ce qui casse, verdict). **Pause : décision de Juan David.**
- **Implémentation** (`network-programmer` mène ; `engine-programmer` pour le cœur ; `gameplay-programmer` pour les héros) : composants testables sans réseau d'abord (fonctions pures, codec d'instantanés).
- **Sécurité** (`security-engineer`) : validation des entrées, versions, triche de l'hôte, avant toute ouverture réseau.
- **Validation** (`qa-tester` indépendant) : tests GdUnit4 des fonctions pures ; deux instances en local avec latence et pertes simulées ; mêmes graines ⇒ même arène ; mesure de la bande passante vs budget.
- **Portes** : G1 relecture, G2 performance, G4 N héros, G6 `technical-director` (réseau et ADR), G7 story. Lobby et menus : appelle `bs-team-interface`.

## Rapport final
Rapport standard de `bs-studio` (section 6), avec l'étape traitée, les mesures réseau relevées et ce qui reste à décider.

## Suite
Livre via `bs-livraison` (branche, commits, PR, HANDOFF), puis propose la prochaine étape logique en une ligne.
