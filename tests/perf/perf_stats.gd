extends RefCounted
## Statistiques de temps d'image pour la scène de mesure `arena_60_enemies.tscn` (feuille de route, jalon M0).
## Fonctions pures : testées par `tests/unit/perf/perf_stats_test.gd`.

## Budget ADR-0012 : 60 images/s, soit 16,6 ms par image ; 2 000 appels de dessin au plus.
const BUDGET_FRAME_MS := 16.6
const BUDGET_DRAW_CALLS := 2000


## Résumé d'une série de temps d'image (ms) : moyenne, médiane, 95e et 99e centiles, pire image,
## images/s moyennes et « 1 % bas » (images/s de la pire image du 99e centile), part des images hors budget.
static func summarize(frame_ms: Array) -> Dictionary:
	if frame_ms.is_empty():
		return {"count": 0, "avg_ms": 0.0, "p50_ms": 0.0, "p95_ms": 0.0, "p99_ms": 0.0, "worst_ms": 0.0,
			"avg_fps": 0.0, "low1_fps": 0.0, "over_budget": 0.0}
	var sorted := frame_ms.duplicate()
	sorted.sort()
	var total := 0.0
	var over := 0
	for v in frame_ms:
		total += float(v)
		if float(v) > BUDGET_FRAME_MS:
			over += 1
	var n := sorted.size()
	var avg := total / n
	var p99 := float(sorted[_index(n, 0.99)])
	return {
		"count": n,
		"avg_ms": avg,
		"p50_ms": float(sorted[_index(n, 0.50)]),
		"p95_ms": float(sorted[_index(n, 0.95)]),
		"p99_ms": p99,
		"worst_ms": float(sorted[-1]),
		"avg_fps": 1000.0 / avg if avg > 0.0 else 0.0,
		"low1_fps": 1000.0 / p99 if p99 > 0.0 else 0.0,
		"over_budget": float(over) / n,
	}


## Moyenne d'une série (0 si vide).
static func mean(values: Array) -> float:
	if values.is_empty():
		return 0.0
	var total := 0.0
	for v in values:
		total += float(v)
	return total / values.size()


## Verdict lisible d'une phase : « OK » si le 95e centile tient le budget et que les appels de dessin restent sous le plafond.
static func verdict(summary: Dictionary, draw_calls: float) -> String:
	if int(summary.get("count", 0)) == 0:
		return "pas de mesure"
	var ok_time := float(summary["p95_ms"]) <= BUDGET_FRAME_MS
	var ok_draw := draw_calls <= BUDGET_DRAW_CALLS
	if ok_time and ok_draw:
		return "OK"
	var why: PackedStringArray = []
	if not ok_time:
		why.append("images trop longues")
	if not ok_draw:
		why.append("trop d'appels de dessin")
	return "HORS BUDGET (%s)" % ", ".join(why)


## Ligne de tableau Markdown d'une phase.
static func table_row(label: String, s: Dictionary, gpu_ms: float, cpu_ms: float, draw_calls: float) -> String:
	return "| %s | %.0f | %.0f | %.2f | %.2f | %.2f | %.2f | %.2f | %.0f | %.0f %% | %s |" % [
		label, s["avg_fps"], s["low1_fps"], s["avg_ms"], s["p95_ms"], s["worst_ms"], gpu_ms, cpu_ms,
		draw_calls, float(s["over_budget"]) * 100.0, verdict(s, draw_calls)]


const TABLE_HEADER := "| Phase | Images/s moy. | 1 % bas | Image moy. (ms) | 95e centile (ms) | Pire (ms) | GPU (ms) | CPU rendu (ms) | Appels de dessin | Hors budget | Verdict |\n|---|---|---|---|---|---|---|---|---|---|---|"


static func _index(n: int, q: float) -> int:
	return clampi(int(ceil(n * q)) - 1, 0, n - 1)
