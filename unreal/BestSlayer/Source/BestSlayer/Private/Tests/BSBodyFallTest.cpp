// Chute du Contremaître mort (Presentation/BSBodyFall), depuis la vraie pose de son clip « death » à 0,9 s.
// Cloud : unreal/tools/cloud-tests/run.sh depouilles.

#include "BSTestMacros.h"
#include "BSBodyFallPose.h"
#include "BSVfxTestData.h"
#include "Presentation/BSBodyFall.h"

namespace BSBodyFallTestKit
{
	constexpr const TCHAR* Block = TEXT("contremaitre.model.ragdoll");

	bool Begin(FBSBodyFall& Fall, const TArray<FBSFallWall>& Walls = {})
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::LoadTuned(TEXT("bosses"), Json) || !Fall.Setup(Json, Block, 315.0)) { return false; }
		TArray<FVector> Now, Was;
		for (const FString& Joint : Fall.GetJoints())
		{
			for (const FBSFallPoseRow& Row : BSForemanDeathPose)
			{
				if (Joint == Row.Bone)
				{
					Now.Add(FVector(Row.Now[0], Row.Now[1], Row.Now[2]));
					Was.Add(FVector(Row.Was[0], Row.Was[1], Row.Was[2]));
				}
			}
		}
		Fall.Start(Now, Was, 1.0 / 60.0, FVector(0, 1, 0), 0.0, Walls);
		return Fall.IsStarted();
	}

	FVector At(const FBSBodyFall& Fall, const TCHAR* Bone)
	{
		for (int32 I = 0; I < Fall.GetJoints().Num(); ++I)
		{
			if (Fall.GetJoints()[I] == Bone) { return Fall.GetPoints()[I]; }
		}
		return FVector::ZeroVector;
	}
}

BS_TEST(FBSBodyFallLiesTest, "BestSlayer.Presentation.Fall.TheForemanLiesDown")
{
	using namespace BSBodyFallTestKit;
	for (const float Rate : {30.f, 60.f, 144.f})
	{
		FBSBodyFall Fall;
		BS_TRUE("pantin", Begin(Fall));
		const double Arm = (At(Fall, TEXT("LeftForeArm")) - At(Fall, TEXT("LeftArm"))).Size();
		const double Trunk = (At(Fall, TEXT("Neck")) - At(Fall, TEXT("Hips"))).Size();
		TArray<FBSPoseQuat> Before;
		for (int32 I = 0; I < Fall.NumParts(); ++I) { Before.Add(FBSPoseQuat()); }
		double Lowest = 1000.0, Rest = 0.0, Stretch = 0.0, Spin = 0.0;
		int32 Hits = 0;
		float Strongest = 0.f;
		for (int32 I = 0; I < static_cast<int32>(Rate * 6.f) && !Fall.IsAtRest(); ++I)
		{
			const float Power = Fall.Step(1.f / Rate);
			Hits += Power > 0.f ? 1 : 0;
			Strongest = FMath::Max(Strongest, Power);
			Rest = static_cast<double>(I) / static_cast<double>(Rate);
			for (const FVector& P : Fall.GetPoints()) { Lowest = FMath::Min(Lowest, P.Z); }
			Stretch = FMath::Max(Stretch, FMath::Abs((At(Fall, TEXT("LeftForeArm")) - At(Fall, TEXT("LeftArm"))).Size() - Arm));
			for (int32 K = 0; K < Fall.NumParts(); ++K)
			{
				Spin = FMath::Max(Spin, FBSPoseQuat::Angle(Before[K], Fall.PartTurn(K)) * static_cast<double>(Rate));
				Before[K] = Fall.PartTurn(K);
			}
		}
		const FVector Head = At(Fall, TEXT("HeadTop_End")), Hips = At(Fall, TEXT("Hips")), Neck = At(Fall, TEXT("Neck"));
		BS_TRUE("il s'arrête de bouger", Fall.IsAtRest() && Rest > 1.0);
		BS_TRUE("couché : le bassin est tombé", Hips.Z < 230.0);
		BS_TRUE("couché : la tête est au sol", Head.Z < 200.0);
		BS_TRUE("tombé en avant", Neck.Y > Hips.Y + 0.6 * Trunk);
		BS_TRUE("rien sous le sol", Lowest > 0.0);
		BS_TRUE("les os gardent leur longueur", Stretch < 12.0);
		BS_TRUE("deux fracas, le second plus fort", Hits == 2 && Strongest > 0.95f);
		BS_TRUE("aucun os ne claque d'un coup", Spin < 25.0);
	}
	BS_PASS;
}

BS_TEST(FBSBodyFallWallTest, "BestSlayer.Presentation.Fall.StaysOutOfTheWall")
{
	using namespace BSBodyFallTestKit;
	FBSFallWall Wall;
	Wall.At = FVector(0, 260, 200);
	Wall.Out = FVector(0, -1, 0);
	Wall.ReachCm = 600.0;
	FBSBodyFall Fall;
	BS_TRUE("pantin", Begin(Fall, {Wall}));
	for (int32 I = 0; I < 480; ++I) { Fall.Step(1.f / 60.f); }
	double Through = 0.0;
	for (const FVector& P : Fall.GetPoints()) { Through = FMath::Max(Through, P.Y - 260.0); }
	BS_TRUE("le mur l'arrête", Through < 1.0);
	BS_TRUE("il finit au repos", Fall.IsAtRest());

	// Un boss sans pantin garde son clip
	FBSFlatJson Json;
	BS_TRUE("données", BSVfxTestData::LoadTuned(TEXT("bosses"), Json));
	FBSBodyFall None;
	BS_FALSE("pas de pantin pour les autres", None.Setup(Json, TEXT("astrarique.model.ragdoll"), 240.0));
	BS_PASS;
}

BS_TEST(FBSBodyFallPushTest, "BestSlayer.Presentation.Fall.NeverSlidesAway")
{
	using namespace BSBodyFallTestKit;
	// Quarante morts en plein mouvement : une dépouille qui se corrige elle-même ne doit pas se propulser
	for (int32 Case = 0; Case < 40; ++Case)
	{
		FBSFlatJson Json;
		BS_TRUE("données", BSVfxTestData::LoadTuned(TEXT("bosses"), Json));
		FBSBodyFall Fall;
		BS_TRUE("pantin", Fall.Setup(Json, Block, 315.0));
		TArray<FVector> Now, Was;
		for (const FString& Joint : Fall.GetJoints())
		{
			for (const FBSFallPoseRow& Row : BSForemanDeathPose)
			{
				if (Joint != Row.Bone) { continue; }
				const double K = static_cast<double>(Now.Num() * 7 + Case * 13);
				const FVector Pace(220.0 * FMath::Sin(K), 220.0 * FMath::Cos(K * 1.7), 120.0 * FMath::Sin(K * 0.6));
				Now.Add(FVector(Row.Now[0], Row.Now[1], Row.Now[2]));
				Was.Add(Now.Last() - Pace / 60.0);
			}
		}
		Fall.Start(Now, Was, 1.0 / 60.0, FVector(0, 1, 0), 0.0, {});
		int32 Frames = 0;
		for (; Frames < 420 && !Fall.IsAtRest(); ++Frames) { Fall.Step(1.f / 60.f); }
		const FVector Hips = At(Fall, TEXT("Hips"));
		BS_TRUE("il se pose", Fall.IsAtRest() && Frames < 360);
		BS_TRUE("près de sa mort", FVector(Hips.X, Hips.Y, 0.0).Size() < 700.0);
		BS_TRUE("couché", Hips.Z < 230.0);
	}
	BS_PASS;
}
