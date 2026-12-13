extends SceneTree
## Fabrique les clips dédiés du kit d'un héros (audit AAA 2026-12-09, constat 9 : « plus aucun clip joué à une autre
## vitesse que 1 pour simuler un autre geste »). Un seul outil pour les quatre héros : Fantassin (ancien squelette
## Mixamo, avant sa cuisson sur le modèle Tripo), Sévère, Demain-9 et Brèche (directement sur leur modèle Tripo).
##
## Chaque pièce du kit reçoit son propre geste, tranché dans un clip source et joué à vitesse 1 :
## - clips de la Universal Animation Library 1 et 2 de Quaternius (CC0) reciblés par `recibler_ual_fantassin.gd`
##   (`--cible=` le modèle du héros ; bibliothèque intermédiaire « src », hors dépôt) ;
## - ou clips déjà portés par le modèle (banque de Sévère, coups de pied de Demain-9…), retranchés.
## Une tranche peut porter un rythme (`rate`, secondes de source par seconde de clip) : il rend aux coups de pied de
## Demain-9 leur vitesse d'origine (clips Mixamo étirés à 1 s par `bake_demain_9_motion.gd`, ×2,17 plus lents) ; le
## clip fabriqué, lui, est joué à vitesse 1.
## Démarrage et arrêt de course sont composés (repos → course avec appui vers l'avant ; course → repos avec freinage).
## Le moment de l'impact est mesuré et rangé dans la méta `impact` du clip (s) : pointe de l'épée la plus rapide
## (Fantassin) ou main / pied le plus rapide (`impact = limbs`) ; l'animateur cale ce moment sur le premier tick actif.
## Héros qui marchent (`ground`) : aucune image ne passe sous le sol (sommets du maillage mesurés, hanche remontée).
##
## Chaîne (téléchargement CC0 sur opengameart.org, hors dépôt) :
##   godot --headless --path . -s res://tools/art/recibler_ual_fantassin.gd -- [--cible=<scène du héros>] \
##     <UAL.glb> <brut.res> <clip>…        (clips listés dans `HEROES.<héros>.ual`)
##   godot --headless --path . -s res://tools/art/fabriquer_kit_heros.gd -- <héros> <brut.res>
##   Fantassin seulement, ensuite : godot --headless --path . -s res://tools/art/cuire_animations_tripo.gd -- kit
## `-- <héros> <brut.res> sonde [clip…]` : durée de chaque clip source et instants où main / pied vont le plus vite
## (pour choisir les tranches).
## Sorties : `HEROES.<héros>.out`.

const FPS := 30.0
## Extrémités mesurées pour l'impact `limbs` (os Mixamo).
const LIMBS := ["mixamorig_LeftHand", "mixamorig_RightHand", "mixamorig_LeftFoot", "mixamorig_RightFoot"]
## Par héros : scène cible, bibliothèques déjà portées à ajouter, sortie, repos et course (démarrage / arrêt), mesure
## de l'impact, tranches `pièce → [clip, début (s de source), fin, rythme = 1]`, poses tenues en boucle
## `pièce → [clip, a, b, durée]`, pièces dont l'impact est mesuré, os de l'impact par pièce (défaut : `LIMBS`),
## instants d'impact imposés `impacts : pièce → s de source` (sinon mesurés), démarrage `[durée, penché °]`, arrêt
## `[durée, penché °, flexion m]`, clips UAL à recibler (documentation).
const HEROES := {
	"fantassin": {
		"scene": "res://assets/models/characters/chr_fantassin_anim.glb",
		"libs": {"ual": "res://assets/animations/fantassin_ual.res"},
		"out": "res://assets/animations/fantassin_kit.res",
		"idle": "ual/Sword_Idle", "run": "run", "impact": "sword", "ground": false,
		"slices": {
			"combo_1": ["src/Sword_Regular_A", 0.0, 0.43],      # coup 1 : remontée en diagonale
			"combo_2": ["src/Sword_Regular_B", 0.0, 0.53],      # coup 2 : redescente de haut en bas
			"combo_3": ["src/Sword_Attack", 0.0, 0.95],         # finisher : lame levée à deux temps, frappe au sol
			"rising": ["src/Sword_Regular_C", 0.22, 0.75],      # Lame montante : bond, lame qui monte
			"charge_release": ["src/Sword_Regular_C", 0.64, 1.30],  # Estoc chargé : fente, lame tendue devant
			"spin": ["src/Melee_Hook", 0.0, 0.47],              # Moulinet : grand revers (le modèle tourne aussi)
			"dash_attack": ["src/Sword_Dash_RM", 0.0, 0.55],    # attaque en dash : ruée basse, lame en avant
			"dash": ["src/Shield_Dash_RM", 0.0, 0.40],          # dash : buste plongé vers l'avant
			"skill_throw": ["src/OverhandThrow", 0.18, 0.95],   # Lame boomerang : lancer par-dessus l'épaule
			"jump_start": ["src/Jump_Start", 0.12, 0.55],       # impulsion (l'accroupi d'avant le saut est retiré)
			"land": ["src/Jump_Land", 0.12, 0.75],              # réception : genoux qui amortissent
			"hit_front": ["src/Hit_Chest", 0.0, 0.33],          # coup reçu de face
			"hit_heavy": ["src/Idle_Shield_Break", 0.0, 0.70],  # gros coup : bras rejetés, garde brisée
		},
		# Estoc chargé tenu : boucle d'une seconde entre deux instants de la fente armée (la lame tremble)
		"holds": {"charge_hold": ["src/Sword_Regular_C", 0.64, 0.60, 1.0]},
		"strikes": ["combo_1", "combo_2", "combo_3", "rising", "charge_release", "spin", "dash_attack", "skill_throw"],
		"start": [0.27, 14.0], "stop": [0.36, -10.0, 0.07],
		"ual": ["Sword_Regular_A", "Sword_Regular_B", "Sword_Regular_C", "Sword_Dash_RM", "Shield_Dash_RM",
			"OverhandThrow", "Melee_Hook", "Idle_Shield_Break", "Sword_Attack", "Jump_Start", "Jump_Land", "Hit_Chest"],
	},
	# Sévère lévite (robe portée par le tronc, PR 259) : rien que ses propres clips et sa banque, jambes en lévitation
	# telles que la cuisson les a posées ; pas de recalage au sol (le modèle flotte, `levitation.hover_height`).
	"severe": {
		"scene": "res://assets/models/characters/chr_severe_tripo.tscn",
		"libs": {},
		"out": "res://assets/animations/severe_tripo_kit.res",
		"idle": "banque/Spell_Simple_Idle_Loop", "run": "Float", "impact": "limbs", "ground": false,
		"slices": {
			"combo_1": ["banque/Punch_Cross_Gauche", 0.12, 0.80],  # croissant lancé de la main gauche
			"combo_2": ["banque/Punch_Cross", 0.12, 0.80],         # puis de la main droite
			"combo_3": ["banque/Explosion", 0.0, 0.80],            # bras levés, frappe des deux bras
			"charge_release": ["Cast_Split", 0.0, 0.67],           # Éventail d'éclats : les deux mains s'écartent
			"ember_rise": ["banque/Poussee_Double", 0.0, 0.70],    # Envol de braise : poussée des deux mains
			"dash_attack": ["Cast_Right", 0.0, 0.46],              # attaque en dash : croissant lancé de la droite
			"plunge": ["Air_Cast", 0.0, 0.67],                     # sort aérien
			"skill": ["Seal", 0.0, 0.54],                          # Sceau de braise : sceau posé de la main gauche
			"ult_windup": ["Charge", 0.0, 0.80],                   # Couronne : préparation
			"ultimate": ["Crown", 0.0, 0.79],                      # Couronne ardente
			"dash": ["Dash", 0.0, 0.38],
			"jump_start": ["Rise", 0.0, 0.54],
			"land": ["Land", 0.0, 0.54],
			"hit_front": ["banque/Hit_Chest", 0.0, 0.33],
			"hit_heavy": ["banque/Hit_Head", 0.0, 0.42],
		},
		"holds": {},
		"strikes": ["combo_1", "combo_2", "combo_3", "charge_release", "ember_rise", "dash_attack", "plunge", "skill"],
		"start": [0.3, 8.0], "stop": [0.36, -6.0, 0.0],
		"ual": [],
	},
	# Demain-9 court au sol : ses coups de pied Mixamo rendus à leur vitesse d'origine (rythme 1/0,46), clips UAL pour
	# les gestes qui manquaient ; chaque image reste au sol.
	"demain_9": {
		"scene": "res://assets/models/characters/chr_demain_9_tripo.tscn",
		"libs": {},
		"out": "res://assets/animations/demain_9_tripo_kit.res",
		"idle": "Idle_Loop", "run": "Sprint_Loop", "impact": "limbs", "ground": true,
		"slices": {
			"combo_1": ["kick_jab", 0.0, 1.0, 2.174],        # coup de pied rapide
			"combo_2": ["kick_hook", 0.0, 1.0, 2.174],       # coup de pied de côté
			"combo_3": ["kick_heel", 0.0, 1.0, 2.174],       # coup de pied haut (finisher)
			"heel_echo": ["kick_mma", 0.0, 1.0, 2.174],      # Talon à retardement : coup de pied circulaire
			"charge_release": ["src/Shield_Dash_RM", 0.0, 0.55],  # Élan : ruée épaule en avant
			"dash_attack": ["kick_skate", 0.0, 1.0, 2.174],  # attaque en dash : coup de pied après la glissade
			"dive_bounce": ["flip_jump", 0.20, 0.75],        # Piqué : rebond en salto arrière
			"dive_land": ["kick_drop", 0.38, 1.0],           # Piqué raté : réception
			"skill_out": ["src/Roll", 0.0, 0.55],            # Aller-retour : pas en avant (roulade)
			"skill_return": ["src/Slide_Exit", 0.0, 0.55],   # retour à l'ancre : sortie de glissade
			"ult_step": ["src/NinjaJump_Land", 0.0, 0.40],   # Trois secondes d'avance : appui
			"dash": ["Slide_Start", 0.0, 0.50],              # glissade
			"jump_start": ["NinjaJump_Start", 0.10, 0.60],
			"land": ["src/Jump_Land", 0.12, 0.75],
			"hit_front": ["Hit_Chest", 0.0, 0.33],
			"hit_heavy": ["src/Idle_Shield_Break", 0.0, 0.70],  # gros coup : bras rejetés, garde brisée
		},
		# Piqué : jambe tendue vers le sol, tenue pendant la descente (image du coup plongeant, qui vibre à peine)
		"holds": {"dive": ["kick_drop", 0.36, 0.40, 0.5]},
		"strikes": ["combo_1", "combo_2", "combo_3", "heel_echo", "charge_release", "dash_attack", "ult_step"],
		# Coups de pied Mixamo : contact à 39 % du clip étiré (0,18 s sur 0,46, `bake_demain_9_motion.gd`)
		"impacts": {"combo_1": 0.39, "combo_2": 0.39, "combo_3": 0.39, "heel_echo": 0.39, "dash_attack": 0.39},
		"start": [0.24, 16.0], "stop": [0.33, -10.0, 0.06],
		"ual": ["Shield_Dash_RM", "Slide_Exit", "NinjaJump_Land", "Idle_Shield_Break", "Roll", "Jump_Land"],
	},
	# Brèche : poings et remparts ; clips UAL pour la garde, la poussée, le bond, la chute du rempart et l'ultime.
	"breche": {
		"scene": "res://assets/models/characters/chr_breche_tripo.tscn",
		"libs": {},
		"out": "res://assets/animations/breche_tripo_kit.res",
		"idle": "Idle_Shield_Loop", "run": "Walk_Loop", "impact": "limbs", "ground": true,
		"slices": {
			"combo_1": ["Punch_Cross", 0.0, 0.80],             # droite
			"combo_2": ["Punch_Jab", 0.0, 0.70],               # gauche
			"combo_3": ["Shield_OneShot", 0.0, 0.83],          # rupture : frappe des remparts
			"charge_release": ["src/Push_Loop", 0.0, 0.70],    # Poussée des remparts
			"leap": ["src/NinjaJump_Start", 0.0, 0.60],        # Bond du bélier
			"dash_attack": ["src/Melee_Hook", 0.0, 0.70],      # attaque en dash : grand crochet
			"plunge_land": ["src/Sword_Attack", 0.32, 1.20],   # Chute du rempart : frappe au sol à deux mains
			"guard_up": ["src/Sword_Block", 0.0, 0.50],        # Remparts impériaux : garde levée
			"skill_throw": ["OverhandThrow", 0.0, 1.0],        # remparts lancés
			"ult_windup": ["src/Spell_Simple_Enter", 0.0, 0.53],  # Citadelle : rassemble
			"ultimate": ["src/Sword_Regular_C", 0.35, 1.15],      # Citadelle de Faille : poussée des deux mains
			"dash": ["Shield_Dash", 0.0, 0.60],
			"jump_start": ["Jump_Start", 0.12, 0.55],
			"land": ["src/Jump_Land", 0.12, 0.75],
			"hit_front": ["Hit_Chest", 0.0, 0.33],
			"hit_heavy": ["src/Idle_Shield_Break", 0.0, 0.70],  # gros coup : bras rejetés, garde brisée
		},
		"holds": {
			"charge_hold": ["src/Sword_Block", 0.50, 0.70, 1.0],   # Mur d'acier tenu
			"plunge": ["src/Sword_Attack", 0.26, 0.30, 0.5],       # chute : bras levés
		},
		"strikes": ["combo_1", "combo_2", "combo_3", "charge_release", "dash_attack", "plunge_land", "skill_throw",
			"ultimate"],
		# Poussée : bras tendus dès le début de la boucle (la mesure retiendrait un pas des pieds)
		"impacts": {"charge_release": 0.1},
		"start": [0.3, 10.0], "stop": [0.36, -8.0, 0.06],
		"ual": ["Sword_Block", "Melee_Hook", "NinjaJump_Start", "Idle_Shield_Break", "Push_Loop", "Jump_Land",
			"Sword_Attack", "Spell_Simple_Enter", "Sword_Regular_C"],
	},
}

var _cfg: Dictionary
var _model: Node3D
var _sk: Skeleton3D
var _ap: AnimationPlayer
var _sk_path := ""
var _fwd := Vector3.FORWARD
## Haut du monde dans le repère du squelette (les squelettes Mixamo des GLB sont couchés).
var _up := Vector3.UP
var _hips := -1
var _skin_cache := {}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() < 2 or not HEROES.has(args[0]):
		push_error("usage : -- <héros %s> <bibliothèque brute reciblée.res> [sonde [clip…]]" % [HEROES.keys()])
		quit(1)
		return
	_cfg = HEROES[args[0]]
	_model = (load(str(_cfg.scene)) as PackedScene).instantiate() as Node3D
	root.add_child(_model)
	await process_frame
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D
	_ap = _model.find_child("RosterMotion", true, false) as AnimationPlayer
	if _ap == null:
		_ap = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib_name: String in _cfg.libs:
		_ap.add_animation_library(lib_name, load(str(_cfg.libs[lib_name])) as AnimationLibrary)
	if ResourceLoader.exists(args[1]) or FileAccess.file_exists(args[1]):
		_ap.add_animation_library("src", load(args[1]) as AnimationLibrary)
	_sk_path = str(_ap.get_node(_ap.root_node).get_path_to(_sk))
	_hips = _sk.find_bone("mixamorig_Hips")
	var foot := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftFoot")).origin
	var toe := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftToeBase")).origin
	_up = (_sk.global_basis.orthonormalized().inverse() * Vector3.UP).normalized()
	var ft := toe - foot
	_fwd = (ft - _up * ft.dot(_up)).normalized()
	if args.size() > 2 and args[2] == "sonde":
		_probe(args.slice(3))
		quit()
		return
	var sword := _model.find_child("Epee", true, false) as MeshInstance3D if str(_cfg.impact) == "sword" else null
	var lib := AnimationLibrary.new()
	for piece: String in _cfg.slices:
		var s: Array = _cfg.slices[piece]
		var anim := _slice(str(s[0]), float(s[1]), float(s[2]), float(s[3]) if s.size() > 3 else 1.0)
		if piece in _cfg.get("impacts", {}):
			# Contact connu de la source (ex. coups de pied Mixamo : 39 % du clip étiré), ramené au temps du clip
			var rate := float(s[3]) if s.size() > 3 else 1.0
			anim.set_meta("impact", clampf((float(_cfg.impacts[piece]) - float(s[1])) / rate, 0.0, anim.length))
		elif piece in _cfg.strikes:
			anim.set_meta("impact", _impact(anim, sword))
		lib.add_animation(piece, anim)
		print("pièce ", piece, " %.3f s" % anim.length, " impact %.3f" % float(anim.get_meta("impact", -1.0)))
	for piece: String in _cfg.holds:
		var h: Array = _cfg.holds[piece]
		lib.add_animation(piece, _hold(str(h[0]), float(h[1]), float(h[2]), float(h[3])))
	lib.add_animation("run_start", _run_start())
	lib.add_animation("run_stop", _run_stop())
	var err := ResourceSaver.save(lib, str(_cfg.out))
	print("écrit ", _cfg.out, " err=", err)
	quit(err)


## Durée et pics de vitesse des mains et des pieds de chaque clip `clips` (tous si vide).
func _probe(clips: PackedStringArray) -> void:
	var list := Array(clips) if not clips.is_empty() else Array(_ap.get_animation_list())
	print("sol au repos : %.3f m" % _lowest())
	for clip: String in list:
		var anim := _ap.get_animation(clip)
		var peaks := []
		var prev := {}
		var frames := roundi(anim.length * FPS)
		for f in frames + 1:
			var t := anim.length * f / frames
			_sample(clip, t)
			for bone: String in LIMBS:
				var p := _sk.get_bone_global_pose(_sk.find_bone(bone)).origin
				if prev.has(bone):
					peaks.append([p.distance_to(prev[bone]) * FPS, t, bone.trim_prefix("mixamorig_")])
				prev[bone] = p
		peaks.sort_custom(func(a: Array, b: Array) -> bool: return a[0] > b[0])
		var top := ""
		for p: Array in peaks.slice(0, 4):
			top += " %s@%.2f(%.1f)" % [p[2], p[1], p[0]]
		print("%s %.2f s :%s" % [clip, anim.length, top])


## Pose du clip `clip` à `t` : rotations locales de tous les os et position de la hanche.
func _sample(clip: String, t: float) -> Array:
	_ap.play(clip)
	_ap.seek(clampf(t, 0.0, _ap.get_animation(clip).length), true)
	_ap.pause()
	var rots: Array[Quaternion] = []
	for b in _sk.get_bone_count():
		rots.append(_sk.get_bone_pose_rotation(b))
	return [rots, _sk.get_bone_pose_position(_hips)]


func _new_anim(length: float) -> Array:
	var anim := Animation.new()
	anim.length = length
	anim.step = 1.0 / FPS
	var tracks := PackedInt32Array()
	for b in _sk.get_bone_count():
		var t := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(t, "%s:%s" % [_sk_path, _sk.get_bone_name(b)])
		tracks.append(t)
	var hp := anim.add_track(Animation.TYPE_POSITION_3D)
	anim.track_set_path(hp, "%s:mixamorig_Hips" % _sk_path)
	return [anim, tracks, hp]


func _key(made: Array, time: float, pose: Array) -> void:
	if bool(_cfg.ground):
		pose = _grounded(pose)
	var anim := made[0] as Animation
	var tracks := made[1] as PackedInt32Array
	var rots: Array = pose[0]
	for b in tracks.size():
		anim.rotation_track_insert_key(tracks[b], time, rots[b])
	anim.position_track_insert_key(int(made[2]), time, pose[1])


## Tranche [from, to] (s de source) de `clip`, `rate` s de source par s de clip.
func _slice(clip: String, from: float, to: float, rate := 1.0) -> Animation:
	var length := (to - from) / rate
	var made := _new_anim(length)
	var frames := maxi(1, roundi(length * FPS))
	for f in frames + 1:
		var time := length * f / frames
		_key(made, time, _sample(clip, from + time * rate))
	return made[0]


## Boucle tenue : pose `a` → pose `b` → pose `a` sur `length` s.
func _hold(clip: String, a: float, b: float, length: float) -> Animation:
	var made := _new_anim(length)
	var pa := _sample(clip, a)
	var pb := _sample(clip, b)
	for f in 3:
		_key(made, length * f / 2.0, pb if f == 1 else pa)
	(made[0] as Animation).loop_mode = Animation.LOOP_LINEAR
	return made[0]


## Mélange de deux poses (`w` = part de `b`), buste penché de `lean` rad, hanche baissée de `dip` m.
func _mix(a: Array, b: Array, w: float, lean: float, dip: float) -> Array:
	var rots: Array[Quaternion] = []
	for i in (a[0] as Array).size():
		rots.append(((a[0] as Array)[i] as Quaternion).slerp((b[0] as Array)[i], w))
	var hips: Vector3 = (a[1] as Vector3).lerp(b[1], w)
	var axis := _up.cross(_fwd).normalized()   # tourner autour de cet axe penche vers l'avant
	var tilt := Quaternion(axis, lean)
	rots[_hips] = tilt * rots[_hips]
	# Le bassin est la racine du squelette : la hauteur se règle dans son repère (échelle du squelette comprise)
	hips -= _up * dip / maxf(_sk.global_basis.get_scale().y, 0.0001)
	return [rots, hips]


func _run_start() -> Animation:
	var dur := float(_cfg.start[0])
	var lean_deg := float(_cfg.start[1])
	var made := _new_anim(dur)
	var idle := _sample(str(_cfg.idle), 0.0)
	var frames := roundi(dur * FPS)
	for f in frames + 1:
		var time := dur * f / frames
		var k := float(f) / frames
		var w := k * k * (3.0 - 2.0 * k)
		var lean := deg_to_rad(lean_deg) * sin(PI * k) + deg_to_rad(lean_deg) * 0.3 * k
		_key(made, time, _mix(idle, _sample(str(_cfg.run), time), w, lean, 0.0))
	return made[0]


func _run_stop() -> Animation:
	var dur := float(_cfg.stop[0])
	var made := _new_anim(dur)
	var frames := roundi(dur * FPS)
	for f in frames + 1:
		var time := dur * f / frames
		var k := float(f) / frames
		var w := 1.0 - pow(1.0 - k, 2.0)
		_key(made, time, _mix(_sample(str(_cfg.run), time), _sample(str(_cfg.idle), time), w,
			deg_to_rad(float(_cfg.stop[1])) * sin(PI * k), float(_cfg.stop[2]) * sin(PI * k)))
	return made[0]


## Instant (s) de la frappe dans `anim` : la pointe de l'épée (`sword`) ou la main / le pied le plus rapide.
func _impact(anim: Animation, sword: MeshInstance3D) -> float:
	var lib := AnimationLibrary.new()
	lib.add_animation("x", anim)
	if _ap.has_animation_library("mesure"):
		_ap.remove_animation_library("mesure")
	_ap.add_animation_library("mesure", lib)
	var hand := _sk.find_bone("mixamorig_RightHand")
	var tip_local := sword.transform * Vector3(0.0, sword.get_aabb().end.y, 0.0) if sword != null else Vector3.ZERO
	var best := 0.0
	var best_t := 0.0
	var prev := {}
	var frames := roundi(anim.length * FPS)
	for f in frames + 1:
		var t := anim.length * f / frames
		_ap.play("mesure/x")
		_ap.seek(t, true)
		_ap.pause()
		var points := {}
		if sword != null:
			points["epee"] = _sk.global_transform * _sk.get_bone_global_pose(hand) * tip_local
		else:
			for bone: String in LIMBS:
				points[bone] = _sk.global_transform * _sk.get_bone_global_pose(_sk.find_bone(bone)).origin
		for key: String in points:
			if prev.has(key) and (prev[key] as Vector3).distance_to(points[key]) > best:
				best = (prev[key] as Vector3).distance_to(points[key])
				best_t = t
		prev = points
	return best_t


## `pose` posée sur le squelette, hanche remontée si un sommet du maillage passe sous le sol (y = 0).
func _grounded(pose: Array) -> Array:
	var rots: Array = pose[0]
	for b in rots.size():
		_sk.set_bone_pose_rotation(b, rots[b])
	_sk.set_bone_pose_position(_hips, pose[1])
	var low := _lowest()
	if low >= 0.0:
		return pose
	var lifted: Vector3 = (pose[1] as Vector3) + _sk.global_basis.inverse() * Vector3(0.0, -low, 0.0)
	return [rots, lifted]


## Hauteur monde du sommet le plus bas des maillages skinnés du modèle (un sommet sur 8, skinning linéaire).
func _lowest() -> float:
	var low := INF
	for mi: MeshInstance3D in _model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null or mi.mesh == null:
			continue
		if not _skin_cache.has(mi):
			var all := []
			for surf in mi.mesh.get_surface_count():
				all.append(mi.mesh.surface_get_arrays(surf))
			_skin_cache[mi] = all
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := mi.skin.get_bind_bone(i)
			if b < 0:
				b = _sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(_sk.global_transform * _sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		for arrays: Array in _skin_cache[mi]:
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			var per := bones.size() / verts.size()
			var v := 0
			while v < verts.size():
				var y := 0.0
				for k in per:
					var w := weights[v * per + k]
					if w > 0.0:
						y += w * (mats[bones[v * per + k]] * verts[v]).y
				low = minf(low, y)
				v += 8
	return low
