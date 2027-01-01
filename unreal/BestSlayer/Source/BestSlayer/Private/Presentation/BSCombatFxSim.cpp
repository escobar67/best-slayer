#include "Presentation/BSCombatFxSim.h"

#include "Combat/BSCombatMath.h"
namespace BSCombatFxDetail
{
	FLinearColor Fade(const FLinearColor& C, float A)
	{
		return FLinearColor(C.R, C.G, C.B, FMath::Clamp(A, 0.f, 1.f));
	}

	FLinearColor Hot(const FLinearColor& C, float White)
	{
		return FLinearColor(FMath::Lerp(C.R, 1.f, White), FMath::Lerp(C.G, 1.f, White), FMath::Lerp(C.B, 1.f, White), C.A);
	}

	/** Part visible d'un effet selon sa distance à la caméra : rien ne passe devant l'objectif. */
	float Clear(const FVector& At, const FVector& Camera, float EyeCm)
	{
		const float Shut = EyeCm * 0.4f;
		return FMath::Clamp((static_cast<float>((At - Camera).Size()) - Shut) / FMath::Max(EyeCm - Shut, 1.f), 0.f, 1.f);
	}
}

void FBSFxMesh::Reset()
{
	Vertices.Reset();
	Triangles.Reset();
	Colors.Reset();
}

void FBSFxMesh::Tri(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc)
{
	const int32 I = Vertices.Num();
	Vertices.Add(A);
	Vertices.Add(B);
	Vertices.Add(C);
	Triangles.Add(I);
	Triangles.Add(I + 1);
	Triangles.Add(I + 2);
	Colors.Add(Ca);
	Colors.Add(Cb);
	Colors.Add(Cc);
}

float FBSCombatFxSim::Hash(int32 I, int32 K) const
{
	const float V = FMath::Sin(static_cast<float>((Burst % 512) * 131 + I * 17 + K * 7)) * 4375.5453f;
	return V - static_cast<float>(FMath::FloorToInt(V));
}

void FBSCombatFxSim::AddSparks(const FVector& At, const FVector& Dir, float SpreadDeg, int32 Count, float SpeedCmS, float LifeS, const FLinearColor& Color)
{
	++Burst;
	const FVector Axis = Dir.IsNearlyZero() ? FVector(0, 0, 1) : Dir.GetSafeNormal();
	const FVector Ref = FMath::Abs(Axis.Z) > 0.9 ? FVector(1, 0, 0) : FVector(0, 0, 1);
	const FVector U = FVector::CrossProduct(Axis, Ref).GetSafeNormal();
	const FVector V = FVector::CrossProduct(Axis, U);
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(SpreadDeg, 0.f, 180.f)));
	for (int32 I = 0; I < Count && Sparks.Num() < MaxSparks; ++I)
	{
		const float C = FMath::Lerp(MinCos, 1.f, Hash(I, 0));
		const float S = FMath::Sqrt(FMath::Max(1.f - C * C, 0.f));
		const float Phi = 2.f * PI * Hash(I, 1);
		const FVector D = Axis * C + (U * FMath::Cos(Phi) + V * FMath::Sin(Phi)) * S;
		FSpark Spark;
		Spark.Pos = At;
		Spark.Vel = D * (SpeedCmS * FMath::Lerp(0.45f, 1.f, Hash(I, 2)));
		Spark.Age = 0.f;
		Spark.Life = LifeS * FMath::Lerp(0.6f, 1.f, Hash(I, 3));
		Spark.Color = Color;
		Sparks.Add(Spark);
	}
}

void FBSCombatFxSim::AddImpact(const FBSCombatFxConfig& Cfg, const FBSImpactTier& Tier, bool bHeavy, const FVector& At, const FVector& Dir, const FLinearColor& Color)
{
	const FVector Flat = FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal();
	AddSparks(At, Flat + FVector(0, 0, 0.45), bHeavy ? Cfg.SpreadHeavyDeg : Cfg.SpreadLightDeg, Tier.Sparks,
		Cfg.SparkSpeedMS * Tier.SparkSpeed * 100.f, Cfg.SparkLifeS, Color);
	if (!bFlares)
	{
		return;
	}
	FFlash F;
	F.Pos = At;
	F.Dir = Flat;
	F.Age = 0.f;
	F.Life = FMath::Max(Cfg.FlareLifeS, 0.02f);
	F.Color = BSCombatFxDetail::Hot(Color, Cfg.FlareWhite) * Cfg.FlareAlpha; // additif : l'opacité est la force
	if (Flashes.Num() < MaxFlashes)
	{
		F.SizeCm = Tier.FlareM * 50.f;
		F.Spin = Hash(0, 5) * PI;
		F.bCut = false;
		Flashes.Add(F);
	}
	if (Tier.Cut > 0.f && Flashes.Num() < MaxFlashes)
	{
		F.SizeCm = Cfg.CutSizeM * Tier.Cut * 100.f;
		F.Spin = Burst % 2 == 0 ? 0.35f : -0.35f;
		F.Life *= 1.7f;
		F.bCut = true;
		Flashes.Add(F);
	}
}

void FBSCombatFxSim::AddArc(const FVector& Center, const FVector& Dir, float RadiusCm, float HalfAngleDeg, float Side, float TiltDeg, float WidthCm, float LifeS, const FLinearColor& Color)
{
	if (RadiusCm <= 0.f || LifeS <= 0.f)
	{
		return;
	}
	if (Arcs.Num() >= MaxArcs)
	{
		Arcs.RemoveAt(0);
	}
	FArc A;
	A.Center = Center;
	A.Dir = FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal();
	A.Radius = RadiusCm;
	A.HalfDeg = HalfAngleDeg;
	A.Side = Side >= 0.f ? 1.f : -1.f;
	A.TiltDeg = TiltDeg;
	A.Width = WidthCm;
	A.Age = 0.f;
	A.Life = LifeS;
	A.Color = Color;
	Arcs.Add(A);
}

void FBSCombatFxSim::Step(float Dt)
{
	// Constantes de `impact_sparks.gd` : gravité 16 m/s², traînée 3,5 /s
	const float Damp = FMath::Exp(-3.5f * Dt);
	for (int32 I = Sparks.Num() - 1; I >= 0; --I)
	{
		FSpark& S = Sparks[I];
		S.Age += Dt;
		if (S.Age >= S.Life)
		{
			Sparks.RemoveAtSwap(I);
			continue;
		}
		S.Vel = S.Vel * Damp;
		S.Vel.Z -= 1600.f * Dt;
		S.Pos += S.Vel * Dt;
	}
	for (int32 I = Flashes.Num() - 1; I >= 0; --I)
	{
		Flashes[I].Age += Dt;
		if (Flashes[I].Age >= Flashes[I].Life)
		{
			Flashes.RemoveAt(I);
		}
	}
	for (int32 I = Arcs.Num() - 1; I >= 0; --I)
	{
		Arcs[I].Age += Dt;
		if (Arcs[I].Age >= Arcs[I].Life)
		{
			Arcs.RemoveAt(I);
		}
	}
}

void FBSCombatFxSim::Build(const FVector& CameraLocation, FBSFxMesh& Out) const
{
	using namespace BSCombatFxDetail;
	Out.Reset();
	for (const FSpark& S : Sparks)
	{
		const float Speed = static_cast<float>(S.Vel.Size());
		const float Open = Clear(S.Pos, CameraLocation, EyeCm);
		if (Speed < 1.f || Open <= 0.f)
		{
			continue;
		}
		const float T = S.Age / S.Life;
		const FVector Along = S.Vel / Speed;
		const FVector View = (S.Pos - CameraLocation).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Along, View).GetSafeNormal() * (2.2f * (1.f - T * 0.6f));
		// Une aiguille de lumière : une pointe devant, la largeur au quart, puis une longue queue qui s'éteint
		const float Long = FMath::Min(FMath::Clamp(Speed * 0.075f, 12.f, 110.f), 12.f + Speed * S.Age); // jamais derrière le point de contact
		const FVector Tail = S.Pos - Along * Long;
		const FVector Belly = S.Pos - Along * (Long * 0.25f);
		const FLinearColor Head = Fade(Hot(S.Color, FMath::Clamp(1.f - T * 1.6f, 0.f, 1.f)), (1.f - T) * Open);
		const FLinearColor Flank = Fade(S.Color, Head.A * 0.35f), Lost = Fade(S.Color, 0.f);
		Out.Tri(S.Pos, Belly + Side, Tail, Head, Flank, Lost);
		Out.Tri(S.Pos, Tail, Belly - Side, Head, Lost, Flank);
	}
	for (const FFlash& F : Flashes)
	{
		const float T = F.Age / F.Life;
		const FVector View = (F.Pos - CameraLocation).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(FVector(0, 0, 1), View).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(View, Right);
		const float A = FMath::Square(1.f - T) * Clear(F.Pos, CameraLocation, EyeCm);
		if (A <= 0.f) { continue; }
		const FLinearColor Core = Fade(Hot(F.Color, 0.6f), A);
		const FLinearColor Edge = Fade(F.Color, 0.f);
		const int32 Rays = F.bCut ? 2 : 8;
		for (int32 R = 0; R < Rays; ++R)
		{
			// Étoile : huit rayons pointus, longs et courts en alternance ; entaille : un trait en diagonale
			const float Angle = F.Spin + 2.f * PI * R / Rays;
			const float Long = F.bCut ? 0.5f : (R % 2 == 0 ? 1.f : 0.45f);
			const FVector D = Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			const FVector P = Up * FMath::Cos(Angle) - Right * FMath::Sin(Angle);
			const float Half = F.SizeCm * (F.bCut ? 0.05f : 0.09f) * (1.f - T * 0.7f);
			// Vif au centre, éteint sur les flancs et à la pointe : un éclat de lumière, pas une étoile découpée
			const FVector Tip = F.Pos + D * (F.SizeCm * Long * (0.6f + 0.4f * FMath::Sqrt(T)));
			const FVector Waist = F.Pos + D * static_cast<double>(Half);
			Out.Tri(F.Pos, Waist + P * Half, Tip, Core, Edge, Edge);
			Out.Tri(F.Pos, Tip, Waist - P * Half, Core, Edge, Edge);
		}
	}
	for (const FArc& Arc : Arcs)
	{
		// Croissant de `sword_arc.gd` : bord d'attaque épais et clair, queue qui s'efface en premier
		const float L = Arc.Age / Arc.Life;
		constexpr int32 N = ArcSegments;
		constexpr int32 Rows = ArcRows;
		static const float RowAt[Rows] = {0.f, 0.08f, 0.2f, 0.45f, 1.f};
		static const float RowAlpha[Rows] = {0.f, 1.f, 0.85f, 0.45f, 0.f};
		const FVector Fwd = Arc.Dir;
		const FVector RightFlat(-Fwd.Y, Fwd.X, 0.0);
		const float Tilt = FMath::DegreesToRadians(Arc.TiltDeg);
		const FVector Lat = RightFlat * FMath::Cos(Tilt) + FVector(0, 0, 1) * FMath::Sin(Tilt);
		const FVector Normal = FVector::CrossProduct(Fwd, Lat).GetSafeNormal();
		const float Radius = Arc.Radius * (1.f + 0.12f * L);
		auto Point = [&](int32 I, int32 R, FVector& P, FLinearColor& C)
		{
			const float T = static_cast<float>(I) / N;
			const float A = FMath::DegreesToRadians(FMath::Lerp(Arc.HalfDeg, -Arc.HalfDeg, T)) * Arc.Side;
			const FVector D = Fwd * FMath::Cos(A) + Lat * FMath::Sin(A);
			const float W = Arc.Width * (0.3f + 0.7f * T);
			P = Arc.Center + D * FMath::Max(Radius - W * RowAt[R], 10.f);
			const float Dissolve = FMath::Clamp((T - L * 1.1f) / 0.3f + 1.f - L, 0.f, 1.f);
			const float Open = Clear(P, CameraLocation, EyeCm);
			C = Fade(R == 1 ? Hot(Arc.Color, 0.7f) : Arc.Color, RowAlpha[R] * (0.2f + 0.8f * T * T) * Dissolve * Open);
		};
		for (int32 I = 0; I < N; ++I)
		{
			for (int32 R = 0; R + 1 < Rows; ++R)
			{
				FVector P[4];
				FLinearColor C[4];
				Point(I, R, P[0], C[0]);
				Point(I + 1, R, P[1], C[1]);
				Point(I + 1, R + 1, P[2], C[2]);
				Point(I, R + 1, P[3], C[3]);
				Out.Tri(P[0], P[1], P[2], C[0], C[1], C[2]);
				Out.Tri(P[0], P[2], P[3], C[0], C[2], C[3]);
			}
			// Voile dressé sur le fil : vue de dos, la trace à plat seule se réduirait à un trait
			FVector A0, A1;
			FLinearColor C0, C1;
			Point(I, 1, A0, C0);
			Point(I + 1, 1, A1, C1);
			C0.A *= 0.35f;
			C1.A *= 0.35f;
			const FVector Rise = Normal * (Arc.Width * 0.62f);
			const FLinearColor Zero = Fade(Arc.Color, 0.f);
			Out.Tri(A0, A1, A1 + Rise, C0, C1, Zero);
			Out.Tri(A0, A1 + Rise, A0 + Rise, C0, Zero, Zero);
		}
	}
}

void FBSFxMesh::Pad(int32 Capacity, const FVector& At)
{
	const FVector P = Vertices.Num() > 0 ? Vertices.Last() : At;
	while (Vertices.Num() < Capacity)
	{
		Triangles.Add(Vertices.Num());
		Vertices.Add(P);
		Colors.Add(FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
}

FLinearColor FBSDamageNumberConfig::ColorOf(FName Type, float Kept, const FLinearColor* Own) const
{
	if (Kept < ReducedRatio)
	{
		return Reduced;
	}
	if (Own) { return *Own; }
	return Type == TEXT("feu") ? Fire : (Type == TEXT("foudre") ? Lightning : (Type == TEXT("faille") ? Rift : Color));
}

float FBSDamageNumberConfig::KeptShare(FName Type, float Resistance, float Armor, float ShieldReduction)
{
	const bool bPhysical = Type.IsNone() || Type == TEXT("physique");
	return BSCombatMath::ResolveDamageExact(1.f, 1.f, false, 1.f, Resistance, Armor, bPhysical) * (1.f - ShieldReduction);
}

int32 FBSDamageNumbers::Add(int32 TargetId, float NowS, float Amount, bool bCrit, const FVector& At, const FLinearColor& Color)
{
	for (FBSDamageNumber& N : Items)
	{
		const bool bOpen = NowS - N.LastS < (bBusy ? Cfg.MergeWindowBusyS : Cfg.MergeWindowS) || NowS - N.FirstS < Cfg.StackMergeS;
		if (N.TargetId == TargetId && bOpen && (Cfg.MergeMaxS <= 0.f || NowS - N.FirstS < Cfg.MergeMaxS))
		{
			N.HeldRiseCm = Look(N, NowS).RiseCm; // il grossit sur place au lieu de repartir du bas
			N.Total += Amount;
			++N.Hits;
			N.LastS = NowS;
			N.bCrit = N.bCrit || bCrit;
			N.At = At;
			N.Color = Color;
			return FMath::RoundToInt(N.Total);
		}
	}
	if (Cfg.MaxOnScreen > 0 && Items.Num() >= Cfg.MaxOnScreen)
	{
		int32 Smallest = 0;
		for (int32 I = 1; I < Items.Num(); ++I)
		{
			if (Items[I].Total < Items[Smallest].Total)
			{
				Smallest = I;
			}
		}
		if (Amount <= Items[Smallest].Total)
		{
			return 0; // à égalité, l'ancien reste (`damage_number_model.gd > cap_slot`)
		}
		Items.RemoveAt(Smallest);
	}
	FBSDamageNumber N;
	N.TargetId = TargetId;
	N.Total = Amount;
	N.Hits = 1;
	N.FirstS = N.LastS = NowS;
	N.bCrit = bCrit;
	N.At = At;
	N.Color = Color;
	// Un chiffre sur deux de chaque côté : deux cibles voisines ne se recouvrent pas
	N.Side = Born++ % 2 == 0 ? 1.f : -1.f;
	Items.Add(N);
	return FMath::RoundToInt(Amount);
}

void FBSDamageNumbers::Prune(float NowS)
{
	const FBSDamageNumberConfig C = Cfg;
	Items.RemoveAll([&C, NowS](const FBSDamageNumber& N) { return NowS - N.LastS >= (N.bCrit ? C.CritLifeS : C.LifeS); });
}

FBSDamageNumberLook FBSDamageNumbers::Look(const FBSDamageNumber& N, float NowS) const
{
	FBSDamageNumberLook L;
	const float Life = FMath::Max(N.bCrit ? Cfg.CritLifeS : Cfg.LifeS, 0.01f);
	const float T = FMath::Clamp((NowS - N.LastS) / Life, 0.f, 1.f);
	const float Grow = FMath::Min(1.f + Cfg.GrowPerHit * static_cast<float>(N.Hits - 1), Cfg.GrowMax);
	const float Want = (N.bCrit ? Cfg.CritFontPx : Cfg.FontPx) * Grow;
	L.SizePx = Cfg.MaxHeightPx > 0.f ? FMath::Min(Want, Cfg.MaxHeightPx) : Want;
	// Le chiffre claque à chaque coup ajouté, puis se pose
	const float From = N.bCrit ? Cfg.CritPopFrom : 1.f + (Cfg.CritPopFrom - 1.f) * 0.4f;
	const float P = Cfg.CritPopS > 0.f ? FMath::Clamp((NowS - N.LastS) / Cfg.CritPopS, 0.f, 1.f) : 1.f;
	L.Pop = 1.f + (From - 1.f) * FMath::Square(1.f - P);
	L.RiseCm = N.HeldRiseCm >= 0.f ? N.HeldRiseCm : Cfg.RiseM * 100.f * (1.f - FMath::Square(1.f - T));
	L.Alpha = FMath::Clamp((1.f - T) / 0.35f, 0.f, 1.f);
	return L;
}

// --- Placement des chiffres -----------------------------------------------------------------------------------------

double FBSScreenBox::Overlap(const FBSScreenBox& O) const
{
	const double Wide = FMath::Min(X + W, O.X + O.W) - FMath::Max(X, O.X);
	const double Tall = FMath::Min(Y + H, O.Y + O.H) - FMath::Max(Y, O.Y);
	return Wide > 0.0 && Tall > 0.0 ? Wide * Tall : 0.0;
}

FBSScreenBox FBSScreenBox::Swept(double RisePx) const
{
	const double Up = FMath::Max(RisePx, 0.0);
	return {X, Y - Up, W, H + Up};
}

FBSScreenBox FBSScreenBox::Label(const FVector2D& Center, float SizePx, int32 Letters)
{
	const double Tall = SizePx;
	const double Wide = Tall * 0.6 * static_cast<double>(FMath::Max(Letters, 1));
	return {Center.X - Wide * 0.5, Center.Y - Tall * 0.5, Wide, Tall};
}

namespace
{
	/** Prix d'un chiffre plus proche d'une autre cible que de la sienne, en part de sa surface recouverte. */
	constexpr double StrayCost = 0.2;
}

FVector2D BSNumberLayout::Place(const FBSScreenBox& Label, const TArray<FBSScreenBox>& Occupied, float GapPx, float RisePx, float MaxUpPx, float MaxSidePx,
	const TArray<FVector2D>& Neighbours)
{
	// En largeurs et hauteurs du chiffre : sur place, au-dessus, en quinconce, plus haut
	static const double Slots[][2] = {{0, 0}, {0, -1}, {-0.75, -0.5}, {0.75, -0.5}, {-1.1, 0}, {1.1, 0}, {-0.75, -1.5}, {0.75, -1.5}, {0, -2}, {-1.5, -1},
		{1.5, -1}, {-2.2, 0}, {2.2, 0}, {0, -3}, {-1.5, -2.5}, {1.5, -2.5}, {-2.2, -2}, {2.2, -2}, {0, -4},
		{-0.4, 0}, {0.4, 0}, {-0.4, -0.7}, {0.4, -0.7}, {0, -0.5}, {0, -1.4}, {0, 0.6}, {-0.6, 0.6}, {0.6, 0.6}};
	// Peu couvert, du côté de sa propre cible, et près d'elle : un chiffre lu sur le voisin coûte autant qu'un cinquième de recouvrement (V99)
	const double Area = FMath::Max(Label.W * (Label.H + RisePx), 1.0);
	const FVector2D Own(Label.X + Label.W * 0.5, Label.Y + Label.H * 0.5);
	const double Reach = FMath::Max(MaxSidePx, MaxUpPx);
	FVector2D Best(0.0, 0.0);
	double BestCost = -1.0;
	for (const double* Slot : Slots)
	{
		// Un grand chiffre s'écarte jusqu'à la limite au lieu de renoncer à cette place
		FVector2D Off(FMath::Clamp(Slot[0] * Label.W, -static_cast<double>(MaxSidePx), static_cast<double>(MaxSidePx)),
			FMath::Max(Slot[1] * Label.H, -static_cast<double>(MaxUpPx)));
		double Far = Off.Size();
		if (Far > Reach)
		{
			Off = Off * (Reach / Far);
			Far = Reach;
		}
		const FBSScreenBox Moved = FBSScreenBox{Label.X + Off.X, Label.Y + Off.Y, Label.W, Label.H}.Swept(RisePx).Grown(GapPx * 0.5);
		double Cover = 0.0;
		for (const FBSScreenBox& O : Occupied) { Cover += Moved.Overlap(O); }
		double Cost = Cover / Area + 0.0015 * Far;
		for (const FVector2D& N : Neighbours)
		{
			if ((Own + Off - N).Size() < Far)
			{
				Cost += StrayCost;
				break;
			}
		}
		if (BestCost < 0.0 || Cost < BestCost)
		{
			BestCost = Cost;
			Best = Off;
		}
	}
	return Best;
}

namespace
{
	/** Vitesse d'un chiffre qui change de place (px par seconde, pour 1080 px de haut). */
	constexpr double SlidePxS = 600.0;
}

void FBSDamageNumbers::Arrange(float NowS, float Dt, float Scale, const TArray<FBSNumberView>& Views, const FBSScreenBox& Hero)
{
	if (!Cfg.bLayout || Views.Num() != Items.Num())
	{
		return;
	}
	// Place réservée : trois chiffres et deux coups ajoutés, pour qu'un total qui grossit ne morde pas sur son voisin
	const auto Letters = [](const FBSDamageNumber& N) { return FString::FromInt(FMath::RoundToInt(N.Total)).Len() + (N.bCrit ? 2 : 0); };
	const auto Shown = [&](int32 I, const FVector2D& Offset, float SizePx, float RiseCm, int32 Least)
	{
		const FVector2D At = Views[I].Anchor + Offset;
		return FBSScreenBox::Label(FVector2D(At.X, At.Y - RiseCm * Views[I].PxPerCm), SizePx, FMath::Max(Letters(Items[I]), Least));
	};
	const auto Roomy = [&](const FBSDamageNumber& N, float SizePx)
	{
		const float Most = FMath::Min(1.f + Cfg.GrowPerHit * 2.f, Cfg.GrowMax);
		const float Now = FMath::Min(1.f + Cfg.GrowPerHit * static_cast<float>(N.Hits - 1), Cfg.GrowMax);
		const float Room = SizePx * FMath::Max(Most / FMath::Max(Now, 0.01f), 1.f);
		return Cfg.MaxHeightPx > 0.f ? FMath::Min(Room, FMath::Max(Cfg.MaxHeightPx * Scale, SizePx)) : Room;
	};
	constexpr int32 KeptLetters = 3;
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		FBSDamageNumber& N = Items[I];
		if (!Views[I].bVisible)
		{
			continue;
		}
		const FBSDamageNumberLook L = Look(N, NowS);
		const float Size = L.SizePx * Scale;
		const FBSScreenBox Mine = Shown(I, FVector2D(0.0, 0.0), Size, 0.f, 0);
		if (!N.bPlaced || Mine.W > N.Kept.X + 0.5 || Mine.H > N.Kept.Y + 0.5)
		{
			TArray<FBSScreenBox> Taken;
			TArray<FVector2D> Near;
			if (Hero.HasArea()) { Taken.Add(Hero.Grown(Cfg.HeroMarginPx)); }
			for (int32 K = 0; K < Items.Num(); ++K)
			{
				if (K == I || !Items[K].bPlaced || !Views[K].bVisible) { continue; }
				const FBSDamageNumberLook Other = Look(Items[K], NowS);
				if (Other.Alpha < 0.15f) { continue; }
				const float LeftCm = Items[K].HeldRiseCm >= 0.f ? 0.f : FMath::Max(Cfg.RiseM * 100.f - Other.RiseCm, 0.f);
				Near.Add(Views[K].Anchor);
				Taken.Add(Shown(K, Items[K].Goal, Roomy(Items[K], Other.SizePx * Scale), Other.RiseCm, KeptLetters).Swept(LeftCm * Views[K].PxPerCm));
			}
			const float UpCm = N.HeldRiseCm >= 0.f ? N.HeldRiseCm : 0.f;
			const FBSScreenBox Room = Shown(I, FVector2D(0.0, 0.0), Roomy(N, Size), UpCm, KeptLetters);
			N.Goal = BSNumberLayout::Place(Room, Taken, Cfg.GapPx, N.HeldRiseCm >= 0.f ? 0.f : Cfg.RiseM * 100.f * Views[I].PxPerCm, Cfg.MaxUpPx, Cfg.MaxSidePx, Near);
			N.Kept = FVector2D(Room.W, Room.H);
			if (!N.bPlaced) { N.Offset = N.Goal; }
		}
		// Un total devenu trop large glisse vers sa nouvelle place, sans saut
		const FVector2D Left = N.Goal - N.Offset;
		const double Far = Left.Size(), Go = SlidePxS * Dt;
		N.Offset = Far <= Go ? N.Goal : N.Offset + Left * (Go / Far);
		const float Want = Hero.HasArea() && Shown(I, N.Offset, Size, L.RiseCm, 0).Overlap(Hero) > 0.0 ? Cfg.OverHero : 0.f;
		// Né sur le héros : transparent tout de suite ; ensuite en fondu
		const float Step = Cfg.OverHeroFadePerS * Dt;
		N.Veil = N.bPlaced ? FMath::Clamp(Want, N.Veil - Step, N.Veil + Step) : Want;
		N.bPlaced = true;
	}
}
