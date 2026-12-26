// Gestes propres des ripostes (boss_gestures.json) : clips et os présents dans les vrais modèles, pose prise à l'instant du
// coup, retour au clip sans saut, aucune préparation prêtée. L'allure se juge à l'œil. Cloud seulement : GLB lus par la fixture.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "Animation/BSBossAnimator.h"
#include "BSBossGestureFixture.h"
#include "Presentation/BSClipRules.h"

#include <cstdio>
#include <string>

namespace BSBossGestureTest
{
	using namespace BSBossGestureFixture;
	constexpr float Step = 1.f / 60.f;
	const char* const Bosses[] = {"contremaitre", "mere_crachat", "grand_recycleur", "astrarique"};

	bool Same(const char* A, const char* B) { return std::string(A) == B; }

	std::string Raw(const FString& S) { std::string Out; for (int32 i = 0; i < S.Len(); ++i) { Out += static_cast<char>((*S)[i]); } return Out; }

	FBSAnimClip ClipOf(const char* Boss, const std::string& Name)
	{
		FBSAnimClip Out;
		for (const FClip& C : Clips)
		{
			if (Same(C.Boss, Boss) && Name == C.Name) { Out.Clip = FString(C.Name); Out.Length = C.Length; }
		}
		return Out;
	}

	FBSBossGesture GestureOf(const char* Boss, const char* Key)
	{
		FBSBossGesture Out;
		for (const FGesture& G : Gestures)
		{
			if (!Same(G.Boss, Boss) || !Same(G.Key, Key)) { continue; }
			Out.Clip = FString(G.Clip);
			Out.From = G.From;
			Out.To = G.To;
			Out.SettleS = G.SettleS;
			Out.ShakeDeg = G.ShakeDeg;
			Out.ShakeHz = G.ShakeHz;
			for (const FTurn& T : Turns)
			{
				if (!Same(T.Boss, Boss) || !Same(T.Key, Key)) { continue; }
				FBSBossTurn Turn;
				Turn.Bone = FName(T.Bone);
				Turn.Deg = FVector(T.Deg[0], T.Deg[1], T.Deg[2]);
				Out.Turns.Add(Turn);
			}
		}
		return Out;
	}

	FBSBossAnimConfig ConfigOf(const char* Boss)
	{
		FBSBossAnimConfig Out;
		Out.BossId = FString(Boss);
		Out.GestureReleaseS = ReleaseS;
		for (const FClip& C : Clips)
		{
			if (Same(C.Boss, Boss)) { Out.Set(FString(C.Name), ClipOf(Boss, C.Name)); }
		}
		for (const FGesture& G : Gestures)
		{
			if (Same(G.Boss, Boss)) { Out.SetGesture(FString(G.Key), ClipOf(Boss, G.Clip), GestureOf(Boss, G.Key)); }
		}
		return Out;
	}

	/** Écart de pose entre deux gestes : degrés, os par os, plus l'écart de clip et de morceau. */
	double Apart(const FBSBossGesture& A, const FBSBossGesture& B)
	{
		double Sum = A.Clip == B.Clip ? FMath::Abs(A.To - B.To) * 60.0 : 60.0;
		for (const FBSBossTurn& Ta : A.Turns)
		{
			FVector Other = FVector::ZeroVector;
			for (const FBSBossTurn& Tb : B.Turns) { if (Ta.Bone == Tb.Bone) { Other = Tb.Deg; } }
			Sum += (Ta.Deg - Other).Size();
		}
		for (const FBSBossTurn& Tb : B.Turns)
		{
			bool bShared = false;
			for (const FBSBossTurn& Ta : A.Turns) { bShared |= Ta.Bone == Tb.Bone; }
			Sum += bShared ? 0.0 : Tb.Deg.Size();
		}
		return Sum;
	}
}

BS_TEST(FBSBossGestureDataTest, "BestSlayer.BossGestes.ChaqueRiposteASaPose")
{
	using namespace BSBossGestureTest;
	for (const FTurn& T : Turns)
	{
		if (!T.bKnownBone) { std::printf("  %s > %s : os %s absent du modèle\n", T.Boss, T.Key, T.Bone); }
		BS_TRUE("os présent dans le modèle", T.bKnownBone);
	}
	int32 Own = 0;
	for (const FAttack& A : Attacks)
	{
		if (A.Name[0] == '=') { continue; }
		for (const char* Part : {"windup_", "attack_"})
		{
			const std::string Key = std::string(Part) + A.Name;
			const FBSBossGesture G = GestureOf(A.Boss, Key.c_str());
			BS_TRUE("un geste à elle", G.IsValid());
			BS_TRUE("sur un clip du modèle", ClipOf(A.Boss, Raw(G.Clip)).IsValid());
			BS_TRUE("un morceau du clip", G.From >= 0.f && G.From <= 1.f && G.To >= 0.f && G.To <= 1.f && G.Span() != 0.f);
			double Bent = 0.0;
			for (const FBSBossTurn& T : G.Turns) { Bent = FMath::Max(Bent, T.Deg.Size()); }
			BS_TRUE("les os changent la silhouette", Bent >= 10.0);
			++Own;
		}
		BS_TRUE("la pose du coup tranche sur celle de la préparation", Apart(GestureOf(A.Boss, (std::string("windup_") + A.Name).c_str()), GestureOf(A.Boss, (std::string("attack_") + A.Name).c_str())) >= 60.0);
		// Loin de l'autre riposte du même boss, et d'une préparation d'origine jouée jusqu'à sa pose
		const FBSBossGesture Mine = GestureOf(A.Boss, (std::string("windup_") + A.Name).c_str());
		for (const FAttack& B : Attacks)
		{
			if (!Same(A.Boss, B.Boss) || Same(A.Name, B.Name)) { continue; }
			FBSBossGesture Other;
			if (B.Name[0] == '=') { Other.Clip = FString((std::string("windup_") + (B.Name + 1)).c_str()); }
			else { Other = GestureOf(B.Boss, (std::string("windup_") + B.Name).c_str()); }
			BS_TRUE("ne se confond avec aucune autre préparation", Apart(Mine, Other) >= 40.0);
		}
	}
	BS_EQ("deux gestes par riposte, huit ripostes", Own, 16);
	BS_PASS;
}

BS_TEST(FBSBossGesturePlayTest, "BestSlayer.BossGestes.PoseTenueALInstantDuCoup")
{
	using namespace BSBossGestureTest;
	for (const FAttack& A : Attacks)
	{
		if (A.Name[0] == '=') { continue; }
		const FBSBossAnimConfig Config = ConfigOf(A.Boss);
		FBSBossAnimator Animator(Config, 1000.f);
		Animator.OnSpawn();
		Animator.ConsumeCommands();
		FBSBossAnimInput In;
		In.Dt = Step;
		In.Health = 1000.f;
		In.Attack = FString(A.Name);
		In.WindupS = A.WindupS;
		FBSClipCommand Out;
		FVector Last[8];
		double Jump = 0.0;
		const auto Watch = [&]
		{
			// Aucun os ne saute : 40° par pas au plus, tour complet compris
			for (int32 i = 0; i < Animator.GetTurns().Num() && i < 8; ++i)
			{
				const FVector Now = Animator.GetTurns()[i].Deg;
				double D = (Now - Last[i]).Size();
				D = FMath::Min(D, FMath::Abs(D - 360.0));
				Jump = FMath::Max(Jump, D);
				Last[i] = Now;
			}
		};
		In.State = BSClipRules::BossWindup;
		BS_TRUE("la préparation démarre", Animator.Tick(In, Out));
		const std::string Key = std::string("windup_") + A.Name;
		const FBSBossGesture Wind = GestureOf(A.Boss, Key.c_str());
		const float Length = ClipOf(A.Boss, Raw(Wind.Clip)).Length;
		BS_TRUE("clip emprunté", Out.Clip == Wind.Clip);
		BS_NEAR("part de son morceau", Out.Start, Length * Wind.From, 0.001f);
		BS_NEAR("arrive au bout du morceau avec le coup", Out.Start + Out.Rate * A.WindupS, Length * Wind.To, 0.01f);
		const int32 Ticks = FMath::RoundToInt(A.WindupS * 60.f);
		for (int32 i = 0; i < Ticks; ++i) { Animator.Tick(In, Out); }
		BS_EQ("tous les os du geste", Animator.GetTurns().Num(), Wind.Turns.Num());
		for (int32 i = 0; i < Animator.GetTurns().Num() && i < Wind.Turns.Num(); ++i)
		{
			BS_TRUE("pose prise à l'instant du coup", (Animator.GetTurns()[i].Deg - Wind.Turns[i].Deg).Size() <= Wind.ShakeDeg + 1.0);
			Last[i] = Animator.GetTurns()[i].Deg;
		}
		// Le même rang d'os n'est pas garanti d'un geste à l'autre : l'écart se mesure une fois la pose suivante en route
		In.State = BSClipRules::BossActive;
		BS_TRUE("l'attaque suit", Animator.Tick(In, Out) && Animator.GetCurrent() == FString((std::string("attack_") + A.Name).c_str()));
		Animator.Tick(In, Out);
		for (int32 i = 0; i < Animator.GetTurns().Num() && i < 8; ++i) { Last[i] = Animator.GetTurns()[i].Deg; }
		for (int32 i = 0; i < 70; ++i) { Animator.Tick(In, Out); Watch(); }
		In.State = BSClipRules::BossRecover;
		Animator.Tick(In, Out);
		BS_FALSE("la récupération coupe le geste", Animator.GetCurrent().StartsWith(FString("attack_")));
		In.State = BSClipRules::BossChoose;
		for (int32 i = 0; i < 30; ++i) { Animator.Tick(In, Out); Watch(); }
		BS_EQ("les os sont rendus au clip", Animator.GetTurns().Num(), 0);
		BS_TRUE("sans saut", Jump <= 60.0);
	}
	BS_PASS;
}

BS_TEST(FBSBossGestureGrowTest, "BestSlayer.BossGestes.OsSortisEtGrossis")
{
	// Cou sorti de la carapace : pris avec la préparation, rendu ensuite
	FBSBossGesture G;
	G.Clip = FString("windup_gulp");
	FBSBossTurn Neck;
	Neck.Bone = FName(TEXT("head"));
	Neck.MoveM = FVector(0.0, 1.2, 0.3);
	Neck.Grow = 0.35f;
	G.Turns.Add(Neck);
	FBSBossGesturePlayer Player;
	Player.Start(G, 0.5f);
	for (int32 I = 0; I < 15; ++I) { Player.Tick(1.f / 60.f); }
	BS_TRUE("un seul os", Player.GetTurns().Num() == 1);
	const double Half = Player.GetTurns()[0].MoveM.Y;
	BS_TRUE("il sort peu à peu", Half > 0.1 && Half < 1.15);
	for (int32 I = 0; I < 16; ++I) { Player.Tick(1.f / 60.f); }
	BS_NEAR("sorti à l'instant du coup", Player.GetTurns()[0].MoveM.Y, 1.2, 1e-3);
	BS_NEAR("grossi à l'instant du coup", Player.GetTurns()[0].Grow, 0.35f, 1e-3);
	Player.Release(0.16f);
	for (int32 I = 0; I < 12; ++I) { Player.Tick(1.f / 60.f); }
	BS_EQ("rendu au clip", Player.GetTurns().Num(), 0);

	// Racine tournée d'un quart de tour et deux fois plus grande : l'os bouge et grossit quand même droit dans le repère du corps
	TArray<int32> Parents, Bones;
	Parents.Add(-1);
	Parents.Add(0);
	Bones.Add(1);
	TArray<FBSPoseBone> Locals;
	Locals.AddDefaulted(2);
	Locals[0].Rot = FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), 1.5707963);
	Locals[0].Scale = 2.0;
	TArray<FVector> Turns, Moves;
	TArray<float> Grows;
	Turns.Add(FVector::ZeroVector);
	Moves.Add(FVector(0.0, 40.0, 0.0));
	Grows.Add(0.5f);
	BSBossGesturePose::Apply(Parents, Bones, Turns, FVector::ZeroVector, Locals, Moves, Grows);
	const FBSPoseBone Out = Locals[0].Child(Locals[1]);
	BS_TRUE("déplacé de 40 vers l'avant", (Out.Pos - FVector(0.0, 40.0, 0.0)).Size() < 1e-3);
	BS_NEAR("moitié plus gros", Out.Scale, 3.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSBossGestureOffTest, "BestSlayer.BossGestes.SansFichierRienNeChange")
{
	using namespace BSBossGestureTest;
	FBSBossAnimConfig Config;
	Config.BossId = FString("contremaitre");
	Config.Set(FString("idle"), ClipOf("contremaitre", "idle"));
	Config.Set(FString("windup_ram"), ClipOf("contremaitre", "windup_ram"));
	BS_FALSE("clip introuvable : le geste est refusé", Config.SetGesture(FString("windup_ram"), FBSAnimClip(), GestureOf("contremaitre", "windup_purge")));
	FBSBossAnimator Animator(Config, 10.f);
	FBSBossAnimInput In;
	In.Dt = Step;
	In.Health = 10.f;
	In.Attack = FString("ram");
	In.WindupS = 0.8f;
	In.State = BSClipRules::BossWindup;
	FBSClipCommand Out;
	BS_TRUE("la préparation joue", Animator.Tick(In, Out));
	BS_NEAR("depuis le début", Out.Start, 0.f, 0.0001f);
	BS_NEAR("à l'allure d'avant", Out.Rate, ClipOf("contremaitre", "windup_ram").Length / 0.8f, 0.001f);
	BS_EQ("aucun os tourné", Animator.GetTurns().Num(), 0);
	BS_PASS;
}

#endif
