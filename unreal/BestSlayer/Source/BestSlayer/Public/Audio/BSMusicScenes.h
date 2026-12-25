#pragma once

#include "CoreMinimal.h"
#include "Audio/BSMusicModel.h"

/**
 * Moments forts de la musique (propre à Unreal, `music_score` ; éteint sans lui) : l'arrivée d'un boss, ses changements de
 * phase, la fin. Sans moteur : on lui dit chaque image où en est la partie, il répond quoi couper et quel motif jouer.
 *   Arrivée d'un boss : la musique des vagues s'arrête net, le motif du boss (`mus_boss_<id>`) sonne seul boss_hold_s, puis
 *   le thème du boss part de son premier temps.
 *   Changement de phase : la batterie se tait tout de suite, le motif (`mus_phase_<id>`) part sur le temps suivant, et tout
 *   revient sur la première barre après phase_break_s.
 *   Dernière phase : l'ancien ton se tait, le motif (`mus_finale_<id>`) sonne seul dans le ton qui vient, et la barre suivante
 *   (FinaleLeadBeats temps après lui au moins) ouvre le thème de fin du boss (`finale`), à son premier temps. Thème de fin
 *   pas importé : une phase comme les autres.
 *   Fin de partie : la piste de fin part tout de suite, l'ancien thème s'éteint en cut_fade_s jusqu'au silence.
 * Le temps est réel : ni l'arrêt sur image, ni le ralenti, ni la pause n'arrêtent la musique (FBSMusicClock).
 */
struct BESTSLAYER_API FBSMusicMoment
{
	/** Boss en vie ; vide : aucun. */
	FString BossId;
	/** Acteur suivi : deux boss jumeaux ont le même nom, pas la même vie. */
	uint32 BossKey = 0;
	int32 BossPhase = 1;
	/** Nombre de phases de ce boss ; 1 : pas de dernière phase à marquer. */
	int32 BossPhases = 1;
	/** Le thème de fin de ce boss est chargé, prêt à jouer. */
	bool bFinaleReady = false;
	/** Thème entendu : durée d'un temps, et attente du prochain (là où le motif partira). */
	float BeatS = 0.f;
	float ToBeatS = 0.f;
	/** Partie finie : la piste de fin est demandée. */
	bool bOver = false;
	/** Pause du jeu (cartes, menu). */
	bool bPaused = false;
};

struct BESTSLAYER_API FBSMusicScene
{
	/** Motif à lancer à cette image ; vide : rien. */
	FString Sting;
	/** Le motif attend le temps suivant du thème entendu. */
	bool bStingOnBeat = false;
	/** Silence voulu sous le motif d'arrivée. */
	bool bHold = false;
	/** Batterie et voix coupées (changement de phase). */
	bool bBreak = false;
	/** Avec bBreak : tout le thème se tait, le motif est seul (il n'est plus dans son ton). */
	bool bAlone = false;
	/** Dernière phase du boss : son thème de fin (`finale`) prend la suite. Ne revient pas en arrière si le boss se soigne. */
	bool bFinale = false;
	/** S'applique tout de suite, sans attendre la barre, en FadeS secondes (≤ 0 : fondus ordinaires). */
	bool bNow = false;
	float FadeS = -1.f;
};

/** Secondes réelles écoulées d'une image à l'autre : le Dt du monde ralentit, pas la carte son. */
class BESTSLAYER_API FBSMusicClock
{
public:
	/** RealNow : temps réel du monde, non dilaté. 0 à la première image et si le temps recule (nouveau monde). */
	float Step(double RealNow);

private:
	double Last = -1.0;
};

/** Motifs en attente de leur temps ; deux motifs peuvent attendre ensemble (phase et ultime). */
class BESTSLAYER_API FBSMusicStings
{
public:
	void Push(const FString& Sting, float WaitS);
	/** Avance et rend le motif à jouer maintenant ; vide : aucun (un par image au plus). */
	FString Tick(float Dt);
	void Reset() { *this = FBSMusicStings(); }

private:
	TArray<FString> Names;
	TArray<float> Waits;
};

class BESTSLAYER_API FBSMusicScenes
{
public:
	FBSMusicScene Tick(const FBSMusicConfig& Cfg, const FBSMusicMoment& Now, float Dt);
	void Reset() { *this = FBSMusicScenes(); }

	/** Temps entre le départ du motif de fin et la bascule : sa dernière note, au deuxième temps, a un temps à elle. */
	static constexpr float FinaleLeadBeats = 3.f;

	/** Motif « ultime prêt » dans le ton du thème entendu : `mus_ultime_<0..11>` ; vide sans partition ou sans ton connu. */
	static FString UltimateSting(const FBSMusicConfig& Cfg, const FString& Theme);

private:
	FString BossId;
	uint32 BossKey = 0;
	int32 BossPhase = 0;
	float HoldLeft = 0.f;
	float BreakLeft = 0.f;
	bool bFinaleOn = false;
	bool bAlone = false;
};
