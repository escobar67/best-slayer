#pragma once

#include "CoreMinimal.h"

/**
 * Sons et musique (GDD Sons & musique, ADR-0013) : réglages lus dans `assets/data/audio.json` du jeu Godot, sans moteur
 * audio. Portage de la lecture faite par `src/core/audio_service.gd` et `src/core/music_model.gd` (DEFAULTS).
 * Les valeurs par défaut ci-dessous sont celles du code Godot quand une clé manque ; le chargeur remplace tout ce que
 * le JSON donne. Tables « clé → texte » et « clé → liste » en tableaux simples (logique pure testée dans le cloud).
 */

/** Règle de ducking d'un événement (`audio.json > events.<id>.duck`) : true, "boss" (seulement si un boss est là), absent. */
enum class EBSDuckRule : uint8
{
	None,
	Always,
	BossOnly
};

/** Un événement sonore (`audio.json > events.<id>`). */
struct BESTSLAYER_API FBSSoundEventDef
{
	FString Id;
	/** Variantes (fichiers de `assets/audio/sfx/`), dans l'ordre du JSON. */
	TArray<FString> Files;
	/** Bus (Musique, Effets, Ambiance, Voix, Interface) ; vide = Master. */
	FString Bus;
	float VolumeDb = 0.f;
	/** 1 télégraphes et alertes, 2 coups reçus, 3 coups portés / compétences, 4 ambiance et gemmes (3 par défaut). */
	int32 Priority = 3;
	/** Transposition fixe (`pitch`). */
	float Pitch = 1.f;
	/** Variation de hauteur propre (`pitch_var`, ± fraction) ; < 0 = celle du fichier (`pitch_variation`). */
	float PitchVar = -1.f;
	/** Plancher d'atténuation (`floor_db`, dB ≤ 0) ; absent = aucun. */
	bool bHasFloorDb = false;
	float FloorDb = 0.f;
	/** Coupe courte (`length_s` puis fondu `fade_s`) ; 0 = fichier entier. */
	float LengthS = 0.f;
	float FadeS = 0.05f;
	EBSDuckRule Duck = EBSDuckRule::None;
	/** Son d'interface (`ui`) : jamais spatialisé. */
	bool bUi = false;
	/** Boucle (ambiances, `loop`, vrai par défaut pour une ambiance). */
	bool bLoop = true;
	/** Prise sous licence du dossier local seulement (`local_only`) : jamais livrée. */
	bool bLocalOnly = false;
};

/** Table « clé → texte » (combat_events, enemy_telegraphs, boss_vocals…). */
struct BESTSLAYER_API FBSStringTable
{
	TArray<FString> Keys;
	TArray<FString> Values;

	void Set(const FString& Key, const FString& Value);
	/** Valeur de Key ; "" si absente. */
	FString Get(const FString& Key) const;
	bool Has(const FString& Key) const;
};

/** Table « clé → liste de textes » (enemy_impacts, boss_impacts, music > arena_themes). */
struct BESTSLAYER_API FBSStringListTable
{
	TArray<FString> Keys;
	TArray<TArray<FString>> Values;

	void Set(const FString& Key, const TArray<FString>& List);
	/** Liste de Key ; nullptr si absente. */
	const TArray<FString>* Find(const FString& Key) const;
};

/** Table « clé → nombre » (buses, music > theme_gain_db). */
struct BESTSLAYER_API FBSFloatTable
{
	TArray<FString> Keys;
	TArray<float> Values;

	void Set(const FString& Key, float Value);
	/** Valeur de Key ; Fallback si absente. */
	float Get(const FString& Key, float Fallback = 0.f) const;
	bool Has(const FString& Key) const;
};

/** Tempo d'un thème (`music > tempo.<thème>`) : bpm 0 = pas de calage sur la mesure. */
struct BESTSLAYER_API FBSTempo
{
	FString Theme;
	float Bpm = 120.f;
	int32 BeatsPerBar = 4;
};

/** Réglages de la musique (`audio.json > music`, défauts = `music_model.gd > DEFAULTS`). */
struct BESTSLAYER_API FBSMusicConfig
{
	/** Poids de F1 : ennemis vivants, PV manquants, avancée des vagues. */
	float Weights[3] = {0.5f, 0.3f, 0.2f};
	int32 WaveFull = 20;
	/** Seuils des couches : percussions, cuivres/chœurs. */
	float Thresholds[2] = {0.35f, 0.7f};
	float SmoothingS = 2.f;
	float LayerFadeS = 1.5f;
	float ThemeFadeS = 2.f;
	float MenuLayers[3] = {0.8f, 0.f, 0.f};
	float BreakLayers[3] = {1.f, 0.25f, 0.f};
	/** Thème de partie local (piste privée) ; vide = musique publiée adaptative. */
	FString MatchTheme;
	float BossIntroLayers[3] = {1.f, 0.f, 0.f};
	float BossFirstLayers[3] = {1.f, 1.f, 0.f};
	float BossLastLayers[3] = {1.f, 1.f, 1.f};
	float LowHealthRatio = 0.2f;
	float LowHealthDb = -27.f;
	FString BossLocalFallback = TEXT("combat_contremaitre");
	bool bBarSync = true;
	float Bpm = 120.f;
	int32 BeatsPerBar = 4;
	TArray<FBSTempo> Tempo;
	/** Fin de partie : victoire, défaite, égalité ("" = silence). */
	FString EndVictory = TEXT("victory");
	FString EndDefeat = TEXT("defeat");
	FString EndDraw;
	FBSFloatTable ThemeGainDb;
	/** Carte → thèmes de combat joués à tour de rôle. */
	FBSStringListTable ArenaThemes;
	int32 ArenaRotateWaves = 2;
	// Débordement (PvP)
	float PvpPressure = 0.6f;
	float PvpEnemyShare = 0.6f;
	float PvpBreach = 0.25f;
	float PvpHurt = 0.15f;
	float PvpSudden = 0.75f;
	float PvpCalmVolume = 0.55f;
	float PvpBossLayers[3] = {1.f, 1.f, 1.f};
};

/** Réglages des sons (`audio.json`, défauts = ceux de `audio_service.gd` quand une clé manque). */
struct BESTSLAYER_API FBSAudioConfig
{
	int32 MaxVoices = 48;
	int32 MaxPerSound = 4;
	/** Variation de hauteur par défaut (± fraction). */
	float PitchVariation = 0.05f;
	/** Variation de volume (dB, appliquée à ± la moitié : `audio_voice_model.gd > variation`). */
	float VolumeVariationDb = 2.f;
	/** Compensation de mixage de chaque bus (dB), ajoutée au volume de chaque son qui y joue. */
	FBSFloatTable BusTrimDb;
	TArray<FBSSoundEventDef> Events;
	FBSStringTable CombatEvents;
	FBSStringTable DamageTypes;
	FBSStringTable EnemyTelegraphs;
	FBSStringListTable EnemyImpacts;
	FBSStringTable EnemyDeaths;
	FBSStringTable EnemyShots;
	FBSStringTable EnemyVocals;
	FBSStringTable BossTelegraphs;
	FBSStringTable BossVocals;
	FBSStringListTable BossImpacts;
	FBSStringTable VoiceEvents;
	float AmbienceFadeS = 2.5f;
	float VoiceMinGapS = 8.f;
	float VoiceTelegraphGuardS = 1.f;
	int32 DedupMs = 40;
	float DedupRadiusM = 1.5f;
	/** F2 : plein jusqu'à FullM, silence à SilentM, plancher des P1. */
	float SpatialFullM = 5.f;
	float SpatialSilentM = 40.f;
	float SpatialP1FloorDb = -18.f;
	float DuckDb = -4.f;
	float DuckHoldS = 1.f;
	FBSMusicConfig Music;

	/** Événement déclaré ; nullptr sinon. */
	const FBSSoundEventDef* FindEvent(const FString& Id) const;
	bool HasEvent(const FString& Id) const { return FindEvent(Id) != nullptr; }
};
