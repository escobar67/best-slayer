#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Gardien de la cadence : quand l'image dépasse son temps, la finesse de la 3D baisse juste assez ; elle remonte par
 * petits crans quand la partie respire. Il juge sur le résultat : si même le plancher n'accélère rien, le processeur est seul
 * en cause, la finesse est rendue et il se tait un moment. Logique pure.
 */
class BESTSLAYER_API FBSFrameGuard
{
public:
	struct FTuning
	{
		/** Temps moyen, en part du temps visé, au-delà duquel la finesse baisse. */
		float Over = 1.12f;
		/** Durée d'une mesure (s), et repos après un changement : le cran lui-même coûte une image. */
		float MeasureS = 1.5f;
		float RestS = 1.f;
		float Step = 0.08f;
		float Floor = 0.6f;
		/** Calme demandé avant de remonter (s) ; double à chaque remontée ratée. */
		float RiseS = 12.f;
		/** Part de temps gagnée sous laquelle une baisse n'a servi à rien. */
		float MinGain = 0.03f;
		float CpuPauseS = 60.f;
		void Load(const FBSFlatJson& Json);
	};
	FTuning Tuning;

	/** Une image de RealDt secondes. bCounts : une vraie image de combat (ni menu, ni voile, ni pause). Rend la part de finesse à garder. */
	float Update(float RealDt, float BudgetS, bool bCounts);
	float GetShare() const { return Share; }
	/** Le processeur fait la cadence : baisser la finesse ne sert à rien. */
	bool IsCpuBound() const { return Pause > 0.f; }
	/** Temps passé au plancher sans tenir la cadence (s) : la qualité elle-même est trop haute pour ce PC. */
	float GetFloorS() const { return FloorS; }
	void Reset();

private:
	float Share = 1.f;
	float Rest = 0.f;
	float Pause = 0.f;
	float Sum = 0.f;
	int32 Frames = 0;
	float Calm = 0.f;
	float RiseWait = 0.f;
	float SinceRise = 1000.f;
	float FloorS = 0.f;
	/** Au début de la chute en cours : temps moyen (s, 0 : aucune chute) et finesse. */
	float StartMean = 0.f;
	float StartShare = 1.f;
	float BeforeRise = 1.f;
	void Judge(float Mean, float BudgetS, float Span);
	void Restart(float InRest);
};

/** Images par seconde affichées au joueur : moyenne d'une demi-seconde, pour un chiffre qui se lit. Logique pure. */
struct FBSFrameRate
{
	/** Une image de RealDt secondes. Une coupure (chargement, point d'arrêt) repart de zéro. */
	void Add(float RealDt)
	{
		if (RealDt <= 0.f) { return; }
		if (RealDt > 1.f) { Sum = 0.f; Count = 0; return; }
		Sum += RealDt;
		++Count;
		if (Sum < 0.5f) { return; }
		Fps = FMath::RoundToInt(static_cast<float>(Count) / Sum);
		Sum = 0.f;
		Count = 0;
	}
	/** 0 : pas encore mesuré. */
	int32 GetFps() const { return Fps; }

private:
	float Sum = 0.f;
	int32 Count = 0;
	int32 Fps = 0;
};
