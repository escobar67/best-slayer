#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Hero/Control/BSHeroCloth.h"

#ifdef BS_CLOUD_TESTS
#include "BSClothFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

// Étoffes vivantes (constat V3 de l'audit) sur la vraie fiche Data/etoffes.json : ce que le joueur voit bouger dans le
// dos du héros. Squelette d'essai simple ; le vrai modèle est jugé en images par tools/cloth-preview.

namespace
{
	const TCHAR* const ClothHeroes[3] = {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9")};

	const FBSFlatJson& ClothFile()
	{
		static const FBSFlatJson File = []
		{
			FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
			BSClothFixture::Fill(Out);
#else
			TArray<FString> Errors;
			BSFlatJsonLoader::LoadFile(FPaths::ProjectDir() / TEXT("Data/etoffes.json"), Out, Errors);
#endif
			return Out;
		}();
		return File;
	}

	/** Corps debout et os d'étoffe posés aux points de la fiche (gauche, derrière, haut → X, −Y, Z). */
	FBSPoseSkeleton ClothSkeleton(const FBSHeroClothConfig& Config)
	{
		FBSPoseSkeleton S;
		TArray<FVector> At;
		const auto Put = [&S, &At](const FString& Name, int32 Parent, const FVector& Cm)
		{
			S.Names.Add(Name);
			S.Parents.Add(Parent);
			FBSPoseBone B;
			B.Pos = Parent < 0 ? Cm : Cm - At[Parent];
			S.Rest.Add(B);
			At.Add(Cm);
			return S.Names.Num() - 1;
		};
		const auto Body = [&Put](const TCHAR* Name, int32 Parent, double X, double Z) { return Put(FString(TEXT("mixamorig_")) + Name, Parent, FVector(X, 0.0, Z)); };
		const int32 Hips = Body(TEXT("Hips"), -1, 0.0, 100.0);
		const int32 Spine = Body(TEXT("Spine"), Hips, 0.0, 110.0);
		const int32 Spine1 = Body(TEXT("Spine1"), Spine, 0.0, 122.0);
		const int32 Spine2 = Body(TEXT("Spine2"), Spine1, 0.0, 135.0);
		for (const double Side : {1.0, -1.0})
		{
			const FString Name = Side > 0.0 ? TEXT("Left") : TEXT("Right");
			const int32 Up = Body(*(Name + TEXT("UpLeg")), Hips, 9.0 * Side, 95.0);
			const int32 Low = Body(*(Name + TEXT("Leg")), Up, 9.0 * Side, 52.0);
			Body(*(Name + TEXT("Foot")), Low, 9.0 * Side, 10.0);
		}
		for (const FBSClothSheet& Sheet : Config.Sheets)
		{
			for (const FBSClothChain& Chain : Sheet.Chains)
			{
				int32 Parent = Spine2;
				for (int32 J = 0; J < Chain.Bones.Num(); ++J)
				{
					const FVector P = Chain.Points[J] * 100.0;
					Parent = Put(Chain.Bones[J], Parent, FVector(P.X, -P.Y, P.Z));
				}
			}
		}
		return S;
	}

	/** Un héros et son étoffe, avancés comme en jeu : l'image donne la position, la simulation prend ses pas. */
	struct FClothRun
	{
		FBSHeroClothConfig Config;
		FBSPoseSkeleton Skeleton;
		FBSPoseFrame Frame;
		FBSHeroCloth Cloth;
		FBSClothWind Wind;
		FBSPoseBone World;
		TArray<FBSPoseBone> Pose;
		double Swing = 0.0;
		double Deepest = 0.0;
		bool bWhip = false;

		explicit FClothRun(const TCHAR* Hero, const TCHAR* Arena = TEXT("default"))
		{
			Config.Load(ClothFile(), Hero);
			Skeleton = ClothSkeleton(Config);
			World.Scale = 0.01;
			Wind.Load(ClothFile(), Arena);
			Cloth.Setup(Skeleton, Frame, Config, 0.f);
		}

		/** Avance ; Stride : balancement des cuisses (radians). */
		void Go(double Seconds, double Rate, const FVector& VelocityMs, double Stride = 0.0)
		{
			const int32 Count = FMath::RoundToInt(static_cast<float>(Seconds * Rate));
			for (int32 I = 0; I < Count; ++I)
			{
				World.Pos = World.Pos + VelocityMs * (1.0 / Rate);
				Pose = Skeleton.Rest;
				Swing += 14.0 / Rate;
				Pose[Skeleton.Find(TEXT("mixamorig_LeftUpLeg"))].Rot = FBSPoseQuat::AroundAxis(FVector(1.0, 0.0, 0.0), Stride * FMath::Sin(Swing));
				Pose[Skeleton.Find(TEXT("mixamorig_RightUpLeg"))].Rot = FBSPoseQuat::AroundAxis(FVector(1.0, 0.0, 0.0), -Stride * FMath::Sin(Swing));
				Cloth.Tick(static_cast<float>(1.0 / Rate), World, Wind, bWhip, Pose);
				Deepest = FMath::Max(Deepest, Cloth.DeepestM());
			}
		}

		/** Avance de l'ourlet par rapport au héros (m) : négatif, il traîne derrière. Moyenne des chaînes. */
		double Hem() const { return HemAxis(1); }
		double HemAxis(int32 Axis) const
		{
			const TArray<FVector> P = Cloth.Points();
			double Sum = 0.0;
			int32 At = 0, Count = 0;
			for (const FBSClothSheet& Sheet : Config.Sheets)
			{
				for (const FBSClothChain& Chain : Sheet.Chains)
				{
					const FVector D = P[At + Chain.Bones.Num()] - World.Pos;
					Sum += Axis == 0 ? D.X : Axis == 1 ? D.Y : D.Z;
					At += Chain.Bones.Num() + 1;
					++Count;
				}
			}
			return Sum / static_cast<double>(Count);
		}
	};

	const FVector ClothStill(0.0, 0.0, 0.0);
	const FVector ClothAhead(0.0, 7.0, 0.0);
}

BS_TEST(FBSHeroClothBonesTest, "BestSlayer.HeroCloth.OsDuModele")
{
	const int32 Wanted[3] = {17, 40, 12};
	for (int32 I = 0; I < 3; ++I)
	{
		FClothRun Run(ClothHeroes[I]);
		BS_TRUE("étoffe vivante", Run.Cloth.IsActive());
		BS_EQ("os attendus", Run.Config.BoneNames().Num(), Wanted[I]);
		BS_TRUE("un coup au moins la fait claquer", Run.Config.WhipClips.Num() > 0);
		// Modèle pas encore préparé : rien ne bouge, et le journal peut nommer ce qui manque
		FBSPoseSkeleton Bare = Run.Skeleton;
		Bare.Names[Bare.Names.Num() - 1] = TEXT("autre");
		FBSHeroCloth None;
		BS_FALSE("un os manque : inactive", None.Setup(Bare, Run.Frame, Run.Config, 0.f));
		BS_EQ("et nommé", None.MissingBones().Num(), 1);
	}
	FBSHeroClothConfig Breche;
	Breche.Load(ClothFile(), TEXT("breche"));
	BS_FALSE("Brèche n'a pas d'étoffe", Breche.bEnabled);
	FBSHeroClothConfig Nothing;
	Nothing.Load(FBSFlatJson(), TEXT("fantassin"));
	BS_FALSE("sans la fiche, rien ne change", Nothing.bEnabled);
	BS_PASS;
}

BS_TEST(FBSHeroClothRunTest, "BestSlayer.HeroCloth.CourseEtArret")
{
	for (const TCHAR* Hero : ClothHeroes)
	{
		double At60 = 0.0;
		for (const double Rate : {60.0, 30.0, 144.0})
		{
			FClothRun Run(Hero);
			Run.Go(2.0, Rate, ClothStill);
			const double Still = Run.Hem();
			Run.Go(1.5, Rate, ClothAhead, 0.6);
			const double Trail = Still - Run.Hem();
			BS_TRUE("à la course, l'ourlet traîne d'au moins 10 cm", Trail > 0.10);
			if (Rate == 60.0) { At60 = Trail; }
			BS_TRUE("même traîne à 30 et à 144 images/s", FMath::Abs(Trail - At60) < 0.12);
			Run.Go(0.1, Rate, ClothStill);
			BS_TRUE("l'arrêt ne la fige pas", FMath::Abs(Run.Hem() - Still) > 0.02);
			Run.Go(3.0, Rate, ClothStill);
			BS_NEAR("puis elle retombe où elle pendait", Run.Hem(), Still, 0.08);
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothBodyTest, "BestSlayer.HeroCloth.JamaisDansLeCorps")
{
	for (const TCHAR* Hero : ClothHeroes)
	{
		for (const double Rate : {30.0, 60.0, 144.0})
		{
			FClothRun Run(Hero);
			Run.Go(1.0, Rate, ClothStill);
			Run.Deepest = 0.0;
			Run.Go(1.0, Rate, ClothAhead, 0.7);
			Run.Go(1.0, Rate, FVector(0.0, -4.5, 0.0), 0.7); // recul : le vent plaque l'étoffe sur les jambes
			Run.Go(0.3, Rate, FVector(5.0, -7.0, 0.0), 0.3); // choc lourd, de travers
			Run.Go(0.2, Rate, FVector(0.0, 20.0, 0.0), 0.3); // dash
			Run.Go(0.6, Rate, ClothStill);
			// Les capsules ont 2 cm d'épaisseur de tissu de marge : au-delà, une jambe se verrait au travers
			BS_TRUE("jamais à travers une jambe", Run.Deepest < 0.02);
			const TArray<FVector> P = Run.Cloth.Points();
			int32 At = 0;
			for (const FBSClothSheet& Sheet : Run.Config.Sheets)
			{
				for (const FBSClothChain& Chain : Sheet.Chains)
				{
					for (int32 J = 0; J < Chain.Bones.Num(); ++J)
					{
						BS_NEAR("aucun os étiré", (P[At + J + 1] - P[At + J]).Size(), (Chain.Points[J + 1] - Chain.Points[J]).Size(), 1e-4);
						BS_TRUE("jamais sous le sol", P[At + J].Z > -1e-6);
					}
					At += Chain.Bones.Num() + 1;
				}
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothCharacterTest, "BestSlayer.HeroCloth.CaractereDeChacun")
{
	// Voile de Demain-9 : il ne sait pas encore qu'elle est partie, il rejoue le départ un temps après
	const auto Late = [](const TCHAR* Hero)
	{
		FClothRun Run(Hero);
		Run.Wind = FBSClothWind();
		Run.Go(2.0, 60.0, ClothStill);
		const double Still = Run.Hem();
		Run.Go(0.12, 60.0, ClothAhead);
		return FMath::Abs(Run.Hem() - Still);
	};
	BS_TRUE("après 0,12 s : la laine du Fantassin a bougé", Late(TEXT("fantassin")) > 0.03);
	BS_TRUE("le voile de Demain-9, presque pas", Late(TEXT("demain_9")) < 0.01);

	// Saut : la robe de Sévère s'ouvre
	const auto Width = [](double Up)
	{
		FClothRun Run(TEXT("severe"));
		Run.Wind = FBSClothWind();
		Run.Go(2.0, 60.0, ClothStill);
		Run.Go(0.5, 60.0, FVector(0.0, 0.0, Up));
		const TArray<FVector> P = Run.Cloth.Points();
		double Sum = 0.0;
		for (int32 I = 5; I < P.Num(); I += 6) { const FVector D = P[I] - Run.World.Pos; Sum += FVector(D.X, D.Y, 0.0).Size(); }
		return Sum / 8.0;
	};
	BS_TRUE("elle gonfle d'au moins 3 cm en retombant", Width(-6.0) > Width(0.0) + 0.03);

	// Coup final : quand le geste s'arrête, l'étoffe continue et claque. Écart de l'ourlet avec le même geste sans fouet
	FClothRun Plain(TEXT("fantassin"));
	FClothRun Whipped(TEXT("fantassin"));
	double Apart = 0.0;
	for (FClothRun* Run : {&Plain, &Whipped})
	{
		Run->Wind = FBSClothWind();
		Run->Go(2.0, 60.0, ClothStill);
	}
	const int32 Chest = Plain.Skeleton.Find(TEXT("mixamorig_Spine2"));
	for (int32 I = 0; I < 40; ++I)
	{
		// Le buste pivote de 60° en 0,1 s puis s'arrête net
		TArray<FBSPoseBone> Pose = Plain.Skeleton.Rest;
		Pose[Chest].Rot = FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), FMath::Min(I / 6.0, 1.0) * 1.05);
		TArray<FBSPoseBone> Other = Pose;
		Plain.Cloth.Tick(1.f / 60.f, Plain.World, Plain.Wind, false, Pose);
		Whipped.Cloth.Tick(1.f / 60.f, Whipped.World, Whipped.Wind, true, Other);
		const TArray<FVector> A = Plain.Cloth.Points();
		const TArray<FVector> B = Whipped.Cloth.Points();
		for (int32 P = 0; P < A.Num(); ++P) { Apart = FMath::Max(Apart, (A[P] - B[P]).Size()); }
	}
	BS_TRUE("le coup final déplace l'ourlet de plus de 10 cm", Apart > 0.10);
	BS_PASS;
}

BS_TEST(FBSHeroClothWindTest, "BestSlayer.HeroCloth.VentDesArenes")
{
	const auto Mean = [](const TCHAR* Arena)
	{
		FBSClothWind Wind;
		Wind.Load(ClothFile(), Arena);
		FVector Sum(0.0, 0.0, 0.0);
		for (int32 I = 0; I < 600; ++I) { Sum = Sum + Wind.At(I * 0.1, 0.0); }
		return Sum * (1.0 / 600.0);
	};
	const FVector Forge = Mean(TEXT("fonderie"));
	const FVector Dome = Mean(TEXT("radome"));
	BS_TRUE("la Fonderie souffle vers le haut", Forge.Z > 0.4);
	BS_TRUE("le Radôme souffle franchement", FVector(Dome.X, Dome.Y, 0.0).Size() > 1.2);
	BS_TRUE("arène inconnue : vent par défaut", (Mean(TEXT("hub")) - Mean(TEXT("default"))).Size() < 1e-9);
	FClothRun Calm(TEXT("severe"));
	FClothRun Windy(TEXT("severe"), TEXT("radome"));
	Calm.Wind = FBSClothWind();
	Calm.Go(4.0, 60.0, ClothStill);
	Windy.Go(4.0, 60.0, ClothStill);
	const FVector Pushed(Windy.HemAxis(0) - Calm.HemAxis(0), Windy.HemAxis(1) - Calm.HemAxis(1), 0.0);
	BS_TRUE("au repos, le vent se voit dans la robe", Pushed.Size() > 0.02);
	// Réapparition à l'autre bout : pas d'étoffe tirée à travers l'arène
	Windy.World.Pos = Windy.World.Pos + FVector(20.0, 0.0, 0.0);
	Windy.Go(1.0 / 60.0, 60.0, ClothStill);
	for (const FVector& P : Windy.Cloth.Points()) { BS_TRUE("étoffe près du corps", (P - Windy.World.Pos).Size() < 2.0); }
	BS_PASS;
}

#endif
