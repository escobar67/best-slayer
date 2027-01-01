#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSHeroTestData.h"
#include "Hero/Control/BSHeroCape.h"
#include "Hero/Control/BSHeroEntranceRules.h"
#include "Hero/Control/BSHeroPoseMath.h"
#include "Hero/Control/BSHeroShot.h"

// Entrées en scène, plans de caméra, poses et cape (GDD feedback-et-juice R-F8, ADR-0017). Attentes reprises des tests
// GdUnit : pose_builder_test, entrance_rules_test, shot_rules_test, fantassin_cape_test, fantassin_bras_sous_cape_test.

namespace
{
	const TCHAR* const SeqHeroes[4] = {TEXT("heroes/fantassin.json"), TEXT("heroes/severe.json"), TEXT("heroes/demain_9.json"), TEXT("heroes/breche.json")};
	constexpr float SeqDt = 1.f / 60.f;

	/** Squelette d'essai dans le repère des maillages Unreal : devant +Y, droite −X, haut +Z, 100 unités par mètre. */
	FBSPoseSkeleton SeqSkeleton()
	{
		FBSPoseSkeleton S;
		const auto Put = [&S](const TCHAR* Name, int32 Parent, const FVector& Pos)
		{
			S.Names.Add(FString(TEXT("mixamorig_")) + Name);
			S.Parents.Add(Parent);
			FBSPoseBone B;
			B.Pos = Pos;
			S.Rest.Add(B);
			return S.Names.Num() - 1;
		};
		const int32 Hips = Put(TEXT("Hips"), -1, FVector(0.0, 0.0, 95.0));
		const int32 Spine = Put(TEXT("Spine"), Hips, FVector(0.0, 0.0, 15.0));
		const int32 Spine2 = Put(TEXT("Spine2"), Spine, FVector(0.0, 0.0, 25.0));
		Put(TEXT("Head"), Spine2, FVector(0.0, 0.0, 25.0));
		for (const bool bLeft : {true, false})
		{
			const double X = bLeft ? 1.0 : -1.0;
			const int32 Up = Put(bLeft ? TEXT("LeftUpLeg") : TEXT("RightUpLeg"), Hips, FVector(10.0 * X, 0.0, -5.0));
			const int32 Leg = Put(bLeft ? TEXT("LeftLeg") : TEXT("RightLeg"), Up, FVector(0.0, 0.0, -42.0));
			Put(bLeft ? TEXT("LeftFoot") : TEXT("RightFoot"), Leg, FVector(0.0, 0.0, -40.0));
			const int32 Arm = Put(bLeft ? TEXT("LeftArm") : TEXT("RightArm"), Spine2, FVector(18.0 * X, 0.0, 10.0));
			const int32 Fore = Put(bLeft ? TEXT("LeftForeArm") : TEXT("RightForeArm"), Arm, FVector(0.0, 0.0, -28.0));
			Put(bLeft ? TEXT("LeftHand") : TEXT("RightHand"), Fore, FVector(0.0, 0.0, -26.0));
		}
		for (const TCHAR* Chain : {TEXT("d"), TEXT("m"), TEXT("g")})
		{
			int32 Parent = Hips;
			for (int32 I = 1; I <= 4; ++I)
			{
				S.Names.Add(FString(TEXT("cape_")) + Chain + TEXT("_") + FString::FromInt(I));
				S.Parents.Add(Parent);
				FBSPoseBone B;
				B.Pos = I == 1 ? FVector(*Chain == TEXT('d') ? -12.0 : *Chain == TEXT('g') ? 12.0 : 0.0, -22.0, 10.0) : FVector(0.0, 0.0, -22.0);
				S.Rest.Add(B);
				Parent = S.Names.Num() - 1;
			}
		}
		return S;
	}

	bool SeqNoClip(const FString&, float, TArray<FBSPoseBone>&)
	{
		return false;
	}

	FBSHeroShotConfig SeqShots(const TCHAR* Hero)
	{
		FBSFlatJson Json, Feedback;
		BSHeroTestData::Load(Hero, Json);
		BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
		FBSHeroShotConfig Out;
		Out.Load(Json, Feedback);
		return Out;
	}

	float SeqNoWall(const FVector&, const FVector&)
	{
		return -1.f;
	}

	FBSHeroShotInput SeqInput()
	{
		FBSHeroShotInput In;
		In.GameView.PosM = FVector(-3.9, 1.1, 2.3);
		In.GameView.Rot = FBSHeroShotRules::Look(In.GameView.PosM, FVector(10.0, 1.1, 0.0), 0.f);
		In.GameValues.Dist = 3.9f;
		In.GameValues.AimSide = 1.1f;
		return In;
	}
}

BS_TEST(FBSHeroPoseQuatTest, "BestSlayer.HeroSequence.Rotations")
{
	const FVector X(1.0, 0.0, 0.0), Y(0.0, 1.0, 0.0), Z(0.0, 0.0, 1.0);
	const double Half = 3.14159265358979 / 2.0;
	BS_NEAR("quart de tour autour de Z", (FBSPoseQuat::AroundAxis(Z, Half).Rotate(X) - Y).Size(), 0.0, 1e-6);
	const FBSPoseQuat AB = FBSPoseQuat::AroundAxis(X, Half) * FBSPoseQuat::AroundAxis(Z, Half);
	BS_NEAR("A * B applique B puis A", (AB.Rotate(X) - Z).Size(), 0.0, 1e-6);
	for (const FVector& Dir : {FVector(1.0, 2.0, -1.0), FVector(-1.0, 0.0, 0.0), FVector(-3.0, 0.1, 0.5), FVector(0.0, -1.0, 0.9)})
	{
		const FBSPoseQuat Q = FBSPoseQuat::LookAlong(Dir, Z);
		BS_NEAR("l'axe X suit la direction", (Q.Rotate(X) - Dir.GetSafeNormal()).Size(), 0.0, 1e-5);
		BS_NEAR("horizon droit", Q.Rotate(Y).Z, 0.0, 1e-5);
		BS_TRUE("tête en haut", Q.Rotate(Z).Z > 0.0);
	}
	BS_NEAR("demi-tour", (FBSPoseQuat::Arc(X, X * -1.0).Rotate(X) + X).Size(), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSHeroPoseBuilderTest, "BestSlayer.HeroSequence.PosesParCibles")
{
	const FBSPoseSkeleton S = SeqSkeleton();
	const FBSPoseFrame Frame;
	FBSPoseBuilder B(S, S.Rest);
	const FVector Foot = Frame.Metres(FVector(-0.2, 0.3, 0.3));
	B.Reach(TEXT("LeftUpLeg"), TEXT("LeftLeg"), TEXT("LeftFoot"), Foot, Frame.Dir(FVector(0.0, 0.0, 1.0)));
	BS_NEAR("le pied touche sa cible", (B.Position(TEXT("LeftFoot")) - Foot).Size(), 0.0, 0.2);
	BS_TRUE("le genou plie vers l'avant", FVector::DotProduct(B.Position(TEXT("LeftLeg")), Frame.Forward) > 15.0);
	BS_NEAR("longueur de cuisse gardée", (B.Position(TEXT("LeftLeg")) - B.Position(TEXT("LeftUpLeg"))).Size(), 42.0, 0.01);
	BS_TRUE("la gauche du modèle est à gauche", FVector::DotProduct(B.Position(TEXT("LeftUpLeg")), Frame.Right) < 0.0);
	B.Aim(TEXT("RightArm"), TEXT("RightForeArm"), Frame.Dir(FVector(1.0, 0.0, 0.0)));
	const FVector Arm = B.Position(TEXT("RightForeArm")) - B.Position(TEXT("RightArm"));
	BS_NEAR("bras tendu à droite", FVector::DotProduct(Arm, Frame.Right), 28.0, 0.01);
	const TArray<FBSPoseBone> Kept = B.GetLocals();
	B.Turn(TEXT("Queue"), Frame.Up, 1.0);
	BS_NEAR("os absent : rien ne bouge", (B.GetLocals()[0].Pos - Kept[0].Pos).Size(), 0.0, 1e-9);
	BS_PASS;
}

// Sens des opérations « turn » des données : pitch > 0 vers l'avant, roll > 0 vers la droite, yaw > 0 vers la gauche.
BS_TEST(FBSHeroPoseTurnTest, "BestSlayer.HeroSequence.SensDesPenches")
{
	FBSFlatJson Json;
	const TCHAR* const Axes[3] = {TEXT("pitch"), TEXT("roll"), TEXT("yaw")};
	for (int32 I = 0; I < 3; ++I)
	{
		const FString Pose = FString(TEXT("entrance.poses.p")) + FString::FromInt(I) + TEXT(".ops.0.");
		Json.AddText(Pose + TEXT("op"), TEXT("turn"));
		Json.AddText(Pose + TEXT("bone"), TEXT("Spine"));
		Json.AddText(Pose + TEXT("axis"), Axes[I]);
		Json.AddNumber(Pose + TEXT("deg"), 30.f);
		const FString Key = FString(TEXT("entrance.arrival.keys.")) + FString::FromInt(I);
		Json.AddNumber(Key + TEXT(".t"), static_cast<float>(I));
		Json.AddText(Key + TEXT(".pose"), FString(TEXT("p")) + FString::FromInt(I));
	}
	FBSHeroEntranceConfig Config;
	BS_TRUE("bloc lu", Config.Load(Json));
	FBSHeroSequencePose Seq;
	const FBSPoseSkeleton S = SeqSkeleton();
	const FBSPoseFrame Frame;
	Seq.Reset(S, Frame);
	const int32 Head = S.Find(TEXT("Head"));
	const int32 Arm = S.Find(TEXT("RightArm"));
	const FVector RestHead = S.Global(S.Rest, Head).Pos;
	const auto At = [&](float T, int32 Bone) { return S.Global(Seq.At(Config, EBSHeroPhase::Arrival, T, SeqNoClip), Bone).Pos; };
	BS_TRUE("pitch : la tête part vers l'avant", FVector::DotProduct(At(0.f, Head) - RestHead, Frame.Forward) > 10.0);
	BS_TRUE("roll : la tête part vers la droite", FVector::DotProduct(At(1.f, Head) - RestHead, Frame.Right) > 10.0);
	BS_TRUE("yaw à gauche : l'épaule droite avance", FVector::DotProduct(At(2.f, Arm), Frame.Forward) > 5.0);
	BS_PASS;
}

BS_TEST(FBSHeroEntranceTracksTest, "BestSlayer.HeroSequence.Courbes")
{
	BS_NEAR("in", FBSHeroEntranceRules::Curve(EBSHeroEase::In, 0.5f), 0.25, 1e-6);
	BS_NEAR("out", FBSHeroEntranceRules::Curve(EBSHeroEase::Out, 0.5f), 0.75, 1e-6);
	BS_NEAR("inout", FBSHeroEntranceRules::Curve(EBSHeroEase::InOut, 0.5f), 0.5, 1e-6);
	BS_NEAR("snap", FBSHeroEntranceRules::Curve(EBSHeroEase::Snap, 0.5f), 0.9375, 1e-6);
	TArray<FBSHeroTrackKey> Keys;
	for (const float T : {0.f, 1.f, 2.f})
	{
		FBSHeroTrackKey& K = Keys.AddDefaulted_GetRef();
		K.T = T;
		if (T != 1.f) { K.Set(EBSHeroTrack::Up, 4.f - T); } else { K.Set(EBSHeroTrack::Back, 9.f); }
	}
	BS_NEAR("clé sans le champ ignorée", FBSHeroEntranceRules::Track(Keys, 1.f, EBSHeroTrack::Up, 0.f), 3.0, 1e-6);
	BS_NEAR("tenue après la fin", FBSHeroEntranceRules::Track(Keys, 9.f, EBSHeroTrack::Up, 0.f), 2.0, 1e-6);
	BS_NEAR("champ absent : défaut", FBSHeroEntranceRules::Track(Keys, 1.f, EBSHeroTrack::Drop, 7.f), 7.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSHeroEntrancePackTest, "BestSlayer.HeroSequence.MortDuPackSansRetouche")
{
	FBSFlatJson Json;
	BS_TRUE("données lues", BSHeroTestData::Load(SeqHeroes[1], Json));
	FBSHeroEntranceConfig C;
	BS_TRUE("bloc entrance", C.Load(Json));
	const int32 Before = C.Get(EBSHeroPhase::Death)->Keys.Num();
	const int32 Arrival = C.Get(EBSHeroPhase::Arrival)->Keys.Num();
	C.UsePack(Json);
	const FBSHeroPhaseData* Death = C.Get(EBSHeroPhase::Death);
	BS_TRUE("mort du modèle remplacée", Before > 2 && Death->Keys.Num() == 2);
	BS_TRUE("le clip du pack se joue jusqu'au bout", Death->Keys[1].Clip == TEXT("banque__Death01") && Death->Keys[1].To >= 1.f);
	for (const FBSHeroPoseKey& K : Death->Keys) { BS_TRUE("aucune retouche", !C.Poses.IsValidIndex(K.Pose) || C.Poses[K.Pose].Ops.Num() == 0); }
	const FBSHeroPhaseData* Back = C.Get(EBSHeroPhase::Revive);
	BS_TRUE("relève finit au repos", C.Poses.IsValidIndex(Back->Keys.Last().Pose) && C.Poses[Back->Keys.Last().Pose].Name == TEXT("idle"));
	BS_TRUE("arrivée inchangée", C.Get(EBSHeroPhase::Arrival)->Keys.Num() == Arrival);
	BS_PASS;
}

BS_TEST(FBSHeroEntranceDataTest, "BestSlayer.HeroSequence.QuatreHerosComplets")
{
	for (const TCHAR* Hero : SeqHeroes)
	{
		FBSFlatJson Json, Feedback;
		BS_TRUE("données lues", BSHeroTestData::Load(Hero, Json));
		FBSHeroEntranceConfig C;
		BS_TRUE("bloc entrance", C.Load(Json));
		for (int32 I = 0; I < 4; ++I)
		{
			const FBSHeroPhaseData* P = C.Get(static_cast<EBSHeroPhase>(I));
			BS_TRUE("phase présente", P != nullptr);
			if (!P) { BS_PASS; }
			BS_TRUE("au moins deux poses", P->Keys.Num() >= 2);
			for (int32 K = 1; K < P->Keys.Num(); ++K) { BS_TRUE("temps croissants", P->Keys[K].T >= P->Keys[K - 1].T); }
			BS_TRUE("un effet au moins", P->Fx.Num() > 0);
			for (const FBSHeroPoseKey& K : P->Keys) { BS_TRUE("pose connue ou clip", C.Poses.IsValidIndex(K.Pose) || !K.Clip.IsEmpty()); }
			BS_NEAR("le corps finit à sa place", FBSHeroEntranceRules::Track(P->Offset, 99.f, EBSHeroTrack::Up, 0.f), 0.0, 1e-6);
			BS_NEAR("sans recul", FBSHeroEntranceRules::Track(P->Offset, 99.f, EBSHeroTrack::Back, 0.f), 0.0, 1e-6);
			if (static_cast<EBSHeroPhase>(I) != EBSHeroPhase::Death)
			{
				const int32 Last = P->Keys[P->Keys.Num() - 1].Pose;
				BS_TRUE("finit debout au repos", C.Poses.IsValidIndex(Last) && C.Poses[Last].Name == TEXT("idle"));
			}
		}
		const float Arrival = C.Get(EBSHeroPhase::Arrival)->DurationS();
		BS_TRUE("arrivée de 1,6 à 3 s", Arrival >= 1.6f && Arrival <= 3.f);
		BS_TRUE("verrou tenu dans l'arrivée", C.Get(EBSHeroPhase::Arrival)->LockS <= Arrival && C.Get(EBSHeroPhase::Arrival)->LockS > 0.f);
		BS_TRUE("réapparition plus courte", C.Get(EBSHeroPhase::Respawn)->DurationS() < Arrival);
		BS_EQ("mort sans décalage", C.Get(EBSHeroPhase::Death)->Offset.Num(), 0);
		BS_TRUE("clips cités", C.ClipNames().Num() >= 2);
	}
	BS_PASS;
}

// Chaque pose clé des quatre héros reste un corps possible : os de longueur constante, rien d'aplati ni de non fini.
BS_TEST(FBSHeroSequencePoseTest, "BestSlayer.HeroSequence.CorpsJamaisDeforme")
{
	const FBSPoseSkeleton S = SeqSkeleton();
	const int32 Knee = S.Find(TEXT("LeftLeg"));
	const int32 Hips = S.Find(TEXT("Hips"));
	const auto Clip = [&S, Hips](const FString&, float At, TArray<FBSPoseBone>& Out)
	{
		Out = S.Rest;
		Out[Hips].Pos = Out[Hips].Pos + FVector(0.0, 80.0 * At, -40.0 * At);
		return true;
	};
	for (const TCHAR* Hero : SeqHeroes)
	{
		FBSFlatJson Json;
		BSHeroTestData::Load(Hero, Json);
		FBSHeroEntranceConfig C;
		C.Load(Json);
		FBSHeroSequencePose Seq;
		Seq.Reset(S, FBSPoseFrame());
		for (int32 I = 0; I < 4; ++I)
		{
			const EBSHeroPhase Phase = static_cast<EBSHeroPhase>(I);
			const float Length = C.Get(Phase)->DurationS();
			for (float T = 0.f; T <= Length; T += 1.f / 30.f)
			{
				const TArray<FBSPoseBone> P = Seq.At(C, Phase, T, Clip);
				const double Thigh = P[Knee].Pos.Size();
				if (!(Thigh > 41.9 && Thigh < 42.1)) { BS_TRUE("cuisse de longueur constante", false); }
				const FBSPoseQuat& Q = P[Knee].Rot;
				if (!(FMath::Abs(static_cast<float>(Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W) - 1.f) < 0.001f)) { BS_TRUE("rotation valide", false); }
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSHeroEntrancePlayerTest, "BestSlayer.HeroSequence.Deroule")
{
	FBSFlatJson Json, Feedback;
	BSHeroTestData::Load(TEXT("heroes/fantassin.json"), Json);
	BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
	FBSHeroEntranceConfig C;
	C.Load(Json);
	FBSHeroEntrancePlayer P;
	P.Setup(C, Feedback);
	BS_TRUE("arrivée lancée", P.Play(EBSHeroPhase::Arrival, true));
	for (int32 I = 0; I < 30; ++I) { P.TickLock(false); P.Tick(SeqDt, true, false); }
	BS_TRUE("retenue derrière l'écran de chargement", P.IsWaiting() && P.GetTimeS() == 0.f);
	BS_NEAR("verrou entier", P.LockRemainingS(), 1.85, 0.001);
	BS_TRUE("en l'air", P.BodyOffsetM().Y > 4.0);
	P.Tick(0.f, false, false);
	BS_FALSE("l'écran s'efface : l'arrivée part", P.IsWaiting());
	int32 Ticks = 0;
	int32 Slams = 0;
	while (P.IsLocked() && Ticks < 600)
	{
		P.TickLock(false);
		P.Tick(SeqDt, false, false);
		for (const FString& Fx : P.TakeFx()) { Slams += Fx == TEXT("slam") ? 1 : 0; }
		++Ticks;
	}
	BS_EQ("commandes rendues au pas prévu", Ticks, 111);
	BS_EQ("un seul impact", Slams, 1);
	BS_NEAR("au sol", P.BodyOffsetM().Y, 0.0, 1e-6);
	P.Tick(SeqDt, false, true);
	BS_FALSE("bouger rend la main", P.IsPlaying());

	P.Play(EBSHeroPhase::Arrival, false);
	for (int32 I = 0; I < 20; ++I) { P.TickLock(true); P.Tick(SeqDt, false, false); }
	BS_TRUE("pas de saut avant une demi-seconde", P.LockRemainingS() > 1.4f);
	for (int32 I = 0; I < 11; ++I) { P.TickLock(true); P.Tick(SeqDt, false, false); }
	BS_NEAR("passée : verrou ramené à 0,3 s", P.LockRemainingS(), 0.3, 0.02);
	Ticks = 0;
	while (P.IsLocked()) { P.TickLock(false); P.Tick(SeqDt, false, false); ++Ticks; }
	BS_FALSE("la pose finale est atteinte à temps", P.IsPlaying());

	P.Play(EBSHeroPhase::Death, false);
	for (int32 I = 0; I < 300; ++I) { P.Tick(SeqDt, false, true); }
	BS_TRUE("corps tenu à terre", P.IsHoldingDeath() && !P.IsPlaying());
	P.Play(EBSHeroPhase::Revive, false);
	BS_FALSE("relevé", P.IsHoldingDeath());

	BSHeroTestData::Load(TEXT("heroes/breche.json"), Json = FBSFlatJson());
	C.Load(Json);
	P.Setup(C, Feedback);
	float Spread = 1.f, Drop = 1.f;
	P.Play(EBSHeroPhase::Arrival, false);
	P.GetWalls(Spread, Drop);
	BS_NEAR("remparts repliés au départ", Spread, 0.0, 1e-6);
	P.Stop();
	P.GetWalls(Spread, Drop);
	BS_NEAR("en place sans séquence", Spread, 1.0, 1e-6);
	BS_NEAR("et debout", Drop, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSHeroShotGeometryTest, "BestSlayer.HeroSequence.OrbiteDeCamera")
{
	const FVector Aim(0.0, 0.0, 1.0);
	BS_NEAR("0 : derrière", (FBSHeroShotRules::Orbit(Aim, 0.f, 0.f, 0.f, 4.f) - FVector(-4.0, 0.0, 1.0)).Size(), 0.0, 0.001);
	BS_NEAR("90 : à droite", (FBSHeroShotRules::Orbit(Aim, 0.f, 90.f, 0.f, 4.f) - FVector(0.0, 4.0, 1.0)).Size(), 0.0, 0.001);
	BS_NEAR("180 : de face", (FBSHeroShotRules::Orbit(Aim, 0.f, 180.f, 0.f, 4.f) - FVector(4.0, 0.0, 1.0)).Size(), 0.0, 0.001);
	BS_NEAR("héros tourné à droite", (FBSHeroShotRules::Orbit(Aim, 90.f, 0.f, 0.f, 4.f) - FVector(0.0, -4.0, 1.0)).Size(), 0.0, 0.001);
	BS_NEAR("en hauteur", FBSHeroShotRules::Orbit(Aim, 0.f, 0.f, 30.f, 4.f).Z, 3.0, 0.001);
	const FBSPoseQuat Q = FBSHeroShotRules::Look(FVector(-4.0, 0.0, 2.0), Aim, 0.f);
	BS_NEAR("regarde la cible", (Q.Rotate(FVector(1.0, 0.0, 0.0)) - FVector(4.0, 0.0, -1.0).GetSafeNormal()).Size(), 0.0, 0.001);
	const FVector CamDir(-1.0, 0.0, 0.0);
	const FVector Ally(-2.0, 1.0, 0.0);
	const float Turn = FBSHeroShotRules::AllyClearYaw(CamDir, Ally, 120.f, 0.f);
	const FVector Moved = FBSHeroShotRules::Forward(0.f - Turn) * -1.0;
	const double Angle = FMath::RadiansToDegrees(FMath::Acos(static_cast<float>(FVector::DotProduct(Moved, Ally.GetSafeNormal()))));
	BS_NEAR("allié écarté à 120°", Angle, 120.0, 0.05);
	BS_NEAR("déjà de l'autre côté : rien", FBSHeroShotRules::AllyClearYaw(CamDir, FVector(3.0, 0.2, 0.0), 120.f, 0.f), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSHeroShotBlendTest, "BestSlayer.HeroSequence.RaccordExact")
{
	BS_NEAR("attend son tour", FBSHeroShotRules::AdvanceBlend(0.f, 0.1f, 1.f, 0.5f), 0.0, 1e-6);
	float S = 0.f;
	int32 Steps = 0;
	for (int32 Left = 30; Left > 0 && S < 1.f; --Left, ++Steps) { S = FBSHeroShotRules::AdvanceBlend(S, SeqDt, static_cast<float>(Left) / 60.f, 0.5f); }
	BS_EQ("30 pas pour 0,5 s", Steps, 30);
	BS_NEAR("vaut 1 à la fin", S, 1.0, 1e-4);
	const TArray<FBSHeroShotShake> Shake = {{0.5f, 1.4f, 0.12f}};
	const FVector2D A = FBSHeroShotRules::ShakeOffset(Shake, 0.52f, 1.f);
	BS_TRUE("secousse au choc", A.Size() > 0.1);
	BS_NEAR("moitié moins au réglage 0,5", FBSHeroShotRules::ShakeOffset(Shake, 0.52f, 0.5f).Size(), A.Size() * 0.5, 1e-5);
	BS_NEAR("éteinte ensuite", FBSHeroShotRules::ShakeOffset(Shake, 1.5f, 1.f).Size(), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSHeroShotDataTest, "BestSlayer.HeroSequence.PlansConfortables")
{
	for (const TCHAR* Hero : SeqHeroes)
	{
		const FBSHeroShotConfig C = SeqShots(Hero);
		FBSFlatJson Json;
		BSHeroTestData::Load(Hero, Json);
		FBSHeroEntranceConfig E;
		E.Load(Json);
		FBSHeroShotPlan Plan;
		BS_FALSE("désactivé : aucun plan", C.Resolve(EBSHeroPhase::Death, EBSHeroShotMode::Off, false, Plan));
		BS_TRUE("arrivée filmée", C.Resolve(EBSHeroPhase::Arrival, EBSHeroShotMode::Full, false, Plan));
		BS_TRUE("le plan couvre le verrou", Plan.LastKeyS() >= E.Get(EBSHeroPhase::Arrival)->LockS - 0.001f);
		const FBSHeroShotValues Game;
		for (int32 I = 0; I < 4; ++I)
		{
			BS_TRUE("plan présent", C.Resolve(static_cast<EBSHeroPhase>(I), EBSHeroShotMode::Full, false, Plan));
			// Vitesse moyenne de l'orbite d'une clé à la suivante (même règle que shot_rules_test.gd)
			const FBSHeroTrackKey* Prev = nullptr;
			for (const FBSHeroTrackKey& K : Plan.Keys)
			{
				if (!K.Has(EBSHeroTrack::Yaw)) { continue; }
				if (Prev) { BS_TRUE("rotation supportable", FMath::Abs(K.Get(EBSHeroTrack::Yaw) - Prev->Get(EBSHeroTrack::Yaw)) <= 260.f * (K.T - Prev->T)); }
				Prev = &K;
			}
			for (float T = 0.f; T < Plan.LastKeyS(); T += SeqDt)
			{
				const FBSHeroShotValues A = FBSHeroShotRules::Sample(Plan, T, Game);
				if (FMath::Abs(A.Roll) > 4.f) { BS_TRUE("roulis léger", false); }
				if (I == 1 && A.Elev < 0.f) { BS_TRUE("mort jamais en contre-plongée", false); }
			}
		}
		FBSHeroShotPlan Coop;
		C.Resolve(EBSHeroPhase::Death, EBSHeroShotMode::Full, false, Plan);
		C.Resolve(EBSHeroPhase::Death, EBSHeroShotMode::Full, true, Coop);
		BS_TRUE("mort plus courte en coop", Coop.LastKeyS() < Plan.LastKeyS());
		C.Resolve(EBSHeroPhase::Arrival, EBSHeroShotMode::Reduced, false, Plan);
		BS_TRUE("réduit : sans secousse, repère du joueur", Plan.Shake.Num() == 0 && Plan.bCameraFrame);
	}
	BS_PASS;
}

// L'image ne saute jamais : ni au départ, ni au raccord, ni à la remise, qui tombe sur le pas qui rend les commandes.
BS_TEST(FBSHeroSequenceCameraTest, "BestSlayer.HeroSequence.RemiseSansSaut")
{
	for (const TCHAR* Hero : SeqHeroes)
	{
		FBSFlatJson Json, Feedback;
		BSHeroTestData::Load(Hero, Json);
		BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
		FBSHeroEntranceConfig E;
		E.Load(Json);
		FBSHeroEntrancePlayer P;
		P.Setup(E, Feedback);
		FBSHeroSequenceCamera Cam;
		// Même chargement que le composant : aucun héros sans plan
		BS_EQ("quatre séquences filmées", Cam.Load(Json, Feedback), 4);
		FBSHeroShotInput In = SeqInput();
		P.Play(EBSHeroPhase::Arrival, false);
		In.LockS = P.LockRemainingS();
		In.SequenceTimeS = 0.f;
		In.BodyOffsetM = FVector(-P.BodyOffsetM().X, 0.0, P.BodyOffsetM().Y);
		BS_TRUE("plan d'arrivée", Cam.Begin(EBSHeroPhase::Arrival, EBSHeroShotMode::Full, false, In, SeqNoWall));
		FVector Last = Cam.GetView().PosM;
		double Jump = 0.0;
		int32 Ticks = 0;
		while (Cam.IsActive() && Ticks < 600)
		{
			P.TickLock(false);
			P.Tick(SeqDt, false, false);
			In.LockS = P.LockRemainingS();
			In.SequenceTimeS = P.IsPlaying() ? P.GetTimeS() : -1.f;
			In.BodyOffsetM = FVector(-P.BodyOffsetM().X, 0.0, P.BodyOffsetM().Y);
			const bool bLocked = P.IsLocked();
			Cam.Tick(SeqDt, In, SeqNoWall);
			if (bLocked != Cam.IsActive()) { BS_TRUE("remise pile sur le verrou", false); break; }
			Jump = FMath::Max(static_cast<float>(Jump), static_cast<float>((Cam.GetView().PosM - Last).Size()));
			Last = Cam.GetView().PosM;
			++Ticks;
		}
		BS_NEAR("finit sur la caméra de jeu", (Cam.GetView().PosM - In.GameView.PosM).Size(), 0.0, 1e-6);
		BS_NEAR("aucun saut d'image", Jump, 0.0, 0.55);
	}
	BS_PASS;
}

// Une chute en arrière reste cadrée : le regard tombe sur le bassin, pas sur le sol vide devant les pieds.
BS_TEST(FBSHeroDeathPelvisTest, "BestSlayer.HeroSequence.MortCadreLeCorps")
{
	FBSHeroSequenceCamera Cam;
	Cam.Setup(SeqShots(SeqHeroes[0]));
	FBSHeroShotInput In = SeqInput();
	Cam.Begin(EBSHeroPhase::Death, EBSHeroShotMode::Full, false, In, SeqNoWall);
	In.bHasPelvis = true;
	In.PelvisOffsetM = FVector(-1.3, 0.2, 0.2);
	for (int32 I = 0; I < 300; ++I) { Cam.Tick(SeqDt, In, SeqNoWall); }
	const FVector Body = In.HeroPosM + In.PelvisOffsetM;
	const FVector Eye = Cam.GetView().PosM;
	const FVector Look = Cam.GetView().Rot.Rotate(FVector(1.0, 0.0, 0.0));
	BS_TRUE("le corps est au centre de l'image", FVector::DotProduct(Look, (Body - Eye).GetSafeNormal()) > 0.995);
	BS_PASS;
}

BS_TEST(FBSHeroDeathCameraTest, "BestSlayer.HeroSequence.MortPuisRelance")
{
	FBSHeroSequenceCamera Cam;
	Cam.Setup(SeqShots(SeqHeroes[0]));
	FBSHeroShotInput In = SeqInput();
	BS_TRUE("plan de mort", Cam.Begin(EBSHeroPhase::Death, EBSHeroShotMode::Full, false, In, SeqNoWall));
	BS_NEAR("part de la caméra de jeu", (Cam.GetView().PosM - In.GameView.PosM).Size(), 0.0, 1e-6);
	for (int32 I = 0; I < 600; ++I) { Cam.Tick(SeqDt, In, SeqNoWall); }
	BS_TRUE("tenue jusqu'à la relève", Cam.IsActive());
	BS_TRUE("vue d'en haut", Cam.GetView().PosM.Z > 4.0);
	BS_NEAR("image désaturée", Cam.GetGrade(), 1.0, 1e-6);
	const FVector High = Cam.GetView().PosM;
	Cam.Begin(EBSHeroPhase::Revive, EBSHeroShotMode::Full, false, In, SeqNoWall);
	BS_TRUE("repart du plan de mort", (Cam.GetView().PosM - High).Size() < 0.01);
	In.bActing = true;
	int32 Ticks = 0;
	while (Cam.Tick(SeqDt, In, SeqNoWall) && Ticks < 600) { ++Ticks; }
	BS_TRUE("bouger rend la caméra en 0,3 s", Ticks <= 20);
	for (int32 I = 0; I < 40; ++I) { Cam.Tick(SeqDt, In, SeqNoWall); }
	BS_NEAR("couleurs revenues", Cam.GetGrade(), 0.0, 1e-6);
	// Plans coupés par le joueur : la mort désature quand même, et le retour en vie rend toujours les couleurs
	BS_FALSE("option éteinte : pas de plan", Cam.Begin(EBSHeroPhase::Death, EBSHeroShotMode::Off, false, In, SeqNoWall));
	for (int32 I = 0; I < 120; ++I) { Cam.HoldGrade(true); Cam.Tick(SeqDt, In, SeqNoWall); }
	BS_NEAR("désaturée sans plan", Cam.GetGrade(), 1.0, 1e-6);
	for (int32 I = 0; I < 120; ++I) { Cam.HoldGrade(false); Cam.Tick(SeqDt, In, SeqNoWall); }
	BS_FALSE("jamais coincée après le retour en vie", Cam.IsGrading());
	// Mur derrière le héros : la caméra reste devant lui, au-dessus du sol
	In = SeqInput();
	Cam.Begin(EBSHeroPhase::Death, EBSHeroShotMode::Full, false, In, SeqNoWall);
	const auto Wall = [](const FVector& From, const FVector& To) { return (To - From).Size() > 1.5 ? 1.5f : -1.f; };
	for (int32 I = 0; I < 120; ++I) { Cam.Tick(SeqDt, In, Wall); }
	BS_TRUE("jamais dans le mur", (Cam.GetView().PosM - FVector(0.0, 0.0, 0.4)).Size() < 2.6);
	BS_TRUE("jamais sous le sol", Cam.GetView().PosM.Z >= 0.29);
	FBSHeroShotView Near = Cam.GetView();
	Near.PosM.X += 0.7; // dash de 20 m/s à 30 i/s
	BS_FALSE("un dash n'est pas une coupe", FBSHeroShotRules::IsCut(Cam.GetView(), Near, 1.f / 30.f));
	Near.PosM.X += 1.7;
	BS_FALSE("ni le recul d'ultime à 30 i/s", FBSHeroShotRules::IsCut(Cam.GetView(), Near, 1.f / 30.f));
	Near.PosM.X += 3.0;
	BS_TRUE("coupe franche signalée", FBSHeroShotRules::IsCut(Cam.GetView(), Near, 1.f / 30.f));
	BS_PASS;
}

BS_TEST(FBSHeroCapeTest, "BestSlayer.HeroSequence.CapeVivante")
{
	FBSFlatJson Json;
	BSHeroTestData::Load(TEXT("heroes/fantassin.json"), Json);
	FBSHeroCapeConfig Config;
	Config.Load(Json);
	BS_EQ("trois chaînes", Config.Chains.Num(), 3);
	BS_TRUE("nom des os", Config.Chains[0][0] == TEXT("cape_d_1"));
	const FBSPoseSkeleton S = SeqSkeleton();
	const FBSPoseFrame Frame;
	const int32 Root = S.Find(TEXT("cape_m_1"));
	const int32 Low = S.Find(TEXT("cape_m_4"));
	for (const float Rate : {60.f, 144.f, 30.f})
	{
		FBSHeroCape Cape;
		BS_TRUE("installée", Cape.Setup(S, Frame, Config, 0.f));
		FBSPoseBone World;
		World.Scale = 0.01;
		TArray<FBSPoseBone> Pose;
		const auto Run = [&](float Seconds, double Speed)
		{
			for (int32 I = 0; I < FMath::RoundToInt(Seconds * Rate); ++I)
			{
				World.Pos = World.Pos + Frame.Forward * (Speed / static_cast<double>(Rate));
				Pose = S.Rest;
				Cape.Tick(1.f / Rate, World, Pose);
			}
			const FVector Dir = S.Global(Pose, Low).Pos - S.Global(Pose, Root).Pos;
			return static_cast<double>(FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(-FVector::DotProduct(Dir, Frame.Forward)), static_cast<float>(-Dir.Z))));
		};
		BS_TRUE("immobile : pend droite", Run(2.f, 0.0) < 5.0);
		const double Running = Run(1.5f, 7.0);
		BS_TRUE("à la course : traîne derrière", Running > 15.0 && Running < 85.0);
		BS_TRUE("à l'arrêt : retombe", Run(2.5f, 0.0) < 5.0);
		World.Pos = World.Pos + FVector(20.0, 0.0, 0.0);
		const double Jumped = Run(1.f / Rate, 0.0);
		BS_TRUE("téléportation : aucune cape étirée", Jumped < 8.0);
		for (const FVector& Tail : Cape.Tails()) { BS_TRUE("articulation près du corps", (Tail - World.Pos).Size() < 2.5); }
	}
	FBSPoseSkeleton Bare = S;
	for (FString& Name : Bare.Names) { Name = Name.StartsWith(TEXT("cape_")) ? FString(TEXT("autre")) : Name; }
	FBSHeroCape None;
	BS_FALSE("modèle sans os de cape : inactive", None.Setup(Bare, Frame, Config, 0.f));
	BS_PASS;
}

BS_TEST(FBSHeroCapeArmTest, "BestSlayer.HeroSequence.BrasSousLaCape")
{
	const FVector Down(0.0, 0.0, -1.0);
	const double Rad = 3.14159265358979 / 180.0;
	const FBSPoseQuat Swing = FBSPoseQuat::AroundAxis(FVector(1.0, 0.0, 0.0), 70.0 * Rad);
	FBSPoseQuat Q = Swing * FBSPoseQuat::AroundAxis(Down, 40.0 * Rad);
	const double Before = FBSPoseLimits::ClampSwing(Q, FBSPoseQuat(), Down, 22.0 * Rad);
	BS_NEAR("écart lu", Before / Rad, 70.0, 0.01);
	const FBSPoseQuat Want = FBSPoseQuat::AroundAxis(FVector(1.0, 0.0, 0.0), 22.0 * Rad) * FBSPoseQuat::AroundAxis(Down, 40.0 * Rad);
	BS_NEAR("ramené à 22° en gardant la torsion", FBSPoseQuat::Angle(Q, Want) / Rad, 0.0, 0.01);
	const FBSPoseSkeleton S = SeqSkeleton();
	FBSHeroCapeArm Arm;
	Arm.Bind(S);
	TArray<FBSPoseBone> Pose = S.Rest;
	const int32 Left = S.Find(TEXT("LeftArm"));
	const int32 Right = S.Find(TEXT("RightArm"));
	Pose[Left].Rot = Swing;
	Pose[Right].Rot = Swing;
	Arm.Apply(S, Pose);
	BS_NEAR("bras gauche tenu", FBSPoseQuat::Angle(Pose[Left].Rot, FBSPoseQuat()) / Rad, 22.0, 0.01);
	BS_NEAR("bras droit libre", FBSPoseQuat::Angle(Pose[Right].Rot, FBSPoseQuat()) / Rad, 70.0, 0.01);
	BS_PASS;
}

#endif
