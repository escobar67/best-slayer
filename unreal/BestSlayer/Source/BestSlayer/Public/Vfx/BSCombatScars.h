#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Une nature de coup qui entaille la dalle (vfx.json > ground_scars > kinds). Longueurs en cm. */
struct BESTSLAYER_API FBSScarKind
{
	FString Id;
	float LengthCm = 200.f, LengthMult = 1.f;
	/** Demi-largeur la plus grande de l'entaille, et part de suie autour. */
	float CutCm = 8.f, Char = 0.3f;
	float Opacity = 0.75f, OpenS = 0.07f;
	/** Écart à l'axe du coup, un côté puis l'autre : dans l'axe, le héros cacherait sa propre trace. */
	float ShiftCm = 0.f, TurnDeg = 0.f;
	/** Deux entailles qui se rejoignent (les remparts de Brèche) : écart de chaque côté et angle ; 0 : une seule. */
	float ApartCm = 0.f, ConvergeDeg = 0.f;
};

struct BESTSLAYER_API FBSScarConfig
{
	bool bEnabled = false;
	int32 Max = 12, MaxLow = 4;
	float HoldS = 6.f, FadeS = 3.f;
	/** Pierre fraîchement cassée, en parts de la pierre du lieu ; fond de l'entaille, de même. */
	float Fresh = 1.f, Deep = 0.3f;
	TArray<FBSScarKind> Kinds;

	void Load(const FBSFlatJson& Json, const FString& Prefix);
	const FBSScarKind* Find(const FString& Id) const;
};

/** Une entaille posée : un seul trait, du départ (Start) vers Along. */
struct BESTSLAYER_API FBSScar
{
	FVector Start = FVector::ZeroVector, Along = FVector(1, 0, 0), Up = FVector(0, 0, 1);
	float LengthCm = 0.f, CutCm = 0.f, Char = 0.f, Opacity = 0.f, OpenS = 0.07f, Seed = 0.f;
	float Age = 0.f, HoldS = 0.f, FadeS = 0.f;
	/** Numéro de pose, jamais réutilisé ; 0 : place libre. */
	int32 Id = 0;
	/** Poussée dehors par une plus récente : elle finit de s'effacer en vitesse et ne compte plus. */
	bool bLeaving = false;

	/** Part déjà ouverte, 0 à 1,05 : la pierre se fend à la vitesse du coup. */
	float Reach() const { return 1.05f * FMath::Clamp(Age / FMath::Max(OpenS, 0.01f), 0.f, 1.f); }
	float Now() const { return Opacity * (1.f - FMath::Clamp((Age - OpenS - HoldS) / FMath::Max(FadeS, 0.01f), 0.f, 1.f)); }
};

/**
 * Traces de combat qui restent dans la dalle (idée 4 des réels) : entailles sombres et mates, jamais lumineuses, un seul trait dans
 * le sens du coup, jamais un cercle ni une étoile. Présentation seule. Logique pure ; UBSScarDecals les montre.
 */
class BESTSLAYER_API FBSCombatScars
{
public:
	FBSScarConfig Config;

	/** Sol sous un point : faux s'il n'y en a pas. */
	using FFloor = TFunctionRef<bool(const FVector& At, FVector& OutPoint, FVector& OutNormal)>;
	/**
	 * Entaille de nature Kind depuis Start (les pieds) vers Dir. LengthCm 0 : celle des réglages. Elle suit le sol d'un seul tenant et
	 * s'arrête au bord d'un îlot ; au-dessus du vide, rien. Cap : plafond de traces, la plus vieille laisse sa place. Rend le nombre posé.
	 */
	int32 Cut(const FString& Kind, const FVector& Start, const FVector& Dir, float LengthCm, int32 Cap, const FFloor& Floor);
	/** Places à prévoir en plus du plafond pour celles qui s'effacent encore. */
	static constexpr int32 Leaving = 4;
	void Step(float Dt);
	void Reset() { Scars.Reset(); }
	const TArray<FBSScar>& Get() const { return Scars; }

private:
	bool Lay(const FBSScarKind& K, const FVector& Start, const FVector& Along, float LengthCm, int32 Cap, const FFloor& Floor);

	TArray<FBSScar> Scars;
	int32 Count = 0;
};
