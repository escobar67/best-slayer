// Personnages détachés du décor (audit V8). Cloud : unreal/tools/cloud-tests/run.sh horde.

#include "BSTestMacros.h"
#include "Enemies/BSNemesisFx.h"
#include "Enemies/Elites/BSEliteTrophy.h"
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
	bool Read(FBSFlatJson& Json, const TCHAR* File = TEXT("contour_personnages.json"))
	{
#if defined(BS_CLOUD_TESTS)
		for (const BSRimJsonFixture::FRow& Row : BSRimJsonFixture::Rows)
		{
			if (FString(Row.File) != File) { continue; }
			if (Row.Text) { Json.AddText(Row.Key, Row.Text); }
			else { Json.AddNumber(Row.Key, Row.Number); }
		}
		return true;
#else
		TArray<FString> Errors;
		return BSFlatJsonLoader::LoadFile(BSGamePaths::Project(FString(TEXT("Data/")) + File), Json, Errors);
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
		BS_TRUE("Le contour ne change pas une armure en chrome", Rim.Gloss <= 0.35f && Rim.ShineOf(1) == Rim.Gloss);
		BS_TRUE("Le fer noir garde des reflets, mais pas tous", Rim.ShineOf(FBSCharacterRim::DarkLamp) >= 0.3f && Rim.ShineOf(FBSCharacterRim::DarkLamp) <= 0.6f);
		BS_TRUE("Le Faucheur est sombre, le Tank non", Rim.IsDark(TEXT("faucheur")) && !Rim.IsDark(TEXT("tank")));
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
			const float DarkFace = Rim.LuxOn(BSRimTestKit::Turned(Look + 180.f), Look, true);
			BS_TRUE("Un corps sombre reçoit au moins deux fois la lumière de face d'un os clair", DarkFace > 2.f * Face);
			BS_NEAR("Sans changer le bord d'où vient le contour", Rim.LuxOn(BSRimTestKit::Turned(Look - 80.f), Look, true), Right, 0.01f);
			BS_NEAR("Même lumière dans tous les sens", Rim.LuxOn(BSRimTestKit::Turned(Look + 280.f), Look), Edge, 0.01f);
		}
	}
	FBSCharacterRim None;
	BS_FALSE("Arène sans réglage : éteint", None.Load(Json, TEXT("tutoriel")) || None.IsOn());
	BS_PASS;
}

BS_TEST(FBSEliteTrophyTest, "BestSlayer.Horde.Elite.TropheesSurChaqueType")
{
	FBSFlatJson Json;
	BS_TRUE("trophees_elite.json se lit", BSRimTestKit::Read(Json, TEXT("trophees_elite.json")));
	// Chaque type que les vagues peuvent promouvoir (BSEliteEnemies.h)
	for (const TCHAR* Type : {TEXT("faucheur"), TEXT("tank"), TEXT("petard"), TEXT("tireur"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"), TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")})
	{
		FBSEliteTrophy Spot;
		BS_TRUE("Chaque type d'Élite porte des trophées", Spot.Load(Json, Type) && !Spot.Bone.IsEmpty() && Spot.Glow > 0.f);
		BS_TRUE("Plantés dans le dos (avant du maillage vers +Y), jamais devant", Spot.InBody(1.0).Y < 0.0);
		BS_TRUE("Dressés : la silhouette dépasse le corps", Spot.Up().Z > 0.7 && Spot.Up().Y <= 0.0 && Spot.Size >= 0.7f);
		BS_NEAR("Même place en mètres quelle que soit l'échelle du modèle", static_cast<float>(Spot.InBody(2.0).Z * 2.0), static_cast<float>(Spot.InBody(1.0).Z), 0.01f);
	}
	FBSEliteTrophy Armory, Banner;
	BS_TRUE("Le Glaneur, dont la hotte est déjà pleine de lames, a son propre signe", Armory.Load(Json, TEXT("faucheur")) && Banner.Load(Json, TEXT("glaneur")) && Banner.Mesh != Armory.Mesh);
	FBSEliteTrophy None;
	BS_FALSE("Type sans réglage : rien", None.Load(Json, TEXT("inconnu")));
	BS_PASS;
}

BS_TEST(FBSEliteStackTest, "BestSlayer.Horde.Elite.CarteTropheesEtEtiquetteSansGene")
{
	FBSFlatJson Json;
	BS_TRUE("trophees_elite.json se lit", BSRimTestKit::Read(Json, TEXT("trophees_elite.json")));
	// Hauteurs du jeu (tools/models.json) ; pointe de la hallebarde dans prp_trophees_elite.glb, haut de la perche dans prp_banniere_glaneur.glb ; Élite 1,6 fois plus grand
	struct FTall { const TCHAR* Type; double Metres; };
	const FTall Tall[] = {{TEXT("faucheur"), 2.0}, {TEXT("tank"), 2.13}, {TEXT("petard"), 1.1}, {TEXT("tireur"), 1.7}, {TEXT("fissureur"), 1.2}, {TEXT("soigneur"), 2.86}, {TEXT("volant"), 2.25},
		{TEXT("arpenteur"), 3.34}, {TEXT("bourdon"), 2.58}, {TEXT("glaneur"), 3.12}};
	constexpr double Lift = 45.0, HalfLetters = 13.0, ArmsTop = 134.9, PoleTop = 169.7, Grown = 1.6;
	int32 Raised = 0;
	for (const FTall& One : Tall)
	{
		FBSEliteTrophy Spot;
		BS_TRUE("Réglage du type", Spot.Load(Json, One.Type));
		const double Head = One.Metres * 100.0 * Grown, Arms = Spot.TopCm(FString(One.Type) == TEXT("glaneur") ? PoleTop : ArmsTop, Grown);
		const double Label = BSEliteStack::LabelCm(Head, Arms, Lift);
		BS_TRUE("L'étiquette passe au-dessus de la tête et des trophées", Label - HalfLetters >= Head && Label - HalfLetters >= Arms);
		const double From = BSEliteStack::CardFromCm(Head, Label, Lift);
		// La carte se balance : son coin le plus bas est celui du creux
		for (float T = 0.f; T < 4.f; T += 0.1f)
		{
			const double Low = From + static_cast<double>(BSNemesisFx::LiftCm + 5.f * FMath::Sin(T * 1.9f) - BSNemesisFx::HalfHeightCm);
			BS_TRUE("La carte passe au-dessus de l'étiquette", Low > Label + HalfLetters);
		}
		BS_TRUE("Et reste tout près : jamais plus d'un mètre de vide", From + static_cast<double>(BSNemesisFx::LiftCm - BSNemesisFx::HalfHeightCm) - Label < 100.0);
		Raised += Arms > Head ? 1 : 0;
	}
	BS_TRUE("Presque partout les trophées dépassent la tête : sans la règle, la carte les coupait", Raised >= 8);
	BS_NEAR("Sans trophées ni étiquette : au-dessus de la tête, comme avant", static_cast<float>(BSEliteStack::CardFromCm(200.0, 0.0, Lift)), 200.f, 0.01f);
	BS_PASS;
}
