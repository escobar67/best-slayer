extends GdUnitTestSuite
## Couvre : audit point 62 — textes visibles de options, HUD (boss, K.O.), hub et menu principal passés en clés
## de traduction (ADR-0014 §3). Chaque clé doit exister dans fr.po (sinon tr() renvoie la clé brute) et le texte
## affiché reste identique à celui d'avant la migration.

const OptionsMenu := preload("res://src/ui/options_menu.gd")
const FILES := ["res://src/ui/options_menu.gd", "res://src/ui/hud.gd", "res://src/ui/hud_extra.gd",
	"res://src/ui/main_menu.gd", "res://src/levels/hub/hub.gd"]
## Clé -> texte exact d'avant la migration (aucun changement visible).
const EXPECTED := {
	"hud.boss_final": "Boss final",
	"hud.boss_intermediaire": "Boss intermédiaire",
	"hud.ko_title": "K.O. !",
	"hud.ko_lives_one": "Encore %d réapparition",
	"hud.ko_lives_many": "Encore %d réapparitions",
	"hud.boss": "BOSS",
	"options.title": "OPTIONS",
	"options.video": "Vidéo",
	"options.fenetre": "Fenêtré",
	"options.plein_ecran_fenetre": "Plein écran fenêtré",
	"options.desactivees": "Désactivées",
	"options.moyennes": "Moyennes",
	"options.illimite": "Illimité",
	"options.fps": "%d FPS",
	"options.remappage_annule": "Remappage annulé.",
	"hub.porte_de_l_arene": "PORTE DE L'ARÈNE",
	"hub.vestiaire": "VESTIAIRE",
	"hub.etabli_options": "ÉTABLI (OPTIONS)",
	"hub.atelier_termine": "ATELIER TERMINÉ",
	"hub.combo_title_progress": "%s  ·  %d/%d",
	"goal.toucher_avec_un_finisher": "Toucher avec un finisher",
	"menu.partie_suspendue_illisible_ou": "Partie suspendue illisible ou d'une autre version : comptée comme une défaite.",
	"hub.lancer_quand_meme": "Lancer quand même",
}


func test_every_new_key_is_translated() -> void:
	for k: String in EXPECTED:
		assert_str(TranslationServer.translate(k)).override_failure_message("clé absente de fr.po : " + k).is_not_equal(k)
		assert_str(TranslationServer.translate(k)).is_equal(EXPECTED[k])


func test_tr_keys_used_in_migrated_files_exist() -> void:
	var rx := RegEx.create_from_string("\\btr\\(\"([a-z0-9_.]+)\"\\)")
	var missing: Array[String] = []
	for f: String in FILES:
		for m in rx.search_all(FileAccess.get_file_as_string(f)):
			var k := m.get_string(1)
			if TranslationServer.translate(k) == k:
				missing.append("%s : %s" % [f.get_file(), k])
	assert_array(missing).override_failure_message("clés tr() sans traduction : %s" % str(missing)).is_empty()


func test_const_key_lists_resolve_to_previous_text() -> void:
	var modes: Array = OptionsMenu.WINDOW_MODES.map(func(k: String) -> String: return tr(k))
	assert_array(modes).is_equal(["Fenêtré", "Plein écran", "Plein écran fenêtré"])
	var shadows: Array = OptionsMenu.SHADOWS.map(func(k: String) -> String: return tr(k))
	assert_array(shadows).is_equal(["Désactivées", "Moyennes", "Élevées"])
	var msaa: Array = OptionsMenu.MSAA.map(func(k: String) -> String: return tr(k))
	assert_array(msaa).is_equal(["Désactivé", "2x", "4x", "8x"])


func test_composed_texts_keep_previous_rendering() -> void:
	assert_str(tr("hud.ko_lives_many") % 2).is_equal("Encore 2 réapparitions")
	assert_str(tr("hud.ko_lives_one") % 1).is_equal("Encore 1 réapparition")
	assert_str(tr("options.fps") % 60).is_equal("60 FPS")
