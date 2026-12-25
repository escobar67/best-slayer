#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioTypes.h"

/**
 * Musique adaptative (GDD Sons & musique R9, F1, CA-05 ; ADR-0013) : portage fidèle de `src/core/music_model.gd`.
 * Logique pure : à partir de l'état de la partie, calcule le thème (hub, arène de la carte ou thème du boss),
 * l'intensité I (F1) et le volume cible (0..1) des 3 couches : 0 = base, 1 = percussions (I ≥ 0,35),
 * 2 = cuivres/chœurs (I ≥ 0,7). Réglages : `audio.json > music` (FBSMusicConfig).
 *
 * Exemple :
 *   const float I = FBSMusicModel::Intensity(Cfg, 20, 30, 0.5f, 10);          // 0,58 (CA-05)
 *   const FBSMusicTarget T = FBSMusicModel::Targets(Cfg, EBSMusicPhase::Wave, I, TEXT(""), false, TEXT("fonderie"), 1);
 */

/** Phase de la partie vue par la musique (`music_model.gd > targets`). */
enum class EBSMusicPhase : uint8
{
	Menu,
	Prep,
	Wave,
	Break,
	Boss,
	Over
};

/** Cible de la musique : thème et volume des 3 couches. */
struct BESTSLAYER_API FBSMusicTarget
{
	FString Theme;
	float Layers[3] = {0.f, 0.f, 0.f};
};

struct BESTSLAYER_API FBSMusicModel
{
	static constexpr int32 LayerCount = 3;

	static const TCHAR* ArenaTheme() { return TEXT("arena"); }
	static const TCHAR* HubTheme() { return TEXT("hub"); }
	/** Thème publié d'un boss (`boss_<id>`) ; "" si le boss n'en a pas (BOSS_THEMES de Godot). */
	static FString BossTheme(const FString& BossId);

	/** F1 : I = clamp(w0 × vivants / max + w1 × (1 − PV) + w2 × min(vague / wave_full, 1), 0, 1). */
	static float Intensity(const FBSMusicConfig& Cfg, int32 Alive, int32 MaxAlive, float HpRatio, int32 Wave);
	/** Lissage de I sur smoothing_s (exponentiel, indépendant de la cadence d'images). */
	static float Smooth(const FBSMusicConfig& Cfg, float Current, float Target, float Dt);
	/** Base toujours ; percussions et cuivres aux seuils (Godot), ou en montée continue (`Score`). */
	static void LayersFor(const FBSMusicConfig& Cfg, float I, float Out[3]);

	/** Thème du moment : celui du boss pendant son combat s'il en a un, sinon le thème de combat de la carte. */
	static FString ThemeFor(const FBSMusicConfig& Cfg, EBSMusicPhase Phase, const FString& BossId, const FString& MapId, int32 Wave);
	/**
	 * Thème de combat d'une carte : `arena_themes.<carte>` à tour de rôle toutes les `arena_rotate_waves` vagues
	 * (déterministe). Hors vague, on compte la vague QUI VIENT : le changement tombe au début de la pause.
	 */
	static FString ArenaThemeOf(const FBSMusicConfig& Cfg, const FString& MapId, int32 Wave, EBSMusicPhase Phase);
	/** Pistes locales d'un boss : combat_final (boss final), combat_<boss>, puis le repli. */
	static void BossLocalThemes(const FBSMusicConfig& Cfg, const FString& BossId, bool bIsFinal, TArray<FString>& Out);

	/** Cible complète (`targets`) ; héros local mort : cuivres coupés, percussions ≤ 0,4. */
	static FBSMusicTarget Targets(const FBSMusicConfig& Cfg, EBSMusicPhase Phase, float I, const FString& BossId,
		bool bHeroDead, const FString& MapId, int32 Wave);
	/** Rapproche Current de Target à vitesse constante : un fondu complet dure FadeS (≤ 0 : layer_fade_s). */
	static float StepVolume(const FBSMusicConfig& Cfg, float Current, float Target, float Dt, float FadeS = -1.f);
	/** Couches d'un thème de boss : entrée, puis de `first` (phase 1) à `last` (dernière phase). */
	static void BossLayers(const FBSMusicConfig& Cfg, bool bIntro, int32 Phase, int32 PhaseCount, bool bHeroDead, float Out[3]);
	/** Mêlée forte autour du boss (`boss_melee`) : les trois couches montent vers le plein, sans attendre la dernière phase. */
	static void BossMelee(const FBSMusicConfig& Cfg, float Intensity, float InOut[3]);
	/** Phase d'un boss lue sur sa vie : X = phase courante (1..), Y = nombre de phases. */
	static void BossPhaseOf(float HealthRatio, const TArray<float>& Thresholds, int32& OutPhase, int32& OutCount);
	/** Tempo d'un thème (« local_<nom> » prend celui de <nom>) ; défaut bpm / beats_per_bar. */
	static void TempoOf(const FBSMusicConfig& Cfg, const FString& Theme, float& OutBpm, int32& OutBeatsPerBar);
	/** Secondes jusqu'à la prochaine barre de mesure ; 0 sur la barre (à 1 ms) ou tempo inconnu. */
	static float SecondsToNextBar(float PositionS, float Bpm, int32 BeatsPerBar);
	static bool LayersEqual(const float A[3], const float B[3]);
	/** Volume d'une piste unique : celui de la couche la plus forte. */
	static float SingleVolume(const float Layers[3]);
	/** Thème de fin : 1 victoire, 2 défaite (bDraw : égalité → end_themes.draw) ; "" sinon. */
	static FString EndThemeFor(const FBSMusicConfig& Cfg, int32 Outcome, bool bDraw = false);
	static float ThemeGainDb(const FBSMusicConfig& Cfg, const FString& Theme);

	/** Débordement : intensité suivant la pression des moitiés, les Brèches et la mort subite. */
	static float PvpIntensity(const FBSMusicConfig& Cfg, float PressureMine, float PressureTheirs, bool bBreachOpen,
		float HpRatio, bool bSudden);
	static void PvpLayers(const FBSMusicConfig& Cfg, float I, bool bBossOn, bool bHeroDead, float Out[3]);
};
