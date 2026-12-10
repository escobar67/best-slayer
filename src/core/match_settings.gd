extends Node
## Réglages de la prochaine partie, choisis dans le menu principal (GDD Menus & hub R3).
## mode : "complete" (20 vagues, boss à 10 et 20 min, boss final) ou "tranche" (8 vagues puis un boss).

var mode := "complete"
## 0 = graine aléatoire
var seed := 0
var hero := "fantassin"
## Carte de la partie (arena_maps.json) : « cour » (Cour des Astres, nuit) ou « radome » (Radôme 12, jour). Choisie
## sur l'écran de lancement ; la scène chargée la déclare (métadonnée `map_id`). Coop en ligne : carte par défaut.
var map := "cour"
## Niveau de difficulté (arena_waves.json → difficulties) : "normal", "difficile" ou "cauchemar".
var difficulty := "normal"
## Partie suspendue à reprendre (rempli par le menu principal)
var resume := {}
## Mutateurs de la prochaine partie (GDD Mutateurs de partie) : "auto" = tirage à la graine selon
## mutators.json ; "off" = aucun (scène lancée seule, tests) ; sinon une liste forcée "sang_chaud,nuit_neon"
## (essais, captures). Les lancements depuis le menu et le hub passent à "auto".
var mutators := "off"
## Arrivée des héros sur l'arène (HeroEntrance) : coupée par défaut (scène lancée seule, tests : les commandes sont libres
## dès le premier tick) ; les lancements depuis le menu et le hub la passent à vrai.
var intro := false
## Joueurs de la prochaine partie (plan multijoueur E03a) : liste de `{slot, hero_id, is_local, bot}`.
## Vide = solo classique : un seul héros, le nœud `Player` de la scène, avec le héros `hero` ci-dessus (menus, hub,
## sauvegarde et reprise ne lisent que `hero`). Non vide : le nœud `Player` reste le héros LOCAL (son héros est
## toujours `hero` ; il prend l'emplacement de la première entrée `is_local`, 1 sinon) et le directeur de vagues
## crée un héros par autre entrée (`bot: true` = piloté par le bot d'entrées scripté).
## Exemple : `[{"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false},
##            {"slot": 2, "hero_id": "breche", "is_local": false, "bot": true}]`
var players: Array = []
## Mode d'équipe transmis à `MatchServer.start` : "solo" (défaut), "coop" ou "pvp" (plan multijoueur E02b, E03a).
var team_mode := "solo"
## Mode Entraînement (outil de test, `practice_rules.gd`) : arène sans vagues, panneau F1 pour invoquer les boss et
## renforcer le héros. Pris en compte seulement depuis l'éditeur ; le directeur de vagues le remet à faux en le lisant.
var practice := false


## Revient au solo classique (aucun joueur supplémentaire, mode d'équipe « solo »).
func reset_players() -> void:
	players = []
	team_mode = "solo"
