#include "Enemies/BSArmorPlates.h"

#include "Hero/Common/BSFlatJson.h"

bool FBSArmorPlates::Load(const FBSFlatJson& Json, const FString& TypeId)
{
	*this = FBSArmorPlates();
	const FString Head = FString(TEXT("types.")) + TypeId + TEXT(".");
	const FString At = Head + TEXT("at");
	const float Half = Json.NumberOr(Head + TEXT("size"), 0.f) * 100.f;
	if (Half <= 0.f || !Json.Text(Head + TEXT("bone"), Bone) || Json.ArrayNum(At) != 2 * PerSide)
	{
		return false;
	}
	SizeCm = Half;
	for (int32 I = 0; I < 2 * PerSide; ++I)
	{
		const FString Row = FBSFlatJson::Key(At, I);
		const auto Cell = [&Json, &Row](int32 K) { return static_cast<double>(Json.NumberOr(FBSFlatJson::Key(Row, K), 0.f)); };
		FBSArmorPlate& Plate = Rest.AddDefaulted_GetRef();
		// droite, dos, haut -> maillage importé : le dos du modèle regarde -Y
		Plate.At = FVector(Cell(0), -Cell(1), Cell(2)) * 100.0;
		Plate.Out = FVector(Cell(3), -Cell(4), Cell(5)).GetSafeNormal();
	}
	return true;
}
