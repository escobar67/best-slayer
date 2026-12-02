extends RefCounted
## Signal de coop (idée retenue par Juan David le 2026-12-02 : « se coordonner en ligne sans micro, en un clic ») :
## règles pures du marquage. Un appui sur « Signal » (`settings_model.gd > team_signal`) vise ce que montre le centre
## de l'écran : l'ennemi le plus proche du centre (« attaquez-le »), sinon un objet (autel, marchand, portail, stèle
## d'un allié, butin : « ici »), sinon le point du sol visé (« ralliement »). Un seul signal par joueur : le nouveau
## remplace l'ancien. Réglages : `assets/data/hud.json > team_signal`. Affichage : `src/ui/hud_signals.gd`.
##
## Exemple :
##   var c := [{"kind": "enemy", "screen": Vector2(650, 350), "dist": 12.0}]
##   TeamSignalRules.pick(Vector2(640, 360), 1.0, c, Vector3(0, 0, -10), cfg)   # {"kind": "enemy", "index": 0, ...}

const KINDS: Array[String] = ["enemy", "object", "rally"]


## Cible du signal visé depuis `center` (pixels de l'écran, échelle `k` = hauteur / 720) : `candidates` =
## [{"kind": "enemy"|"object", "screen": Vector2, "dist": float (m depuis la caméra)}], ceux hors de l'écran ou derrière
## la caméra déjà écartés. Un ennemi à moins de `pick_px` du centre passe devant tout objet ; à égalité d'écart à 8 px
## près, le plus proche en mètres. Rien sous le centre : ralliement au point `ground`. Renvoie {"kind", "index"} (index
## dans `candidates`, -1 pour un ralliement) et "pos" (`ground` pour un ralliement).
static func pick(center: Vector2, k: float, candidates: Array, ground: Vector3, cfg: Dictionary) -> Dictionary:
	var max_range := float(cfg.get("max_range_m", 45.0))
	for kind in ["enemy", "object"]:
		var limit := float(cfg.get("enemy_pick_px" if kind == "enemy" else "object_pick_px", 60.0)) * k
		var best := -1
		var best_score := INF
		for i in candidates.size():
			var c: Dictionary = candidates[i]
			if str(c.get("kind", "")) != kind or float(c.get("dist", INF)) > max_range:
				continue
			var off := (c["screen"] as Vector2).distance_to(center)
			if off > limit:
				continue
			var score := snappedf(off, 8.0 * k) * 1000.0 + float(c.get("dist", 0.0))
			if score < best_score:
				best_score = score
				best = i
		if best >= 0:
			return {"kind": kind, "index": best, "pos": Vector3.ZERO}
	return {"kind": "rally", "index": -1, "pos": ground}


## Vrai si le joueur `slot` peut poser un signal à `now_ms` (au plus un toutes les `cooldown_s` secondes), et note
## l'envoi dans `last_ms` ({emplacement: ms}). Appliqué chez celui qui vise ET chez l'hôte (un invité trop pressé
## ne noie pas l'écran des autres).
static func allow(last_ms: Dictionary, slot: int, now_ms: int, cfg: Dictionary) -> bool:
	var gap := int(float(cfg.get("cooldown_s", 0.6)) * 1000.0)
	if last_ms.has(slot) and now_ms - int(last_ms[slot]) < gap:
		return false
	last_ms[slot] = now_ms
	return true


## Hôte : demande de signal reçue d'un invité, filtrée (types attendus, genre connu, position finie et dans
## `bound_m` mètres du centre). Renvoie {"kind", "pos", "ref"} ou {} si la demande est refusée.
static func sanitize(args: Dictionary, bound_m: float) -> Dictionary:
	if not (args.get("kind") is String and args.get("pos") is Vector3 and args.get("ref") is int):
		return {}
	var kind := str(args["kind"])
	var pos: Vector3 = args["pos"]
	if not KINDS.has(kind) or not pos.is_finite() or absf(pos.x) > bound_m or absf(pos.z) > bound_m \
			or absf(pos.y) > bound_m:
		return {}
	return {"kind": kind, "pos": pos, "ref": int(args["ref"]) if kind != "rally" else 0}


## Point du sol visé par le rayon `from` → `dir` quand la physique ne touche rien : croisement avec le plan horizontal
## `floor_y`, ramené à `max_range` mètres ; rayon qui ne descend pas : point à `max_range` devant, au sol.
static func ground_on_plane(from: Vector3, dir: Vector3, floor_y: float, max_range: float) -> Vector3:
	var d := dir.normalized()
	var dist := max_range
	if d.y < -0.001:
		dist = minf((from.y - floor_y) / -d.y, max_range)
	var p := from + d * dist
	p.y = floor_y
	return p
