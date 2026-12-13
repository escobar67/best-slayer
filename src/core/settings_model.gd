extends RefCounted
## Modèle pur des réglages (ADR-0010, GDD Menus & hub) : actions d'entrée remappables, valeurs par défaut,
## sérialisation des événements, détection de conflits, réglages vidéo/audio. Aucun nœud, testable sans scène.
##
## Une action a au plus deux liaisons : « clavier-souris » (key / mouse) et « manette » (pad / axis).
## Format d'une liaison : {"t": "key"|"mouse"|"pad"|"axis", "c": code, "v": sens (axes seulement, -1 ou 1)}.

const SLOT_KB := "kb"
const SLOT_PAD := "pad"

## id, libellé, groupe, liaisons par défaut. L'ordre est celui de l'écran d'options.
## Champs facultatifs (plan multijoueur E05b ; GDD Multijoueur PVE, Améliorations, « Touche proposée ») :
## - "extra" : liaisons supplémentaires FIXES (non remappables), ajoutées à l'InputMap tant qu'aucune action remappable
##   ne les utilise (le choix explicite du joueur l'emporte, voir `effective_extras`). Ex. Souris 4 pour `open_offer`.
## - "context": "offer" : action qui n'agit que pendant une offre affichée ; elle peut partager une liaison avec une
##   action suspendue pendant l'offre (OFFER_SUSPENDED : la caméra au stick droit), jamais avec une autre.
## Les libellés des actions d'offre sont des clés de assets/i18n/fr.po (l'écran d'options les passe par tr()).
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
	# Offres d'amélioration (coop) : ouvrir la réserve puis prendre la carte (second appui), C / Souris 4 / LB
	{"id": "open_offer", "label": "input.open_offer", "group": "input.group_offers",
		"kb": {"t": "key", "c": KEY_C}, "pad": {"t": "pad", "c": JOY_BUTTON_LEFT_SHOULDER},
		"extra": [{"t": "mouse", "c": MOUSE_BUTTON_XBUTTON1}]},
	{"id": "offer_prev", "label": "input.offer_prev", "group": "input.group_offers", "context": "offer",
		"kb": {"t": "mouse", "c": MOUSE_BUTTON_WHEEL_UP}, "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": -1},
		"extra": [{"t": "key", "c": KEY_LEFT}, {"t": "pad", "c": JOY_BUTTON_DPAD_LEFT}]},
	{"id": "offer_next", "label": "input.offer_next", "group": "input.group_offers", "context": "offer",
		"kb": {"t": "mouse", "c": MOUSE_BUTTON_WHEEL_DOWN}, "pad": {"t": "axis", "c": JOY_AXIS_RIGHT_X, "v": 1},
		"extra": [{"t": "key", "c": KEY_RIGHT}, {"t": "pad", "c": JOY_BUTTON_DPAD_RIGHT}]},
	{"id": "offer_reroll", "label": "input.offer_reroll", "group": "input.group_offers", "context": "offer",
		"kb": {"t": "key", "c": KEY_R}, "pad": {"t": "pad", "c": JOY_BUTTON_DPAD_UP}},
	# Signal de coop (2026-12-02) : marquer un ennemi, un objet ou un point de ralliement (`hud_signals.gd`)
	{"id": "team_signal", "label": "input.team_signal", "group": "Interface",
		"kb": {"t": "mouse", "c": MOUSE_BUTTON_MIDDLE}, "pad": {"t": "pad", "c": JOY_BUTTON_DPAD_DOWN},
		"extra": [{"t": "key", "c": KEY_G}]},
	# Débordement (PvP, 2026-12-13) : ouvrir le menu des envois de monstres chez l'adversaire (`debordement_hud.gd`)
	{"id": "pvp_sends", "label": "Envois de monstres (PvP)", "group": "Interface",
		"kb": {"t": "key", "c": KEY_B}, "pad": {"t": "pad", "c": JOY_BUTTON_RIGHT_STICK}},
]

## Actions suspendues tant qu'une offre est affichée en coop (le stick droit choisit la carte au lieu de tourner la
## caméra, GDD Multijoueur PVE, Améliorations, « Touche proposée ») : les seules qu'une action d'offre peut doubler.
const OFFER_SUSPENDED: Array[String] = ["look_left", "look_right", "look_up", "look_down"]

## Touches réservées : jamais assignables (pause et retour ; F11 bascule plein écran / fenêtre).
const RESERVED_KEYS: Array[int] = [KEY_ESCAPE, KEY_F11]

const VIDEO_DEFAULTS := {
	"window_mode": 1,        # 0 fenêtre, 1 plein écran (défaut depuis le 2026-11-15), 2 plein écran fenêtré
	"vsync": true,
	"msaa_3d": 0,            # 0 off, 1 2x, 2 4x, 3 8x ; off par défaut depuis le 2026-12-04 (audit 47 : le TAA lisse déjà)
	"taa": true,             # lissage temporel (2026-11-27) : efface le grain des effets d'écran (occlusion, reflets)
	"scale_3d": 1.0,         # 0,5 à 1,0
	"native_resolution": false,  # vrai : 3D à la taille de l'écran, sans plafond RENDER_HEIGHT ni réduction (audit 47)
	"fps_cap": 0,            # 0 = illimité
	"fov": 70.0,             # vertical (≈ 102° horizontal en 16:9) ; 80 du 2026-11-12 au 2026-12-04 (audit point 34),
	                         # 75 avant ; un réglage déjà sauvegardé est gardé tel quel
	"ssao": true,
	"glow": true,
	"shadows": 2,            # 0 off, 1 moyen, 2 élevé
	"render_look": 1,        # 0 classique (rendu d'avant le 2026-11-22, pour comparer), 1 peint
	"fx_quality": 2,         # effets coûteux (lumières d'impact, brouillard volumétrique, SSIL…) : 0 bas, 1 moyen, 2 haut
}
## Volumes linéaires 0..1 (compatibles avec l'ancien user://settings.cfg)
const AUDIO_DEFAULTS := {"master": 1.0, "music": 0.7, "sfx": 1.0, "ui": 0.8}
const GAMEPLAY_DEFAULTS := {"mouse_sensitivity": 0.0025, "gamepad_sensitivity": 2.6, "invert_y": false, "screen_shake": 1.0,
	# Vibrations de la manette 0..1 (audit AAA 2026-12-09, impacts ; feedback.json > haptics)
	"vibration": 1.0,
	"hitstop": true, "photosensitive": false, "number_size": 1.0,
	# Plans de caméra des arrivées, morts et relèves (2026-11-25, porte G3) : "full", "reduced" ou "off"
	"cinematic_camera": "full",
	# Curseur de visée discret qui montre où part le prochain coup (2026-12-02, hud.json > aim_cursor)
	"aim_cursor": true,
	# Aide à la visée à la manette (2026-12-03, viseur fixe morceau 2 ; hero_controller.json > aim > assist)
	"aim_assist": true,
	# Solo : les niveaux gagnés restent en réserve (touche « open_offer ») au lieu de couper la partie (2026-12-13)
	"offer_reserve": true,
	# Plafond de dégâts par seconde à la place de la longue invulnérabilité après coup (essai comparatif, 2026-12-13)
	"damage_cap": false,
	# HUD de combat (story hud-007) : bornes 0,75 – 1,25 et 0,5 – 1,0 dans assets/data/hud.json
	"hud_scale": 1.0, "hud_opacity": 1.0,
	# Échelle de toute l'interface (ADR-0014) sur la base 1920×1080 : bornes ui_scale_min / ui_scale_max de hud.json
	"ui_scale": 1.25,
	# Style d'interface (2026-11-23) : "celeste" (nouveau, défaut) ou "classique" (ancien, pour comparer)
	"ui_style": "celeste",
	# Mode daltonien des codes danger (audit point 37) : "none", "protanopia", "deuteranopia" ou "tritanopia"
	# (palettes dans feedback.json > colorblind, src/core/danger_palette.gd)
	"colorblind_mode": "none",
	# Langue du jeu (constat 17, 2026-12-09) : "auto" (langue du système, français si fr sinon anglais), "fr" ou "en"
	"language": "auto"}
## Version du fichier de réglages. 2 (2026-11-12) : le champ de vision par défaut passe de 75 à 80 ; un ancien
## fichier qui garde l'ancien défaut prend le nouveau (un choix différent du joueur est conservé).
const SETTINGS_VERSION := 4
const FOV_MIGRATION := {"from": 75.0, "to": 80.0}
## Version 3 (2026-11-15, jeu remis aux testeurs) : la fenêtre, ancien défaut, passe en plein écran.
const WINDOW_MIGRATION := {"from": 0, "to": 1}
## Version 4 (2026-12-04, audit 47) : MSAA 2x + TAA était redondant ; un ancien fichier qui garde exactement l'ancien
## défaut (MSAA 2x avec TAA actif) passe en TAA seul. MSAA 4x/8x, ou MSAA sans TAA, sont des choix du joueur : gardés.
const MSAA_MIGRATION := {"from": 1, "to": 0}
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


## Noms des boutons de manette (disposition Xbox), des axes et des boutons de souris, pour les options et l'indicateur
## d'offre (AM-08) : clés de assets/i18n/fr.po (« input.pad.lb » → « LB », « input.mouse.x1 » → « Souris 4 »).
const PAD_NAMES := {JOY_BUTTON_A: "input.pad.a", JOY_BUTTON_B: "input.pad.b", JOY_BUTTON_X: "input.pad.x",
	JOY_BUTTON_Y: "input.pad.y", JOY_BUTTON_BACK: "input.pad.back", JOY_BUTTON_START: "input.pad.start",
	JOY_BUTTON_LEFT_STICK: "input.pad.l3", JOY_BUTTON_RIGHT_STICK: "input.pad.r3", JOY_BUTTON_LEFT_SHOULDER: "input.pad.lb",
	JOY_BUTTON_RIGHT_SHOULDER: "input.pad.rb", JOY_BUTTON_DPAD_UP: "input.pad.up", JOY_BUTTON_DPAD_DOWN: "input.pad.down",
	JOY_BUTTON_DPAD_LEFT: "input.pad.left", JOY_BUTTON_DPAD_RIGHT: "input.pad.right"}
## Axe → [clé du sens négatif, clé du sens positif].
const AXIS_NAMES := {JOY_AXIS_LEFT_X: ["input.axis.lx_neg", "input.axis.lx_pos"],
	JOY_AXIS_LEFT_Y: ["input.axis.ly_neg", "input.axis.ly_pos"], JOY_AXIS_RIGHT_X: ["input.axis.rx_neg", "input.axis.rx_pos"],
	JOY_AXIS_RIGHT_Y: ["input.axis.ry_neg", "input.axis.ry_pos"], JOY_AXIS_TRIGGER_LEFT: ["input.axis.lt", "input.axis.lt"],
	JOY_AXIS_TRIGGER_RIGHT: ["input.axis.rt", "input.axis.rt"]}
const MOUSE_NAMES := {MOUSE_BUTTON_LEFT: "input.mouse.left", MOUSE_BUTTON_RIGHT: "input.mouse.right",
	MOUSE_BUTTON_MIDDLE: "input.mouse.middle", MOUSE_BUTTON_WHEEL_UP: "input.mouse.wheel_up",
	MOUSE_BUTTON_WHEEL_DOWN: "input.mouse.wheel_down", MOUSE_BUTTON_XBUTTON1: "input.mouse.x1",
	MOUSE_BUTTON_XBUTTON2: "input.mouse.x2"}


## Nom lisible d'une liaison, traduit. Exemples : {"t": "key", "c": KEY_C} → « C » ;
## {"t": "pad", "c": JOY_BUTTON_LEFT_SHOULDER} → « LB » ; {"t": "mouse", "c": MOUSE_BUTTON_XBUTTON1} → « Souris 4 » ;
## {} → « — ».
static func label_of(d: Dictionary) -> String:
	if d.is_empty():
		return "—"
	var code := int(d.get("c", 0))
	match str(d.get("t", "")):
		"key":
			return key_label(code)
		"mouse":
			if MOUSE_NAMES.has(code):
				return _tr(MOUSE_NAMES[code])
			return _tr("input.mouse.n") % code
		"pad":
			if PAD_NAMES.has(code):
				return _tr(PAD_NAMES[code])
			return _tr("input.pad.n") % code
		"axis":
			var positive := int(d.get("v", 1)) > 0
			if AXIS_NAMES.has(code):
				return _tr((AXIS_NAMES[code] as Array)[1 if positive else 0])
			return _tr("input.axis.n") % [code, "+" if positive else "−"]
	return "—"


## Nom affiché de la touche physique `code` sur la disposition du clavier du joueur : la touche W d'un clavier
## QWERTY s'écrit Z sur un AZERTY (les liaisons sont physiques, audit visuel du 2026-12-03 : « ZQSD à côté de WASD »).
## Sans écran (tests, serveur), ou si la disposition ne connaît pas la touche : le nom QWERTY.
static func key_label(code: int) -> String:
	var shown := code
	if DisplayServer.get_name() != "headless":
		var mapped := DisplayServer.keyboard_get_label_from_physical(code as Key)
		if mapped != KEY_NONE:
			shown = mapped
	if KEY_NAMES.has(shown):
		return _tr(KEY_NAMES[shown])
	return OS.get_keycode_string(shown as Key)


## Touches dont le nom anglais du moteur se lit mal dans un jeu en français (msgid français, ADR-0014).
const KEY_NAMES := {KEY_SPACE: "Espace", KEY_ESCAPE: "Échap", KEY_ENTER: "Entrée", KEY_BACKSPACE: "Retour"}


static func _tr(key: String) -> String:
	return str(TranslationServer.translate(key))


# --- Conflits et liaison ---------------------------------------------------------------

## Renvoie l'action qui utilise déjà cette liaison (dans le même emplacement), ou "" s'il n'y en a pas.
## Une action d'offre et une action suspendue pendant l'offre peuvent la partager (`can_share`) : pas de conflit.
static func find_conflict(bindings: Dictionary, action_id: String, d: Dictionary) -> String:
	var slot := slot_of(d)
	for other: String in bindings:
		if other == action_id or can_share(action_id, other):
			continue
		var b: Dictionary = (bindings[other] as Dictionary).get(slot, {})
		if not b.is_empty() and b == d:
			return other
	return ""


## Vrai si les actions `a` et `b` peuvent avoir la même liaison : l'une n'agit que pendant une offre affichée
## ("context": "offer") et l'autre est suspendue pendant ce temps (OFFER_SUSPENDED). Ex. `offer_next` et `look_right`
## sur le stick droit → vrai ; `offer_next` et `dash` → faux.
static func can_share(a: String, b: String) -> bool:
	var a_offer := str(action_info(a).get("context", "")) == "offer"
	var b_offer := str(action_info(b).get("context", "")) == "offer"
	return (a_offer and OFFER_SUSPENDED.has(b)) or (b_offer and OFFER_SUSPENDED.has(a))


## Liaisons fixes de `action_id` ("extra") vraiment posées dans l'InputMap : celles qu'aucune autre action n'utilise
## dans `bindings` (un remappage du joueur sur Souris 4 retire Souris 4 de `open_offer`, sans conflit à résoudre).
static func effective_extras(bindings: Dictionary, action_id: String) -> Array:
	var out: Array = []
	for d: Dictionary in action_info(action_id).get("extra", []):
		if find_conflict(bindings, action_id, d) == "":
			out.append(d)
	return out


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
## `native` (option « Résolution native ») : 1.0, quels que soient l'écran et le curseur d'échelle.
## Exemple : `effective_scale_3d(2160, 1.0)` → 0.5 (4K rendu en 1080p) ; `effective_scale_3d(1080, 0.8)` → 0.8 ;
## `effective_scale_3d(2160, 0.7, true)` → 1.0.
static func effective_scale_3d(window_height: int, user_scale: float, native := false) -> float:
	if native:
		return 1.0
	if window_height <= RENDER_HEIGHT:
		return user_scale
	return clampf(user_scale * float(RENDER_HEIGHT) / float(window_height), 0.25, 1.0)


## Mode d'agrandissement de la 3D pour l'échelle `scale` : FSR 2 (temporel, remplace aussi le TAA) sous 1, bilinéaire
## (aucun agrandissement) à 1. Le rendu de compatibilité (« gl_compatibility ») n'a pas FSR : toujours bilinéaire.
## Exemple : `scaling_3d_mode(0.75, "forward_plus")` → Viewport.SCALING_3D_MODE_FSR2 ;
## `scaling_3d_mode(1.0, "forward_plus")` → Viewport.SCALING_3D_MODE_BILINEAR.
static func scaling_3d_mode(scale: float, rendering_method: String) -> Viewport.Scaling3DMode:
	if scale < 1.0 and rendering_method != "gl_compatibility":
		return Viewport.SCALING_3D_MODE_FSR2
	return Viewport.SCALING_3D_MODE_BILINEAR


## Migration douce d'un ancien settings.cfg (section vidéo lue telle quelle, `version` du fichier) : seuls les anciens
## défauts encore en place prennent les nouveaux ; tout choix différent du joueur est conservé.
## Exemple : `migrate_video({"msaa_3d": 1, "taa": true}, 3)` → {"msaa_3d": 0, "taa": true}.
static func migrate_video(saved: Dictionary, version: int) -> Dictionary:
	var out := saved.duplicate()
	if version < 2 and is_equal_approx(float(out.get("fov", 0.0)), float(FOV_MIGRATION["from"])):
		out["fov"] = float(FOV_MIGRATION["to"])
	if version < 3 and int(out.get("window_mode", -1)) == int(WINDOW_MIGRATION["from"]):
		out["window_mode"] = int(WINDOW_MIGRATION["to"])
	# Types vérifiés : un fichier abîmé (texte, dictionnaire) ne doit pas interrompre le chargement
	var msaa: Variant = out.get("msaa_3d")
	var taa: Variant = out.get("taa", true)
	if version < 4 and typeof(msaa) == TYPE_INT and msaa == int(MSAA_MIGRATION["from"]) \
			and typeof(taa) == TYPE_BOOL and taa:
		out["msaa_3d"] = int(MSAA_MIGRATION["to"])
	return out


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
	out["fx_quality"] = clampi(int(out["fx_quality"]), 0, 2)
	out["render_look"] = clampi(int(out["render_look"]), 0, 1)
	return out
