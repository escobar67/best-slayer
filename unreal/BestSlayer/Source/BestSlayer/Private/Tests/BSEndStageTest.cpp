// Fin de partie (Presentation/) : plan de caméra, braises, cendres et dissolution, sur les vraies données de feedback.json.
// Cloud : unreal/tools/cloud-tests/run.sh fin_partie.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Presentation/BSDissolve.h"
#include "Presentation/BSEndShot.h"

namespace BSEndStageTestKit
{
	bool Sheet(const TCHAR* Block, FBSVfxSheet& Out)
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::Load(TEXT("feedback.json"), Json))
		{
			return false;
		}
		Out.Take(Json, FString(Block), FString(Block));
		return Out.Json.ArrayNum(TEXT("shot.keys")) > 0;
	}

	const FVector Feet(1200, -800, 50);

	/** Caméra de jeu à 5 m du héros, DegBehind de côté par rapport à son dos ; elle vise au-dessus de lui. */
	FBSEndShot From(const FBSVfxSheet& Look, float DegBehind, FVector& Eye, FVector& Dir)
	{
		const float A = FMath::DegreesToRadians(180.f + DegBehind);
		Eye = Feet + FVector(FMath::Cos(A) * 500.0, FMath::Sin(A) * 500.0, 260.0);
		Dir = (Feet + FVector(0, 0, 190) - Eye).GetSafeNormal();
		FBSEndShot Shot;
		Shot.Begin(Look, Feet, FVector(1, 0, 0), Eye, Dir, 58.f);
		return Shot;
	}
}

BS_TEST(FBSEndStageShotTest, "BestSlayer.Presentation.EndStage.Shot")
{
	using namespace BSEndStageTestKit;
	for (const TCHAR* Block : {TEXT("victory_stage"), TEXT("defeat_stage")})
	{
		FBSVfxSheet Look;
		BS_TRUE("réglages lus", Sheet(Block, Look));
		for (const float Behind : {0.f, 25.f, -25.f, 110.f, -160.f, 180.f})
		{
			FVector Eye(0, 0, 0), Dir(0, 0, 0);
			const FBSEndShot Shot = From(Look, Behind, Eye, Dir);
			const FBSEndShot::FPose Start = Shot.At(0.f);
			BS_TRUE("raccord exact avec la caméra de jeu", (Start.Eye - Eye).Size() < 0.5);
			BS_TRUE("même visée", FVector::DotProduct((Start.Aim - Start.Eye).GetSafeNormal(), Dir) > 0.99999);
			BS_NEAR("même champ", Start.FovDeg, 58.f, 0.001f);
			FVector Last = Start.Eye;
			double Jump = 0.0;
			bool bClear = true;
			for (int32 I = 1; I <= 600; ++I)
			{
				const FBSEndShot::FPose P = Shot.At(static_cast<float>(I) / 60.f);
				Jump = FMath::Max(Jump, (P.Eye - Last).Size());
				Last = P.Eye;
				const double Flat = FVector(P.Eye.X - Feet.X, P.Eye.Y - Feet.Y, 0.0).Size();
				bClear = bClear && (Flat > 90.0 || P.Eye.Z > Feet.Z + 250.0) && P.Eye.Z >= Feet.Z + 29.0;
			}
			BS_TRUE("caméra sans saut", Jump < 45.0);
			BS_TRUE("elle ne traverse ni le héros ni le sol", bClear);
			// Le héros regarde vers +X : de face, l'œil est devant lui
			const FBSEndShot::FPose End = Shot.At(4.6f);
			BS_TRUE("le visage est cadré", (End.Eye - Feet).GetSafeNormal().X > 0.5);
			BS_TRUE("le héros est au centre", FVector(End.Aim.X - Feet.X, End.Aim.Y - Feet.Y, 0.0).Size() < 5.0);
		}
		BS_EQ("aucun réglage absent", Look.Missing.Num(), 0);
	}
	BS_NEAR("mur : l'œil se rapproche aussitôt", FBSEndShot::EaseRoom(1.f, 0.4f, 0.016f), 0.4f, 0.0001f);
	const float Back = FBSEndShot::EaseRoom(0.4f, 1.f, 0.016f);
	BS_TRUE("puis s'éloigne en douceur", Back > 0.4f && Back < 0.45f);
	BS_PASS;
}

BS_TEST(FBSEndStageLampTest, "BestSlayer.Presentation.EndStage.Lamps")
{
	using namespace BSEndStageTestKit;
	FBSVfxSheet Look;
	BS_TRUE("réglages lus", Sheet(TEXT("victory_stage"), Look));
	FVector Eye(0, 0, 0), Dir(0, 0, 0);
	const FBSEndShot Shot = From(Look, 20.f, Eye, Dir);
	const FVector View = Shot.At(4.f).Eye;
	const FVector Toward = FVector(View.X - Feet.X, View.Y - Feet.Y, 0.0).GetSafeNormal();
	const FVector Rim = Shot.LampAt(FVector(0.5, 2.0, -1.2), View);
	const FVector Fill = Shot.LampAt(FVector(-1.0, 1.7, 2.2), View);
	BS_TRUE("contre-jour derrière le héros", FVector::DotProduct(Rim - Feet, Toward) < -100.0);
	BS_TRUE("appoint devant", FVector::DotProduct(Fill - Feet, Toward) > 200.0);
	BS_NEAR("à hauteur de tête", static_cast<float>(Rim.Z - Feet.Z), 200.f, 0.1f);
	BS_PASS;
}

BS_TEST(FBSEndStageMotesTest, "BestSlayer.Presentation.EndStage.Motes")
{
	using namespace BSEndStageTestKit;
	const FVector Eye = Feet + FVector(500, 0, 150);
	for (const TCHAR* Block : {TEXT("victory_stage"), TEXT("defeat_stage")})
	{
		const bool bWon = FString(Block) == TEXT("victory_stage");
		FBSVfxSheet Look;
		BS_TRUE("réglages lus", Sheet(Block, Look));
		FBSVfxMesh First, FirstDust;
		BSEndFx::DrawMotes(First, FirstDust, Look, Feet, 0.f, 3.f, Eye, 10.f);
		BS_TRUE("déjà vivant à la première image", (bWon ? First : FirstDust).Vertices.Num() > 60);
		BS_EQ("une seule couche", (bWon ? FirstDust : First).Vertices.Num(), 0);
		bool bSane = true;
		for (int32 I = 0; I < 300; ++I)
		{
			FBSVfxMesh Glow, Dust;
			BSEndFx::DrawMotes(Glow, Dust, Look, Feet, static_cast<float>(I) / 20.f, 3.f, Eye, 10.f);
			const FBSVfxMesh& Used = bWon ? Glow : Dust;
			bSane = bSane && Used.Vertices.Num() > 60 && Used.Vertices.Num() < 3000;
			for (const FVector& V : Used.Vertices)
			{
				bSane = bSane && V.Z > Feet.Z - 15.0 && (V - Feet).Size() < 1300.0;
			}
		}
		BS_TRUE("nuage sain et borné", bSane);
		FBSVfxMesh Again, AgainDust;
		BSEndFx::DrawMotes(Again, AgainDust, Look, Feet, 0.f, 3.f, Eye, 10.f);
		BS_EQ("même image pour le même temps", Again.Vertices.Num() + AgainDust.Vertices.Num(), First.Vertices.Num() + FirstDust.Vertices.Num());
		BS_EQ("aucun réglage absent", Look.Missing.Num(), 0);
	}
	BS_PASS;
}

BS_TEST(FBSEndStageDissolveTest, "BestSlayer.Presentation.EndStage.Dissolve")
{
	FBSFlatJson Feedback;
	BS_TRUE("réglages lus", BSVfxTestData::Load(TEXT("feedback.json"), Feedback));
	FBSDissolveLook Look;
	Look.Load(Feedback, FBSFlatJson());
	BS_TRUE("activée", Look.bEnabled);
	// Intact à 0 : le point le plus bas (0) dépasse encore liseré et matière brûlée ; parti à 1
	BS_NEAR("intact au départ", Look.Threshold(0.f), -(Look.EdgeWidth + Look.CharWidth), 0.0001f);
	BS_NEAR("tout est parti à la fin", Look.Threshold(1.f), 1.f, 0.0001f);
	BS_TRUE("la dissolution commence pendant la chute", Look.StartAt(1.2f) > 0.f && Look.StartAt(1.2f) < 1.2f);
	BS_TRUE("elle a toujours une durée", Look.EndAt(0.f) > Look.StartAt(0.f));
	BS_PASS;
}
