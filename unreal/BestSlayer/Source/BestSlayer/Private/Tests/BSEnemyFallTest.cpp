// Petits ennemis en pantin (Presentation/BSBodyFall, feedback.json > enemy_ragdoll), depuis leur vraie pose de course.
// Cloud : unreal/tools/cloud-tests/run.sh depouilles.

#include "BSTestMacros.h"
#include "BSEnemyFallPose.h"
#include "BSVfxTestData.h"
#include "Presentation/BSBodyFall.h"

namespace BSEnemyFallTestKit
{
	constexpr const TCHAR* Shared = TEXT("enemy_ragdoll");
	const TArray<FString> Kinds = {TEXT("faucheur"), TEXT("tank"), TEXT("tireur"), TEXT("petard"), TEXT("fissureur")};

	struct FBSFallCase
	{
		FVector At = FVector::ZeroVector;
		FVector Away = FVector(0, -1, 0);
		FVector Carried = FVector::ZeroVector;
		bool bHeavy = false;
		float Roll = 0.f;
		TArray<FBSFallWall> Walls;
		TArray<FBSFallBump> Bumps;
	};

	bool Begin(FBSBodyFall& Fall, const FString& Kind, const FBSFallCase& Case)
	{
		FBSFlatJson Json;
		const FString Block = FString(Shared) + TEXT(".types.") + Kind;
		if (!BSVfxTestData::LoadTuned(TEXT("feedback"), Json) || !Fall.Setup(Json, Block, 100.0, Shared)) { return false; }
		TArray<FVector> Now;
		for (const FString& Joint : Fall.GetJoints())
		{
			for (const FBSEnemyPoseRow& Row : BSEnemyFallPose)
			{
				if (Kind == Row.Enemy && Joint == Row.Joint) { Now.Add(Case.At + FVector(Row.At[0], Row.At[1], Row.At[2])); }
			}
		}
		Fall.Start(Now, Now, 0.0, FVector(0, 1, 0), 0.0, Case.Walls);
		Fall.SetBumps(Case.Bumps);
		Fall.Throw(FBSFallThrow::Make(Json, Shared, Kind, Case.Away, Case.bHeavy, Case.Carried, Case.Roll));
		return Fall.IsStarted();
	}

	FVector Middle(const FBSBodyFall& Fall)
	{
		FVector Sum = FVector::ZeroVector;
		for (const FVector& P : Fall.GetPoints()) { Sum = Sum + P; }
		return Sum * (1.0 / Fall.GetPoints().Num());
	}

	double Top(const FBSBodyFall& Fall)
	{
		double High = 0.0;
		for (const FVector& P : Fall.GetPoints()) { High = FMath::Max(High, P.Z); }
		return High;
	}

	double Far(const FVector& From, const FVector& To) { return FVector(To.X - From.X, To.Y - From.Y, 0.0).Size(); }

	/** Joue la chute jusqu'au repos ; durée en secondes, ou -1 s'il ne se pose pas. */
	double Play(FBSBodyFall& Fall, float Rate, int32& Hits, double& Lowest)
	{
		for (int32 I = 0; I < static_cast<int32>(Rate * 4.f); ++I)
		{
			Hits += Fall.Step(1.f / Rate) > 0.f ? 1 : 0;
			for (const FVector& P : Fall.GetPoints()) { Lowest = FMath::Min(Lowest, P.Z); }
			if (Fall.IsAtRest()) { return static_cast<double>(I + 1) / static_cast<double>(Rate); }
		}
		return -1.0;
	}

	/** Plus grande profondeur d'un point de Fall dans les dépouilles Bumps (cm). */
	double Sunk(const FBSBodyFall& Fall, const TArray<FBSFallBump>& Bumps)
	{
		double Deep = 0.0;
		for (const FVector& P : Fall.GetPoints())
		{
			for (const FBSFallBump& Bump : Bumps)
			{
				const FVector Axis = Bump.B - Bump.A;
				const FVector On = Bump.A + Axis * FMath::Clamp(FVector::DotProduct(P - Bump.A, Axis) / FMath::Max(Axis.SizeSquared(), 1.0), 0.0, 1.0);
				Deep = FMath::Max(Deep, Bump.RadiusCm - (P - On).Size());
			}
		}
		return Deep;
	}
}

BS_TEST(FBSEnemyFallLiesTest, "BestSlayer.Presentation.EnemyFall.EveryKindLiesDown")
{
	using namespace BSEnemyFallTestKit;
	for (const FString& Kind : Kinds)
	{
		for (const float Rate : {30.f, 60.f, 144.f})
		{
			double Went[2] = {0.0, 0.0};
			for (int32 Heavy = 0; Heavy < 2; ++Heavy)
			{
				FBSBodyFall Fall;
				FBSFallCase Case;
				Case.bHeavy = Heavy == 1;
				Case.Roll = 0.4f;
				BS_TRUE("pantin", Begin(Fall, Kind, Case));
				const FVector From = Middle(Fall);
				double Bottom = 1000.0;
				for (const FVector& P : Fall.GetPoints()) { Bottom = FMath::Min(Bottom, P.Z); }
				int32 Hits = 0;
				double Lowest = 1000.0;
				const double Rest = Play(Fall, Rate, Hits, Lowest);
				BS_TRUE("il se pose vite", Rest > 0.8 && Rest < 3.6);
				// Une patte prise sous le sol par sa course en sort ; aucune ne s'enfonce plus
				BS_TRUE("rien sous le sol", Lowest > FMath::Min(Bottom, 0.0) - 0.1);
				BS_TRUE("un seul choc au sol", Hits == 1);
				BS_TRUE("il ne tient plus debout", Middle(Fall).Z < From.Z * 0.72);
				BS_TRUE("il part dans le sens du coup", Middle(Fall).Y < From.Y - 60.0);
				Went[Heavy] = Far(From, Middle(Fall));
			}
			BS_TRUE("un coup léger le couche sur place", Went[0] < 450.0);
			BS_TRUE("un coup lourd le projette", Went[1] > Went[0] * 1.5 && Went[1] < 950.0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSEnemyFallEveryDrawTest, "BestSlayer.Presentation.EnemyFall.NoDrawGetsUpAgain")
{
	using namespace BSEnemyFallTestKit;
	for (const FString& Kind : Kinds)
	{
		for (int32 I = 0; I < 42; ++I)
		{
			FBSBodyFall Fall;
			FBSFallCase Case;
			Case.bHeavy = I % 2 == 1;
			Case.Roll = static_cast<float>(I / 2) * 0.1f - 1.f;
			BS_TRUE("pantin", Begin(Fall, Kind, Case));
			const double Stood = Top(Fall), Up = Middle(Fall).Z;
			int32 Hits = 0;
			double Last = 0.0, Low = 1000.0, Rise = 0.0;
			for (int32 Frame = 1; Frame <= 240 && !Fall.IsAtRest(); ++Frame)
			{
				if (Fall.Step(1.f / 60.f) > 0.f) { ++Hits; Last = Frame / 60.0; }
				if (Hits > 0)
				{
					Low = FMath::Min(Low, Top(Fall));
					Rise = FMath::Max(Rise, Top(Fall) - Low);
				}
			}
			BS_TRUE("posé, et entendu une fois, quand il s'effondre", Fall.IsAtRest() && Hits == 1 && Last < 1.0);
			BS_TRUE("couché", Top(Fall) < Stood * (Kind == TEXT("tank") ? 0.5 : 0.76));
			// Le Tireur et le Fissureur sont déjà bas debout ; les deux qui marchent droit s'étalent
			if (Kind == TEXT("faucheur") || Kind == TEXT("tank")) { BS_TRUE("étalé au sol, pas accroupi", Middle(Fall).Z < Up * 0.3); }
			// Le corps rond du Pétard rebondit : c'est voulu
			BS_TRUE("mort, il ne se redresse pas", Rise < (Kind == TEXT("petard") ? 45.0 : 40.0));
		}
	}
	BS_PASS;
}

BS_TEST(FBSEnemyFallRampTest, "BestSlayer.Presentation.EnemyFall.ItLiesOnTheRamp")
{
	using namespace BSEnemyFallTestKit;
	for (const FString& Kind : Kinds)
	{
		FBSBodyFall Fall;
		FBSFallCase Case;
		Case.bHeavy = true;
		BS_TRUE("pantin", Begin(Fall, Kind, Case));
		// Projeté vers une rampe de 15 degrés : le sol se met à monter sous lui en plein vol
		const double Tilt = 0.268;
		double Quick = 0.0, Deep = 0.0;
		for (int32 Frame = 0; Frame < 300 && !Fall.IsAtRest(); ++Frame)
		{
			if (Frame == 20) { Fall.SetFloor(FVector(0, 0, 0), FVector(0, Tilt, 1).GetSafeNormal()); }
			const FVector Was = Middle(Fall);
			Fall.Step(1.f / 60.f);
			Deep = 0.0;
			for (const FVector& P : Fall.GetPoints()) { Deep = FMath::Max(Deep, -P.Y * Tilt - P.Z); }
			Quick = FMath::Max(Quick, (Middle(Fall) - Was).Size());
		}
		BS_TRUE("posé sur la rampe", Fall.IsAtRest() && Deep < 1.0 && Middle(Fall).Z > 20.0);
		BS_TRUE("soulevé sans être craché", Quick < 12.0);
	}
	BS_PASS;
}

BS_TEST(FBSEnemyFallWallTest, "BestSlayer.Presentation.EnemyFall.TheWallStopsIt")
{
	using namespace BSEnemyFallTestKit;
	int32 Knocks = 0;
	for (const FString& Kind : Kinds)
	{
		FBSFallWall Wall;
		Wall.At = FVector(0, -260, 60);
		Wall.Out = FVector(0, 1, 0);
		Wall.ReachCm = 900.0;
		FBSBodyFall Fall;
		FBSFallCase Case;
		Case.bHeavy = true;
		Case.Walls = {Wall};
		BS_TRUE("pantin", Begin(Fall, Kind, Case));
		int32 Hits = 0;
		// Le mur sonne à sa hauteur, puis le corps retombe et le sol sonne à son tour
		int32 Walls = 0;
		bool bInOrder = true;
		for (int32 Frame = 0; Frame < 240 && !Fall.IsAtRest(); ++Frame)
		{
			Hits += Fall.Step(1.f / 60.f) > 0.f ? 1 : 0;
			if (!Fall.HitWall()) { continue; }
			++Walls;
			bInOrder = bInOrder && Hits == 0 && Fall.GetKnock().Y < -150.0;
		}
		BS_TRUE("il se pose", Fall.IsAtRest());
		BS_TRUE("le sol sonne toujours", Hits == 1);
		BS_TRUE("le mur au plus une fois, avant lui", Walls <= 1 && bInOrder);
		Knocks += Walls;
		for (const FVector& P : Fall.GetPoints()) { BS_TRUE("rien dans le mur", P.Y > -261.0); }
	}
	BS_TRUE("le mur s'entend", Knocks >= 2);
	BS_PASS;
}

namespace BSEnemyFallTestKit
{
	const TArray<FString> Crowd = {TEXT("faucheur"), TEXT("faucheur"), TEXT("tank"), TEXT("faucheur"), TEXT("petard"), TEXT("tireur"), TEXT("faucheur"), TEXT("fissureur"), TEXT("petard")};

	/** Neuf morts presque au même endroit, un tous les dix images ; bPile : chacun se pose sur les précédents ; Draw : autre tirage. */
	bool PlayCrowd(TArray<FBSBodyFall>& Falls, TArray<FVector>& From, bool bPile, int32 Draw)
	{
		for (int32 I = 0; I < Crowd.Num(); ++I)
		{
			Falls.Add(FBSBodyFall());
			From.Add(FVector(static_cast<double>((I * 37) % 5) * 55.0 - 110.0, -90.0 * (I % 3), 0.0));
		}
		for (int32 Frame = 0; Frame < 330; ++Frame)
		{
			TArray<FBSFallBump> Bumps;
			for (int32 I = 0; I < Crowd.Num() && I * 10 <= Frame; ++I)
			{
				if (Frame == I * 10)
				{
					FBSFallCase Case;
					Case.At = From[I];
					Case.Away = FVector(-From[I].X, -150.0 - From[I].Y, 0.0);
					Case.Roll = static_cast<float>((I + Draw) % 5) * 0.4f - 0.8f;
					Case.Bumps = Bumps;
					if (!Begin(Falls[I], Crowd[I], Case)) { return false; }
				}
				else
				{
					Falls[I].SetBumps(Bumps);
					Falls[I].Step(1.f / 60.f);
				}
				if (bPile) { Falls[I].AddBumps(Bumps); }
			}
		}
		return true;
	}
}

BS_TEST(FBSEnemyFallPileTest, "BestSlayer.Presentation.EnemyFall.TheDeadPileUp")
{
	using namespace BSEnemyFallTestKit;
	int32 Resting = 0;
	double Through = 0.0;
	for (int32 Draw = 0; Draw < 5; ++Draw)
	{
		TArray<FBSBodyFall> Falls, Alone;
		TArray<FVector> From, Same;
		BS_TRUE("pantins", PlayCrowd(Falls, From, true, Draw) && PlayCrowd(Alone, Same, false, Draw));
		TArray<FBSFallBump> Bumps, Flat;
		for (int32 I = 0; I < Crowd.Num(); ++I)
		{
			BS_TRUE("tous se posent", Falls[I].IsAtRest());
			BS_TRUE("aucun n'est craché au loin", Far(From[I], Middle(Falls[I])) < 700.0);
			BS_TRUE("aucun n'est enfoncé dans un autre", Sunk(Falls[I], Bumps) < 8.0);
			Through = FMath::Max(Through, Sunk(Alone[I], Flat));
			double High = 0.0, Bare = 0.0;
			for (const FVector& P : Falls[I].GetPoints()) { High += P.Z; }
			for (const FVector& P : Alone[I].GetPoints()) { Bare += P.Z; }
			Resting += High > Bare + 5.0 * Falls[I].GetPoints().Num() ? 1 : 0;
			Falls[I].AddBumps(Bumps);
			Alone[I].AddBumps(Flat);
		}
	}
	BS_TRUE("sans les autres, ils se traverseraient", Through > 15.0);
	BS_TRUE("dans une foule fauchée, plusieurs reposent sur les autres", Resting >= 5);
	BS_PASS;
}

BS_TEST(FBSEnemyFallSupportTest, "BestSlayer.Presentation.EnemyFall.ItFallsWhenItsSupportGoes")
{
	using namespace BSEnemyFallTestKit;
	FBSFallBump Under;
	Under.A = FVector(-150, -120, 45);
	Under.B = FVector(150, -120, 45);
	Under.RadiusCm = 45.0;
	FBSBodyFall Fall;
	FBSFallCase Case;
	Case.Bumps = {Under};
	BS_TRUE("pantin", Begin(Fall, TEXT("faucheur"), Case));
	int32 Hits = 0;
	double Lowest = 1000.0;
	BS_TRUE("il se pose sur l'autre", Play(Fall, 60.f, Hits, Lowest) > 0.0);
	const double Held = Top(Fall);
	Fall.SetBumps({});
	Fall.Wake();
	BS_TRUE("réveillé", !Fall.IsAtRest());
	BS_TRUE("il se repose", Play(Fall, 60.f, Hits, Lowest) > 0.0);
	BS_TRUE("plus bas", Top(Fall) < Held - 20.0);

	// Une marche de 60 cm : le sol change sous lui
	Fall.SetFloor(FVector(0, 0, -60));
	BS_TRUE("il se pose au bas de la marche", Play(Fall, 60.f, Hits, Lowest) > 0.0 && Middle(Fall).Z < 0.0 && Lowest > -60.0);
	BS_PASS;
}

BS_TEST(FBSEnemyFallThrowTest, "BestSlayer.Presentation.EnemyFall.TheBlowSetsTheThrow")
{
	using namespace BSEnemyFallTestKit;
	FBSFlatJson Json;
	BS_TRUE("données", BSVfxTestData::LoadTuned(TEXT("feedback"), Json));
	const auto Make = [&](const TCHAR* Kind, bool bHeavy, float Roll, const FVector& Away, const FVector& Carried) { return FBSFallThrow::Make(Json, Shared, Kind, Away, bHeavy, Carried, Roll); };
	const FVector Ahead(1, 0, 0), None = FVector::ZeroVector;
	BS_TRUE("lourd plus fort", Make(TEXT("faucheur"), true, 0.f, Ahead, None).Push.X > 2.0 * Make(TEXT("faucheur"), false, 0.f, Ahead, None).Push.X);
	BS_TRUE("le Tank recule moins que le Pétard", Make(TEXT("tank"), true, 0.f, Ahead, None).Push.X < 0.6 * Make(TEXT("petard"), true, 0.f, Ahead, None).Push.X);
	BS_TRUE("deux voisins ne partent pas pareil", Make(TEXT("faucheur"), false, 1.f, Ahead, None).Push.Y > 0.0 && Make(TEXT("faucheur"), false, -1.f, Ahead, None).Push.Y < 0.0);
	const FBSFallThrow Still = Make(TEXT("faucheur"), false, 0.f, None, None);
	BS_TRUE("sans coup, il s'affaisse sur place", FMath::Abs(Still.Push.X) + FMath::Abs(Still.Push.Y) + Still.Topple.Size() < 0.01);
	BS_TRUE("sa course le porte, sans excès", FMath::Abs(Make(TEXT("faucheur"), false, 0.f, None, FVector(2000, 0, 0)).Push.X - 150.0) < 1.0);
	// Roulade : le haut d'un corps rond part dans le sens du coup
	const FBSFallThrow Round = Make(TEXT("petard"), true, 0.f, Ahead, None);
	BS_TRUE("le Pétard roule vers l'avant", FVector::CrossProduct(Round.Spin, FVector(0, 0, 1)).X > 1.0);
	BS_TRUE("plafond par qualité", Json.ArrayNum(FString(Shared) + TEXT(".max")) == 3);
	BS_PASS;
}
