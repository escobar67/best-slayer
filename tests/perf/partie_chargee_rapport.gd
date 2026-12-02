extends RefCounted
## Rapport de la mesure « partie chargée » (`tests/perf/partie_chargee.gd`, mission « Mesurer les FPS en partie
## chargée », 2026-12-02) : regroupe les images mesurées par moment de la partie (vague, boss, pause entre deux vagues,
## pics d'ennemis) et écrit le tableau Markdown. Fonctions pures, testées par
## `tests/unit/perf/partie_chargee_rapport_test.gd`. Statistiques et verdict : `perf_stats.gd` (budget ADR-0012).
##
## Exemple :
##   var b := {}
##   Rapport.add_sample(b, {"frame_ms": 12.0, "gpu_ms": 8.0, "cpu_ms": 2.0, "proc_ms": 3.0, "phys_ms": 1.5,
##       "draws": 900, "enemies": 24})
##   print(Rapport.row("Vague 12", b))

const PerfStats := preload("res://tests/perf/perf_stats.gd")

## Une image plus longue que ce seuil se voit comme une saccade (deux images à 60 images/s).
const HITCH_MS := 33.3
## Nombre d'images les plus longues gardées avec leur contexte.
const WORST_KEEP := 10

const TABLE_HEADER := "| Moment | Images | Images/s moy. | 1 % bas | 95e centile (ms) | Pire (ms) | Saccades > 33 ms | GPU (ms) | CPU rendu (ms) | Traitement (ms) | Simulation (ms) | Appels de dessin max | Ennemis max | Verdict |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"


## Nom du moment de la partie où tombe une image : le boss en cours d'abord, puis la vague, sinon la pause.
static func moment_label(wave: int, boss_id: String, in_wave: bool) -> String:
	if boss_id != "":
		return "Boss %s (après la vague %d)" % [boss_id, wave]
	if in_wave and wave > 0:
		return "Vague %d" % wave
	return "Entre deux vagues (après la vague %d)" % wave


## Ajoute une image à un groupe (dictionnaire vide au départ). `sample` : frame_ms, gpu_ms, cpu_ms, proc_ms, phys_ms,
## draws, enemies.
static func add_sample(bucket: Dictionary, sample: Dictionary) -> void:
	for key: String in ["frame_ms", "gpu_ms", "cpu_ms", "proc_ms", "phys_ms"]:
		if not bucket.has(key):
			bucket[key] = []
		(bucket[key] as Array).append(float(sample.get(key, 0.0)))
	bucket["draws_max"] = maxf(float(bucket.get("draws_max", 0.0)), float(sample.get("draws", 0.0)))
	bucket["enemies_max"] = maxi(int(bucket.get("enemies_max", 0)), int(sample.get("enemies", 0)))


## Nombre d'images au-delà de `limit_ms`.
static func count_over(frames: Array, limit_ms: float) -> int:
	var n := 0
	for v in frames:
		if float(v) > limit_ms:
			n += 1
	return n


## Ligne de tableau d'un groupe d'images.
static func row(label: String, bucket: Dictionary) -> String:
	var frames: Array = bucket.get("frame_ms", [])
	var s := PerfStats.summarize(frames)
	var draws := float(bucket.get("draws_max", 0.0))
	return "| %s | %d | %.0f | %.0f | %.2f | %.2f | %d | %.2f | %.2f | %.2f | %.2f | %.0f | %d | %s |" % [
		label, int(s["count"]), s["avg_fps"], s["low1_fps"], s["p95_ms"], s["worst_ms"],
		count_over(frames, HITCH_MS), PerfStats.mean(bucket.get("gpu_ms", [])), PerfStats.mean(bucket.get("cpu_ms", [])),
		PerfStats.mean(bucket.get("proc_ms", [])), PerfStats.mean(bucket.get("phys_ms", [])), draws,
		int(bucket.get("enemies_max", 0)), PerfStats.verdict(s, draws)]


## Garde dans `worst` (trié du plus long au plus court) les `keep` images les plus longues. `entry` : frame_ms, moment,
## enemies, clock.
static func keep_worst(worst: Array, entry: Dictionary, keep: int = WORST_KEEP) -> void:
	var ms := float(entry.get("frame_ms", 0.0))
	if worst.size() >= keep and ms <= float((worst[-1] as Dictionary).get("frame_ms", 0.0)):
		return
	var at := worst.size()
	for i in worst.size():
		if ms > float((worst[i] as Dictionary).get("frame_ms", 0.0)):
			at = i
			break
	worst.insert(at, entry)
	while worst.size() > keep:
		worst.pop_back()


## Rapport complet. `meta` : lignes d'en-tête déjà rédigées (Array de String) ; `order` : noms des groupes dans l'ordre
## d'apparition ; `buckets` : groupe → images ; `totals` : lignes de synthèse (nom → groupe) placées en tête ;
## `worst` : images les plus longues (voir `keep_worst`).
static func markdown(title: String, meta: Array, totals: Dictionary, order: Array, buckets: Dictionary,
		worst: Array) -> String:
	var lines: PackedStringArray = ["# " + title, ""]
	for m in meta:
		lines.append("- " + str(m))
	lines.append("")
	lines.append("## Synthèse")
	lines.append("")
	lines.append(TABLE_HEADER)
	for name: String in totals:
		lines.append(row(name, totals[name]))
	lines.append("")
	lines.append("## Moment par moment")
	lines.append("")
	lines.append(TABLE_HEADER)
	for name: String in order:
		if buckets.has(name):
			lines.append(row(name, buckets[name]))
	lines.append("")
	lines.append("## Images les plus longues")
	lines.append("")
	if worst.is_empty():
		lines.append("Aucune image mesurée.")
	else:
		lines.append("| Durée (ms) | Moment | Ennemis | Horloge de partie |")
		lines.append("|---|---|---|---|")
		for w: Dictionary in worst:
			var clock := float(w.get("clock", 0.0))
			lines.append("| %.1f | %s | %d | %d:%02d |" % [float(w.get("frame_ms", 0.0)), str(w.get("moment", "?")),
				int(w.get("enemies", 0)), int(clock) / 60, int(clock) % 60])
	return "\n".join(lines) + "\n"
