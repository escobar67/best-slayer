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
	return true;
}

FBSRimLamp FBSCharacterRim::Lamp(int32 I, float CameraYawDeg) const
{
	FBSRimLamp L;
	if (I == 2)
	{
		// De l'épaule gauche de la caméra vers les corps
		L.YawDeg = CameraYawDeg + FrontSideDeg;
		L.PitchDeg = -FrontPitchDeg;
		L.Lux = FrontLux;
		L.Color = FrontColor;
		return L;
	}
	const float Side = I == 0 ? 1.f : -1.f;
	L.YawDeg = CameraYawDeg + 180.f + SideDeg * Side;
	L.PitchDeg = -PitchDeg;
	L.Lux = I == 0 ? Lux : Lux * Second;
	L.Color = Color;
	return L;
}

float FBSCharacterRim::LuxOn(const FVector& Normal, float CameraYawDeg) const
{
	float Sum = 0.f;
	for (int32 I = 0; I < LampCount; ++I)
	{
		const FBSRimLamp L = Lamp(I, CameraYawDeg);
		Sum += L.Lux * FMath::Max(-static_cast<float>(FVector::DotProduct(Normal, L.Way())), 0.f);
	}
	return Sum;
}
