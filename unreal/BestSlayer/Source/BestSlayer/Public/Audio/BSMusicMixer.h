#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioTypes.h"

/**
 * Lecteur de musique adaptative sans moteur : portage de la boucle de `src/core/music_service.gd` (_process,
 * _update_bar_sync, _restart_if_silent, _playable_theme, _apply_volumes). Il tient pour chaque thème son mode
 * (3 couches synchronisées, piste unique ou rien), le volume linéaire de ses couches et son horloge de lecture, et dit
 * au sous-système quoi démarrer, quoi arrêter et à quel volume (dB) jouer chaque couche.
 *
 * Calage sur la mesure (audit point 66) : la cible demandée (Request) n'est appliquée qu'à la prochaine barre de mesure
 * du thème entendu ; ensuite les couches suivent en fondus (layer_fade_s pour le thème entendu, theme_fade_s pour les
 * autres, qui s'éteignent puis s'arrêtent).
 *
 * Exemple :
 *   FBSMusicMixer Mix;  Mix.AddTheme(TEXT("arena_fonderie_a"), EBSMusicMode::Single, 182.f, true);
 *   const float L[3] = {1, 1, 0};  Mix.Request(Cfg, TEXT("arena_fonderie_a"), L);
 *   Mix.Tick(Cfg, Dt, DuckDb, BusTrimDb);  puis Mix.Starts() / Mix.Stops() / Mix.LayerDb(Theme, Couche).
 */
enum class EBSMusicMode : uint8
{
	None,
	Layers,
	Single
};

struct BESTSLAYER_API FBSMusicThemeState
{
	FString Name;
	EBSMusicMode Mode = EBSMusicMode::None;
	float Vol[3] = {0.f, 0.f, 0.f};
	bool bPlaying = false;
	/** Position de lecture (s), tenue ici (le moteur ne la donne pas de façon fiable). */
	float PositionS = 0.f;
	/** Durée d'une boucle (s) ; ≤ 0 = inconnue (l'horloge tourne sans fin). */
	float DurationS = 0.f;
	bool bLoop = true;
	/** Vient de partir de son premier temps : monte en `enter_fade_s` jusqu'à sa cible. */
	bool bEntering = false;
	/** Piste sans boucle jouée jusqu'au bout : ne repart qu'après un autre thème. */
	bool bDone = false;
};

class BESTSLAYER_API FBSMusicMixer
{
public:
	static constexpr float SilentDb = -80.f;

	/** Ajoute (ou remplace) un thème résolu par le moteur ; renvoie son index. */
	int32 AddTheme(const FString& Name, EBSMusicMode Mode, float DurationS, bool bLoop);
	/** Index du thème ; -1 s'il n'a pas encore été résolu. */
	int32 Find(const FString& Name) const;
	EBSMusicMode ModeOf(const FString& Name) const;
	int32 ThemeCount() const { return Themes.Num(); }
	const FBSMusicThemeState& Theme(int32 Index) const { return Themes[Index]; }

	/**
	 * Thème réellement jouable (`_playable_theme`) : lui-même s'il a des fichiers, sinon l'arène, sinon le hub, sinon ""
	 * (silence propre). Les thèmes doivent avoir été résolus (AddTheme) avant.
	 */
	FString PlayableTheme(const FString& Name) const;

	/** Cible demandée (thème "" = silence). Démarre le thème s'il est arrêté (`_ensure_theme` / `_start_if_stopped`). */
	void Request(const FBSMusicConfig& Cfg, const FString& Theme, const float Layers[3]);
	/** Moment fort (FBSMusicScenes), à redire à chaque image : bNow n'attend pas la barre, FadeS > 0 remplace tous les fondus. */
	void SetMoment(bool bNow, float FadeS)
	{
		bComeBack = bComeBack || (MomentFadeS > 0.f && FadeS <= 0.f);
		bMomentNow = bNow;
		MomentFadeS = FadeS;
	}
	const FString& RequestedTheme() const { return CurrentTheme; }
	const FString& AppliedTheme() const { return AppliedThemeName; }

	/**
	 * Une image : horloges, calage sur la mesure, fondus, arrêts. DuckDbNow : ducking en cours (≤ 0) ; BusTrimDb :
	 * compensation du bus Musique (`buses.Musique`). Ajoute à Starts() / Stops() (vidés par ClearCommands).
	 */
	void Tick(const FBSMusicConfig& Cfg, float Dt, float DuckDbNow, float BusTrimDb);

	/** Thèmes à (re)démarrer du début, et à arrêter, à cette image (index). */
	const TArray<int32>& Starts() const { return StartList; }
	const TArray<int32>& Stops() const { return StopList; }
	/** Le moteur a appliqué Starts() et Stops() : on les vide. */
	void ClearCommands() { StartList.Reset(); StopList.Reset(); }
	/** Volume à donner à la couche Layer du thème Index (dB ; SilentDb = muet). Piste unique : la couche 0 seule. */
	float LayerDb(int32 Index, int32 Layer) const;
	/** Secondes avant que la cible demandée ne s'applique (0 = tout de suite). */
	float WaitForBar(const FBSMusicConfig& Cfg) const;

private:
	void StartIfStopped(int32 Index);
	void RestartIfSilent(int32 Index);
	void UpdateBarSync(const FBSMusicConfig& Cfg, float Dt);

	TArray<FBSMusicThemeState> Themes;
	/** Volume de sortie par thème (3 couches, dB), recalculé à chaque image. */
	TArray<float> OutDb;
	FString CurrentTheme;
	float TargetLayers[3] = {0.f, 0.f, 0.f};
	FString AppliedThemeName;
	float AppliedLayers[3] = {0.f, 0.f, 0.f};
	float BarWait = -1.f;
	bool bMomentNow = false;
	float MomentFadeS = -1.f;
	/** Fondu du thème qui sort : court entre un thème de boss et sa dernière phase (deux tons ne se mêlent pas) ; ≤ 0 : ordinaire. */
	float LeaveFadeS = -1.f;
	/** Le moment fort est passé : les couches reviennent d'un coup, sur la barre. */
	bool bComeBack = false;
	TArray<int32> StartList;
	TArray<int32> StopList;
};
