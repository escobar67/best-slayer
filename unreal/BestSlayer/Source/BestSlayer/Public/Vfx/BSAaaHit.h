#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/** Réglages de l'éclat et de l'écrasement d'un ennemi touché (feedback.json > flash, rim, hit_common.squash). */
struct BESTSLAYER_API FBSAaaHitConfig
{
	float HoldS = 0.033f, DecayS = 0.11f;
	float CritTime = 1.3f, TimeMult = 0.8f;
	float Strength = 2.f, CritStrength = 2.8f;
	float Emission = 0.1f, CritEmission = 0.2f;
	float Sharpness = 6.f, Tint = 0.35f;
	/** Portée de l'éclat autour du point touché (reglages/feedback.json > rim) : cm au moins, part de la hauteur du corps, et ce qui reste
	 *  du liseré plus loin. Clés absentes : tout le corps s'éclaire, comme dans le jeu Godot. */
	float ReachCm = 0.f, ReachPart = 0.f, Far = 1.f;
	float ReachOf(float HeightCm) const { return ReachCm > 0.f ? FMath::Max(ReachCm, ReachPart * HeightCm) : 0.f; }
	/** Part du liseré gardée hors de la zone : une Élite n'y perd jamais son liseré permanent (Idle). */
	float FarOf(float Rim, float Idle) const { return FMath::Clamp(FMath::Max(Far, Idle / FMath::Max(Rim, 0.001f)), 0.f, 1.f); }
	FLinearColor Peak = FLinearColor(0.f, 0.f, 0.f), Hit = FLinearColor(0.f, 0.f, 0.f);
	/** Éclair du corps du héros : coup reçu (flash > hero_hurt), brûlure ; durée (flash > enemy_s). */
	FLinearColor Hurt = FLinearColor(0.f, 0.f, 0.f), Burn = FLinearColor(0.f, 0.f, 0.f);
	float HurtS = 0.15f;
	/** Part de couleur sur tout le corps du héros, pas seulement au bord : il se lit de dos, à 5 m. */
	static constexpr float HurtBody = 0.5f;
	float SquashLight = 0.06f, SquashHeavy = 0.12f, SquashInS = 0.03f, SquashBackS = 0.12f;
	TArray<FString> Rigid;
	/** Liseré permanent d'une Élite (enemies.json > elite > visual > rim). */
	float EliteRim = 0.9f;

	bool Load(const FBSFlatJson& Feedback, const FBSFlatJson& Enemies, TArray<FString>& OutErrors);
};

/** Éclat d'un corps touché (`hit_flash_curve.gd`) : pic franc, puis chute exponentielle. */
struct BESTSLAYER_API FBSAaaFlash
{
	float Age = 1.0e6f;
	float HoldS = 0.f, DecayS = 0.11f;
	float Strength = 0.f, Emission = 0.f;
	FLinearColor Peak = FLinearColor(0.f, 0.f, 0.f), Tail = FLinearColor(0.f, 0.f, 0.f);

	/** Mix : part accordée par la limite de flashs (1 sans mode photosensible) ; bPeak faux : pas de pic blanc. */
	static FBSAaaFlash Hit(const FBSAaaHitConfig& Config, const FLinearColor& AttackColor, bool bCrit, float Mix, bool bPeak, bool bRimOnly);
	/** Héros touché (`player.gd > _flash`) : couleur franche dès la première image, jamais de pic blanc. */
	static FBSAaaFlash Hurt(const FBSAaaHitConfig& Config, bool bBurn, float Mix);
	/** Niveau 0 à 1 au temps T. */
	static float Level(float T, float Hold, float Decay);
	float Now() const { return Level(Age, HoldS, DecayS); }
	FLinearColor Color() const;
	bool IsAlive() const { return Age < HoldS + DecayS; }
};

/** Coups parés à cette image : un balayage peut en faire parer plusieurs. Les adresses servent de clés, jamais de pointeurs. */
struct FBSAaaParry
{
	void Note(const void* Target, float NowS)
	{
		if (NowS != At) { Held.Reset(); }
		At = NowS;
		if (!Held.Contains(Target)) { Held.Add(Target); }
		Past.RemoveAll([Target, NowS](const FPast& P) { return P.Target == Target || NowS - P.At > 1.f; });
		Past.Add({Target, NowS});
	}
	bool Has(const void* Target, float NowS) const { return Target && NowS == At && Held.Contains(Target); }
	/** Paré il y a moins de WithinS : en coop, la confirmation de l'hôte arrive après la parade vue par l'invité. */
	bool Lately(const void* Target, float NowS, float WithinS) const
	{
		for (const FPast& P : Past)
		{
			if (P.Target == Target) { return NowS - P.At <= WithinS; }
		}
		return false;
	}

private:
	struct FPast { const void* Target = nullptr; float At = 0.f; };
	TArray<const void*> Held;
	TArray<FPast> Past;
	float At = -1.f;
};

/** Écrasement d'un corps touché (`hit_squash.gd`) : il se tasse, s'élargit, puis revient ; le volume ne change pas. */
struct BESTSLAYER_API FBSAaaSquash
{
	/** Retour du modèle du héros après une ruée ou un atterrissage (`player.gd > _squash`) : léger dépassement puis repos. */
	static constexpr float HeroBackS = 0.25f;
	static FVector HeroScale(const FVector& Start, float AgeS);

	static constexpr float Max = 0.3f;
	float Top = 0.f;
	float From = 0.f;
	float Age = 1.0e6f;
	float InS = 0.03f, BackS = 0.12f;

	/** Un nouveau coup repart de l'écrasement en cours : jamais de saut. */
	void Hit(float Amount, float NewInS, float NewBackS);
	float Now() const;
	bool IsAlive() const { return Age < InS + BackS; }
	/** Échelle (X et Y, Z) à multiplier à celle du corps. */
	static FVector ScaleFor(float Amount);
};
