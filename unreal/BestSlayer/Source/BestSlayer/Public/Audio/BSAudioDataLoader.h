#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioTypes.h"

class FJsonObject;

/**
 * Remplit FBSAudioConfig depuis `assets/data/audio.json` du jeu Godot (une seule source de vérité). Fidèle au code
 * Godot : les réglages lus avec `.get(clé, défaut)` dans `audio_service.gd` / `music_model.gd` sont facultatifs (défaut
 * du code Godot) ; seul `events` est obligatoire. Les clés de documentation (`_doc`, `_<clé>`) sont ignorées.
 * La même règle est reproduite par `unreal/tools/cloud-tests/modules/audio.fixture.sh` pour les tests cloud.
 *
 * Exemple :
 *   FBSAudioConfig Cfg; TArray<FString> Errors;
 *   FBSAudioDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Cfg, Errors);
 */
class BESTSLAYER_API FBSAudioDataLoader
{
public:
	static bool Load(const FString& DataDir, FBSAudioConfig& Out, TArray<FString>& OutErrors);
	static bool Parse(const TSharedPtr<FJsonObject>& Audio, FBSAudioConfig& Out, TArray<FString>& OutErrors);
	static void ParseMusic(const TSharedPtr<FJsonObject>& Music, FBSMusicConfig& Out);
	/** `boss_soundscape` : boucles de présence et voix au repos de chaque boss (`boss_soundscape.gd`). */
	static void ParsePresence(const TSharedPtr<FJsonObject>& Soundscape, TArray<FBSBossPresence>& Out);

	/** Déclencheurs du jeu Unreal : `unreal/BestSlayer/Data/audio_cues.json` (propre au projet Unreal). */
	static FString DefaultCuesFile();
	static bool LoadCues(const FString& Path, FBSCueTable& Out, TArray<FString>& OutErrors);
	/**
	 * Sons propres à Unreal (`audio_cues.json > audio_overlay`) ajoutés à la config d'audio.json : un événement de même
	 * nom remplace l'original, les tables enemy_* s'ajoutent clé par clé. Sans effet si la clé manque.
	 */
	static void LoadOverlay(const FString& CuesPath, FBSAudioConfig& Out, TArray<FString>& OutErrors);
	static void ApplyOverlay(const TSharedPtr<FJsonObject>& Overlay, FBSAudioConfig& Out);
	/** `cues` : « a+b », « @sfx:clé|repli », « @telegraph »… analysés une fois en termes. */
	static bool ParseCues(const TSharedPtr<FJsonObject>& Json, FBSCueTable& Out, TArray<FString>& OutErrors);

	/** Sons d'attaque d'un héros (`heroes/<id>.json > sfx`, clés sans `_`). Sans fichier ou sans table : vide. */
	static bool LoadHeroSfx(const FString& DataDir, const FString& HeroId, FBSStringTable& Out, TArray<FString>& OutErrors);
	/** `hero_controller.json > read_dodge > sound` (esquive lue) ; « esquive_lue » par défaut. */
	static FString LoadReadDodgeSound(const FString& DataDir);
	/** Boucle d'ambiance d'une carte (`arena_maps.json > maps.<id>.ambience`) ; "" sans. */
	static FString LoadMapAmbience(const FString& DataDir, const FString& MapId);
	/** Réverbération d'une carte (`arena_maps.json > maps.<id>.reverb`) ; bOn faux sans (carte sèche). */
	static FBSArenaReverb LoadMapReverb(const FString& DataDir, const FString& MapId);
};
