#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Hero/Control/BSHeroCape.h"
#include "Hero/Control/BSHeroCloth.h"
#include "BSHeroClothClips.inl"

#ifdef BS_CLOUD_TESTS
#include "BSClothFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

#include <cmath>

// Étoffes vivantes (constat V3 de l'audit) sur la vraie fiche Data/etoffes.json : ce que le joueur voit bouger dans le
// dos du héros. FClothRun : squelette d'essai simple. FClothPlay : vrai squelette et vrais clips du jeu (BSHeroClothClips.inl).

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
		const auto Put = [&S, &At](const FString& Name, int32 Parent, const FVector& SpotCm)
		{
			S.Names.Add(Name);
			S.Parents.Add(Parent);
			FBSPoseBone B;
			B.Pos = Parent < 0 ? SpotCm : SpotCm - At[Parent];
			S.Rest.Add(B);
			At.Add(SpotCm);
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
		bool bGrounded = true;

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
				Cloth.Tick(static_cast<float>(1.0 / Rate), World, Wind, bWhip, bGrounded, Pose);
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

	/** Le vrai corps du héros dans les vrais clips du jeu, vu de lui : gauche, devant et haut en mètres. */
	struct FClothPlay
	{
		const BSHeroClothClips::FHero* Hero = nullptr;
		FBSHeroClothConfig Config;
		FBSPoseSkeleton Skeleton;
		FBSHeroCloth Cloth;
		FBSClothWind Wind;
		FBSPoseBone World;
		FBSHeroCapeArm Arm;
		TArray<FBSPoseBone> Pose;
		TArray<FBSPoseBone> From;
		double Yaw = 0.0;
		double Deepest = 0.0;
		/** Bornes des bouts de chaînes, vus du héros, depuis le dernier Watch ; et leur hauteur moyenne sous le bassin. */
		TArray<FVector> Low;
		TArray<FVector> High;
		double HemSum = 0.0;
		int32 HemCount = 0;

		explicit FClothPlay(const TCHAR* Id)
		{
			for (const BSHeroClothClips::FHero& One : BSHeroClothClips::Heroes) { if (FString(One.Id) == Id) { Hero = &One; } }
			Config.Load(ClothFile(), Id);
			Wind.Load(ClothFile(), TEXT("default"));
			for (int32 I = 0; I < Hero->Bones; ++I)
			{
				const double* R = Hero->Rest + I * 8;
				FBSPoseBone B;
				B.Rot = FBSPoseQuat(R[0], R[1], R[2], R[3]);
				B.Pos = FVector(R[4], R[5], R[6]);
				B.Scale = R[7];
				Skeleton.Names.Add(Hero->Names[I]);
				Skeleton.Parents.Add(Hero->Parents[I]);
				Skeleton.Rest.Add(B);
			}
			World.Scale = 0.01 * Hero->Stature;
			FBSPoseFrame Frame;
			Frame.UnitsPerM = 100.0 / Hero->Stature;
			Cloth.Setup(Skeleton, Frame, Config, 0.4f);
			Arm.Bind(Skeleton);
			Pose = Skeleton.Rest;
			Watch();
		}

		void Watch()
		{
			Low.Reset();
			High.Reset();
			HemSum = 0.0;
			HemCount = 0;
			Deepest = 0.0;
		}

		void Read(const BSHeroClothClips::FClip& Clip, double Seconds, TArray<FBSPoseBone>& Out) const
		{
			const double At = (Clip.bLoop ? std::fmod(Seconds, Clip.Seconds) : FMath::Min(Seconds, Clip.Seconds)) / Clip.Seconds * (Clip.Frames - 1);
			const int32 First = FMath::Min(static_cast<int32>(At), Clip.Frames - 2);
			const double Part = At - First;
			const int32 Width = 3 + Hero->Moving * 4;
			const int32* A = Clip.Data + First * Width;
			const int32* B = A + Width;
			Out = Skeleton.Rest;
			Out[0].Pos = (FVector(A[0], A[1], A[2]) * (1.0 - Part) + FVector(B[0], B[1], B[2]) * Part) * 0.01;
			for (int32 I = 0; I < Hero->Moving; ++I)
			{
				const int32* P = A + 3 + I * 4;
				const int32* Q = B + 3 + I * 4;
				Out[I].Rot = FBSPoseQuat::Slerp(FBSPoseQuat(P[0], P[1], P[2], P[3]).Normalized(), FBSPoseQuat(Q[0], Q[1], Q[2], Q[3]).Normalized(), Part);
			}
		}

		/** Joue un clip : AheadMs = vitesse vers l'avant, TurnDeg = virage (degrés/s), fondu de 0,12 s comme en jeu. */
		void Go(const TCHAR* Name, double Seconds, double Rate, double AheadMs, double TurnDeg = 0.0, const TFunction<void()>& Each = TFunction<void()>())
		{
			const BSHeroClothClips::FClip* Clip = nullptr;
			for (const BSHeroClothClips::FClip& One : Hero->Clips) { if (One.Name && FString(One.Name) == Name) { Clip = &One; } }
			const int32 Count = FMath::RoundToInt(static_cast<float>(Seconds * Rate));
			const TArray<FBSPoseBone> Was = From;
			TArray<FBSPoseBone> Now;
			for (int32 F = 0; F < Count; ++F)
			{
				const double T = F / Rate;
				Read(*Clip, T, Now);
				From = Now;
				if (Was.Num() == Now.Num() && T < 0.12) { for (int32 I = 0; I < Now.Num(); ++I) { Now[I] = FBSPoseBone::Mix(Was[I], Now[I], T / 0.12); } }
				Yaw += FMath::DegreesToRadians(TurnDeg) / Rate;
				World.Rot = FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), Yaw);
				World.Pos = World.Pos + World.Rot.Rotate(FVector(0.0, AheadMs / Rate, 0.0));
				Pose = Now;
				Cloth.Tick(static_cast<float>(1.0 / Rate), World, Wind, FString(Name) == TEXT("coup"), true, Pose);
				Deepest = FMath::Max(Deepest, Cloth.DeepestM());
				Note();
				if (Each) { Each(); }
			}
		}

		TArray<FVector> Tips() const
		{
			TArray<FVector> Out;
			const TArray<FVector> P = Cloth.Points();
			int32 At = -1;
			for (const FBSClothSheet& Sheet : Config.Sheets)
			{
				for (const FBSClothChain& Chain : Sheet.Chains)
				{
					At += Chain.Bones.Num() + 1;
					Out.Add(World.Rot.Inverse().Rotate(P[At] - World.Pos));
				}
			}
			return Out;
		}

		void Note()
		{
			const TArray<FVector> Tip = Tips();
			if (Low.Num() == 0) { Low = Tip; High = Tip; }
			const double Hips = World.Child(Skeleton.Global(Pose, 0)).Pos.Z;
			for (int32 I = 0; I < Tip.Num(); ++I)
			{
				Low[I] = FVector(FMath::Min(Low[I].X, Tip[I].X), FMath::Min(Low[I].Y, Tip[I].Y), FMath::Min(Low[I].Z, Tip[I].Z));
				High[I] = FVector(FMath::Max(High[I].X, Tip[I].X), FMath::Max(High[I].Y, Tip[I].Y), FMath::Max(High[I].Z, Tip[I].Z));
				HemSum += Tip[I].Z + World.Pos.Z - Hips;
				++HemCount;
			}
		}

		double Widest() const
		{
			double Out = 0.0;
			for (int32 I = 0; I < Low.Num(); ++I) { Out = FMath::Max(Out, High[I].X - Low[I].X); }
			return Out;
		}
	};

	/** Un geste joué par FClothPlay. */
	struct FClothMove
	{
		const TCHAR* Clip;
		double Seconds;
		double AheadMs;
	};

	const FVector ClothStill(0.0, 0.0, 0.0);
	const FVector ClothAhead(0.0, 7.0, 0.0);
}

BS_TEST(FBSHeroClothBonesTest, "BestSlayer.HeroCloth.OsDuModele")
{
	const int32 Wanted[3] = {29, 65, 12};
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
	// Corps sans cape (waiting) : la fiche reste lisible, BSHeroDress n'anime rien et libère le bras gauche
	FBSFlatJson Bald;
	Bald.AddNumber(TEXT("heroes.fantassin.enabled"), 1.f);
	Bald.AddNumber(TEXT("heroes.fantassin.waiting"), 1.f);
	FBSHeroClothConfig Waiting;
	Waiting.Load(Bald, TEXT("fantassin"));
	BS_TRUE("en attente de sa cape", Waiting.bWaiting && Waiting.bEnabled);
	FBSHeroClothConfig Severe;
	Severe.Load(ClothFile(), TEXT("severe"));
	BS_FALSE("Sévère a sa robe", Severe.bWaiting);
	FBSHeroClothConfig Fighter;
	Fighter.Load(ClothFile(), TEXT("fantassin"));
	BS_TRUE("le Fantassin a sa cape, derrière un bras libre", Fighter.bEnabled && !Fighter.bWaiting && Fighter.bFreeArm);
	FBSHeroClothConfig Nothing;
	Nothing.Load(FBSFlatJson(), TEXT("fantassin"));
	BS_FALSE("sans la fiche, rien ne change", Nothing.bEnabled || Nothing.bFreeArm);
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
			BS_TRUE("jamais à travers une jambe", Run.Deepest < 0.003);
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
		Plain.Cloth.Tick(1.f / 60.f, Plain.World, Plain.Wind, false, true, Pose);
		Whipped.Cloth.Tick(1.f / 60.f, Whipped.World, Whipped.Wind, true, true, Other);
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

BS_TEST(FBSHeroClothRealClipsTest, "BestSlayer.HeroCloth.VraisClips")
{
	for (const TCHAR* Id : ClothHeroes)
	{
		for (const double Rate : {30.0, 60.0, 144.0})
		{
			FClothPlay Play(Id);
			BS_TRUE("le vrai modèle a son étoffe", Play.Cloth.IsActive());
			Play.Go(TEXT("repos"), 0.5, Rate, 0.0);
			Play.Go(TEXT("course"), 1.2, Rate, 7.0);
			Play.Go(TEXT("dash"), 0.2, Rate, 20.0);
			Play.Go(TEXT("course"), 0.6, Rate, -4.5);
			Play.Go(TEXT("coup"), 0.75, Rate, 2.0);
			Play.Go(TEXT("choc"), 0.7, Rate, -7.0);
			Play.Go(TEXT("course"), 0.6, Rate, 7.0, 300.0);
			BS_TRUE("dans les vrais gestes, l'étoffe n'entre pas dans le corps (5 mm au plus)", Play.Deepest < 0.005);
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothHeavyRunTest, "BestSlayer.HeroCloth.CourseLourde")
{
	// Laine lourde du Fantassin : elle traîne derrière lui, elle ne bat pas d'un côté à l'autre et ne remonte pas en ceinture
	FClothPlay Play(TEXT("fantassin"));
	Play.Go(TEXT("repos"), 0.6, 60.0, 0.0);
	Play.Go(TEXT("course"), 1.0, 60.0, 7.0);
	Play.Watch();
	Play.Go(TEXT("course"), 1.6, 60.0, 7.0);
	BS_TRUE("moins de 20 cm d'un côté à l'autre", Play.Widest() < 0.20);
	BS_TRUE("ourlet sous le bassin", Play.HemSum / Play.HemCount < 0.0);
	double Back = 0.0;
	for (const FVector& Tip : Play.Tips()) { Back = FMath::Min(Back, Tip.Y); }
	BS_TRUE("elle traîne derrière", Back < -0.35);
	BS_PASS;
}

BS_TEST(FBSHeroClothWideTest, "BestSlayer.HeroCloth.LargeurDeLaCape")
{
	// Vue de dos en permanence : dans la foulée, la cape du Fantassin garde sa largeur au lieu de se tasser sous l'épaule
	FClothPlay Play(TEXT("fantassin"));
	Play.Go(TEXT("repos"), 0.6, 60.0, 0.0);
	Play.Go(TEXT("course"), 1.0, 60.0, 7.0);
	double Narrowest = 1.0;
	for (int32 F = 0; F < 60; ++F)
	{
		Play.Go(TEXT("course"), 1.0 / 60.0, 60.0, 7.0);
		double Left = -1.0, Right = 1.0;
		for (const FVector& Tip : Play.Tips()) { Left = FMath::Max(Left, Tip.X); Right = FMath::Min(Right, Tip.X); }
		Narrowest = FMath::Min(Narrowest, Left - Right);
	}
	// Les bouts d'os sont en retrait des bords du tissu ; coupe au repos : 27 cm d'un bout à l'autre, `fan` l'ouvre à la course
	BS_TRUE("27 cm au moins entre les bouts des deux bords", Narrowest > 0.27);
	BS_PASS;
}

BS_TEST(FBSHeroClothRightSideOutTest, "BestSlayer.HeroCloth.JamaisRetournee")
{
	// Revers, coup final et frappe montante font tournoyer le buste : la cape du Fantassin reste dans son dos, endroit dehors.
	// Angle entre la toile (chaînes c et g) et le dos, contre celui de la coupe : 90°, elle passe de profil ; 180°, elle est
	// retournée devant lui. 105° au plus, un éclair au départ du coup.
	for (const double Rate : {30.0, 60.0, 144.0})
	{
		FClothPlay Play(TEXT("fantassin"));
		const int32 Chest = Play.Skeleton.Find(TEXT("mixamorig_Spine2"));
		const auto Outward = [](const FVector& C2, const FVector& G2, const FVector& C4) { return FVector::CrossProduct(G2 - C2, C4 - C2).GetSafeNormal(); };
		const auto Bone = [&Play](const TCHAR* Name) { return Play.Skeleton.Global(Play.Skeleton.Rest, Play.Skeleton.Find(Name)).Pos; };
		const FVector Cut = Play.Skeleton.Global(Play.Skeleton.Rest, Chest).Rot.Inverse().Rotate(Outward(Bone(TEXT("cape_c_2")), Bone(TEXT("cape_g_2")), Bone(TEXT("cape_c_4"))));
		double Least = 1.0;
		const auto Look = [&]
		{
			// Cinq points par chaîne, dans l'ordre d, c, m, g, e
			const TArray<FVector> P = Play.Cloth.Points();
			const FVector Back = Play.World.Child(Play.Skeleton.Global(Play.Pose, Chest)).Rot.Rotate(Cut);
			Least = FMath::Min(Least, FVector::DotProduct(Outward(P[6], P[16], P[8]), Back));
		};
		Play.Go(TEXT("repos"), 0.6, Rate, 0.0);
		Play.Go(TEXT("revers"), 0.42, Rate, 1.5, 0.0, Look);
		Play.Go(TEXT("coup"), 0.75, Rate, 2.5, 0.0, Look);
		Play.Go(TEXT("repos"), 0.5, Rate, 0.0, 0.0, Look);
		Play.Go(TEXT("montee"), 0.75, Rate, 4.0, 0.0, Look);
		Play.Go(TEXT("repos"), 0.5, Rate, 0.0, 0.0, Look);
		BS_TRUE("la toile ne passe jamais devant le héros", Least > -0.26);
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothArmTest, "BestSlayer.HeroCloth.CapeDerriereLeBras")
{
	// Vu de dos, la cape du Fantassin recouvre son bras gauche : aucun point ne passe devant lui, sinon le bras la traverse et
	// elle reste de l'autre côté jusqu'au geste suivant. « Devant » se lit sur le buste, près du bras (6 cm de part et d'autre).
	const TCHAR* const Limb[3] = {TEXT("mixamorig_LeftArm"), TEXT("mixamorig_LeftForeArm"), TEXT("mixamorig_LeftHand")};
	for (const double Rate : {30.0, 60.0, 144.0})
	{
		FClothPlay Play(TEXT("fantassin"));
		const int32 Chest = Play.Skeleton.Find(TEXT("mixamorig_Spine2"));
		const FBSPoseQuat Upright = Play.Skeleton.Global(Play.Skeleton.Rest, Chest).Rot.Inverse();
		const int32 Row = Play.Config.Sheets[0].Chains[0].Bones.Num() + 1;
		const int32 CapePoints = Play.Config.Sheets[0].Chains.Num() * Row;
		int32 Frames = 0, Through = 0;
		const auto Look = [&]
		{
			const auto At = [&Play](int32 Bone) { return Play.World.Child(Play.Skeleton.Global(Play.Pose, Bone)); };
			const FVector Ahead = (At(Chest).Rot * Upright).Rotate(FVector(0.0, 1.0, 0.0));
			const TArray<FVector> P = Play.Cloth.Points();
			bool bThrough = false;
			for (int32 L = 0; L < 2; ++L)
			{
				const FVector A = At(Play.Skeleton.Find(Limb[L])).Pos;
				const FVector Axis = At(Play.Skeleton.Find(Limb[L + 1])).Pos - A;
				const FVector Flat = Axis - Ahead * FVector::DotProduct(Axis, Ahead);
				for (int32 I = 0; I < CapePoints; ++I)
				{
					if (I % Row == 0) { continue; } // l'attache, cousue sous l'épaulière
					const FVector D = P[I] - A;
					const FVector Spot = D - Ahead * FVector::DotProduct(D, Ahead);
					const double T = FMath::Clamp(FVector::DotProduct(Spot, Flat) / FMath::Max(Flat.SizeSquared(), 1e-9), 0.0, 1.0);
					const double Before = FVector::DotProduct(D - Axis * T, Ahead);
					bThrough = bThrough || ((Spot - Flat * T).Size() < 0.06 && Before > 0.0 && Before < 0.4);
				}
			}
			++Frames;
			Through += bThrough ? 1 : 0;
		};
		Play.Go(TEXT("repos"), 0.6, Rate, 0.0);
		Play.Go(TEXT("course"), 1.0, Rate, 7.0, 0.0, Look);
		Play.Go(TEXT("dash"), 0.2, Rate, 20.0, 0.0, Look);
		Play.Go(TEXT("repos"), 0.5, Rate, 0.0, 0.0, Look);
		Play.Go(TEXT("revers"), 0.42, Rate, 1.5, 0.0, Look);
		Play.Go(TEXT("coup"), 0.75, Rate, 2.5, 0.0, Look);
		Play.Go(TEXT("repos"), 0.5, Rate, 0.0, 0.0, Look);
		Play.Go(TEXT("montee"), 0.75, Rate, 4.0, 0.0, Look);
		Play.Go(TEXT("repos"), 0.5, Rate, 0.0, 0.0, Look);
		BS_TRUE("le bras ne traverse pas la cape (3 % des images au plus)", Through * 100 <= Frames * 3);
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothFrontTest, "BestSlayer.HeroCloth.PanDeDevantVivant")
{
	// Le pan court du Fantassin est une toile, pas une plaque collée au torse : à la course il bouge, vu du buste
	FClothPlay Play(TEXT("fantassin"));
	const int32 Chest = Play.Skeleton.Find(TEXT("mixamorig_Spine2"));
	Play.Go(TEXT("course"), 1.0, 60.0, 7.0);
	FVector Low(9.0, 9.0, 9.0), High(-9.0, -9.0, -9.0);
	Play.Go(TEXT("course"), 1.0, 60.0, 7.0, 0.0, [&]
	{
		const FBSPoseBone At = Play.World.Child(Play.Skeleton.Global(Play.Pose, Chest));
		const FVector D = At.Rot.Inverse().Rotate(Play.Cloth.Points().Last() - At.Pos);
		Low = FVector(FMath::Min(Low.X, D.X), FMath::Min(Low.Y, D.Y), FMath::Min(Low.Z, D.Z));
		High = FVector(FMath::Max(High.X, D.X), FMath::Max(High.Y, D.Y), FMath::Max(High.Z, D.Z));
	});
	BS_TRUE("le bas du pan bouge d'au moins 3 cm", (High - Low).Size() > 0.03);
	BS_PASS;
}

BS_TEST(FBSHeroClothFaceTest, "BestSlayer.HeroCloth.FaceDeLaToile")
{
	// Chaque os de la cape présente la même face que la toile autour de lui : de travers, la doublure perce et fait des trous noirs
	FClothPlay Play(TEXT("fantassin"));
	const TArray<FBSClothChain>& Cape = Play.Config.Sheets[0].Chains;
	const int32 Row = Cape[0].Bones.Num() + 1;
	int32 Seen = 0, Wrong = 0;
	const auto Look = [&]
	{
		const TArray<FVector> P = Play.Cloth.Points();
		for (int32 C = 1; C + 1 < Cape.Num(); ++C)
		{
			for (int32 J = 1; J + 1 < Row; ++J)
			{
				const auto Tip = [&](int32 Chain) { return Play.Skeleton.Global(Play.Skeleton.Rest, Play.Skeleton.Find(Cape[Chain].Bones[J])).Pos; };
				const int32 Bone = Play.Skeleton.Find(Cape[C].Bones[J]);
				const FBSPoseBone Stand = Play.Skeleton.Global(Play.Skeleton.Rest, Bone);
				const FVector Down = Stand.Pos - Play.Skeleton.Global(Play.Skeleton.Rest, Play.Skeleton.Find(Cape[C].Bones[J - 1])).Pos;
				const FVector Face = Stand.Rot.Inverse().Rotate(FVector::CrossProduct(Down, Tip(C + 1) - Tip(C - 1)).GetSafeNormal());
				const int32 I = C * Row + J;
				const FVector Cloth = FVector::CrossProduct(P[I + 1] - P[I], P[I + Row + 1] - P[I - Row + 1]).GetSafeNormal();
				const FVector Shown = Play.World.Child(Play.Skeleton.Global(Play.Pose, Bone)).Rot.Rotate(Face);
				++Seen;
				Wrong += FVector::DotProduct(Cloth, Shown) < 0.5 ? 1 : 0; // plus de 60 degrés d'écart
			}
		}
	};
	Play.Go(TEXT("course"), 0.8, 60.0, 7.0);
	for (const TCHAR* Clip : {TEXT("course"), TEXT("repos"), TEXT("revers"), TEXT("coup"), TEXT("montee"), TEXT("repos")}) { Play.Go(Clip, 0.6, 60.0, 1.5, 0.0, Look); }
	BS_TRUE("les os suivent la face de la toile (3 % de travers au plus)", Wrong * 100 <= Seen * 3);
	BS_PASS;
}

BS_TEST(FBSHeroClothTipSpeedTest, "BestSlayer.HeroCloth.PasDeSautDePointe")
{
	// Chemin le plus long d'un bout, vu du héros, d'une image à la suivante, dans les vrais gestes
	const auto Leap = [](const TCHAR* Id, double Rate, const TArray<FClothMove>& Moves)
	{
		FClothPlay Play(Id);
		Play.Go(TEXT("repos"), 0.6, Rate, 0.0);
		TArray<FVector> Was = Play.Tips();
		double Most = 0.0;
		for (const FClothMove& Move : Moves)
		{
			Play.Go(Move.Clip, Move.Seconds, Rate, Move.AheadMs, 0.0, [&Play, &Was, &Most]
			{
				const TArray<FVector> Now = Play.Tips();
				for (int32 I = 0; I < Now.Num(); ++I) { Most = FMath::Max(Most, (Now[I] - Was[I]).Size()); }
				Was = Now;
			});
		}
		return Most;
	};
	for (const TCHAR* Id : ClothHeroes)
	{
		BS_TRUE("coup final : 25 cm au plus par image", Leap(Id, 60.0, {{TEXT("coup"), 0.75, 2.5}, {TEXT("repos"), 0.4, 0.0}}) < 0.25);
		BS_TRUE("dash et arrêt : 25 cm au plus par image", Leap(Id, 60.0, {{TEXT("course"), 0.4, 7.0}, {TEXT("dash"), 0.2, 20.0}, {TEXT("repos"), 0.4, 0.0}}) < 0.25);
		BS_TRUE("à 30 images/s : la même allure", Leap(Id, 30.0, {{TEXT("coup"), 0.75, 2.5}, {TEXT("repos"), 0.4, 0.0}}) < 0.5);
	}
	BS_TRUE("la robe de Sévère part en course sans bond", Leap(TEXT("severe"), 60.0, {{TEXT("course"), 0.8, 6.5}}) < 0.14);
	BS_PASS;
}

BS_TEST(FBSHeroClothWindWatchTest, "BestSlayer.HeroCloth.VentReluApresLArene")
{
	FBSWindWatch Hub, Match;
	BS_TRUE("tout de suite", Hub.Due(0.016f) && Match.Due(0.016f));
	BS_FALSE("puis pas à chaque image", Match.Due(0.016f));
	BS_TRUE("une seconde après, l'arène a pu être posée", Match.Due(1.f));
	Match.Found();
	BS_FALSE("trouvée : plus jamais", Match.Due(10.f));
	int32 Reads = 1;
	for (int32 I = 0; I < 1000; ++I) { Reads += Hub.Due(0.5f) ? 1 : 0; }
	BS_EQ("au hub, sans arène, elle cesse de chercher", Reads, 8);
	BS_PASS;
}

BS_TEST(FBSHeroClothTurnTest, "BestSlayer.HeroCloth.Virage")
{
	for (const TCHAR* Id : ClothHeroes)
	{
		FClothPlay Play(Id);
		Play.Go(TEXT("course"), 1.0, 60.0, 7.0);
		for (int32 Quarter = 0; Quarter < 8; ++Quarter)
		{
			Play.Go(TEXT("course"), 0.1, 60.0, 7.0, 300.0);
			// Toute la chaîne tient dans ses bornes : aucun os à l'horizontale
			const TArray<FVector> P = Play.Cloth.Points();
			int32 At = 0;
			for (const FBSClothSheet& Sheet : Play.Config.Sheets)
			{
				for (const FBSClothChain& Chain : Sheet.Chains)
				{
					const FVector Whole = (P[At + Chain.Bones.Num()] - P[At]).GetSafeNormal();
					const FVector Cut = Chain.Points.Last() - Chain.Points[0];
					if (Cut.GetSafeNormal().Z < -0.8) { BS_TRUE("elle pend, même en virage serré", Whole.Z < -0.3); }
					At += Chain.Bones.Num() + 1;
				}
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothFirstFrameTest, "BestSlayer.HeroCloth.DejaEnPlace")
{
	for (const TCHAR* Id : ClothHeroes)
	{
		// Première image, puis réapparition : l'étoffe est déjà tombée, on ne la voit pas se déplier
		FClothPlay Play(Id);
		for (int32 Life = 0; Life < 2; ++Life)
		{
			Play.World.Pos = Play.World.Pos + FVector(12.0, 0.0, 0.0);
			Play.From.Reset(); // il réapparaît debout, sans fondu depuis sa dernière pose : seule l'étoffe est jugée
			Play.Go(TEXT("repos"), 1.0 / 60.0, 60.0, 0.0);
			const TArray<FVector> First = Play.Tips();
			Play.Go(TEXT("repos"), 0.25, 60.0, 0.0);
			const TArray<FVector> Later = Play.Tips();
			for (int32 I = 0; I < First.Num(); ++I) { BS_TRUE("elle ne tombe pas sous les yeux du joueur : moins de 5 cm en un quart de seconde", (First[I] - Later[I]).Size() < 0.05); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroClothJumpFloorTest, "BestSlayer.HeroCloth.SolAuSommetDuSaut")
{
	// Au sommet du saut le héros ne monte plus ni ne descend : le sol reste en bas, pas sous ses pieds
	FClothRun Run(TEXT("severe"));
	Run.Wind = FBSClothWind();
	Run.Go(1.0, 60.0, ClothStill);
	Run.bGrounded = false;
	Run.Go(0.3, 60.0, FVector(0.0, 0.0, 5.0));
	FClothRun Told = Run;
	Told.bGrounded = true;
	// Le temps que la robe, plus souple, finisse de battre
	Run.Go(1.6, 60.0, ClothStill);
	Told.Go(1.6, 60.0, ClothStill);
	double Lowest = 1.0;
	for (const FVector& P : Run.Cloth.Points()) { Lowest = FMath::Min(Lowest, P.Z - Run.World.Pos.Z); }
	double Held = 1.0;
	for (const FVector& P : Told.Cloth.Points()) { Held = FMath::Min(Held, P.Z - Told.World.Pos.Z); }
	BS_TRUE("posé au sol, l'ourlet s'y arrête", Held > -1e-6);
	BS_TRUE("en l'air, il pend plus bas que les pieds", Lowest < Held - 0.01);
	BS_PASS;
}

#endif
