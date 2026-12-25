// Personnages détachés du décor (audit V8). Cloud : unreal/tools/cloud-tests/run.sh horde.

#include "BSTestMacros.h"
#include "Hero/Common/BSFlatJson.h"
#include "Presentation/BSCharacterRim.h"

#if defined(BS_CLOUD_TESTS)
#include "BSRimJsonFixture.h"
#else
#include "Data/BSGamePaths.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

namespace BSRimTestKit
{
	bool Read(FBSFlatJson& Json)
	{
#if defined(BS_CLOUD_TESTS)
		for (const BSRimJsonFixture::FRow& Row : BSRimJsonFixture::Rows)
		{
			if (Row.Text) { Json.AddText(Row.Key, Row.Text); }
			else { Json.AddNumber(Row.Key, Row.Number); }
		}
		return true;
#else
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/contour_personnages.json")), Json, Errors);
#endif
	}

	FVector Turned(float YawDeg)
	{
		const float A = FMath::DegreesToRadians(YawDeg);
		return FVector(FMath::Cos(A), FMath::Sin(A), 0.0);
	}
}

BS_TEST(FBSCharacterRimTest, "BestSlayer.Horde.Contour.SuitLaCameraPartout")
{
	FBSFlatJson Json;
	BS_TRUE("contour_personnages.json se lit", BSRimTestKit::Read(Json));
	for (const TCHAR* Place : {TEXT("fonderie"), TEXT("cour"), TEXT("cour_jour"), TEXT("radome"), TEXT("astres_morts")})
	{
		FBSCharacterRim Rim;
		BS_TRUE("Chaque arène a son contour", Rim.Load(Json, Place) && Rim.IsOn());
		const float Edge = Rim.LuxOn(BSRimTestKit::Turned(180.f + 100.f), 0.f);
		for (int32 Yaw = 0; Yaw < 360; Yaw += 15)
		{
			const float Look = static_cast<float>(Yaw);
			// Le bord d'un corps tourne presque le dos à la caméra ; son visage la regarde
			const float Left = Rim.LuxOn(BSRimTestKit::Turned(Look + 80.f), Look);
			const float Right = Rim.LuxOn(BSRimTestKit::Turned(Look - 80.f), Look);
			const float Face = Rim.LuxOn(BSRimTestKit::Turned(Look + 180.f), Look);
			BS_TRUE("Les deux bords reçoivent le contour", FMath::Min(Left, Right) > 0.3f * Rim.Lux);
			BS_TRUE("Un bord l'emporte : le corps garde son volume", FMath::Max(Left, Right) > 1.15f * FMath::Min(Left, Right));
			BS_TRUE("Le visage n'est pas noir", Face > 0.4f * Rim.FrontLux);
			BS_TRUE("Le contour reste plus fort que le visage", FMath::Max(Left, Right) > 1.5f * Face);
			BS_NEAR("Même lumière dans tous les sens", Rim.LuxOn(BSRimTestKit::Turned(Look + 280.f), Look), Edge, 0.01f);
		}
	}
	FBSCharacterRim None;
	BS_FALSE("Arène sans réglage : éteint", None.Load(Json, TEXT("tutoriel")) || None.IsOn());
	BS_PASS;
}
