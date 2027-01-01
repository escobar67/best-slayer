#include "Vfx/BSVfxTypes.h"

namespace BSVfxMath
{
	static int32 VfxHexDigit(TCHAR C)
	{
		if (C >= TEXT('0') && C <= TEXT('9')) { return static_cast<int32>(C - TEXT('0')); }
		if (C >= TEXT('a') && C <= TEXT('f')) { return static_cast<int32>(C - TEXT('a')) + 10; }
		if (C >= TEXT('A') && C <= TEXT('F')) { return static_cast<int32>(C - TEXT('A')) + 10; }
		return -1;
	}

	bool ParseHex(const FString& Hex, FBSRgb& Out)
	{
		if (Hex.Len() != 7)
		{
			return false;
		}
		const TCHAR* P = *Hex;
		if (P[0] != TEXT('#'))
		{
			return false;
		}
		float V[3] = {0.f, 0.f, 0.f};
		for (int32 I = 0; I < 3; ++I)
		{
			const int32 High = VfxHexDigit(P[1 + I * 2]);
			const int32 Low = VfxHexDigit(P[2 + I * 2]);
			if (High < 0 || Low < 0)
			{
				return false;
			}
			V[I] = static_cast<float>(High * 16 + Low) / 255.f;
		}
		Out.R = V[0];
		Out.G = V[1];
		Out.B = V[2];
		return true;
	}

	static float VfxChannelToLinear(float C)
	{
		return C <= 0.04045f ? C / 12.92f : FMath::Pow((C + 0.055f) / 1.055f, 2.4f);
	}

	FLinearColor ToLinear(const FBSRgb& C)
	{
		return FLinearColor(VfxChannelToLinear(C.R), VfxChannelToLinear(C.G), VfxChannelToLinear(C.B), 1.f);
	}

	FLinearColor HexToLinear(const FString& Hex, const FLinearColor& Fallback)
	{
		FBSRgb C;
		return ParseHex(Hex, C) ? ToLinear(C) : Fallback;
	}

	float SmoothStep(float Edge0, float Edge1, float X)
	{
		if (Edge0 == Edge1)
		{
			return X < Edge0 ? 0.f : 1.f;
		}
		const float T = FMath::Clamp((X - Edge0) / (Edge1 - Edge0), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	float Wrap(float X, float M)
	{
		const float R = FMath::Fmod(X, M);
		return R < 0.f ? R + M : R;
	}

	float Hash(int32 I, int32 K)
	{
		// Mélange d'entiers non signés : mêmes valeurs partout, sans dépendre de la précision de sin()
		uint32 H = static_cast<uint32>(I) * 374761393u + static_cast<uint32>(K) * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H ^= H >> 16;
		return static_cast<float>(H & 0xFFFFFFu) / 16777216.f;
	}

	FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float T)
	{
		return FLinearColor(FMath::Lerp(A.R, B.R, T), FMath::Lerp(A.G, B.G, T), FMath::Lerp(A.B, B.B, T), FMath::Lerp(A.A, B.A, T));
	}

	FLinearColor WithAlpha(const FLinearColor& C, float A)
	{
		return FLinearColor(C.R, C.G, C.B, FMath::Clamp(A, 0.f, 1.f));
	}

	FVector Flat(const FVector& Dir, const FVector& Fallback)
	{
		const FVector F = FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal();
		return F.IsNearlyZero() ? Fallback : F;
	}

	float ConeGap(const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, const FVector& Point)
	{
		const FVector Rel(Point.X - Feet.X, Point.Y - Feet.Y, 0.0);
		const FVector D = Flat(Fwd);
		const float X = static_cast<float>(FVector::DotProduct(Rel, D));
		const float Y = static_cast<float>(FMath::Abs(Rel.X * D.Y - Rel.Y * D.X));
		const float Half = FMath::DegreesToRadians(HalfDeg);
		if (X >= static_cast<float>(Rel.Size()) * FMath::Cos(Half))
		{
			return FMath::Max(static_cast<float>(Rel.Size()) - ReachCm, 0.f);
		}
		// Hors de l'ouverture : le plus près est sur le bord droit du cône
		const float Along = FMath::Clamp(X * FMath::Cos(Half) + Y * FMath::Sin(Half), 0.f, ReachCm);
		const float Dx = X - Along * FMath::Cos(Half), Dy = Y - Along * FMath::Sin(Half);
		return FMath::Sqrt(Dx * Dx + Dy * Dy);
	}

	FVector Yaw(const FVector& Dir, float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		const float C = FMath::Cos(R);
		const float S = FMath::Sin(R);
		return FVector(Dir.X * C - Dir.Y * S, Dir.X * S + Dir.Y * C, Dir.Z);
	}

	void Basis(const FVector& Axis, FVector& OutU, FVector& OutV)
	{
		const FVector Ref = FMath::Abs(Axis.Z) > 0.9 ? FVector(1, 0, 0) : FVector(0, 0, 1);
		OutU = FVector::CrossProduct(Axis, Ref).GetSafeNormal();
		OutV = FVector::CrossProduct(Axis, OutU);
	}
}

void FBSVfxMesh::Reset()
{
	Vertices.Reset();
	Triangles.Reset();
	Colors.Reset();
	UVs.Reset();
}

void FBSVfxMesh::Tri(const FVector& A, const FVector& B, const FVector& C, const FLinearColor& Ca, const FLinearColor& Cb,
	const FLinearColor& Cc, const FVector2D& Ua, const FVector2D& Ub, const FVector2D& Uc)
{
	const int32 First = Vertices.Num();
	Vertices.Add(A);
	Vertices.Add(B);
	Vertices.Add(C);
	Colors.Add(Ca);
	Colors.Add(Cb);
	Colors.Add(Cc);
	UVs.Add(Ua);
	UVs.Add(Ub);
	UVs.Add(Uc);
	for (int32 I = 0; I < 3; ++I)
	{
		Triangles.Add(First + I);
	}
}

void FBSVfxMesh::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FLinearColor& Ca, const FLinearColor& Cb,
	const FLinearColor& Cc, const FLinearColor& Cd, const FVector2D& Ua, const FVector2D& Ub, const FVector2D& Uc, const FVector2D& Ud)
{
	Tri(A, B, C, Ca, Cb, Cc, Ua, Ub, Uc);
	Tri(A, C, D, Ca, Cc, Cd, Ua, Uc, Ud);
}

void FBSVfxMesh::Pad(int32 Capacity)
{
	const FVector P = Vertices.Num() > 0 ? Vertices.Last() : FVector::ZeroVector;
	while (Vertices.Num() < Capacity)
	{
		Triangles.Add(Vertices.Num());
		Vertices.Add(P);
		Colors.Add(FLinearColor(0.f, 0.f, 0.f, 0.f));
		UVs.Add(FVector2D(0.0, -1.0));
	}
}

int32 FBSVfxMesh::Tier(int32 Count, int32 Floor)
{
	int32 T = FMath::Max(Floor, 3);
	T += (3 - T % 3) % 3;
	while (T < Count)
	{
		T *= 2;
	}
	return T;
}

bool FBSVfxTier::Fit(int32 Count, int32 Floor, float Dt)
{
	const int32 Needed = FBSVfxMesh::Tier(Count, Floor);
	const bool bLess = Needed < Size;
	Quiet = bLess ? Quiet + Dt : 0.f;
	Peak = bLess ? FMath::Max(Peak, Needed) : 0;
	if (Needed > Size) { Size = Needed; return true; }
	if (Quiet < QuietS) { return false; }
	Size = Peak;
	Quiet = 0.f;
	Peak = 0;
	return true;
}

void FBSVfxSheet::Take(const FBSFlatJson& Source, const FString& Prefix, const FString& InName)
{
	Name = InName;
	Json.Entries.Reset();
	Missing.Reset();
	const FString Head = Prefix + TEXT(".");
	for (const FBSFlatJson::FEntry& E : Source.Entries)
	{
		if (E.Key.StartsWith(Head))
		{
			FBSFlatJson::FEntry Copy = E;
			Copy.Key = E.Key.Mid(Head.Len(), E.Key.Len() - Head.Len());
			Json.Entries.Add(Copy);
		}
	}
}

void FBSVfxSheet::Note(const FString& Key) const
{
	const FString Full = Name + TEXT(" > ") + Key;
	if (!Missing.Contains(Full))
	{
		Missing.Add(Full);
	}
}

float FBSVfxSheet::N(const FString& Key, float Fallback) const
{
	float V = Fallback;
	if (!Json.Number(Key, V))
	{
		Note(Key);
		return Fallback;
	}
	return V;
}

int32 FBSVfxSheet::I(const FString& Key, int32 Fallback) const
{
	return FMath::RoundToInt(N(Key, static_cast<float>(Fallback)));
}

FString FBSVfxSheet::S(const FString& Key, const FString& Fallback) const
{
	FString V;
	if (!Json.Text(Key, V))
	{
		Note(Key);
		return Fallback;
	}
	return V;
}

FLinearColor FBSVfxSheet::Color(const FString& Key, const FLinearColor& Fallback) const
{
	FBSRgb C;
	FString Hex;
	if (!Json.Text(Key, Hex) || !BSVfxMath::ParseHex(Hex, C))
	{
		Note(Key);
		return Fallback;
	}
	return BSVfxMath::ToLinear(C);
}

float FBSVfxFoeBlow::Left(const TArray<FBSVfxFoeBlow>& Blows, const FVector& P)
{
	float Most = 0.f;
	for (const FBSVfxFoeBlow& B : Blows)
	{
		const float Gap = static_cast<float>(FVector(P.X - B.At.X, P.Y - B.At.Y, 0.0).Size()) - B.ReachCm;
		const float Near = 1.f - BSVfxMath::SmoothStep(40.f, 190.f, Gap);
		const float When = BSVfxMath::SmoothStep(-0.01f, 0.04f, B.Age) * (1.f - BSVfxMath::SmoothStep(0.4f, LifeS, B.Age));
		Most = FMath::Max(Most, Near * When);
	}
	return 1.f - 0.8f * Most;
}

EBSVfxHitRole FBSVfxHitRoles::Take(double NowS, bool bAimed, int32 Weight)
{
	const bool bFresh = NowS - FullAtS >= static_cast<double>(HoldS);
	const bool bBetter = Fulls < 2 && ((bAimed && !bFullAimed && Weight >= FullWeight) || Weight > FullWeight);
	if (bFresh || bBetter)
	{
		if (bFresh)
		{
			FullAtS = NowS; // la reprise ne prolonge pas l'attente : un enchaînement rapide garde chaque coup entier
			Echoes = Fulls = 0;
		}
		++Fulls;
		bFullAimed = bAimed;
		FullWeight = Weight;
		return EBSVfxHitRole::Full;
	}
	return ++Echoes <= EchoMax ? EBSVfxHitRole::Echo : EBSVfxHitRole::Mute;
}

bool FBSVfxHitRoles::Aimed(const FVector& Hero, const FVector& Facing, const FVector& Target)
{
	return FVector::DotProduct(BSVfxMath::Flat(Target - Hero), BSVfxMath::Flat(Facing)) > 0.94;
}

float FBSVfxShare::Take(const FVector& At)
{
	int32 Close = 0;
	for (const FMark& M : Recent)
	{
		Close += (M.At - At).SizeSquared() < 260.0 * 260.0 ? 1 : 0;
	}
	FMark New;
	New.At = At;
	Recent.Add(New);
	return FMath::Max(1.f / (1.f + 0.7f * static_cast<float>(Close)), 0.25f);
}

void FBSVfxShare::Step(float Dt)
{
	for (int32 I = Recent.Num() - 1; I >= 0; --I)
	{
		Recent[I].Age += Dt;
		if (Recent[I].Age > 0.14f) { Recent.RemoveAt(I); }
	}
}
