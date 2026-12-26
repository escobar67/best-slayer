#include "Presentation/BSCrowdRank.h"

#include "Hero/Common/BSFlatJson.h"

namespace BSCrowdRankDetail
{
	/** Largeur d'un corps, en part de sa hauteur : assez pour ses bras et sa hotte. */
	constexpr double HalfWide = 0.28;

	float Smooth(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / (B - A), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	/** Place d'un corps à l'écran (tangentes du champ). */
	struct FSeen
	{
		double X = 0.0, Y = 0.0, DeepCm = 0.0, Half = 0.0;
		bool bFront = false;
	};

	struct FEye
	{
		FVector From, Ahead, Side, Up;
		FEye(const FVector& Eye, const FVector& Look) : From(Eye), Ahead(Look.GetSafeNormal())
		{
			Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Ahead).GetSafeNormal();
			Up = FVector::CrossProduct(Ahead, Side);
		}
		FSeen See(const FBSCrowdFoe& Foe) const
		{
			FSeen S;
			const FVector D = Foe.At - From;
			S.DeepCm = FVector::DotProduct(D, Ahead);
			S.bFront = S.DeepCm >= 50.0;
			if (S.bFront)
			{
				S.X = FVector::DotProduct(D, Side) / S.DeepCm;
				S.Y = FVector::DotProduct(D, Up) / S.DeepCm;
				S.Half = Foe.HeightCm * 0.5 / S.DeepCm;
			}
			return S;
		}
	};

	double Common(double A, double HalfA, double B, double HalfB)
	{
		return FMath::Max(FMath::Min(A + HalfA, B + HalfB) - FMath::Max(A - HalfA, B - HalfB), 0.0);
	}
}

bool FBSCrowdRank::Load(const FBSFlatJson& Json)
{
	*this = FBSCrowdRank();
	const TArray<float> Crowd = Json.Numbers(TEXT("rangs.assez"));
	if (Crowd.Num() != 2 || Crowd[1] <= Crowd[0])
	{
		return false;
	}
	Few = Crowd[0];
	Many = Crowd[1];
	Near = FMath::Clamp(Json.NumberOr(TEXT("rangs.proche"), Near), 0.f, 1.f);
	NearSize = Json.NumberOr(TEXT("rangs.taille_proche"), NearSize);
	FarSize = FMath::Min(Json.NumberOr(TEXT("rangs.taille_fond"), FarSize), NearSize - 0.001f);
	Spread = FMath::Clamp(Json.NumberOr(TEXT("rangs.ecart"), Spread), 0.f, 1.f);
	Yield = FMath::Clamp(Json.NumberOr(TEXT("rangs.efface"), Yield), 0.f, 1.f);
	RiseS = Json.NumberOr(TEXT("rangs.monte_s"), RiseS);
	FallS = Json.NumberOr(TEXT("rangs.baisse_s"), FallS);
	HoldS = Json.NumberOr(TEXT("rangs.tient_s"), HoldS);
	VeilFrom = Json.NumberOr(TEXT("rangs.voile.part"), VeilFrom);
	VeilWaitS = Json.NumberOr(TEXT("rangs.voile.attente_s"), VeilWaitS);
	VeilMax = FMath::Clamp(Json.NumberOr(TEXT("rangs.voile.force"), VeilMax), 0.f, 0.8f);
	VeilS = Json.NumberOr(TEXT("rangs.voile.pose_s"), VeilS);
	VeilBackS = Json.NumberOr(TEXT("rangs.voile.retour_s"), VeilBackS);
	bOn = true;
	return true;
}

float FBSCrowdRank::Force(int32 Count) const
{
	return bOn ? BSCrowdRankDetail::Smooth(Few, Many, static_cast<float>(Count)) : 0.f;
}

void FBSCrowdRank::Aim(const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, float Zoom, TArray<float>& OutRanks) const
{
	using namespace BSCrowdRankDetail;
	OutRanks.Reset();
	for (int32 I = 0; I < Foes.Num(); ++I) { OutRanks.Add(0.f); }
	if (!bOn)
	{
		return;
	}
	const FEye View(Eye, Ahead);
	TArray<FSeen> Seen;
	TArray<int32> Ready;
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		Seen.Add(View.See(Foes[I]));
		if (Foes[I].bReady) { Ready.Add(I); }
	}
	const float Spaced = Force(Foes.Num());
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		const FSeen& Here = Seen[I];
		if (Foes[I].bReady)
		{
			OutRanks[I] = -1.f;
			continue;
		}
		if (Foes[I].bElite || Foes[I].bBoss || !Here.bFront || Spaced <= 0.f)
		{
			continue;
		}
		float Rank = Near + (1.f - Near) * (1.f - Smooth(FarSize, NearSize, static_cast<float>(Here.Half) * Zoom));
		// Deux voisins de même taille ne prennent pas la même lumière : leur bord se lit
		Rank += Spread * static_cast<float>(FMath::Fmod(Foes[I].Id * 0.618034, 1.0) - 0.5);
		// Devant un ennemi qui prépare son coup : il s'efface, à mesure qu'il le couvre
		for (const int32 J : Ready)
		{
			const FSeen& There = Seen[J];
			if (!There.bFront || There.DeepCm <= Here.DeepCm) { continue; }
			const float Reach = static_cast<float>(Here.Half + There.Half);
			const float Gap = static_cast<float>(FVector2D(Here.X - There.X, Here.Y - There.Y).Size());
			Rank = FMath::Max(Rank, Yield * (1.f - Smooth(0.5f * Reach, Reach, Gap)));
		}
		OutRanks[I] = FMath::Clamp(Rank, 0.f, 1.f) * Spaced;
	}
}

float FBSCrowdRank::Ease(float Now, float Wanted, float Dt) const
{
	const float Span = Wanted < Now ? RiseS : FallS;
	return Span <= 0.f ? Wanted : FMath::Clamp(Wanted, Now - Dt / Span, Now + Dt / Span);
}

float FBSCrowdRank::Hides(const FBSCrowdFoe& Body, const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead) const
{
	using namespace BSCrowdRankDetail;
	if (!bOn || !Body.bElite)
	{
		return 0.f;
	}
	const FEye View(Eye, Ahead);
	const FSeen Mine = View.See(Body);
	double Most = 0.0;
	for (const FBSCrowdFoe& Foe : Foes)
	{
		const FSeen Boss = Foe.bBoss ? View.See(Foe) : FSeen();
		if (!Mine.bFront || !Boss.bFront || Boss.DeepCm <= Mine.DeepCm) { continue; }
		const double Wide = Common(Mine.X, Mine.Half * 2.0 * HalfWide, Boss.X, Boss.Half * 2.0 * HalfWide);
		const double Tall = Common(Mine.Y, Mine.Half, Boss.Y, Boss.Half);
		Most = FMath::Max(Most, Wide * Tall / (Boss.Half * Boss.Half * 8.0 * HalfWide));
	}
	return static_cast<float>(FMath::Min(Most, 1.0));
}

void FBSCrowdRank::StepVeil(FBSCrowdVeil& Veil, float Hidden, bool bReady, float Dt) const
{
	// Il faut découvrir la moitié de ce qui a déclenché l'effacement pour en sortir : pas de va-et-vient au seuil
	const bool bHides = !bReady && Hidden >= (Veil.HidesS >= VeilWaitS ? 0.5f * VeilFrom : VeilFrom);
	Veil.HidesS = bHides ? FMath::Min(Veil.HidesS + Dt, VeilWaitS) : 0.f;
	const float Wanted = Veil.HidesS >= VeilWaitS ? VeilMax : 0.f;
	const float Span = Wanted > Veil.Shown ? VeilS : bReady ? VeilBackS : VeilS;
	const float Step = Span <= 0.f ? 1.f : VeilMax * Dt / Span;
	Veil.Shown = FMath::Clamp(Wanted, Veil.Shown - Step, Veil.Shown + Step);
}
