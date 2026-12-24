#pragma once

#include "CoreMinimal.h"
#include "Audio/BSMusicModel.h"

/**
 * Moments forts de la musique (propre à Unreal, `music_score` ; éteint sans lui) : l'arrivée d'un boss, ses changements de
 * phase, la fin. Sans moteur : on lui dit chaque image où en est la partie, il répond quoi couper et quel motif jouer.
 *   Arrivée d'un boss : la musique des vagues s'arrête net, le motif du boss (`mus_boss_<id>`) sonne seul boss_hold_s, puis
 *   le thème du boss part de son premier temps.
 *   Changement de phase : la batterie se tait phase_break_s sous le motif (`mus_phase_<id>`), puis tout revient sur la barre.
 *   Fin de partie : la piste de fin part tout de suite, sans attendre la mesure.
 */
struct BESTSLAYER_API FBSMusicMoment
{
	/** Boss en vie ; vide : aucun. */
	FString BossId;
	int32 BossPhase = 1;
	/** Partie finie : la piste de fin est demandée. */
	bool bOver = false;
	/** Pause du jeu (cartes, menu). */
	bool bPaused = false;
};

struct BESTSLAYER_API FBSMusicScene
{
	/** Motif à lancer à cette image ; vide : rien. */
	FString Sting;
	/** Silence voulu sous le motif d'arrivée. */
	bool bHold = false;
	/** Batterie et voix coupées (changement de phase). */
	bool bBreak = false;
	/** S'applique tout de suite, sans attendre la barre, en FadeS secondes (≤ 0 : fondus ordinaires). */
	bool bNow = false;
	float FadeS = -1.f;
};

class BESTSLAYER_API FBSMusicScenes
{
public:
	FBSMusicScene Tick(const FBSMusicConfig& Cfg, const FBSMusicMoment& Now, float Dt);
	void Reset() { *this = FBSMusicScenes(); }

	/** Motif « ultime prêt » dans le ton du thème entendu : `mus_ultime_<0..11>` ; vide sans partition ou sans ton connu. */
	static FString UltimateSting(const FBSMusicConfig& Cfg, const FString& Theme);

private:
	FString BossId;
	int32 BossPhase = 0;
	float HoldLeft = 0.f;
	float BreakLeft = 0.f;
	bool bWasOver = false;
};
