extends GdUnitTestSuite
## Build privée pour amis (2026-12-02) : dans un .exe, les prises locales sont lues dans `audio-prive/` à côté de
## l'exécutable (`AudioService.local_wav_path`), jamais ailleurs.

const AudioService := preload("res://src/core/audio_service.gd")


func test_exe_reads_private_audio_next_to_the_executable() -> void:
	# Act
	var windows := AudioService.local_wav_path(false, "C:/Jeux/BS/BestSlayer.exe", "music/home.wav")
	var linux := AudioService.local_wav_path(false, "/home/ami/BS/BestSlayer.x86_64", "music/home.wav")
	# Assert
	assert_str(windows).is_equal("C:/Jeux/BS/audio-prive/music/home.wav")
	assert_str(linux).is_equal("/home/ami/BS/audio-prive/music/home.wav")


func test_editor_keeps_the_ignored_local_folder() -> void:
	var path := AudioService.local_wav_path(true, "", "music/home.wav")
	assert_str(path).is_equal(ProjectSettings.globalize_path(AudioService.LOCAL_AUDIO + "music/home.wav"))


func test_escaping_or_empty_paths_give_nothing() -> void:
	assert_str(AudioService.local_wav_path(false, "C:/Jeux/BS/BestSlayer.exe", "../secret.wav")).is_empty()
	assert_str(AudioService.local_wav_path(false, "C:/Jeux/BS/BestSlayer.exe", "")).is_empty()
	assert_str(AudioService.local_wav_path(false, "", "music/home.wav")).is_empty()
