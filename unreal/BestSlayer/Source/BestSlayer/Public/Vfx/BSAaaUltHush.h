#pragma once

#include "CoreMinimal.h"

/**
 * Le monde se tait pendant un ultime, sans moteur : il s'assombrit pendant la préparation, reste sombre tant que les coups
 * tombent, puis revient. Les lumières de l'ultime gardent leur éclat : ce sont elles que l'œil suit. Secondes de jeu.
 */
struct BESTSLAYER_API FBSUltHush
{
	/** Réglages : vfx_aaa.json > ult_stage. */
	float HoldS = 0.55f;
	float FadeS = 0.6f;
	/** Préparation jamais suivie d'un coup : le monde revient seul au bout de ce délai. */
	float LostS = 0.8f;

	void Begin(float WindupS);
	/** Un coup de l'ultime tombe ; plusieurs coups de suite prolongent la nuit. */
	void Strike();
	void Cancel();
	void Step(float Dt);
	/** 0 : monde normal ; 1 : tout se tait. */
	float Level() const { return Now; }

private:
	enum class EPhase : uint8 { Rest, Windup, Hold, Fade };
	EPhase Phase = EPhase::Rest;
	float Clock = 0.f, WindupS = 0.3f, Now = 0.f, From = 0.f;
};
