// Tests du choix des clips (scène jouable) : mêmes réponses que enemy_animator.gd > clip_for et boss_model.gd > clip_for.
// Unreal : Automation RunTests BestSlayer.Presentation ; cloud : bash unreal/tools/cloud-tests/run.sh

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Presentation/BSClipRules.h"

namespace
{
	constexpr float ClipTestEnemyThreshold = 0.35f;
	constexpr float ClipTestBossThreshold = 0.4f;

	TSet<FString> ContremaitreClips()
	{
		TSet<FString> Has;
		for (const char* C : {"idle", "move", "intro", "phase", "hit", "stunned", "death", "spent", "windup_ram", "attack_ram",
			"windup_hook", "attack_hook", "windup_pilon", "attack_pilon"})
		{
			Has.Add(FString(C));
		}
		return Has;
	}
}

BS_TEST(FBSClipRulesEnemyTest, "BestSlayer.Presentation.EnemyClipFollowsPhase")
{
	using namespace BSClipRules;
	BS_TRUE("Marche lente : idle", EnemyClip(EnemyMove, 0.2f, ClipTestEnemyThreshold, FString()) == FString("idle"));
	BS_TRUE("Marche : move", EnemyClip(EnemyMove, 2.f, ClipTestEnemyThreshold, FString()) == FString("move"));
	BS_TRUE("Préparation", EnemyClip(EnemyWindup, 0.f, ClipTestEnemyThreshold, FString()) == FString("attack_windup"));
	BS_TRUE("Coup", EnemyClip(EnemyActive, 0.f, ClipTestEnemyThreshold, FString()) == FString("attack"));
	BS_TRUE("Récupération : l'attaque va au bout", EnemyClip(EnemyRecover, 0.f, ClipTestEnemyThreshold, FString("attack")) == FString("attack"));
	BS_TRUE("Récupération : attaque finie → idle", EnemyClip(EnemyRecover, 0.f, ClipTestEnemyThreshold, FString()) == FString("idle"));
	BS_TRUE("Étourdi : le coup reçu va au bout", EnemyClip(EnemyStunned, 0.f, ClipTestEnemyThreshold, FString("hit")) == FString("hit"));
	BS_TRUE("Mort", EnemyClip(EnemyDead, 0.f, ClipTestEnemyThreshold, FString()) == FString("death"));
	BS_FALSE("Pas de « hit » pendant la préparation (télégraphe lisible)", EnemyHitAllowed(EnemyWindup));
	BS_FALSE("Pas de « hit » pendant le coup", EnemyHitAllowed(EnemyActive));
	BS_TRUE("« hit » en marche", EnemyHitAllowed(EnemyMove));
	BS_PASS;
}

BS_TEST(FBSClipRulesAdvanceTest, "BestSlayer.Presentation.ArretSurCoupNeRembobinePas")
{
	// Ultime du Fantassin : clip de 0,5 s, geste écrit jusqu'à 0,92 s
	float Time = 0.f, Over = 0.f;
	for (int32 I = 0; I < 42; ++I) { BSClipRules::Advance(Time, Over, 1.f / 60.f, 0.5f, false); }
	BS_NEAR("clip à sa dernière image", Time, 0.5f, 1e-4);
	BS_NEAR("le geste continue", Time + Over, 0.7f, 1e-3);
	for (int32 I = 0; I < 5; ++I) { BSClipRules::Advance(Time, Over, 0.f, 0.5f, false); }
	BS_NEAR("arrêt sur coup d'un coéquipier : rien ne recule", Time + Over, 0.7f, 1e-3);
	BSClipRules::Advance(Time, Over, 1.f / 60.f, 0.5f, false);
	BS_NEAR("il repart de là", Time + Over, 0.7f + 1.f / 60.f, 1e-3);
	Time = 0.1f;
	Over = 0.f;
	BSClipRules::Advance(Time, Over, 0.f, 0.5f, false);
	BS_NEAR("arrêt avant la fin : le clip attend", Time, 0.1f, 1e-6);
	BS_NEAR("et rien ne déborde", Over, 0.f, 1e-6);
	Time = 0.45f;
	BSClipRules::Advance(Time, Over, 0.1f, 0.5f, true);
	BS_NEAR("un cycle reprend au début", Time, 0.05f, 1e-4);
	BS_NEAR("un cycle ne déborde pas", Over, 0.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSClipRulesBossTest, "BestSlayer.Presentation.BossClipFollowsState")
{
	using namespace BSClipRules;
	const TSet<FString> Has = ContremaitreClips();
	BS_TRUE("Entrée", BossClip(BossIntro, FString(), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("intro"));
	BS_TRUE("Choix immobile : idle", BossClip(BossChoose, FString(), 0.1f, ClipTestBossThreshold, Has, FString(), false) == FString("idle"));
	BS_TRUE("Repositionnement : move", BossClip(BossReposition, FString(), 3.f, ClipTestBossThreshold, Has, FString(), false) == FString("move"));
	BS_TRUE("Préparation du crochet", BossClip(BossWindup, FString("hook"), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("windup_hook"));
	BS_TRUE("Coup du pilon", BossClip(BossActive, FString("pilon"), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("attack_pilon"));
	BS_TRUE("Attaque sans clip propre : idle", BossClip(BossActive, FString("chain"), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("idle"));
	BS_TRUE("Récupération : l'attaque va au bout", BossClip(BossRecover, FString("ram"), 0.f, ClipTestBossThreshold, Has, FString("attack_ram"), false) == FString("attack_ram"));
	BS_TRUE("Récupération après préparation coupée : l'attaque joue", BossClip(BossRecover, FString("ram"), 0.f, ClipTestBossThreshold, Has, FString("windup_ram"), false) == FString("attack_ram"));
	BS_TRUE("Récupération, attaque finie : idle", BossClip(BossRecover, FString("ram"), 0.f, ClipTestBossThreshold, Has, FString("attack_ram"), true) == FString("idle"));
	BS_TRUE("Changement de phase", BossClip(BossTransition, FString(), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("phase"));
	BS_TRUE("Étourdi", BossClip(BossStunned, FString(), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("stunned"));
	BS_TRUE("Mort", BossClip(BossDead, FString(), 0.f, ClipTestBossThreshold, Has, FString(), false) == FString("death"));
	BS_TRUE("Aucun clip : rien ne change", BossClip(BossActive, FString(), 0.f, ClipTestBossThreshold, TSet<FString>(), FString(), false).IsEmpty());
	// Comme boss_model.gd : immobile au choix, « idle » est demandé tel quel ; l'animateur ne joue rien s'il manque
	BS_TRUE("Choix immobile sans clip : idle demandé", BossClip(BossChoose, FString(), 0.f, ClipTestBossThreshold, TSet<FString>(), FString(), false) == FString("idle"));
	BS_FALSE("Pas de « hit » sur le boss pendant une préparation", BossHitAllowed(BossWindup));
	BS_TRUE("« hit » sur le boss quand il choisit", BossHitAllowed(BossChoose));
	BS_PASS;
}

BS_TEST(FBSClipRulesBlendTest, "BestSlayer.Presentation.RunRateAndBlend")
{
	using namespace BSClipRules;
	BS_NEAR("Course à 7 m/s : vitesse 1", RunRate(7.f, 7.f), 1.f, 1e-6);
	BS_NEAR("Course lente bornée à 0,6", RunRate(1.f, 7.f), 0.6f, 1e-6);
	BS_NEAR("Course rapide bornée à 1,6", RunRate(30.f, 7.f), 1.6f, 1e-6);
	BS_NEAR("Fondu : départ", BlendAlpha(0.f, 0.1f), 0.f, 1e-6);
	BS_NEAR("Fondu : milieu", BlendAlpha(0.05f, 0.1f), 0.5f, 1e-6);
	BS_NEAR("Fondu : fini", BlendAlpha(0.2f, 0.1f), 1.f, 1e-6);
	BS_NEAR("Sans fondu : tout de suite", BlendAlpha(0.f, 0.f), 1.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSClipRulesMirrorTest, "BestSlayer.Presentation.MirroredArmsSwapSides")
{
	using namespace BSClipRules;
	BS_TRUE("Main", OtherArmBone(FString("mixamorig_LeftHandMiddle1")) == FString("mixamorig_RightHandMiddle1"));
	BS_TRUE("Avant-bras", OtherArmBone(FString("mixamorig_RightForeArm")) == FString("mixamorig_LeftForeArm"));
	BS_TRUE("Épaule", OtherArmBone(FString("mixamorig_LeftShoulder")) == FString("mixamorig_RightShoulder"));
	BS_TRUE("Une jambe ne bouge pas", OtherArmBone(FString("mixamorig_LeftUpLeg")).IsEmpty());
	BS_TRUE("Ni la colonne", OtherArmBone(FString("mixamorig_Spine")).IsEmpty());
	const FVector Side(0, 1, 0);
	const FVector Forward = MirrorAxis(FVector(0, 1, 0), Side);  // lever le bras devant : même sens des deux côtés
	const FVector Out = MirrorAxis(FVector(1, 0, 0), Side);      // l'écarter du corps : sens opposé
	BS_NEAR("Vers l'avant : gardé", Forward.Y, 1.0, 1e-6);
	BS_NEAR("Vers le côté : retourné", Out.X, -1.0, 1e-6);
	const FVector Once(0.3, -0.5, 0.8);
	BS_NEAR("Deux miroirs = rien", (MirrorAxis(MirrorAxis(Once, Side), Side) - Once).Size(), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSClipRulesFadeStackTest, "BestSlayer.Presentation.InterruptedBlendKeepsPose")
{
	using namespace BSClipRules;
	TArray<FFadeLayer> Layers;
	// Pose d'essai : chaque clip vaut un nombre, dans l'ordre où il a été lancé
	TArray<float> Poses;
	const auto Pose = [&Layers, &Poses]()
	{
		float Out = Poses[0];
		for (int32 I = 1; I < Layers.Num(); ++I) { Out = FMath::Lerp(Out, Poses[I], Layers[I].Alpha); }
		return Out;
	};
	const auto Drop = [&Poses](int32 Count) { for (int32 I = 0; I < Count; ++I) { Poses.RemoveAt(0); } };
	const auto Play = [&Layers, &Poses, &Drop](float Value, float BlendS) { Poses.Add(Value); Drop(PushFade(Layers, BlendS)); };

	Play(0.f, 0.1f);
	BS_NEAR("Premier clip : entier tout de suite", Layers[0].Alpha, 1.f, 1e-6);
	Play(10.f, 0.1f);
	Drop(AdvanceFades(Layers, 0.05f));
	const float Before = Pose();
	BS_NEAR("Fondu à moitié", Before, 5.f, 1e-4);
	Play(20.f, 0.1f);
	BS_NEAR("Fondu interrompu : la pose affichée ne saute pas", Pose(), Before, 1e-4);
	BS_EQ("Les trois clips comptent", Layers.Num(), 3);
	float Last = Pose();
	bool bSmooth = true;
	for (int32 I = 0; I < 12; ++I)
	{
		Drop(AdvanceFades(Layers, 0.01f));
		bSmooth = bSmooth && FMath::Abs(Pose() - Last) < 4.f;
		Last = Pose();
	}
	BS_TRUE("Aucun saut jusqu'au bout", bSmooth);
	BS_EQ("Clips recouverts lâchés", Layers.Num(), 1);
	BS_NEAR("Pose finale", Pose(), 20.f, 1e-4);
	for (int32 I = 0; I < 20; ++I) { Play(static_cast<float>(I), 0.2f); }
	BS_EQ("Pile bornée", Layers.Num(), MaxFadeLayers);
	BS_EQ("Clips au même rang", Poses.Num(), Layers.Num());
	Play(7.f, 0.f);
	BS_EQ("Sans fondu : un seul clip", Layers.Num(), 1);
	BS_NEAR("Sans fondu : pose immédiate", Pose(), 7.f, 1e-6);
	BS_PASS;
}

#endif
