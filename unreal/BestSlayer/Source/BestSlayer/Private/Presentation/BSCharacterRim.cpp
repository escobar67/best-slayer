#include "Presentation/BSCharacterRim.h"

#include "Hero/Common/BSFlatJson.h"

FVector FBSRimLamp::Way() const
{
	const float Turn = FMath::DegreesToRadians(YawDeg);
	const float Drop = FMath::DegreesToRadians(PitchDeg);
	return FVector(FMath::Cos(Turn) * FMath::Cos(Drop), FMath::Sin(Turn) * FMath::Cos(Drop), FMath::Sin(Drop));
}

bool FBSCharacterRim::Load(const FBSFlatJson& Json, const FString& MapId)
{
	*this = FBSCharacterRim();
	const FString Head = FString(TEXT("arenes.")) + MapId + TEXT(".");
	float Found = 0.f;
	if (!Json.Number(Head + TEXT("lux"), Found))
	{
		return false;
	}
	Lux = Found;
	Second = Json.NumberOr(Head + TEXT("second"), Second);
	SideDeg = Json.NumberOr(Head + TEXT("side_deg"), SideDeg);
	PitchDeg = Json.NumberOr(Head + TEXT("pitch_deg"), PitchDeg);
	FrontLux = Json.NumberOr(Head + TEXT("front_lux"), FrontLux);
	FrontSideDeg = Json.NumberOr(Head + TEXT("front_side_deg"), FrontSideDeg);
	FrontPitchDeg = Json.NumberOr(Head + TEXT("front_pitch_deg"), FrontPitchDeg);
	Json.Text(Head + TEXT("color"), Color);
	Json.Text(Head + TEXT("front_color"), FrontColor);
	Gloss = Json.NumberOr(TEXT("reflet"), Gloss);
	DarkLux = Json.NumberOr(Head + TEXT("sombres_lux"), DarkLux);
	DarkGloss = Json.NumberOr(TEXT("sombres.reflet"), DarkGloss);
	DarkTypes = ReadDark(Json);
	return true;
}

TArray<FString> FBSCharacterRim::ReadDark(const FBSFlatJson& Json)
{
	TArray<FString> Types;
	const FString List(TEXT("sombres.types"));
	for (int32 I = 0; I < Json.ArrayNum(List); ++I)
	{
		FString Type;
		if (Json.Text(FBSFlatJson::Key(List, I), Type))
		{
			Types.Add(Type);
		}
	}
	return Types;
}

FBSRimLamp FBSCharacterRim::Lamp(int32 I, float CameraYawDeg) const
{
	FBSRimLamp L;
	if (I >= 2)
	{
		// De l'épaule gauche de la caméra vers les corps
		L.YawDeg = CameraYawDeg + FrontSideDeg;
		L.PitchDeg = -FrontPitchDeg;
		L.Lux = I == DarkLamp ? DarkLux : FrontLux;
		L.Color = FrontColor;
		return L;
	}
	const float Side = I == 1 ? -1.f : 1.f;
	L.YawDeg = CameraYawDeg + 180.f + SideDeg * Side;
	L.PitchDeg = -PitchDeg;
	L.Lux = Lux * (I == 1 ? Second : 1.f);
	L.Color = Color;
	return L;
}

float FBSCharacterRim::LuxOn(const FVector& Normal, float CameraYawDeg, bool bDark) const
{
	float Sum = 0.f;
	for (int32 I = 0; I < (bDark ? LampCount : DarkLamp); ++I)
	{
		const FBSRimLamp L = Lamp(I, CameraYawDeg);
		Sum += L.Lux * FMath::Max(-static_cast<float>(FVector::DotProduct(Normal, L.Way())), 0.f);
	}
	return Sum;
}
