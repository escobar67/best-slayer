// Animations du roster (Animation/BSRosterAnimator) : mêmes choix que roster_animator.gd, chemin « kit ».
// Unreal : Automation RunTests BestSlayer.Animation.Roster ; cloud : bash unreal/tools/cloud-tests/run.sh animation

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Animation/BSRosterAnimator.h"

namespace
{
	void RosterTestClip(FBSRosterAnimConfig& C, EBSRosterAnim Anim, float Length, float Impact = 0.f, bool bLoop = false)
	{
		FBSAnimClip& Clip = C.Edit(Anim);
		Clip.Clip = FString(BSRosterAnim::Key(Anim));
		Clip.Length = Length;
		Clip.Impact = Impact;
		Clip.bLoop = bLoop;
	}

	/** Toutes les pièces, clip nommé comme sa clé. */
	FBSRosterAnimConfig RosterTestConfig()
	{
		FBSRosterAnimConfig C;
		for (int32 I = 0; I < static_cast<int32>(EBSRosterAnim::Count); ++I)
		{
			RosterTestClip(C, static_cast<EBSRosterAnim>(I), 0.8f, 0.3f);
		}
		for (const EBSRosterAnim Anim : {EBSRosterAnim::Idle, EBSRosterAnim::Run, EBSRosterAnim::Air, EBSRosterAnim::GuardIdle, EBSRosterAnim::GuardRun})
		{
			RosterTestClip(C, Anim, 1.f, 0.f, true);
		}
		return C;
	}

	/** Une image entière, comme le présentateur : dernier ordre donné (Clip vide = rien de nouveau). */
	FBSClipCommand RosterTestStep(FBSRosterAnimator& A, const FBSHeroAnimInput& In, bool bGuard = false)
	{
		FBSClipCommand Last;
		for (const FBSClipCommand& C : A.ConsumeCommands()) { Last = C; }
		FBSClipCommand Out;
		if (A.Tick(In, bGuard, Out)) { Last = Out; }
		for (const FBSClipCommand& C : A.ConsumeCommands()) { Last = C; }
		return Last;
	}

	FBSHeroAnimInput RosterTestInput(float Speed = 0.f)
	{
		FBSHeroAnimInput In;
		In.Dt = 1.f / 60.f;
		In.GroundSpeedMS = Speed;
		return In;
	}
}

BS_TEST(FBSRosterAnimStrikeTest, "BestSlayer.Animation.RosterStrikes")
{
	FBSRosterAnimator A(RosterTestConfig());
	RosterTestStep(A, RosterTestInput());
	A.OnSwing(2, false, 0.1f, 0.4f);
	TArray<FBSClipCommand> Orders = A.ConsumeCommands();
	BS_EQ("Un seul ordre", Orders.Num(), 1);
	BS_TRUE("Troisième coup", Orders[0].Clip == FString("attack_3"));
	BS_NEAR("L'impact du clip tombe à la fin de l'armement", Orders[0].Start, 0.2f, 1e-5);
	BS_NEAR("Vitesse 1", Orders[0].Rate, 1.f, 1e-6);

	A.OnHurt(FVector(1, 0, 0), 3.f);
	BS_EQ("Un coup reçu ne coupe pas l'attaque", A.ConsumeCommands().Num(), 0);
	BS_TRUE("… mais le buste réagit", A.GetFlinch().IsActive());
	A.OnMove(EBSRosterAnim::Dash);
	BS_TRUE("Le dash coupe l'attaque", A.GetCurrent() == FString("dash"));
	A.OnMove(EBSRosterAnim::UltWindup, 0.7f);
	BS_NEAR("Préparation tenue sa durée réelle", A.GetLock(), 0.7f, 1e-6);
	A.OnMove(EBSRosterAnim::Dash);
	A.OnSwing(0, false, 0.1f, 0.3f);
	BS_TRUE("Rien ne coupe l'ultime", A.GetCurrent() == FString("ult_windup"));
	A.OnMove(EBSRosterAnim::Ultimate);
	BS_TRUE("Sauf sa suite", A.GetCurrent() == FString("ultimate"));

	FBSRosterAnimator B(RosterTestConfig());
	B.OnSwing(2, true, 0.1f, 0.4f);
	BS_TRUE("Talon à retardement", B.GetCurrent() == FString("pause_finisher"));
	FBSRosterAnimConfig Bare = RosterTestConfig();
	Bare.Edit(EBSRosterAnim::PauseFinisher) = FBSAnimClip();
	Bare.Edit(EBSRosterAnim::DiveBounce) = FBSAnimClip();
	FBSRosterAnimator D(Bare);
	D.OnSwing(2, true, 0.1f, 0.4f);
	BS_TRUE("Sans clip de talon : le finisher", D.GetCurrent() == FString("attack_3"));
	D.OnMove(EBSRosterAnim::DiveBounce);
	BS_TRUE("Pièce absente : ignorée", D.GetCurrent() == FString("attack_3"));
	BS_PASS;
}

BS_TEST(FBSRosterAnimChargeTest, "BestSlayer.Animation.RosterCharge")
{
	FBSRosterAnimator A(RosterTestConfig());
	A.OnMove(EBSRosterAnim::Charge);
	for (int32 I = 0; I < 300; ++I) { RosterTestStep(A, RosterTestInput(3.f)); }
	BS_TRUE("Pose de charge tenue tant que le clic l'est", A.GetCurrent() == FString("charge"));
	A.OnReleased();
	BS_TRUE("Charge perdue : la course reprend", RosterTestStep(A, RosterTestInput(3.f)).Clip == FString("run"));

	A.OnMove(EBSRosterAnim::Charge);
	A.OnMove(EBSRosterAnim::ChargeRelease);
	const FBSClipCommand Release = RosterTestStep(A, RosterTestInput());
	BS_TRUE("Coup relâché", Release.Clip == FString("charge_release"));
	BS_NEAR("Impact 0,05 s après le signal", Release.Start, 0.25f, 1e-5);
	// Sévère : le geste entier du relâché, la main levée s'abat
	FBSRosterAnimConfig Whole = RosterTestConfig();
	Whole.ReleaseLeadS = 0.3f;
	Whole.ReleaseBlendS = 0.16f;
	FBSRosterAnimator Thrower(Whole);
	Thrower.OnMove(EBSRosterAnim::ChargeRelease);
	const FBSClipCommand Throw = Thrower.ConsumeCommands()[0];
	BS_NEAR("Relâché joué du début", Throw.Start, 0.f, 1e-5);
	BS_NEAR("Fondu propre au relâché", Throw.Blend, 0.16f, 1e-5);
	Thrower.OnMove(EBSRosterAnim::Skill);
	BS_NEAR("Les autres coups gardent leur avance", Thrower.ConsumeCommands()[0].Start, Whole.Get(EBSRosterAnim::Skill).Impact - Whole.LeadS, 1e-5);

	// Brèche : l'arrêt sur image suit le choc, la pose d'impact doit être là tout de suite
	FBSRosterAnimator Lander(RosterTestConfig());
	Lander.OnMove(EBSRosterAnim::PlungeLand);
	const FBSClipCommand Landing = Lander.ConsumeCommands()[0];
	BS_NEAR("Réception sans fondu", Landing.Blend, 0.f, 1e-6);
	BS_NEAR("Réception sur la pose d'impact", Landing.Start, RosterTestConfig().Get(EBSRosterAnim::PlungeLand).Impact, 1e-5);

	// Sort aérien de Sévère : impact au tick d'impact du jeu ; plongeon de Brèche : joué du début
	FBSRosterAnimConfig C = RosterTestConfig();
	C.PlungeLeadS = 13.f / 60.f;
	FBSRosterAnimator Severe(C);
	Severe.OnMove(EBSRosterAnim::Plunge);
	BS_NEAR("Impact calé", Severe.ConsumeCommands()[0].Start, 0.3f - 13.f / 60.f, 1e-5);
	FBSRosterAnimator Breche(RosterTestConfig());
	Breche.OnMove(EBSRosterAnim::Plunge);
	BS_NEAR("Du début", Breche.ConsumeCommands()[0].Start, 0.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSRosterAnimLocomotionTest, "BestSlayer.Animation.RosterLocomotion")
{
	FBSRosterAnimator A(RosterTestConfig());
	BS_TRUE("Repos", RosterTestStep(A, RosterTestInput()).Clip == FString("idle"));
	BS_TRUE("Démarrage", RosterTestStep(A, RosterTestInput(6.5f)).Clip == FString("run_start"));
	FBSClipCommand Order;
	FBSHeroAnimInput In = RosterTestInput(6.5f);
	In.ClipTime = 0.7f;
	for (int32 I = 0; I < 60 && Order.Clip.IsEmpty(); ++I) { Order = RosterTestStep(A, In); }
	BS_TRUE("Puis la course", Order.Clip == FString("run"));
	BS_NEAR("Au même instant du cycle", Order.Start, 0.7f, 1e-5);
	BS_FALSE("La course continue sans repartir", RosterTestStep(A, In).bRestart);
	BS_TRUE("Garde : marche les remparts levés", RosterTestStep(A, In, true).Clip == FString("guard_run"));
	RosterTestStep(A, In);
	BS_TRUE("Arrêt", RosterTestStep(A, RosterTestInput()).Clip == FString("run_stop"));

	// Saut, sommet, chute, réception
	FBSHeroAnimInput Air = RosterTestInput();
	Air.bOnFloor = false;
	Air.VerticalSpeedMS = 5.f;
	A.OnReleased();
	A.OnMove(EBSRosterAnim::Jump);
	for (int32 I = 0; I < 30; ++I) { RosterTestStep(A, Air); }
	BS_TRUE("Le clip de saut va au bout", A.GetCurrent() == FString("jump"));
	Air.bClipFinished = true;
	BS_TRUE("Puis la pose en l'air", RosterTestStep(A, Air).Clip == FString("air"));
	Air.bClipFinished = false;
	Air.VerticalSpeedMS = 0.f;
	BS_TRUE("Gardée au sommet", RosterTestStep(A, Air).Clip == FString("air"));
	Air.VerticalSpeedMS = -8.f;
	RosterTestStep(A, Air);
	BS_TRUE("Réception", RosterTestStep(A, RosterTestInput()).Clip == FString("land"));
	BS_PASS;
}

BS_TEST(FBSRosterAnimLifeTest, "BestSlayer.Animation.RosterLife")
{
	FBSRosterAnimator A(RosterTestConfig());
	A.OnHurt(FVector(1, 0, 0), 15.f);
	BS_TRUE("Gros recul : gros coup", A.GetCurrent() == FString("hit_heavy"));
	const TArray<FBSClipCommand> Blow = A.ConsumeCommands();
	BS_TRUE("La pose figée par l'arrêt sur image recule déjà", Blow.Num() == 1 && Blow[0].Start > 0.04f && Blow[0].Blend < 0.01f);
	const float Before = A.GetLock();
	FBSHeroAnimInput Frozen = RosterTestInput();
	Frozen.bFrozen = true;
	RosterTestStep(A, Frozen);
	BS_NEAR("Gel sur coup : le geste attend", A.GetLock(), Before, 1e-6);
	A.OnMove(EBSRosterAnim::Ultimate);
	A.OnReleased();
	BS_TRUE("Un coup annulé ne coupe pas l'ultime", A.IsHolding(EBSRosterAnim::Ultimate));
	A.OnReleased(true);
	BS_FALSE("Un ultime interrompu, si", A.IsHolding(EBSRosterAnim::Ultimate));
	A.OnMove(EBSRosterAnim::Ultimate);
	A.OnDeath();
	BS_TRUE("La mort passe avant tout", A.GetCurrent() == FString("death"));
	A.OnSwing(0, false, 0.1f, 0.3f);
	A.OnMove(EBSRosterAnim::Dash);
	A.OnReleased();
	RosterTestStep(A, RosterTestInput(5.f));
	BS_TRUE("Rien ne relève un mort", A.GetCurrent() == FString("death"));
	A.OnRespawn();
	BS_TRUE("Relève", RosterTestStep(A, RosterTestInput()).Clip == FString("idle"));

	FBSRosterCastLift Lift;
	Lift.HeightM = 0.48f;
	Lift.LandingS = 0.22f;
	float H = 0.f;
	for (int32 I = 0; I < 36; ++I) { H = Lift.Tick(1.f / 60.f, true, 0.6f, false, false); }
	BS_NEAR("Demain-9 monté à la fin de sa préparation", H, 0.48f, 1e-4);
	H = Lift.Tick(1.f / 60.f, false, 0.6f, true, false);
	BS_NEAR("Reste en l'air pendant le voyage", H, 0.48f, 1e-4);
	for (int32 I = 0; I < 15; ++I) { H = Lift.Tick(1.f / 60.f, false, 0.6f, false, false); }
	BS_NEAR("Se repose", H, 0.f, 1e-5);
	BS_PASS;
}

#endif
