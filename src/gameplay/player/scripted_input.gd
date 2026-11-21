extends RefCounted
## Bot d'entrées scripté et déterministe (plan multijoueur, étape E00 « test d'or du solo »).
## Il fabrique un `InputFrame` par tick à partir du SEUL numéro de tick : aucun hasard, aucune lecture de la scène,
## aucune horloge réelle. Deux exécutions donnent donc exactement la même suite d'entrées.
## Motif : le héros avance en tournant en cercle (le lacet tourne d'un pas fixe par tick), attaque à intervalle
## régulier, dashe de temps en temps, lance sa compétence et tente son ultime plus rarement.
## Les valeurs ci-dessous décrivent un motif d'outil de test, pas de l'équilibrage : le jeu ne les lit jamais.
## Resservira aux bots locaux (E03c) puis réseau (E10c) : la seule dépendance est le héros qui reçoit les trames.
##
## Exemple :
##   var bot := ScriptedInput.new()
##   get_tree().physics_frame.connect(func() -> void: bot.feed(hero))   # avant le _physics_process du héros
##   # ou, sans héros : var frame := bot.frame_for(120)

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

## Rotation du lacet par tick (radians) : avec la vitesse de marche, donne un cercle de quelques mètres.
var yaw_step := 0.012
## Lacet au tick 0 (radians).
var yaw_start := 0.0
## Direction de marche relative à la caméra (y négatif = vers l'avant), longueur ≤ 1.
var move := Vector2(0.0, -1.0)
## Une attaque (front montant) tous les `attack_every` ticks.
var attack_every := 18
## Un dash tous les `dash_every` ticks (décalé de `dash_offset`).
var dash_every := 150
var dash_offset := 75
## La compétence tous les `skill_every` ticks (décalé de `skill_offset`).
var skill_every := 300
var skill_offset := 40
## L'ultime tous les `ultimate_every` ticks (refusé par le héros tant que la jauge n'est pas pleine).
var ultimate_every := 600
var ultimate_offset := 590
## Toutes les `pause_every` ticks, le héros s'arrête `pause_length` ticks (il frappe sur place) ; 0 = jamais.
var pause_every := 240
var pause_length := 60

## Nombre de trames déjà produites par `next_frame` / `feed` (numéro du prochain tick du bot).
var tick := 0


## Trame du tick `t` : fonction pure du numéro de tick et des réglages du motif.
func frame_for(t: int) -> RefCounted:
	var buttons := 0
	if attack_every > 0 and t % attack_every == 0:
		buttons |= InputFrame.ATTACK
	if dash_every > 0 and t % dash_every == dash_offset % dash_every:
		buttons |= InputFrame.DASH
	if skill_every > 0 and t % skill_every == skill_offset % skill_every:
		buttons |= InputFrame.SKILL
	if ultimate_every > 0 and t % ultimate_every == ultimate_offset % ultimate_every:
		buttons |= InputFrame.ULTIMATE
	var m := move
	if pause_every > 0 and t % pause_every >= pause_every - pause_length:
		m = Vector2.ZERO
	return InputFrame.make(t, m, yaw_start + yaw_step * float(t), buttons)


## Trame suivante (avance le compteur interne d'un tick).
func next_frame() -> RefCounted:
	var f := frame_for(tick)
	tick += 1
	return f


## Donne la trame suivante au héros (`player.submit_frame`). À appeler une fois par tick de simulation, avant le
## `_physics_process` du héros (ex. sur `SceneTree.physics_frame`), et pas pendant une pause : le héros ne
## consommerait pas la trame. Renvoie la trame envoyée, ou null si `hero` n'est pas valide.
func feed(hero: Object) -> RefCounted:
	if hero == null or not is_instance_valid(hero) or not hero.has_method("submit_frame"):
		return null
	var f := next_frame()
	hero.call("submit_frame", f)
	return f
