extends RefCounted
## Première partie guidée du Débordement (lot 8, Story PVP-LOT8 ; juge du 2026-12-16, chantier 13 « Tutoriel ») :
## quelques consignes courtes, chacune montrée UNE SEULE FOIS dans la vie du profil, au moment où elle sert (la Foreuse
## à défendre, la pression qui monte, la Rancune à dépenser, la Brèche ouverte, un mini-boss qui arrive, le boss
## commun, la mort subite). Modèle pur : aucun nœud, aucune horloge réelle, aucune sauvegarde. Le HUD
## (`debordement_hud.gd`) lui donne l'état de la partie, affiche la consigne rendue et l'inscrit au profil
## (`ProfileService.mark_guide_seen`).
## Réglages : `hud.json > pvp_hud > guide` = {enabled, min_gap_s, hints: [{id, when, text, seconds, …}]}.
## Déclencheurs (`when`) : « start » (horloge ≥ `after_s`), « pressure » (pression de sa moitié ≥ `at`), « rancune »
## (un envoi est abordable), « breach_open », « miniboss_in », « boss », « sudden ».
##
## Exemple :
##   var guide := PvpGuideModel.new(cfg, ProfileService.guides_seen())
##   var hint := guide.tick(delta, {"clock": 5.0, "pressure": 0.2})   # {"id": "defend", "text": "pvp.guide.defend", …}
##   guide.tick(delta, {"clock": 6.0, "pressure": 0.2})               # {} : déjà montrée

## Préfixe des drapeaux de sauvegarde (un par consigne) : « pvp.debordement.<id> ».
const FLAG_PREFIX := "pvp.debordement."

var cfg: Dictionary
## Consignes déjà montrées (id → vrai), profil et partie en cours confondus.
var seen := {}
## Secondes depuis la dernière consigne montrée (INF = aucune).
var _since := INF


func _init(p_cfg: Dictionary = {}, seen_flags: Array = []) -> void:
	cfg = p_cfg
	for flag: Variant in seen_flags:
		var s := str(flag)
		if s.begins_with(FLAG_PREFIX):
			seen[s.substr(FLAG_PREFIX.length())] = true


## Drapeau de sauvegarde de la consigne `id`.
static func flag_of(id: String) -> String:
	return FLAG_PREFIX + id


func enabled() -> bool:
	return bool(cfg.get("enabled", true))


## Consignes encore à montrer, dans l'ordre de la liste.
func remaining() -> Array:
	var out: Array = []
	for h: Dictionary in cfg.get("hints", []):
		if not seen.has(str(h.get("id", ""))):
			out.append(h)
	return out


## Vrai si tout a déjà été montré (ou si le guidage est coupé) : le HUD n'a plus rien à suivre.
func done() -> bool:
	return not enabled() or remaining().is_empty()


## Vrai si le déclencheur de la consigne `hint` est rempli par l'état `ctx` ({clock, pressure, affordable,
## breach_open, miniboss_in, boss_on, sudden}). Fonction pure.
static func triggered(hint: Dictionary, ctx: Dictionary) -> bool:
	match str(hint.get("when", "")):
		"start":
			return float(ctx.get("clock", 0.0)) >= float(hint.get("after_s", 0.0))
		"pressure":
			return float(ctx.get("pressure", 0.0)) >= float(hint.get("at", 1.0))
		"rancune":
			return bool(ctx.get("affordable", false))
		"breach_open":
			return bool(ctx.get("breach_open", false))
		"miniboss_in":
			return bool(ctx.get("miniboss_in", false))
		"boss":
			return bool(ctx.get("boss_on", false))
		"sudden":
			return bool(ctx.get("sudden", false))
	return false


## Avance de `delta` s et rend la consigne à montrer MAINTENANT ({} si aucune) : la première de la liste, jamais
## montrée, dont le déclencheur est rempli, à au moins `min_gap_s` de la précédente (une seule à la fois). La consigne
## rendue est notée montrée : elle ne reviendra plus, ni dans cette partie ni dans les suivantes (au HUD de l'inscrire
## au profil). `ctx.busy` vrai (fin de partie, écran d'offre) : rien ne sort.
func tick(delta: float, ctx: Dictionary) -> Dictionary:
	if _since < INF:
		_since += delta
	if not enabled() or bool(ctx.get("busy", false)) or _since < float(cfg.get("min_gap_s", 0.0)):
		return {}
	for h: Dictionary in cfg.get("hints", []):
		var id := str(h.get("id", ""))
		if id == "" or seen.has(id) or not triggered(h, ctx):
			continue
		seen[id] = true
		_since = 0.0
		return h.duplicate()
	return {}
