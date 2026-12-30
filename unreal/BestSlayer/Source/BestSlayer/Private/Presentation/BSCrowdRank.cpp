#include "Presentation/BSCrowdRank.h"

#include "Hero/Common/BSFlatJson.h"

namespace BSCrowdRankDetail
{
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

	/** Un nombre par ennemi ou par boss : « tête.identifiant ». */
	void ReadById(const FBSFlatJson& Json, const FString& Head, float Least, float Most, TMap<FName, float>& Out)
	{
		for (const FBSFlatJson::FEntry& Entry : Json.Entries)
		{
			if (Entry.bIsNumber && Entry.Key.StartsWith(Head)) { Out.Add(FName(*Entry.Key.Mid(Head.Len(), Entry.Key.Len())), FMath::Clamp(Entry.Number, Least, Most)); }
		}
	}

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
	EliteRank = -FMath::Clamp(Json.NumberOr(TEXT("rangs.elite"), 0.f), 0.f, 1.f);
	BSCrowdRankDetail::ReadById(Json, TEXT("rangs.boss_gain."), 1.f, MaxBossGain, BossGains);
	BSCrowdRankDetail::ReadById(Json, TEXT("rangs.trophee."), 0.2f, 1.f, Trophies);
	BSCrowdRankDetail::ReadById(Json, TEXT("rangs.voile.largeur."), 0.1f, 4.f, Wides);
	RiseS = Json.NumberOr(TEXT("rangs.monte_s"), RiseS);
	FallS = Json.NumberOr(TEXT("rangs.baisse_s"), FallS);
	HoldS = Json.NumberOr(TEXT("rangs.tient_s"), HoldS);
	VeilFrom = Json.NumberOr(TEXT("rangs.voile.part"), VeilFrom);
	VeilSmall = Json.NumberOr(TEXT("rangs.voile.part_petite"), VeilSmall);
	VeilCrowd = FMath::Max(Json.NumberOr(TEXT("rangs.voile.part_foule"), VeilCrowd), 0.01f);
	VeilWaitS = Json.NumberOr(TEXT("rangs.voile.attente_s"), VeilWaitS);
	VeilMax = FMath::Clamp(Json.NumberOr(TEXT("rangs.voile.force"), VeilMax), 0.f, 0.8f);
	VeilReady = FMath::Clamp(Json.NumberOr(TEXT("rangs.voile.force_attaque"), VeilReady), 0.f, VeilMax);
	VeilNear = FMath::Clamp(Json.NumberOr(TEXT("rangs.voile.force_pres"), VeilReady), 0.f, VeilMax);
	VeilTallCm = 100.f * Json.NumberOr(TEXT("rangs.voile.grand_m"), 0.01f * VeilTallCm);
	VeilNearCm = 100.f * Json.NumberOr(TEXT("rangs.voile.pres_m"), 0.f);
	VeilStruckS = Json.NumberOr(TEXT("rangs.voile.frappe_s"), VeilStruckS);
	VeilS = Json.NumberOr(TEXT("rangs.voile.pose_s"), VeilS);
	VeilBackS = Json.NumberOr(TEXT("rangs.voile.retour_s"), VeilBackS);
	bOn = true;
	return true;
}

float FBSCrowdWindow::OpenAt(float AtX, float AtY, float Soft) const
{
	if (!IsSet() || HalfWide <= 0.f) { return 0.f; }
	const float U = (AtX - X) / HalfWide, V = (AtY - Y) / HalfTall;
	return 1.f - BSCrowdRankDetail::Smooth(1.f, 1.f + Soft, FMath::Sqrt(FMath::Sqrt(U * U * U * U + V * V * V * V)));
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
	TArray<int32> Leads;
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		Seen.Add(View.See(Foes[I]));
		if (Foes[I].bReady || Foes[I].bElite || Foes[I].bBoss) { Leads.Add(I); }
	}
	const float Spaced = Force(Foes.Num());
	/** De 0 à 1, combien deux corps se touchent à l'écran, l'un devant l'autre ou côte à côte. */
	const auto Touch = [&Seen](int32 A, int32 B)
	{
		const float Reach = static_cast<float>(Seen[A].Half + Seen[B].Half);
		const float Gap = static_cast<float>(FVector2D(Seen[A].X - Seen[B].X, Seen[A].Y - Seen[B].Y).Size());
		return Seen[B].bFront ? 1.f - Smooth(0.5f * Reach, Reach, Gap) : 0.f;
	};
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		const FSeen& Here = Seen[I];
		if (Foes[I].bReady)
		{
			OutRanks[I] = -LeadOf(Spaced);
			continue;
		}
		if (Foes[I].bBoss || !Here.bFront || Spaced <= 0.f)
		{
			OutRanks[I] = Foes[I].bBoss ? -Spaced : 0.f;
			continue;
		}
		// La taille à l'écran dit la distance
		float Rank = Foes[I].bElite ? EliteRank : Near + (1.f - Near) * (1.f - Smooth(FarSize, NearSize, static_cast<float>(Here.Half) * Zoom)), Masks = 0.f;
		// Contre un corps plus important que lui, il recule à mesure qu'il le touche ; un Élite garde son éclat
		for (const int32 J : Leads)
		{
			if (Foes[I].bElite) { break; }
			Rank = FMath::Max(Rank, Yield * Touch(I, J));
			if (Foes[J].bReady && Seen[J].DeepCm > Here.DeepCm) { Masks = FMath::Max(Masks, Yield * Touch(I, J)); }
		}
		// Un corps sur deux tire vers la lumière, l'autre vers l'ombre : le bord entre voisins se lit. Sauf devant celui qui frappe : là, chacun s'efface
		if (!Foes[I].bElite) { Rank = FMath::Max(FMath::Lerp(Rank, FMath::Fmod(Foes[I].Id * 0.618034, 1.0) >= 0.5 ? 1.f : 0.f, Spread), Masks); }
		OutRanks[I] = FMath::Clamp(Rank, Foes[I].bElite ? EliteRank : 0.f, 1.f) * Spaced;
	}
}

float FBSCrowdRank::Ease(float Now, float Wanted, float Dt) const
{
	const float Span = Wanted < Now ? RiseS : FallS;
	return Span <= 0.f ? Wanted : FMath::Clamp(Wanted, Now - Dt / Span, Now + Dt / Span);
}

float FBSCrowdRank::Covers(const FBSCrowdFoe& Body, const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, FBSCrowdWindow* OutWindow) const
{
	using namespace BSCrowdRankDetail;
	if (!bOn || Body.bBoss) { return 0.f; }
	const FEye View(Eye, Ahead);
	const FSeen Mine = View.See(Body);
	double Most = 0.0;
	for (const FBSCrowdFoe& Foe : Foes)
	{
		const FSeen Boss = Foe.bBoss ? View.See(Foe) : FSeen();
		if (!Mine.bFront || !Boss.bFront || Boss.DeepCm <= Mine.DeepCm) { continue; }
		const double Wide = Common(Mine.X, Mine.Half * Body.Wide, Boss.X, Boss.Half * Foe.Wide);
		const double Tall = Common(Mine.Y, Mine.Half, Boss.Y, Boss.Half);
		const double Part = Wide * Tall / (Boss.Half * Boss.Half * 4.0 * Foe.Wide);
		if (Part <= Most) { continue; }
		Most = Part;
		if (OutWindow != nullptr) { *OutWindow = {static_cast<float>(Boss.X), static_cast<float>(Boss.Y), static_cast<float>(Boss.Half * Foe.Wide), static_cast<float>(Boss.Half)}; }
	}
	return static_cast<float>(FMath::Min(Most, 1.0));
}

float FBSCrowdRank::CoveredBy(const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead) const
{
	float Sum = 0.f;
	if (VeilSmall > 0.f)
	{
		for (const FBSCrowdFoe& Foe : Foes) { Sum += Covers(Foe, Foes, Eye, Ahead); }
	}
	return Sum;
}

float FBSCrowdRank::Hides(const FBSCrowdFoe& Body, const TArray<FBSCrowdFoe>& Foes, const FVector& Eye, const FVector& Ahead, FBSCrowdWindow* OutWindow, float Covered) const
{
	if ((Body.bReady && VeilReady <= 0.f) || (Body.bNear && !Body.bReady && VeilNear <= 0.f) || Body.bFought) { return 0.f; }
	const float Part = Covers(Body, Foes, Eye, Ahead, OutWindow);
	const float Alone = Body.bElite || Body.HeightCm >= VeilTallCm ? Part : 0.f;
	// Ramené à VeilFrom, qui reste le seul seuil : atteint quand ce corps ET la foule entière dépassent chacun le leur
	return VeilSmall > 0.f ? FMath::Max(Alone, FMath::Min(VeilFrom * FMath::Min(Part / VeilSmall, Covered / VeilCrowd), 1.f)) : Alone;
}

void FBSCrowdRank::StepVeil(FBSCrowdVeil& Veil, float Hidden, const FBSCrowdFoe& Body, float Dt) const
{
	// Il faut découvrir la moitié de ce qui a déclenché l'effacement pour en sortir : pas de va-et-vient au seuil
	const bool bHides = !Body.bFought && Hidden >= (Veil.HidesS >= VeilWaitS ? 0.5f * VeilFrom : VeilFrom);
	// Une attaque est plus courte que l'attente : devant le boss, celui qui frappe le découvre tout de suite
	Veil.HidesS = !bHides ? 0.f : Body.bReady ? VeilWaitS : FMath::Min(Veil.HidesS + Dt, VeilWaitS);
	const float Wanted = Veil.HidesS >= VeilWaitS ? (Body.bReady ? VeilReady : Body.bNear ? VeilNear : VeilMax) : 0.f;
	const float Span = Wanted > Veil.Shown ? VeilS : Body.bReady || Body.bFought ? VeilBackS : VeilS;
	const float Step = Span <= 0.f ? 1.f : VeilMax * Dt / Span;
	Veil.Shown = FMath::Clamp(Wanted, Veil.Shown - Step, Veil.Shown + Step);
}

float FBSCrowdRank::VeiledRank(float Wanted, const FBSCrowdVeil& Veil, bool bReady) const
{
	return bReady || VeilMax <= 0.f || Veil.Shown <= 0.f ? Wanted : FMath::Lerp(Wanted, 1.f, FMath::Min(Veil.Shown / VeilMax, 1.f));
}
