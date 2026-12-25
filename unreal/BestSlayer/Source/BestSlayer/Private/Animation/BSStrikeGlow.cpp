#include "Animation/BSStrikeGlow.h"

#include "Hero/Common/BSFlatJson.h"

namespace
{
	FVector StrikePoint(const FBSFlatJson& Json, const FString& Key)
	{
		const TArray<float> N = Json.Numbers(Key);
		return N.Num() == 3 ? FVector(N[0], N[1], N[2]) * 100.0 : FVector::ZeroVector;
	}

	double StrikeStep(double From, double To, double X)
	{
		const double T = FMath::Clamp((X - From) / (To - From), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}
}

bool FBSStrikeGlow::Load(const FBSFlatJson& Json, const FString& Prefix, const FString& Id, FBSStrikeGlow& Out)
{
	Out = FBSStrikeGlow();
	const FString Own = FBSFlatJson::Key(Prefix, Id);
	const FString Start = Own + TEXT(".");
	for (const FBSFlatJson::FEntry& Entry : Json.Entries)
	{
		// « <préfixe>.<id>.<attaque>.0.from »
		if (!Entry.Key.StartsWith(Start) || !Entry.Key.EndsWith(TEXT(".0.from"))) { continue; }
		FMove Move;
		Move.Attack = Entry.Key.Mid(Start.Len(), Entry.Key.Len() - Start.Len() - 7);
		const FString List = FBSFlatJson::Key(Own, Move.Attack);
		for (int32 I = 0; I < FMath::Min(Json.ArrayNum(List), MaxLimbs); ++I)
		{
			const FString One = FBSFlatJson::Key(List, I);
			FBSStrikeLimb Limb;
			Limb.From = Json.TextOr(FBSFlatJson::Key(One, FString(TEXT("from"))), FString());
			Limb.To = Json.TextOr(FBSFlatJson::Key(One, FString(TEXT("to"))), Limb.From);
			Limb.A = StrikePoint(Json, FBSFlatJson::Key(One, FString(TEXT("a"))));
			Limb.B = StrikePoint(Json, FBSFlatJson::Key(One, FString(TEXT("b"))));
			Limb.RadiusCm = Json.NumberOr(FBSFlatJson::Key(One, FString(TEXT("r"))), 0.f) * 100.f;
			if (Limb.RadiusCm > 0.f) { Move.Limbs.Add(Limb); }
		}
		if (Move.Limbs.Num() > 0) { Out.Moves.Add(Move); }
	}
	return Out.Moves.Num() > 0;
}

const TArray<FBSStrikeLimb>* FBSStrikeGlow::Find(const FString& Attack) const
{
	const TArray<FBSStrikeLimb>* Fallback = nullptr;
	for (const FMove& Move : Moves)
	{
		if (Move.Attack == Attack) { return &Move.Limbs; }
		if (Move.Attack == TEXT("default")) { Fallback = &Move.Limbs; }
	}
	return Fallback;
}

double BSStrikeGlowMath::Light(const FVector& P, const FVector& A, const FVector& B, double Radius, double Rim, double Amount, double Climb)
{
	const FVector Along = B - A;
	const double T = FMath::Clamp(FVector::DotProduct(P - A, Along) / FMath::Max(FVector::DotProduct(Along, Along), 1e-3), 0.0, 1.0);
	const double Near = 1.0 - StrikeStep(0.8, 1.35, (P - (A + Along * T)).Size() / Radius);
	const double Risen = 1.0 - StrikeStep(Climb * 1.25 - 0.25, Climb * 1.25, T);
	return Amount * 4.0 * (Rim * 0.10 + Near * (0.2 + 0.8 * Risen) * (0.012 + 0.95 * Rim * StrikeStep(0.15, 0.6, Rim)));
}

double BSStrikeGlowMath::OldLight(double Rim, double Amount)
{
	return Amount * 4.0 * (0.04 + Rim);
}
