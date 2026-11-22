extends GdUnitTestSuite
## Musique de test d'une build pour amis (`MusicService.test_track_path`, audio.json > music > test_track_file ; retour
## du test du 2026-11-22) : le MP3 est cherché à côté de l'exécutable, jamais ailleurs.

const MusicService := preload("res://src/core/music_service.gd")


func test_test_track_is_looked_for_next_to_the_executable() -> void:
	# Act
	var windows := MusicService.test_track_path("C:/Jeux/BestSlayer/BestSlayer.exe", "musique-test.mp3")
	var linux := MusicService.test_track_path("/home/ami/BestSlayer/BestSlayer.x86_64", "musique-test.mp3")
	# Assert
	assert_str(windows).is_equal("C:/Jeux/BestSlayer/musique-test.mp3")
	assert_str(linux).is_equal("/home/ami/BestSlayer/musique-test.mp3")


func test_empty_or_folder_names_give_no_test_track() -> void:
	assert_str(MusicService.test_track_path("C:/Jeux/BestSlayer.exe", "")).is_empty()
	assert_str(MusicService.test_track_path("C:/Jeux/BestSlayer.exe", "   ")).is_empty()
	assert_str(MusicService.test_track_path("C:/Jeux/BestSlayer.exe", "../autre/musique.mp3")).is_empty()
	assert_str(MusicService.test_track_path("", "musique-test.mp3")).is_empty()


func test_data_names_the_test_track_file() -> void:
	# La build de test (build_alpha.sh --musique-test) dépose ce nom-là à côté de l'exe
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))
	assert_str(str((cfg["music"] as Dictionary).get("test_track_file", ""))).is_equal("musique-test.mp3")
