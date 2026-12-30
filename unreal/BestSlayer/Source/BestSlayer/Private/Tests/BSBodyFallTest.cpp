// Chute du Contremaître mort (Presentation/BSBodyFall), depuis la vraie pose de son clip « death » à 0,9 s.
// Cloud : unreal/tools/cloud-tests/run.sh depouilles.

#include "BSTestMacros.h"
#include "BSBodyFallPose.h"
#include "BSVfxTestData.h"
#include "Presentation/BSBodyFall.h"

namespace BSBodyFallTestKit
{
	constexpr const TCHAR* Block = TEXT("contremaitre.model.ragdoll");

	/** Lâche ce boss depuis la pose de son clip de mort. */
	template <int32 Count> bool Drop(FBSBodyFall& Fall, const TCHAR* Boss, double ModelCm, const FBSFallPoseRow (&Pose)[Count], const TArray<FBSFallWall>& Walls = {})
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::LoadTuned(TEXT("bosses"), Json) || !Fall.Setup(Json, Boss, ModelCm)) { return false; }
		TArray<FVector> Now, Was;
		for (const FString& Joint : Fall.GetJoints())
		{
			for (const FBSFallPoseRow& Row : Pose)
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

	bool Begin(FBSBodyFall& Fall, const TArray<FBSFallWall>& Walls = {})
	{
		return Drop(Fall, Block, 315.0, BSForemanDeathPose, Walls);
	}

	/** Ce que voient les rayons du jeu autour du boss, devant des murs droits et sans fin. */
	TArray<FBSFallWall> Seen(const TArray<FBSFallWall>& Planes)
	{
		const FVector From(0, 0, 140);
		TArray<FBSFallWall> Hits;
		for (int32 I = 0; I < BSFallWalls::Rays; ++I)
		{
			const double Turn = static_cast<double>(I) * 2.0 * PI / BSFallWalls::Rays;
			const FVector Dir(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
			double Near = BSFallWalls::RangeCm;
			FBSFallWall Hit;
			for (const FBSFallWall& Plane : Planes)
			{
				const double Slope = FVector::DotProduct(Dir, Plane.Out);
				const double Far = Slope < -1.0e-3 ? FVector::DotProduct(Plane.At - From, Plane.Out) / Slope : Near;
				if (Far < Near)
				{
					Near = Far;
					Hit.At = From + Dir * Far;
					Hit.Out = Plane.Out;
				}
			}
			if (Near < BSFallWalls::RangeCm) { Hits.Add(Hit); }
		}
		return BSFallWalls::Merge(From, Hits);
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

BS_TEST(FBSBodyFallObliqueTest, "BestSlayer.Presentation.Fall.NoWallLetsItThrough")
{
	using namespace BSBodyFallTestKit;
	// Murs de face et de biais, de près et de loin, tels que les rayons du jeu les voient
	for (int32 Slant = -4; Slant <= 4; ++Slant)
	{
		for (int32 Step = 0; Step < 7; ++Step)
		{
			const double Turn = static_cast<double>(Slant) * 11.25 * PI / 180.0;
			FBSFallWall Plane;
			Plane.Out = FVector(-FMath::Sin(Turn), -FMath::Cos(Turn), 0.0);
			Plane.At = Plane.Out * -(300.0 + 100.0 * Step);
			const TArray<FBSFallWall> Walls = Seen({Plane});
			BS_TRUE("le mur est vu, sans un morceau par rayon", Walls.Num() >= 1 && Walls.Num() <= 4);
			FBSBodyFall Fall;
			BS_TRUE("pantin", Begin(Fall, Walls));
			int32 Hits = 0, Frames = 0, Spent = 0;
			for (; Frames < 420 && !Fall.IsAtRest(); ++Frames)
			{
				Hits += Fall.Step(1.f / 60.f) > 0.f ? 1 : 0;
				Spent += Fall.IsSpent() ? 1 : 0;
			}
			double Through = 0.0;
			for (const FVector& P : Fall.GetPoints()) { Through = FMath::Max(Through, FVector::DotProduct(Plane.At - P, Plane.Out)); }
			BS_TRUE("rien dans le mur", Through < 5.0);
			BS_TRUE("il se pose", Fall.IsAtRest() && Frames < 330);
			BS_TRUE("au moins un vrai fracas", Hits >= 1);
		}
	}
	// Un coin de deux murs : deux faces, aucune ne déborde sur la cour
	FBSFallWall North, East;
	North.At = FVector(0, 500, 0);
	North.Out = FVector(0, -1, 0);
	East.At = FVector(450, 0, 0);
	East.Out = FVector(-1, 0, 0);
	FBSBodyFall Fall;
	const TArray<FBSFallWall> Corner = Seen({North, East});
	BS_TRUE("les deux murs sont vus", Corner.Num() >= 2 && Corner.Num() <= 6);
	BS_TRUE("pantin", Begin(Fall, Corner));
	for (int32 I = 0; I < 420; ++I) { Fall.Step(1.f / 60.f); }
	double Through = 0.0;
	for (const FVector& P : Fall.GetPoints()) { Through = FMath::Max(Through, FMath::Max(P.X - 450.0, P.Y - 500.0)); }
	BS_TRUE("rien dans le coin", Through < 5.0 && Fall.IsAtRest());
	BS_PASS;
}

BS_TEST(FBSBodyFallOthersTest, "BestSlayer.Presentation.Fall.TheToadAndTheRecyclerLieDown")
{
	using namespace BSBodyFallTestKit;
	for (const float Rate : {30.f, 60.f, 144.f})
	{
		for (const bool bToad : {true, false})
		{
			FBSBodyFall Fall;
			BS_TRUE("pantin", bToad ? Drop(Fall, TEXT("mere_crachat.model.ragdoll"), 175.0, BSToadDeathPose) : Drop(Fall, TEXT("grand_recycleur.model.ragdoll"), 210.0, BSRecyclerDeathPose));
			int32 Hits = 0, Frames = 0;
			for (; Frames < static_cast<int32>(Rate * 6.f) && !Fall.IsAtRest(); ++Frames) { Hits += Fall.Step(1.f / Rate) > 0.f ? 1 : 0; }
			BS_TRUE("il se pose", Fall.IsAtRest());
			BS_TRUE("un vrai fracas", Hits >= 1);
			BS_TRUE("près de lui", FVector(Fall.GetCrash().X, Fall.GetCrash().Y, 0.0).Size() < 700.0);
			const TArray<FString> Feet = bToad ? TArray<FString>{TEXT("foot_F_L+"), TEXT("foot_F_R+"), TEXT("foot_B_L+"), TEXT("foot_B_R+")} : TArray<FString>{TEXT("foot_L+"), TEXT("foot_R+")};
			for (const FString& Foot : Feet) { BS_TRUE("aucune patte ne reste en l'air", At(Fall, *Foot).Z < 60.0); }
			for (int32 K = 0; bToad && K < Fall.NumParts(); ++K)
			{
				if (!Fall.PartBone(K).StartsWith(TEXT("foot_"))) { continue; }
				BS_TRUE("semelle au sol, doigts à plat", Fall.PartTurn(K).Rotate(FVector(0, 0, 1)).Z > 0.8);
			}
			BS_TRUE("le corps est à terre", At(Fall, bToad ? TEXT("pelvis") : TEXT("hips")).Z < 170.0);
		}
	}
	BS_PASS;
}
