#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/BSLockMark.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Ce que le joueur lit sans quitter sa cible, autour du viseur, SANS moteur : le rythme de la Frappe au rebond, la
 * recharge de l'esquive et l'éclat d'une capacité qui revient. Même dessin en solo, chez l'hôte et chez l'invité.
 */

/** Le coup en cours, lu sur le héros à chaque image (ticks de 60 Hz). */
struct FBSRunHudBeat
{
	/** Ticks avant l'impact ; −1 : aucun coup armé. */
	int32 ToStrike = -1;
	/** Ticks depuis l'impact ; −1 : pas encore. */
	int32 Since = -1;
	/** Fenêtre du clic juste ; To nul : la règle est éteinte. */
	int32 From = 0;
	int32 To = 0;
	int32 Heat = 0;
	int32 HeatMax = 0;
};

/** HUD de combat qui s'efface quand rien ne se passe, et revient au premier signe. */
class BESTSLAYER_API FBSRunHudCalm
{
public:
	/** Secondes sans rien avant de s'effacer, durée du départ et du retour (hud.json > comfort). */
	float HoldS = 4.f;
	float OutS = 0.8f;
	float InS = 0.12f;
	void Update(bool bBusy, float Dt);
	float Alpha() const { return Value; }

private:
	float Quiet = 0.f;
	float Value = 1.f;
};

class BESTSLAYER_API FBSRunHudFocus
{
public:
	/** Capacités dans l'ordre des plaques : part prête (négative : absente) et icône. */
	static constexpr int32 Skills = 3;
	void Update(const FBSRunHudBeat& Beat, const float (&Ready)[Skills], float Dt);
	void SetIcon(int32 Index, const FString& Path) { Icons[Index] = Path; }
	/**
	 * (X, Y) : le viseur ; K : taille du HUD et du viseur. Lock : pince posée sur une cible ; c'est alors elle qui se referme au
	 * rythme (UBSLockMarkWidget), les mors d'enclume ne se dessinent pas, et le reste se range hors d'elle.
	 */
	void Paint(IBSMenuCanvas& C, float X, float Y, float K, float Alpha, bool bReduceMotion, bool bPhotosensitive, const FBSLockSpot& Lock = FBSLockSpot()) const;

	/** Places du trait d'esquive et de l'icône d'une capacité revenue, contours compris, jamais sous la pince. */
	struct FSeats
	{
		FBSMenuRect Dash;
		FBSMenuRect Icon;
	};
	static FSeats Seats(float X, float Y, float K, const FBSLockSpot& Lock);

	/** Écart des mâchoires : 1 ouvertes (avant l'impact), 0 fermées (trop tard). */
	float Gap() const { return Open; }
	float JawAlpha() const { return Jaws; }
	/** Éclat d'un coup juste et d'une chaleur perdue (1 → 0) : la pince les joue aussi. */
	float Gain() const;
	float Loss() const;
	/** Capacité dont l'éclat est à l'écran ; −1 : aucune. */
	int32 Glint() const { return SinceBack < GlintS ? Back : -1; }

private:
	static constexpr float GlintS = 0.9f;
	static constexpr float VerdictS = 0.28f;
	float Open = 1.f;
	float Jaws = 0.f;
	int32 Heat = 0;
	float SinceGain = 100.f;
	float SinceLoss = 100.f;
	float Dash = 1.f;
	float SinceDash = 100.f;
	float Was[Skills] = {1.f, 1.f, 1.f};
	int32 Back = -1;
	float SinceBack = 100.f;
	bool bStarted = false;
	FString Icons[Skills];
};
