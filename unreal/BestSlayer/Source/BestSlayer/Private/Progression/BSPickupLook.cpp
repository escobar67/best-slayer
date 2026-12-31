#include "Progression/BSPickupLook.h"

#include "Progression/BSWallet.h"

namespace BSPickupLookDetail
{
	using FRing = TArray<FVector>;
	constexpr double TwoPi = 6.283185307179586;
	constexpr double GoldenAngle = 2.399963;

	/** Position et orientation d'une pièce de la forme. */
	struct FPlace
	{
		FVector Axis = FVector(0.0, 0.0, 1.0);
		double Angle = 0.0;
		FVector At = FVector::ZeroVector;
		double Scale = 1.0;

		void Turn(const FVector& InAxis, double InAngle)
		{
			Axis = InAxis;
			Angle = InAngle;
		}
		/** Rotation de Rodrigues : cette logique tourne aussi sans Unreal, sans quaternion. */
		FVector Rotate(const FVector& P) const
		{
			const double C = FMath::Cos(Angle);
			return P * C + FVector::CrossProduct(Axis, P) * FMath::Sin(Angle) + Axis * (FVector::DotProduct(Axis, P) * (1.0 - C));
		}
		FVector operator()(const FVector& P) const { return Rotate(P * Scale) + At; }
	};

	FRing Polygon(int32 Sides, double Radius, double Z)
	{
		FRing Out;
		for (int32 i = 0; i < Sides; ++i)
		{
			const double A = TwoPi * static_cast<double>(i) / static_cast<double>(Sides);
			Out.Add(FVector(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius, Z));
		}
		return Out;
	}

	/** Une facette, tournée à l'opposé de Heart (le cœur de la pièce convexe). */
	void Tri(FBSPickupFacets& Out, const FVector& A, const FVector& B, const FVector& C, const FVector& Heart, double Shade)
	{
		FVector N = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		if (N.IsNearlyZero()) { return; }
		const bool bOutward = FVector::DotProduct(N, (A + B + C) / 3.0 - Heart) >= 0.0;
		if (!bOutward) { N = -N; }
		const int32 First = Out.Points.Num();
		for (const FVector& P : {A, B, C})
		{
			Out.Points.Add(P);
			Out.Normals.Add(N);
			Out.Shades.Add(FVector2D(Shade, 1.0));
		}
		// Même sens que FBSArenaMeshBuilder (validé sur capture)
		Out.Indices.Add(First);
		Out.Indices.Add(First + (bOutward ? 2 : 1));
		Out.Indices.Add(First + (bOutward ? 1 : 2));
	}

	/** Clarté d'une facette : deux voisines ne se confondent jamais. */
	double Shade(int32 Face) { return Face % 2 == 0 ? 1.0 : 0.7 + 0.09 * static_cast<double>(Face / 2 % 3); }

	/** Pièce convexe entre deux polygones de même nombre de côtés. bFloor, bRoof : faces du dessous et du dessus, inutiles si une autre pièce les couvre. */
	void Solid(FBSPickupFacets& Out, const FRing& Low, const FRing& High, const FPlace& Place = FPlace(), bool bFloor = true, bool bRoof = true)
	{
		const int32 N = Low.Num();
		FVector Heart = FVector::ZeroVector;
		for (int32 i = 0; i < N; ++i) { Heart += Place(Low[i]) + Place(High[i]); }
		Heart = Heart * (1.0 / static_cast<double>(2 * N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 j = (i + 1) % N;
			Tri(Out, Place(Low[i]), Place(Low[j]), Place(High[j]), Heart, Shade(i));
			Tri(Out, Place(Low[i]), Place(High[j]), Place(High[i]), Heart, Shade(i));
		}
		for (int32 i = 1; i + 1 < N; ++i)
		{
			if (bRoof) { Tri(Out, Place(High[0]), Place(High[i]), Place(High[i + 1]), Heart, 1.0); }
			if (bFloor) { Tri(Out, Place(Low[0]), Place(Low[i + 1]), Place(Low[i]), Heart, 0.6); }
		}
	}

	/** Normales partagées aux points communs : matière lisse au lieu de facettes. */
	void Smooth(FBSPickupFacets& Out)
	{
		TArray<FVector> Soft;
		for (int32 i = 0; i < Out.Points.Num(); ++i)
		{
			FVector Sum = FVector::ZeroVector;
			for (int32 j = 0; j < Out.Points.Num(); ++j)
			{
				if ((Out.Points[j] - Out.Points[i]).SizeSquared() < 1.0e-6) { Sum += Out.Normals[j]; }
			}
			Soft.Add(Sum.GetSafeNormal());
			Out.Shades[i].X = 1.0;
		}
		Out.Normals = Soft;
	}

	void Gem(FBSPickupFacets& Out)
	{
		FRing Low, High, Tip, Crown;
		for (int32 j = 0; j < 6; ++j)
		{
			const double A = TwoPi * j / 6.0;
			const double R = j % 2 == 0 ? 0.62 : 0.5;
			Low.Add(FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, -0.1));
			High.Add(FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.45));
			Tip.Add(FVector(0.0, 0.0, -1.5));
			Crown.Add(FVector(0.0, 0.0, 1.1));
		}
		// Un seul cœur : pas de cloison à l'intérieur de l'éclat
		const FVector Heart(0.0, 0.0, 0.1);
		for (int32 j = 0; j < 6; ++j)
		{
			const int32 k = (j + 1) % 6;
			Tri(Out, Tip[j], Low[j], Low[k], Heart, Shade(j));
			Tri(Out, Low[j], Low[k], High[k], Heart, Shade(j + 1));
			Tri(Out, Low[j], High[k], High[j], Heart, Shade(j + 1));
			Tri(Out, High[j], High[k], Crown[j], Heart, Shade(j));
		}
	}

	void Coins(FBSPickupFacets& Out, int32 Count)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			// Trois à plat, trois en appui dessus, la dernière au sommet
			const double Level = static_cast<double>(i / 3);
			const double A = GoldenAngle * i;
			const double Reach = 0.62 - 0.22 * Level;
			FPlace Place;
			Place.Turn(FVector(FMath::Sin(A), -FMath::Cos(A), 0.0), 0.05 + 0.06 * static_cast<double>(i % 3) + 0.05 * Level);
			Place.At = FVector(FMath::Cos(A) * Reach, FMath::Sin(A) * Reach, 0.12 + 0.3 * Level);
			// Tranche biseautée des deux côtés, médaillon en relief : une pièce frappée, pas un jeton
			Solid(Out, Polygon(14, 0.6, -0.1), Polygon(14, 0.68, -0.04), Place, true, false);
			Solid(Out, Polygon(14, 0.68, -0.04), Polygon(14, 0.68, 0.04), Place, false, false);
			Solid(Out, Polygon(14, 0.68, 0.04), Polygon(14, 0.6, 0.1), Place, false, true);
			Solid(Out, Polygon(8, 0.4, 0.1), Polygon(8, 0.34, 0.15), Place, false, true);
		}
	}

	void Ingot(FBSPickupFacets& Out)
	{
		// Coins abattus : les arêtes accrochent la lumière
		const auto Slab = [](double X, double Y, double Cut, double Z)
		{
			return FRing{FVector(-X + Cut, -Y, Z), FVector(X - Cut, -Y, Z), FVector(X, -Y + Cut, Z), FVector(X, Y - Cut, Z),
				FVector(X - Cut, Y, Z), FVector(-X + Cut, Y, Z), FVector(-X, Y - Cut, Z), FVector(-X, -Y + Cut, Z)};
		};
		Solid(Out, Slab(1.1, 0.55, 0.12, 0.0), Slab(0.9, 0.39, 0.1, 0.52));
		Solid(Out, Slab(0.9, 0.39, 0.1, 0.52), Slab(0.82, 0.32, 0.1, 0.6));
		// Marque de coulée au sommet : un lingot, pas un pavé
		Solid(Out, Slab(0.58, 0.18, 0.06, 0.6), Slab(0.52, 0.13, 0.05, 0.67));
	}

	void Heap(FBSPickupFacets& Out)
	{
		const struct { double Scale; FVector At; double Yaw; } Lumps[] = {
			{0.75, FVector(-0.3, 0.1, 0.0), 0.3}, {0.55, FVector(0.5, 0.3, 0.0), 1.4}, {0.45, FVector(0.15, -0.55, 0.0), 2.2}};
		for (const auto& L : Lumps)
		{
			FPlace Place;
			Place.Scale = L.Scale;
			Place.At = L.At;
			Place.Turn(FVector(0.0, 0.0, 1.0), L.Yaw);
			Solid(Out, Polygon(5, 1.0, 0.0), Polygon(5, 0.8, 0.5), Place);
			Solid(Out, Polygon(5, 0.8, 0.5), Polygon(5, 0.25, 0.95), Place);
		}
	}

	void Drop(FBSPickupFacets& Out)
	{
		// Lourde en bas, le col penché : une coulée qui fige, pas une pierre taillée
		const double Rings[][3] = {{0.5, 0.05, 0.0}, {0.82, 0.28, 0.0}, {0.86, 0.55, 0.0}, {0.66, 0.9, 0.04}, {0.36, 1.22, 0.12}, {0.13, 1.5, 0.24}, {0.03, 1.68, 0.36}};
		const auto Ring = [&Rings](int32 i)
		{
			FRing R = Polygon(12, Rings[i][0], Rings[i][1]);
			for (FVector& V : R) { V.X += Rings[i][2]; }
			return R;
		};
		for (int32 i = 0; i < 6; ++i) { Solid(Out, Ring(i), Ring(i + 1), FPlace(), false, i == 5); }
		Smooth(Out);
		// Deux perles échappées : elle a coulé là, sans flaque ronde qui se lirait comme une zone
		for (const FVector& At : {FVector(-0.95, 0.42, 0.0), FVector(-0.55, -0.95, 0.0)})
		{
			FPlace Bead;
			Bead.Scale = At.Y > 0.0 ? 0.34 : 0.24;
			Bead.At = At;
			Solid(Out, Polygon(8, 0.7, 0.0), Polygon(8, 1.0, 0.4), Bead);
			Solid(Out, Polygon(8, 1.0, 0.4), Polygon(8, 0.45, 1.05), Bead);
		}
	}

	void Bone(FBSPickupFacets& Out)
	{
		FPlace Lean;
		Lean.Turn(FVector(0.0, 1.0, 0.0), 1.5);
		Solid(Out, Polygon(6, 0.24, -0.75), Polygon(6, 0.24, 0.75), Lean);
		for (const double End : {-1.0, 1.0})
		{
			for (const double Side : {-0.24, 0.24})
			{
				FPlace Head = Lean;
				Head.At = Lean.Rotate(FVector(Side, 0.0, End * 0.85));
				Solid(Out, Polygon(6, 0.16, -0.3), Polygon(6, 0.34, 0.0), Head);
				Solid(Out, Polygon(6, 0.34, 0.0), Polygon(6, 0.16, 0.3), Head);
			}
		}
	}

	void Prism(FBSPickupFacets& Out)
	{
		const struct { double Scale; FVector At; double Lean; } Shards[] = {{1.0, FVector::ZeroVector, 0.12}, {0.55, FVector(0.55, 0.2, -0.35), -0.5}};
		for (const auto& S : Shards)
		{
			FPlace Place;
			Place.Scale = S.Scale;
			Place.At = S.At;
			Place.Turn(FVector(0.0, 1.0, 0.0), S.Lean);
			Solid(Out, Polygon(5, 0.42, -0.8), Polygon(5, 0.5, 0.55), Place);
			Solid(Out, Polygon(5, 0.5, 0.55), Polygon(5, 0.04, 1.15), Place);
		}
	}
}

FBSPickupFacets FBSPickupFacets::Make(EBSPickupShape Shape, int32 Pieces)
{
	using namespace BSPickupLookDetail;
	FBSPickupFacets Out;
	switch (Shape)
	{
	case EBSPickupShape::Gem: BSPickupLookDetail::Gem(Out); break;
	case EBSPickupShape::Coins: BSPickupLookDetail::Coins(Out, FMath::Max(Pieces, 1)); break;
	case EBSPickupShape::Ingot: BSPickupLookDetail::Ingot(Out); break;
	case EBSPickupShape::Heap: BSPickupLookDetail::Heap(Out); break;
	case EBSPickupShape::Drop: BSPickupLookDetail::Drop(Out); break;
	case EBSPickupShape::Bone: BSPickupLookDetail::Bone(Out); break;
	case EBSPickupShape::Prism: BSPickupLookDetail::Prism(Out); break;
	}
	double Low = Out.Points[0].Z;
	double High = Low;
	for (const FVector& P : Out.Points)
	{
		Low = FMath::Min(Low, P.Z);
		High = FMath::Max(High, P.Z);
	}
	Out.Bottom = static_cast<float>(Low);
	for (int32 i = 0; i < Out.Points.Num(); ++i)
	{
		Out.Shades[i].Y = FMath::Clamp((Out.Points[i].Z - Low) / FMath::Max(High - Low, 0.001), 0.0, 1.0);
	}
	return Out;
}

FBSPickupModel FBSPickupModel::ForXp(int32 Xp, const FBSPickupTuning& Tuning)
{
	FBSPickupModel M;
	M.SizeCm = 100.f * FMath::Min(Tuning.XpSize + Tuning.XpSizePerValue * static_cast<float>(FMath::Max(Xp, 1)), Tuning.XpSizeMax);
	M.bHover = true;
	// Bleu glacé : le cyan d'avant se confondait avec les gemmes du Fantassin. Grosse gemme : plus pâle, le rose reste aux objets épiques
	M.Color = Xp >= BSPickupLook::BigGem ? TEXT("#C4E2FF") : TEXT("#80C7FF");
	M.Rough = 0.18f;
	M.Idle = 0.22f;
	M.BirthCm = BSPickupLook::GemBirthCm;
	return M;
}

FBSPickupModel FBSPickupModel::ForLoot(const FBSResourceDef& Def, int32 Amount, const FBSPickupTuning& Tuning)
{
	FBSPickupModel M;
	M.SizeCm = 100.f * Tuning.DisplaySize(Def.Id, Def.bRare, Amount);
	M.Color = Def.Color;
	M.BirthCm = Tuning.Height * 100.f;
	M.bHover = M.bRare = Def.bRare;
	if (Def.Id == TEXT("gold"))
	{
		M.Shape = EBSPickupShape::Coins;
		M.Pieces = FMath::Clamp(2 + Amount / 6, 2, 7);
		M.Metal = 1.f;
		M.Rough = 0.3f;
		M.Idle = 0.12f;
	}
	else if (Def.Id == TEXT("ash")) { M.Shape = EBSPickupShape::Heap; M.Rough = 0.95f; }
	else if (Def.Id == TEXT("sap")) { M.Shape = EBSPickupShape::Drop; M.Rough = 0.12f; M.Idle = 0.1f; }
	else if (Def.Id == TEXT("bones")) { M.Shape = EBSPickupShape::Bone; M.bHover = false; M.SizeCm *= 0.65f; M.Metal = 0.6f; M.Rough = 0.7f; M.Idle = 0.1f; }
	else if (Def.bRare) { M.Shape = EBSPickupShape::Prism; M.SizeCm *= 0.75f; M.Rough = 0.15f; M.Idle = 0.3f; }
	else { M.Shape = EBSPickupShape::Ingot; M.Metal = 0.9f; M.Rough = 0.42f; }
	return M;
}

FString FBSPickupModel::PaintKey(bool bLit) const
{
	return Color + FString::FromInt(static_cast<int32>(Shape)) + (bLit ? TEXT("+") : TEXT("-"));
}

void FBSPickupFlight::Leave(const FVector& From, float WaitS)
{
	bOn = true;
	bPop = false;
	bFlying = false;
	Start = At = From;
	Time = -FMath::Max(WaitS, 0.f);
	Span = 0.f;
	Show = 1.f;
}

void FBSPickupFlight::Burst(const FVector& From, const FVector& PopTo, float WaitS)
{
	bOn = true;
	bPop = true;
	At = From;
	Start = From;
	Side = PopTo;
	Time = -FMath::Max(WaitS, 0.f);
	Show = 0.f;
}

bool FBSPickupFlight::Step(float Dt, const FVector& Chest)
{
	if (!bOn) { return false; }
	Time += Dt;
	if (Time <= 0.f) { return false; }
	if (bPop)
	{
		const float K = FMath::Min(Time / PopS, 1.f);
		const float Out = 1.f - (1.f - K) * (1.f - K);
		At = Start + (Side - Start) * static_cast<double>(Out) + FVector(0.0, 0.0, static_cast<double>(22.f * FMath::Sin(UE_PI * K)));
		Show = BSPickupLook::Reveal(K, 0.f, 1.f);
		if (Time < PopS + HangS) { return false; }
		Time -= PopS + HangS;
		bPop = false;
		Start = Side;
		Show = 1.f;
	}
	if (Span <= 0.f) { Span = FMath::Clamp(static_cast<float>((Chest - Start).Size()) / FlyCmPerS, FlyS, FlyMaxS); }
	bFlying = true;
	// Il se soulève en reculant un peu, puis fonce : l'œil a le temps de le quitter du sol
	const float K = FMath::Min(Time / Span, 1.f);
	const double E = static_cast<double>(K * K * (1.6f - 0.6f * K));
	const FVector Bend = Start + (Start - Chest).GetSafeNormal() * 35.0 + FVector(0.0, 0.0, 70.0);
	At = Start * ((1.0 - E) * (1.0 - E)) + Bend * (2.0 * E * (1.0 - E)) + Chest * (E * E);
	Show = 1.f - 0.6f * FMath::Clamp((K - 0.75f) / 0.25f, 0.f, 1.f);
	return K >= 1.f;
}

float BSPickupLook::Reveal(float Age, float Delay, float Time)
{
	const float K = FMath::Clamp((Age - Delay) / FMath::Max(Time, 0.001f), 0.f, 1.f);
	return K * K * (3.f - 2.f * K) + FMath::Sin(K * UE_PI) * 0.55f * K;
}

float BSPickupLook::RestCm(const FBSPickupModel& Model, float Bottom, float HoverCm)
{
	return -Bottom * Model.SizeCm + (Model.bHover ? HoverCm : 0.f);
}
