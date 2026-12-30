#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

class FBSBossBarModel;
struct FBSHudTuning;

/**
 * Barre du boss, SANS moteur : la même en solo, chez l'invité, en PvP et à l'entraînement. Une ligne « nom, phase », la vie
 * encochée aux seuils de phase, puis la jauge de déséquilibre avec son nom à sa gauche.
 */
struct BESTSLAYER_API FBSRunHudBoss
{
	FString Name;
	/** Haut du bloc et taille de la barre (base 1080). */
	float Top = 8.f;
	float BarW = 720.f;
	float BarH = 26.f;
	float HatchPx = 14.f;
	/** Jauge de déséquilibre ; son mot prend sa place à gauche. */
	float StaggerW = 440.f;
	float StaggerH = 8.f;
	/** Rouge de la vie et son haut plus clair, déjà adaptés au mode daltonien. */
	FBSMenuColor Fill = FBSMenuColor::Hex(0xC4201A);
	FBSMenuColor FillTop = FBSMenuColor::Hex(0xFF5A3C);
	/** Mort : la jauge de déséquilibre s'efface. */
	bool bDead = false;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	/** Temps (s), pour ce qui bat. */
	float Clock = 0.f;

	static FBSRunHudBoss From(const FString& InName, const FBSHudTuning& Tuning);
	/** Barre de vie à l'écran, et bas du bloc entier (base 1080), à cette taille de HUD et de texte. */
	FBSMenuRect Bar(float ScreenW, float Zoom) const;
	float Bottom(float Zoom) const;
	/** Alpha : la barre ; Under : la jauge de déséquilibre, qui suit l'opacité du reste du HUD. */
	void Paint(IBSMenuCanvas& C, const FBSBossBarModel& Model, float Alpha, float Under, float Zoom) const;
	/** « II / III » ; vide pour un boss d'une seule phase. */
	static FString PhaseOf(const FBSBossBarModel& Model);

private:
	float BarTop() const;
	/** En 4:3, la barre se resserre entre la colonne des alliés et le bord d'en face. */
	float Wide(float DesignW) const { return FMath::Min(BarW, FMath::Max(DesignW - 2.f * 396.f, 480.f)); }
	void PaintLife(IBSMenuCanvas& C, const FBSBossBarModel& Model, const FBSMenuRect& R) const;
	void PaintStagger(IBSMenuCanvas& C, const FBSBossBarModel& Model, float Y) const;
};
