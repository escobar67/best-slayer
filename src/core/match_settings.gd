extends Node
## Réglages de la prochaine partie, choisis dans le menu principal (GDD Menus & hub R3).
## mode : "complete" (20 vagues, boss à 10 et 20 min, boss final) ou "tranche" (8 vagues puis un boss).

var mode := "complete"
## 0 = graine aléatoire
var seed := 0
var hero := "fantassin"
## Niveau de difficulté (arena_waves.json → difficulties) : "normal", "difficile" ou "cauchemar".
var difficulty := "normal"
## Partie suspendue à reprendre (rempli par le menu principal)
var resume := {}
## Mutateurs de la prochaine partie (GDD Mutateurs de partie) : "auto" = tirage à la graine selon
## mutators.json ; "off" = aucun (scène lancée seule, tests) ; sinon une liste forcée "sang_chaud,nuit_neon"
## (essais, captures). Les lancements depuis le menu et le hub passent à "auto".
var mutators := "off"
## Arène de la prochaine partie (GDD Arène procédurale) : "auto" = plan et univers tirés à la graine ; "off" = arène
## d'origine (scène lancée seule, tests) ; sinon un choix forcé "univers,contour,gabarit" (essais, captures), par
## exemple "astres_morts", "terminus,rond" ou ",octogone,anneau". Les lancements depuis le menu et le hub passent à "auto".
var arena := "off"
