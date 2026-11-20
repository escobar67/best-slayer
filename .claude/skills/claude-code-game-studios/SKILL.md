---
name: claude-code-game-studios
description: "Porte d'entrée du studio Best Slayer : lance le workflow complet (bs-avance) ou oriente vers une équipe bs-team-* ou une commande du kit Claude Code Game Studios. À utiliser pour « /claude-code-game-studios », « lance le studio », « ouvre le studio »."
argument-hint: "[avance | sujet | aide]"
user-invocable: true
allowed-tools: Read, Glob, Grep, Write, Edit, Bash, Agent, AskUserQuestion, Skill
disable-model-invocation: true
---

# /claude-code-game-studios — porte d'entrée du studio

Réponds en français, court. Cette commande ne fait rien elle-même : elle choisit le bon skill et le charge.
Le kit Claude Code Game Studios (agents de `.claude/agents/`, skills de `.claude/skills/`) est déjà installé dans ce dépôt ;
il n'y a rien à installer.

## 1. Lire la demande
- **Sans argument, ou « avance »** : charge `bs-avance` et suis-le (il choisit la tâche, pose une question si les
  priorités se valent, livre par PR et termine par le résumé « En jeu / Sous le capot »).
- **Un sujet** (« un nouveau boss », « le HUD », « ça rame ») : charge `bs-avance` avec ce sujet ; il passe par
  `bs-studio`, qui route vers l'équipe `bs-team-*` adaptée.
- **« aide », « où en est-on », « que peux-tu faire »** : ne code rien. Donne l'état en cinq lignes au plus
  (`production/HANDOFF.md`, PR ouvertes), puis les entrées utiles : `/bs-avance`, les équipes `bs-team-*`,
  et côté kit `/help`, `/sprint-status`, `/gate-check`, `/balance-check`, `/perf-profile`.
- **Une commande du kit nommée** (`/sprint-plan`, `/design-review`…) : charge ce skill tel quel.

## 2. Règles
- Lire `AGENTS.md` et `production/HANDOFF.md` avant toute modification (réservation par PR brouillon, pas de doublon).
- Jamais de push sur `main`, de force push ni de `reset --hard`. La livraison passe par `bs-livraison`.
- Une seule question au plus avant de commencer, et seulement si la cible n'est pas claire.

## 3. Suite
Termine par le résumé final de `bs-avance`, ou, en mode « aide », par la commande recommandée pour la prochaine étape.
