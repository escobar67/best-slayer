extends RefCounted
## Modèle pur des réglages (ADR-0010, GDD Menus & hub) : actions d'entrée remappables, valeurs par défaut,
## sérialisation des événements, détection de conflits, réglages vidéo/audio. Aucun nœud, testable sans scène.
##
## Une action a au plus deux liaisons : « clavier-souris » (key / mouse) et « manette » (pad / axis).
## Format d'une liaison : {"t": "key"|"mouse"|"pad"|"axis", "c": code, "v": sens (axes seulement, -1 ou 1)}.

const SLOT_KB := "kb"
const SLOT_PAD := "pad"

## id, libellé, groupe, liaisons par défaut. L'ordre est celui de l'écran d'options.
const ACTIONS: Array[Dictionary] = [
	{"id": "move_forward", "label": "Avancer", "group": "Déplacement", "kb": {"t": "key", "c": KEY_W}, "pad": {"t": "axis", "c": JOY_AXIS_LEFT_Y, "v": -1}},
	{"id": "move_back", "label": "Reculer", "group": "Déplacement", "kb": {"t": "key", "c": KEY_S}, "pad": {"t": "axis", "c": JOY_AXIS_LEFT_Y, "v": 1}},
	{"id": "move_left", "label": "Gauche", "group": "Déplacement", "kb": {"t": "key", "c": KEY_A}, "pad": {"t": "axis", "c": JOY_AXIS_LEFT_X, "v": -1}},
	{"id": "move_right", "label": "Droite", "group": "Déplacement", "kb": {"t": "key", "c": KEY_D}, "pad": {"t": "axis", "c": JOY_AXIS_LEFT_X, "v": 1}},
	{"id": "jump", "label": "Saut", "group": "Déplacement", "kb": {"t": "key", "c": KEY_SPACE}, "pad": {"t": "pad", "c": JOY_BUTTON_A}},
	{"id": "dash", "label": "Dash", "group": "Déplacement", "kb": {"t": "key", "c": KEY_SHIFT}, "pad": {"t": "pad", "c": JOY_BUTTON_RIGHT_SHOULDER}},
	{"id": "attack", "label": "Attaque (combo)", "group": "Combat", "kb": {"t": "mouse", "c": MOUSE_BUTTON_LEFT}, "pad": {"t": "axis", "c": JOY_AXIS_TRIGGER_RIGHT, "v": 1}},
	{"id": "skill", "label": "Compétence (lame)", "group": "Combat", "kb": {"t": "mouse", "c": MOUSE_BUTTON_RIGHT}, "pad": {"t": "axis", "c": JOY_AXIS_TRIGGER_LEFT, "v": 1}},
	{"id": "ultimate", "label": "Ultime", "group": "Combat", "kb": {"t": "key", "c": KEY_E}, "pad": {"t": "pad", "c": JOY_BUTTON_Y}},
	{"id": "sheet", "label": "Tableau de bord (maintenir)", "group": "Interface", "kb": {"t": "key", "c": KEY_TAB}, "pad": {"t": "pad", "c": JOY_BUTTON_BACK}},
	{"id": "interact", "label": "Interagir (hub, forgeron)", "group": "Interface", "kb": {"t": "key", "c": KEY_F}, "pad": {"t": "pad", "c": JOY_BUTTON_X}},
	{"id": "look_left", "label": "Caméra gauche (manette)", "group": "Caméra", "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": -1}},
	{"id": "look_right", "label": "Caméra droite (manette)", "group": "Caméra", "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": 1}},
	{"id": "look_up", "label": "Caméra haut (manette)", "group": "Caméra", "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_Y, "v": -1}},
	{"id": "look_down", "label": "Caméra bas (manette)", "group": "Caméra", "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_Y, "v": 1}},
]

## Touches réservées : jamais assignables (pause et retour ; F11 bascule plein écran / fenêtre).
const RESERVED_KEYS: Array[int] = [KEY_ESCAPE, KEY_F11]

const VIDEO_DEFAULTS := {
	"window_mode": 1,        # 0 fenêtre, 1 plein écran (défaut depuis le 2026-11-15), 2 plein écran fenêtré
	"vsync": true,
	"msaa_3d": 1,            # 0 off, 1 2x, 2 4x, 3 8x
	"scale_3d": 1.0,         # 0,5 à 1,0
	"fps_cap": 0,            # 0 = illimité
	"fov": 80.0,             # vertical ; 75 avant le 2026-11-12 (voir FOV_MIGRATION)
	"ssao": true,
	"glow": true,
	"shadows": 2,            # 0 off, 1 moyen, 2 élevé
}
## Volumes linéaires 0..1 (compatibles avec l'ancien user://settings.cfg)
const AUDIO_DEFAULTS := {"master": 1.0, "music": 0.7, "sfx": 1.0, "ui": 0.8}
const GAMEPLAY_DEFAULTS := {"mouse_sensitivity": 0.0025, "gamepad_sensitivity": 2.6, "invert_y": false, "screen_shake": 1.0,
	"hitstop": true, "photosensitive": false, "number_size": 1.0,
	# HUD de combat (story hud-007) : bornes 0,75 – 1,25 et 0,5 – 1,0 dans assets/data/hud.json
	"hud_scale": 1.0, "hud_opacity": 1.0,
	# Échelle de toute l'interface (ADR-0014) sur la base 1920×1080 : bornes ui_scale_min / ui_scale_max de hud.json
	"ui_scale": 1.25}
## Version du fichier de réglages. 2 (2026-11-12) : le champ de vision par défaut passe de 75 à 80 ; un ancien
## fichier qui garde l'ancien défaut prend le nouveau (un choix différent du joueur est conservé).
const SETTINGS_VERSION := 3
const FOV_MIGRATION := {"from": 75.0, "to": 80.0}
## Version 3 (2026-11-15, jeu remis aux testeurs) : la fenêtre, ancien défaut, passe en plein écran.
const WINDOW_MIGRATION := {"from": 0, "to": 1}
## Hauteur de rendu de la 3D : Full HD. Sur un écran plus grand (1440p, 4K), la 3D est calculée en 1920×1080 puis
## agrandie ; l'interface reste nette à la taille de l'écran. Même image et même coût pour tous les testeurs.
const RENDER_HEIGHT := 1080


static func action_ids() -> Array[String]:
	var out: Array[String] = []
	for a in ACTIONS:
		out.append(str(a["id"]))
	return out


static func action_info(id: String) -> Dictionary:
	for a in ACTIONS:
		if a["id"] == id:
			return a
	return {}


## {action_id: {"kb": dict|null, "pad": dict|null}}
static func default_bindings() -> Dictionary:
	var out := {}
	for a in ACTIONS:
		var entry := {}
		for slot in [SLOT_KB, SLOT_PAD]:
			if a.has(slot):
				entry[slot] = (a[slot] as Dictionary).duplicate()
		out[a["id"]] = entry
	return out


# --- Événements <-> dictionnaires -------------------------------------------------

static func event_to_dict(ev: InputEvent) -> Dictionary:
	if ev is InputEventKey:
		var k := ev as InputEventKey
		return {"t": "key", "c": int(k.physical_keycode if k.physical_keycode != KEY_NONE else k.keycode)}
	if ev is InputEventMouseButton:
		return {"t": "mouse", "c": int((ev as InputEventMouseButton).button_index)}
	if ev is InputEventJoypadButton:
		return {"t": "pad", "c": int((ev as InputEventJoypadButton).button_index)}
	if ev is InputEventJoypadMotion:
		var m := ev as InputEventJoypadMotion
		return {"t": "axis", "c": int(m.axis), "v": 1 if m.axis_value >= 0.0 else -1}
	return {}


static func dict_to_event(d: Dictionary) -> InputEvent:
	match str(d.get("t", "")):
		"key":
			var k := InputEventKey.new()
			k.physical_keycode = int(d["c"]) as Key
			return k
		"mouse":
			var m := InputEventMouseButton.new()
			m.button_index = int(d["c"]) as MouseButton
			return m
		"pad":
			var b := InputEventJoypadButton.new()
			b.button_index = int(d["c"]) as JoyButton
			return b
		"axis":
			var a := InputEventJoypadMotion.new()
			a.axis = int(d["c"]) as JoyAxis
			a.axis_value = float(d.get("v", 1))
			return a
	return null


static func slot_of(d: Dictionary) -> String:
	return SLOT_PAD if str(d.get("t", "")) in ["pad", "axis"] else SLOT_KB


static func is_capturable(ev: InputEvent) -> bool:
	if ev is InputEventKey:
		var k := ev as InputEventKey
		return k.pressed and not k.echo and not RESERVED_KEYS.has(int(k.physical_keycode))
	if ev is InputEventMouseButton:
		return (ev as InputEventMouseButton).pressed
	if ev is InputEventJoypadButton:
		return (ev as InputEventJoypadButton).pressed
	if ev is InputEventJoypadMotion:
		return absf((ev as InputEventJoypadMotion).axis_value) >= 0.7
	return false


static func label_of(d: Dictionary) -> String:
	if d.is_empty():
		return "—"
	match str(d.get("t", "")):
		"key":
			return OS.get_keycode_string(int(d["c"]) as Key)
		"mouse":
			match int(d["c"]):
				MOUSE_BUTTON_LEFT: return "Clic gauche"
				MOUSE_BUTTON_RIGHT: return "Clic droit"
				MOUSE_BUTTON_MIDDLE: return "Clic molette"
				_: return "Souris %d" % int(d["c"])
		"pad":
			return "Manette %d" % int(d["c"])
		"axis":
			return "Axe %d%s" % [int(d["c"]), "+" if int(d.get("v", 1)) > 0 else "−"]
	return "—"


# --- Conflits et liaison ---------------------------------------------------------------

## Renvoie l'action qui utilise déjà cette liaison (dans le même emplacement), ou "" s'il n'y en a pas.
static func find_conflict(bindings: Dictionary, action_id: String, d: Dictionary) -> String:
	var slot := slot_of(d)
	for other: String in bindings:
		if other == action_id:
			continue
		var b: Dictionary = (bindings[other] as Dictionary).get(slot, {})
		if not b.is_empty() and b == d:
			return other
	return ""


## Assigne `d` à `action_id`. Si une autre action l'utilisait, les deux liaisons sont ÉCHANGÉES (aucune action ne reste sans touche
## par accident). Renvoie l'action échangée ou "".
static func assign(bindings: Dictionary, action_id: String, d: Dictionary) -> String:
	var slot := slot_of(d)
	var conflict := find_conflict(bindings, action_id, d)
	var previous: Dictionary = (bindings[action_id] as Dictionary).get(slot, {})
	if conflict != "":
		if previous.is_empty():
			(bindings[conflict] as Dictionary).erase(slot)
		else:
			(bindings[conflict] as Dictionary)[slot] = previous
	(bindings[action_id] as Dictionary)[slot] = d
	return conflict


## Toutes les actions de combat et de déplacement ont-elles au moins une liaison clavier-souris ?
static func missing_keyboard_actions(bindings: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for a in ACTIONS:
		if a.has("kb") and (bindings.get(a["id"], {}) as Dictionary).get(SLOT_KB, {}).is_empty():
			out.append(str(a["id"]))
	return out


# --- Sérialisation ----------------------------------------------------------------------

## Fusionne des liaisons lues dans un fichier avec les valeurs par défaut (actions manquantes ou invalides = défaut).
static func merge_bindings(saved: Dictionary) -> Dictionary:
	var out := default_bindings()
	for id: String in out:
		if not saved.has(id) or not (saved[id] is Dictionary):
			continue
		for slot in [SLOT_KB, SLOT_PAD]:
			var d: Variant = (saved[id] as Dictionary).get(slot)
			if d is Dictionary and dict_to_event(d) != null:
				(out[id] as Dictionary)[slot] = d
	# Deux actions ne partagent jamais la même liaison après une fusion douteuse
	for id: String in out:
		for slot in [SLOT_KB, SLOT_PAD]:
			var d: Dictionary = (out[id] as Dictionary).get(slot, {})
			if d.is_empty():
				continue
			var other := find_conflict(out, id, d)
			if other != "":
				(out[other] as Dictionary)[slot] = (default_bindings()[other] as Dictionary).get(slot, {})
	return out


## Échelle 3D réellement appliquée : celle des options, réduite pour que la 3D ne dépasse pas RENDER_HEIGHT lignes.
## Exemple : `effective_scale_3d(2160, 1.0)` → 0.5 (4K rendu en 1080p) ; `effective_scale_3d(1080, 0.8)` → 0.8.
static func effective_scale_3d(window_height: int, user_scale: float) -> float:
	if window_height <= RENDER_HEIGHT:
		return user_scale
	return clampf(user_scale * float(RENDER_HEIGHT) / float(window_height), 0.25, 1.0)


static func clamp_video(v: Dictionary) -> Dictionary:
	var out := VIDEO_DEFAULTS.duplicate()
	for key: String in out:
		if v.has(key) and typeof(v[key]) == TYPE_FLOAT and not is_finite(float(v[key])):
			continue   # NaN ou infini dans un fichier abîmé : valeur par défaut
		if v.has(key) and typeof(v[key]) == typeof(out[key]):
			out[key] = v[key]
		elif v.has(key) and typeof(out[key]) == TYPE_FLOAT and typeof(v[key]) == TYPE_INT:
			out[key] = float(v[key])
	out["window_mode"] = clampi(int(out["window_mode"]), 0, 2)
	out["msaa_3d"] = clampi(int(out["msaa_3d"]), 0, 3)
	out["scale_3d"] = clampf(float(out["scale_3d"]), 0.5, 1.0)
	out["fps_cap"] = clampi(int(out["fps_cap"]), 0, 360)
	out["fov"] = clampf(float(out["fov"]), 60.0, 110.0)
	out["shadows"] = clampi(int(out["shadows"]), 0, 2)
	return out
