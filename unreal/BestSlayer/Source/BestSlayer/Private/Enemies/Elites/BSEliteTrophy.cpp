#include "Enemies/Elites/BSEliteTrophy.h"

#include "Hero/Common/BSFlatJson.h"

bool FBSEliteTrophy::Load(const FBSFlatJson& Json, const FString& TypeId)
{
	*this = FBSEliteTrophy();
	const FString Head = FString(TEXT("types.")) + TypeId + TEXT(".");
	const FString At = Head + TEXT("at_m");
	if (!Json.Text(TEXT("mesh"), Mesh) || !Json.Text(Head + TEXT("bone"), Bone) || Json.ArrayNum(At) != 3)
	{
		return false;
	}
	AtM = FVector(static_cast<double>(Json.NumberOr(FBSFlatJson::Key(At, 0), 0.f)), static_cast<double>(Json.NumberOr(FBSFlatJson::Key(At, 1), 0.f)), static_cast<double>(Json.NumberOr(FBSFlatJson::Key(At, 2), 0.f)));
	Mesh = Json.TextOr(Head + TEXT("mesh"), Mesh);
	LeanDeg = Json.NumberOr(Head + TEXT("lean_deg"), 0.f);
	Size = Json.NumberOr(Head + TEXT("size"), 1.f);
	Glow = Json.NumberOr(TEXT("glow"), Glow);
	return Size > 0.f;
}

FVector FBSEliteTrophy::InBody(double BodyScale) const
{
	const double Cm = 100.0 / FMath::Max(BodyScale, 1.0e-3);
	return FVector(AtM.X * Cm, -AtM.Y * Cm, AtM.Z * Cm); // le dos du modèle regarde -Y
}

FVector FBSEliteTrophy::Up() const
{
	const double Lean = FMath::DegreesToRadians(static_cast<double>(LeanDeg));
	return FVector(0.0, -FMath::Sin(Lean), FMath::Cos(Lean));
}

double FBSEliteTrophy::TopCm(double ArmsTopCm, double Grown) const
{
	return (AtM.Z * 100.0 + ArmsTopCm * static_cast<double>(Size)) * Grown;
}

double BSEliteStack::LabelCm(double HeadCm, double TrophyTopCm, double LiftCm)
{
	return FMath::Max(HeadCm + LiftCm, TrophyTopCm + LiftCm * 0.5);
}

double BSEliteStack::CardFromCm(double HeadCm, double LabelAtCm, double LiftCm)
{
	constexpr double SwayCm = 6.0; // la carte se balance de 5 cm
	return FMath::Max(HeadCm, LabelAtCm - LiftCm + SwayCm);
}
