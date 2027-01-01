// Tests des animateurs (Animation/) : mêmes choix que hero_animator.gd (chemin « kit »), enemy_animator.gd,
// boss_model.gd, crowd_variety.gd, enemy_variety.gd et attack_weight_model.gd.
// Unreal : Automation RunTests BestSlayer.Animation ; cloud : bash unreal/tools/cloud-tests/run.sh animation

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Animation/BSBossAnimator.h"
#include "Animation/BSCrowdVariety.h"
#include "Animation/BSEnemyAnimator.h"
#include "Animation/BSHeroAnimator.h"
#include "Presentation/BSClipRules.h"

namespace
{
	FBSAnimClip AnimTestClip(const char* Name, float Length, float Impact = 0.f, bool bLoop = false)
	{
		FBSAnimClip C;
		C.Clip = FString(Name);
		C.Length = Length;
		C.Impact = Impact;
		C.bLoop = bLoop;
		return C;
	}

	/** Fantassin du jeu : clips du kit (durées de l'ordre de celles du GLB), réglages de fantassin.json > poses. */
	FBSHeroAnimConfig AnimTestHeroConfig()
	{
		FBSHeroAnimConfig C;
		C.Edit(EBSHeroAnim::Idle) = AnimTestClip("ual__Sword_Idle", 2.f, 0.f, true);
		C.Edit(EBSHeroAnim::Run) = AnimTestClip("ual__Jog_Fwd_Loop", 0.8f, 0.f, true);
		C.Edit(EBSHeroAnim::Air) = AnimTestClip("ual__Jump_Loop", 0.6f, 0.f, true);
		C.Edit(EBSHeroAnim::Jump) = AnimTestClip("kit__jump_start", 0.3f);
		C.Edit(EBSHeroAnim::Land) = AnimTestClip("kit__land", 0.5f);
		C.Edit(EBSHeroAnim::RunStart) = AnimTestClip("kit__run_start", 0.4f);
		C.Edit(EBSHeroAnim::RunStop) = AnimTestClip("kit__run_stop", 0.5f);
		C.Edit(EBSHeroAnim::Attack1) = AnimTestClip("kit__combo_1", 0.7f, 0.30f);
		C.Edit(EBSHeroAnim::Attack2) = AnimTestClip("kit__combo_2", 0.7f, 0.35f);
		C.Edit(EBSHeroAnim::Attack3) = AnimTestClip("kit__combo_3", 0.9f, 0.45f);
		C.Edit(EBSHeroAnim::Spin) = AnimTestClip("kit__spin", 0.8f, 0.40f);
		C.Edit(EBSHeroAnim::DashAttack) = AnimTestClip("kit__dash_attack", 0.6f, 0.20f);
		C.Edit(EBSHeroAnim::Plunge) = AnimTestClip("proc__plunge_dive", 0.5f);
		C.Edit(EBSHeroAnim::PlungeLand) = AnimTestClip("proc__plunge_plant", 0.5f);
		C.Edit(EBSHeroAnim::Dash) = AnimTestClip("kit__dash", 0.5f);
		C.Edit(EBSHeroAnim::Hit) = AnimTestClip("kit__hit_front", 0.6f);
		C.Edit(EBSHeroAnim::HitHeavy) = AnimTestClip("kit__hit_heavy", 0.9f);
		C.Edit(EBSHeroAnim::Death) = AnimTestClip("death", 1.5f);
		C.RestDelayMin = 3.5f;
		C.RestDelayMax = 7.f;
		C.RestBlendInS = 0.3f;
		C.RestBlendOutS = 0.45f;
		for (const char* V : {"posture__idle_pointe", "posture__idle_canne", "posture__idle_nuque"})
		{
			FBSRestVariant R;
			R.Clip = AnimTestClip(V, 2.5f);
			C.RestVariants.Add(R);
		}
		return C;
	}

	FBSHeroAnimInput AnimTestGround(float Speed, float Dt = 1.f / 60.f)
	{
		FBSHeroAnimInput In;
		In.Dt = Dt;
		In.GroundSpeedMS = Speed;
		In.bOnFloor = true;
		return In;
	}

	/** Fait tourner l'animateur jusqu'à ce que le geste tenu et sa fin soient passés. */
	void AnimTestSettle(FBSHeroAnimator& A, float Speed, float Seconds)
	{
		FBSClipCommand Out;
		for (float T = 0.f; T < Seconds; T += 1.f / 60.f)
		{
			A.ConsumeCommands();
			A.Tick(AnimTestGround(Speed), Out);
		}
		A.ConsumeCommands();
	}

	FBSEnemyAnimConfig AnimTestEnemyConfig()
	{
		FBSEnemyAnimConfig C;
		C.Edit(EBSEnemyAnim::Idle) = AnimTestClip("idle", 2.f, 0.f, true);
		C.Edit(EBSEnemyAnim::Move) = AnimTestClip("move", 1.f, 0.f, true);
		C.Edit(EBSEnemyAnim::AttackWindup) = AnimTestClip("attack_windup", 0.8f);
		C.Edit(EBSEnemyAnim::Attack) = AnimTestClip("attack", 1.f);
		C.Edit(EBSEnemyAnim::Hit) = AnimTestClip("hit", 0.4f);
		C.Edit(EBSEnemyAnim::Death) = AnimTestClip("death", 1.2f);
		// feedback.json > crowd_variety et enemy_weight (défauts + faucheur)
		FBSCrowdVarietyConfig& V = C.Variety;
		V.bEnabled = true;
		V.RateJitter = 0.09f;
		V.bFlinch = true;
		V.Kick = 3.6f;
		V.HeavyKick = 7.5f;
		V.Stiffness = 170.f;
		V.HeavyStiffness = 55.f;
		V.Damping = 0.42f;
		V.MaxDeg = 38.f;
		V.TelegraphMult = 0.2f;
		V.HeavyStepM = 0.35f;
		V.StepReturn = 4.f;
		V.bStrike = true;
		V.TwistMinDeg = 7.f;
		V.TwistMaxDeg = 16.f;
		V.FollowThrough = 0.7f;
		V.DepthMin = 0.75f;
		V.DepthMax = 1.3f;
		FBSAttackWeightConfig& W = C.Weight;
		W.bEnabled = true;
		W.LeanBackDeg = 14.f;
		W.CrouchM = 0.12f;
		W.StrikeLeanDeg = 22.f;
		W.RecoverRate = 0.75f;
		W.HitHoldS = 0.07f;
		return C;
	}

	FBSBossAnimConfig AnimTestBossConfig()
	{
		FBSBossAnimConfig C;
		C.BossId = FString("contremaitre");
		C.IntroTimeS = 2.5f;
		C.StepIntervalS = 0.5f;
		C.Set(FString("idle"), AnimTestClip("idle", 2.f, 0.f, true));
		C.Set(FString("move"), AnimTestClip("move", 1.2f, 0.f, true));
		C.Set(FString("intro"), AnimTestClip("intro", 3.f));
		C.Set(FString("hit"), AnimTestClip("hit", 0.5f));
		C.Set(FString("death"), AnimTestClip("death", 3.f));
		C.Set(FString("windup_ram"), AnimTestClip("windup_ram", 1.f));
		C.Set(FString("attack_ram"), AnimTestClip("attack_ram", 0.8f, 0.f, true));
		C.Set(FString("windup_leap"), AnimTestClip("windup_furnace", 1.5f));
		return C;
	}

	FBSBossAnimInput AnimTestBossIn(int32 State, float Health, const char* Attack = "")
	{
		FBSBossAnimInput In;
		In.Dt = 1.f / 60.f;
		In.State = State;
		In.Health = Health;
		In.Attack = FString(Attack);
		return In;
	}
}

// --- Héros -------------------------------------------------------------------------------------------------------

BS_TEST(FBSAnimHeroSwingSyncedTest, "BestSlayer.Animation.HeroSwingImpactLandsOnFirstActiveTick")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	A.OnSwing(0, false, 3.f / 60.f, 14.f / 60.f);
	const TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_EQ("Un ordre", C.Num(), 1);
	BS_TRUE("Coup 1 du kit", C[0].Clip == FString("kit__combo_1"));
	BS_NEAR("Départ = impact − armement", C[0].Start, 0.30f - 0.05f, 1e-5);
	BS_NEAR("Vitesse 1 (le geste dure ce que dure le coup)", C[0].Rate, 1.f, 1e-6);
	BS_NEAR("Tenu tout le coup", A.GetLock(), 14.f / 60.f, 1e-5);
	BS_NEAR("Fin du clip effaçable", A.GetTail(), 0.7f - 0.25f - 14.f / 60.f, 1e-5);
	A.OnSwing(7, false, 0.05f, 0.2f);
	BS_TRUE("Coup au-delà de 3 : le finisher", A.ConsumeCommands()[0].Clip == FString("kit__combo_3"));
	BS_PASS;
}

BS_TEST(FBSAnimHeroHitstopTest, "BestSlayer.Animation.HeroHitstopHoldsGestureAndSwingSnaps")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	A.OnSwing(0, false, 3.f / 60.f, 14.f / 60.f);
	const TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_NEAR("Fondu du coup ≤ armement : pose de frappe entière à l'impact", C[0].Blend, 3.f / 60.f, 1e-6);
	FBSClipCommand Out;
	FBSHeroAnimInput Frozen = AnimTestGround(0.f);
	Frozen.bFrozen = true;
	for (int32 I = 0; I < 6; ++I)   // 0,1 s de gel sur coup
	{
		A.Tick(Frozen, Out);
	}
	BS_NEAR("Gel : le geste tenu ne s'écoule pas", A.GetLock(), 14.f / 60.f, 1e-5);
	A.Tick(AnimTestGround(0.f), Out);
	BS_NEAR("Hors gel : il reprend", A.GetLock(), 13.f / 60.f, 1e-5);
	FBSHeroAnimConfig NoSpin = AnimTestHeroConfig();
	NoSpin.Edit(EBSHeroAnim::Spin) = FBSAnimClip();
	FBSHeroAnimator B(NoSpin);
	B.OnSwing(2, true, 0.1f, 0.5f);
	BS_EQ("Sans clip de moulinet : le modèle tourne quand même", B.ConsumeCues().Num(), 1);
	BS_TRUE("Et le coup 3 est joué", B.ConsumeCommands()[0].Clip == FString("kit__combo_3"));
	BS_PASS;
}

BS_TEST(FBSAnimHeroMoulinetTest, "BestSlayer.Animation.HeroMoulinetPlaysSpinAndTurnsModel")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	A.OnSwing(2, true, 0.1f, 0.5f);
	const TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Revers du moulinet", C.Num() == 1 && C[0].Clip == FString("kit__spin"));
	const TArray<FBSHeroAnimCue> Cues = A.ConsumeCues();
	BS_EQ("Tour complet du modèle demandé", Cues.Num(), 1);
	BS_NEAR("Après 0,12 s", Cues[0].SpinDelayS, 0.12f, 1e-6);
	BS_NEAR("En 0,3 s", Cues[0].SpinTurnS, 0.3f, 1e-6);
	FBSHeroAnimator Slow(AnimTestHeroConfig());
	Slow.OnSwing(2, true, 0.37f, 0.67f);
	BS_NEAR("Armement long : le tour part 0,07 s avant la frappe", Slow.ConsumeCues()[0].SpinDelayS, 0.3f, 1e-5);
	BS_PASS;
}

BS_TEST(FBSAnimHeroRunCycleTest, "BestSlayer.Animation.HeroRunStartsStopsAndKeepsCadence")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	FBSClipCommand Out;
	BS_TRUE("Au repos : idle", A.Tick(AnimTestGround(0.f), Out) && Out.Clip == FString("ual__Sword_Idle"));
	A.Tick(AnimTestGround(5.f), Out);
	TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Démarrage de course depuis le repos", C.Num() == 1 && C[0].Clip == FString("kit__run_start"));
	BS_NEAR("Tenu 90 % du clip", A.GetLock(), 0.36f, 1e-5);
	for (int32 I = 0; I < 22; ++I)
	{
		A.Tick(AnimTestGround(5.f), Out);
	}
	FBSHeroAnimInput In = AnimTestGround(7.f);
	In.ClipTime = 0.38f;
	BS_TRUE("La course prend le relais", A.Tick(In, Out) && Out.Clip == FString("ual__Jog_Fwd_Loop"));
	BS_NEAR("Au même instant de son cycle", Out.Start, 0.38f, 1e-5);
	BS_NEAR("Cadence des pieds = vitesse au sol", Out.Rate, 1.f, 1e-5);
	BS_TRUE("Course en cours : vitesse seule", A.Tick(AnimTestGround(10.5f), Out) && !Out.bRestart);
	BS_NEAR("1,5 à 10,5 m/s", Out.Rate, 1.5f, 1e-5);
	BS_TRUE("Toujours en course", A.Tick(AnimTestGround(14.f), Out) && !Out.bRestart);
	BS_NEAR("Bornée au-delà", Out.Rate, 1.6f, 1e-5);
	A.Tick(AnimTestGround(0.f), Out);
	C = A.ConsumeCommands();
	BS_TRUE("Arrêt de course", C.Num() == 1 && C[0].Clip == FString("kit__run_stop"));
	BS_FALSE("Plus en course", A.IsRunning());
	BS_PASS;
}

BS_TEST(FBSAnimHeroLandingTest, "BestSlayer.Animation.HeroLandsOnlyFromRealFall")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	FBSClipCommand Out;
	FBSHeroAnimInput Air = AnimTestGround(0.f);
	Air.bOnFloor = false;
	Air.VerticalSpeedMS = -2.f;
	BS_TRUE("En l'air : boucle de chute", A.Tick(Air, Out) && Out.Clip == FString("ual__Jump_Loop"));
	BS_NEAR("Fondu de 0,15 s", Out.Blend, 0.15f, 1e-6);
	A.Tick(AnimTestGround(0.f), Out);
	BS_EQ("Petit saut (2 m/s) : pas de réception", A.ConsumeCommands().Num(), 0);
	Air.VerticalSpeedMS = -9.f;
	A.Tick(Air, Out);
	A.Tick(AnimTestGround(0.f), Out);
	TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Vraie chute : réception", C.Num() == 1 && C[0].Clip == FString("kit__land"));
	BS_NEAR("À l'arrêt : 60 % du clip (moins l'image en cours)", A.GetLock(), 0.3f - 1.f / 60.f, 1e-5);
	FBSHeroAnimator B(AnimTestHeroConfig());
	B.Tick(Air, Out);
	B.Tick(AnimTestGround(6.f), Out);
	B.ConsumeCommands();
	BS_NEAR("En course : réception brève (moins l'image en cours)", B.GetLock(), 0.12f - 1.f / 60.f, 1e-5);
	BS_TRUE("La course reprend sans démarrage", B.IsRunning());
	BS_PASS;
}

BS_TEST(FBSAnimHeroHurtTest, "BestSlayer.Animation.HeroHurtLightHeavyAndSoft")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	A.OnHealthDrop();
	A.OnHurt(FVector(-1.0, 0.0, 0.0), 8.f);
	TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Coup léger : coup de face", C.Num() == 1 && C[0].Clip == FString("kit__hit_front"));
	BS_TRUE("La pose figée par l'arrêt sur image recule déjà", C[0].Start > 0.04f && C[0].Blend < 0.01f);
	BS_NEAR("Tenu 0,3 s", A.GetLock(), 0.3f, 1e-6);
	BS_TRUE("Le buste réagit", A.GetFlinch().IsActive());
	FBSClipCommand Out;
	A.Tick(AnimTestGround(0.f), Out);
	BS_EQ("La direction connue remplace le coup de face en attente", A.ConsumeCommands().Num(), 0);
	A.OnHurt(FVector(1.0, 0.0, 0.0), 14.f);
	BS_TRUE("Gros recul : garde brisée", A.ConsumeCommands()[0].Clip == FString("kit__hit_heavy"));
	BS_NEAR("Tenu 0,5 s", A.GetLock(), 0.5f, 1e-6);

	FBSHeroAnimator Soft(AnimTestHeroConfig());
	Soft.OnHealthDrop();
	Soft.Tick(AnimTestGround(0.f), Out);
	C = Soft.ConsumeCommands();
	BS_TRUE("Vie perdue sans direction : coup de face", C.Num() == 1 && C[0].Clip == FString("kit__hit_front"));
	BS_NEAR("Réaction atténuée", Soft.GetFlinch().Strength, 0.6f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAnimHeroChargeHurtTest, "BestSlayer.Animation.HeroHurtSurvivesChargeCancel")
{
	FBSHeroAnimConfig C = AnimTestHeroConfig();
	C.Edit(EBSHeroAnim::Charge) = AnimTestClip("kit__charge_hold", 1.f, 0.f, true);
	FBSHeroAnimator A(C);
	A.OnChargeStart();
	A.OnChargeCancel();
	BS_NEAR("Charge annulée : le héros est libéré", A.GetLock(), 0.f, 1e-6);
	// Touché en chargeant : le coup arrive d'abord, l'annulation de la charge ensuite
	A.OnChargeStart();
	A.OnHurt(FVector(1, 0, 0), 0.f);
	A.OnChargeCancel();
	BS_TRUE("Le geste de douleur reste", A.GetCurrent() == FString("kit__hit_front"));
	BS_TRUE("Et il est tenu", A.GetLock() > 0.1f);
	BS_PASS;
}

BS_TEST(FBSAnimHeroRecallTest, "BestSlayer.Animation.HeroPullsBladeBackWithoutCuttingASwing")
{
	FBSHeroAnimConfig C = AnimTestHeroConfig();
	C.Edit(EBSHeroAnim::Skill) = AnimTestClip("kit__skill_throw", 0.6f);
	FBSHeroAnimator A(C);
	A.ConsumeCommands();
	A.OnRecall();
	TArray<FBSClipCommand> Commands = A.ConsumeCommands();
	BS_EQ("Un geste", Commands.Num(), 1);
	BS_TRUE("Le lancer à l'envers", Commands[0].Rate < 0.f && Commands[0].Start > 0.1f);
	A.OnSwing(0, false, 0.1f, 0.4f);
	A.ConsumeCommands();
	A.OnRecall();
	BS_EQ("Rien par-dessus un coup", A.ConsumeCommands().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAnimHeroUltimateLandedTest, "BestSlayer.Animation.HeroUltimeRetombeRendLaMain")
{
	const auto Pressed = [](float LandedS, float AtS, bool bJump)
	{
		FBSHeroAnimConfig C = AnimTestHeroConfig();
		C.Edit(EBSHeroAnim::Skill) = AnimTestClip("kit__skill_throw", 0.6f);
		C.Edit(EBSHeroAnim::Ultimate) = AnimTestClip("quaternius__ultimate", 0.5f);
		C.HoldUltimate = 0.92f;
		C.UltimateLandedS = LandedS;
		FBSHeroAnimator A(C);
		A.OnUltimate();
		AnimTestSettle(A, 0.f, AtS);
		A.ConsumeCommands();
		if (bJump) { A.OnJump(); } else { A.OnRecall(); }
		return A.ConsumeCommands().Num();
	};
	for (const bool bJump : {true, false})
	{
		BS_EQ("en l'air : l'ultime garde le corps", Pressed(0.46f, 0.3f, bJump), 0);
		BS_EQ("retombé : le geste demandé joue", Pressed(0.46f, 0.55f, bJump), 1);
		BS_EQ("sans la clé : comme avant", Pressed(0.f, 0.55f, bJump), 0);
	}
	BS_PASS;
}

BS_TEST(FBSAnimHeroTailTest, "BestSlayer.Animation.HeroClipTailFadesWhenMoving")
{
	FBSHeroAnimator Still(AnimTestHeroConfig());
	FBSHeroAnimator Moving(AnimTestHeroConfig());
	Still.OnSkill();
	Moving.OnSkill();
	FBSClipCommand Out;
	for (int32 I = 0; I < 30; ++I)   // 0,5 s : le geste tenu (0,4 s par défaut) est passé
	{
		Still.Tick(AnimTestGround(0.f), Out);
	}
	BS_TRUE("Sans clip de lancer, le repos reprend", Still.GetCurrent() == FString("ual__Sword_Idle"));
	Still.OnDash();
	Moving.OnDash();
	for (int32 I = 0; I < 15; ++I)   // 0,25 s : dash tenu 0,22 s, fin du clip à effacer
	{
		Still.Tick(AnimTestGround(0.f), Out);
		Moving.Tick(AnimTestGround(0.f), Out);
	}
	BS_TRUE("Immobile : la fin du dash va au bout", !Still.Tick(AnimTestGround(0.f), Out) && Still.GetCurrent() == FString("kit__dash"));
	Moving.ConsumeCommands();
	const bool bPlayed = Moving.Tick(AnimTestGround(6.f), Out);
	// Pas de démarrage de course depuis un dash (seulement depuis le repos) : le cycle de course reprend aussitôt
	BS_TRUE("En mouvement : la fin s'efface, la course reprend", bPlayed && Out.Clip == FString("ual__Jog_Fwd_Loop"));
	BS_EQ("Rien d'autre en file", Moving.ConsumeCommands().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAnimHeroRestVariantTest, "BestSlayer.Animation.HeroRestVariantsNeverRepeat")
{
	FBSHeroAnimator A(AnimTestHeroConfig(), 42);
	FBSClipCommand Out;
	FString Last;
	int32 Variants = 0;
	for (int32 Frame = 0; Frame < 60 * 60; ++Frame)
	{
		FBSHeroAnimInput In = AnimTestGround(0.f);
		In.bClipFinished = Frame % 200 == 199;   // les variantes finissent de temps en temps
		if (A.Tick(In, Out) && Out.Clip != FString("ual__Sword_Idle"))
		{
			BS_TRUE("Une variante n'est jamais rejouée deux fois de suite", Out.Clip != Last);
			BS_NEAR("Fondu d'entrée de poses > rest", Out.Blend, 0.3f, 1e-6);
			Last = Out.Clip;
			++Variants;
		}
	}
	BS_TRUE("Plusieurs variantes en une minute d'attente", Variants >= 3);
	FBSHeroAnimConfig NoRest = AnimTestHeroConfig();
	NoRest.RestVariants.Reset();
	FBSHeroAnimator B(NoRest);
	B.Tick(AnimTestGround(0.f), Out);
	BS_FALSE("Sans variante : l'idle seul", B.Tick(AnimTestGround(0.f, 100.f), Out));
	BS_PASS;
}

BS_TEST(FBSAnimHeroJumpPlungeDeathTest, "BestSlayer.Animation.HeroJumpPlungeAndDeath")
{
	FBSHeroAnimator A(AnimTestHeroConfig());
	A.OnSwing(0, false, 0.05f, 0.3f);
	A.ConsumeCommands();
	A.OnJump();
	BS_EQ("Saut pendant un coup : le coup reste à l'écran", A.ConsumeCommands().Num(), 0);
	AnimTestSettle(A, 0.f, 2.f);
	A.OnJump();
	TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Impulsion du saut", C.Num() == 1 && C[0].Clip == FString("kit__jump_start"));
	A.OnPlungeStart();
	C = A.ConsumeCommands();
	BS_TRUE("Estoc plongeant : lame vers le sol", C.Num() == 1 && C[0].Clip == FString("proc__plunge_dive"));
	BS_NEAR("Fondu de poses > plunge > dive_blend_s", C[0].Blend, 0.07f, 1e-6);
	A.OnPlungeLand();
	C = A.ConsumeCommands();
	BS_TRUE("Lame plantée", C.Num() == 1 && C[0].Clip == FString("proc__plunge_plant"));
	BS_NEAR("Tenu plant_hold_s", A.GetLock(), 0.36f, 1e-6);
	A.OnDeath();
	C = A.ConsumeCommands();
	BS_TRUE("Mort", C.Num() == 1 && C[0].Clip == FString("death"));
	A.OnHurt(FVector::ZeroVector, 20.f);
	FBSClipCommand Out;
	BS_FALSE("Mort : plus rien ne joue", A.Tick(AnimTestGround(6.f), Out) || A.ConsumeCommands().Num() > 0);
	A.OnRespawn();
	BS_TRUE("Réapparition : la locomotion reprend", A.Tick(AnimTestGround(0.f), Out) && Out.Clip == FString("ual__Sword_Idle"));
	BS_PASS;
}

BS_TEST(FBSAnimHeroFlinchTest, "BestSlayer.Animation.HeroFlinchLeansAwayFromAttacker")
{
	BS_NEAR("Enveloppe : sommet en rise", FBSHeroFlinch::Envelope(0.05f, 0.05f, 0.3f), 1.f, 1e-6);
	BS_NEAR("Enveloppe : mi-montée", FBSHeroFlinch::Envelope(0.025f, 0.05f, 0.3f), 0.5f, 1e-6);
	BS_NEAR("Enveloppe : retour au carré", FBSHeroFlinch::Envelope(0.2f, 0.05f, 0.3f), 0.25f, 1e-6);
	BS_NEAR("Enveloppe : fini", FBSHeroFlinch::Envelope(0.35f, 0.05f, 0.3f), 0.f, 1e-6);
	const FVector Fwd(1.0, 0.0, 0.0);
	const FVector Up(0.0, 0.0, 1.0);
	FBSHeroFlinch F;
	F.Push(FVector(-1.0, 0.0, 0.0), 1.f);   // attaquant devant : poussé vers l'arrière
	F.Tick(0.05f, false, 0.05f, 0.3f);
	FVector Axis = FVector::ZeroVector;
	float Angle = 0.f;
	BS_TRUE("Réaction active", F.AxisAngle(Fwd, Up, 16.f, 0.05f, 0.3f, 0.8f, Axis, Angle));
	BS_NEAR("16° au sommet", Angle, FMath::DegreesToRadians(16.f), 1e-4);
	BS_NEAR("Penche vers l'arrière : axe = haut × arrière", Axis.Y, -1.0, 1e-5);
	FBSHeroFlinch Side;
	Side.Push(FVector(0.0, -1.0, 0.0), 1.f);
	Side.Tick(0.05f, true, 0.05f, 0.3f);
	BS_FALSE("Gel sur coup : la réaction n'a pas commencé", Side.AxisAngle(Fwd, Up, 16.f, 0.05f, 0.3f, 0.8f, Axis, Angle));
	Side.Tick(0.05f, false, 0.05f, 0.3f);
	Side.AxisAngle(Fwd, Up, 16.f, 0.05f, 0.3f, 0.8f, Axis, Angle);
	BS_NEAR("Coup de côté : 80 % de l'angle", Angle, FMath::DegreesToRadians(16.f) * 0.8f, 1e-4);
	BS_PASS;
}

// --- Ennemis -----------------------------------------------------------------------------------------------------

BS_TEST(FBSAnimCrowdHashTest, "BestSlayer.Animation.CrowdVarietyMatchesGodotHash")
{
	// Valeurs de crowd_variety.gd > unit (entiers 64 bits de GDScript)
	BS_NEAR("unit(12345, 1)", BSCrowdVariety::Unit(12345, 1), 0.37505948543548584, 1e-7);
	BS_NEAR("unit(12345, 11)", BSCrowdVariety::Unit(12345, 11), 0.4412340521812439, 1e-7);
	BS_NEAR("unit(987654321, 31)", BSCrowdVariety::Unit(987654321, 31), 0.980073094367981, 1e-7);
	BS_NEAR("unit(-42, 71) : décalage arithmétique", BSCrowdVariety::Unit(-42, 71), 0.9093537330627441, 1e-7);
	const FBSEnemyAnimConfig C = AnimTestEnemyConfig();
	BS_NEAR("Allure de move : 1 ± 0,09", BSCrowdVariety::RateMult(C.Variety, 12345, FString("move")), 1.f + (2.f * BSCrowdVariety::Unit(12345, 12) - 1.f) * 0.09f, 1e-6);
	BS_NEAR("Jamais sur la préparation", BSCrowdVariety::RateMult(C.Variety, 12345, FString("attack_windup")), 1.f, 1e-9);
	BS_NEAR("Départ de boucle propre", BSCrowdVariety::LoopStart(C.Variety, 12345, FString("idle"), 2.f), BSCrowdVariety::Unit(12345, 31) * 2.f, 1e-6);
	BS_NEAR("Pas de départ décalé hors boucle", BSCrowdVariety::LoopStart(C.Variety, 12345, FString("attack"), 2.f), 0.f, 1e-9);
	FBSCrowdVarietyConfig Off;
	BS_NEAR("Variété coupée : allure 1", BSCrowdVariety::RateMult(Off, 12345, FString("move")), 1.f, 1e-9);
	BS_PASS;
}

BS_TEST(FBSAnimEnemyWindupTest, "BestSlayer.Animation.EnemyWindupMatchesTelegraph")
{
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 777, 50.f);
	A.OnSpawn();
	TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Apparition : idle", C.Num() == 1 && C[0].Clip == FString("idle"));
	BS_NEAR("Départ désynchronisé", C[0].Start, BSAnimMath::Wrap(777.f * 0.37f, 2.f), 1e-4);
	A.OnPhaseChanged(BSClipRules::EnemyWindup, 1.6f);
	C = A.ConsumeCommands();
	BS_TRUE("Préparation", C.Num() == 1 && C[0].Clip == FString("attack_windup"));
	BS_NEAR("Pose maximale à la fin de la préparation", C[0].Rate, 0.8f / 1.6f, 1e-6);
	A.OnPhaseChanged(BSClipRules::EnemyActive, 1.6f);
	C = A.ConsumeCommands();
	BS_TRUE("Coup", C.Num() == 1 && C[0].Clip == FString("attack") && C[0].bRestart);
	BS_NEAR("Tenu la moitié du clip", A.GetLock(), 0.5f, 1e-6);
	A.OnPhaseChanged(BSClipRules::EnemyStunned, 0.f);
	C = A.ConsumeCommands();
	BS_TRUE("Étourdi : coup reçu", C.Num() == 1 && C[0].Clip == FString("hit"));
	BS_PASS;
}

BS_TEST(FBSAnimEnemyHitTest, "BestSlayer.Animation.EnemyHitKeepsTelegraphReadable")
{
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 5, 50.f);
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyWindup;
	In.WindupTime = 1.f;
	In.Health = 40.f;
	In.LastHitPushLocal = FVector(0.0, 0.0, 1.0);
	FBSClipCommand Out;
	A.Tick(In, Out);
	BS_EQ("Touché pendant la préparation : pas de « hit »", A.ConsumeCommands().Num(), 0);
	BS_TRUE("Mais le corps encaisse un peu (vers l'arrière)", A.GetPose().Pitch > 0.f);
	In.Phase = BSClipRules::EnemyMove;
	In.Health = 30.f;
	A.Tick(In, Out);
	const TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("En marche : « hit »", C.Num() == 1 && C[0].Clip == FString("hit"));
	const float Own = BSCrowdVariety::RateMult(AnimTestEnemyConfig().Variety, 5, FString("hit"));
	BS_TRUE("Allure propre de l'instance", Own != 1.f);
	BS_NEAR("Appliquée au clip", C[0].Rate, Own, 1e-6);
	BS_NEAR("Tenu le clip entier", A.GetLock(), 0.4f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAnimEnemySameTickPhasesTest, "BestSlayer.Animation.EnemyShotPlaysWhenActiveLastsNoFrame")
{
	// Tireur : Active puis Recover dans le même tick, avant que l'image ne lise la phase
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 5, 50.f);
	A.OnPhaseChanged(BSClipRules::EnemyActive, 0.5f);
	A.OnPhaseChanged(BSClipRules::EnemyRecover, 0.5f);
	const TArray<FBSClipCommand> C = A.ConsumeCommands();
	BS_TRUE("Le tir est joué", C.Num() == 1 && C[0].Clip == FString("attack"));
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyRecover;
	In.Health = 50.f;
	FBSClipCommand Out;
	BS_FALSE("Et tenu : pas de retour à l'attente", A.Tick(In, Out));
	BS_PASS;
}

BS_TEST(FBSAnimEnemyNoCorpseTest, "BestSlayer.Animation.EnemyWithoutCorpseStaysSilent")
{
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 5, 50.f);
	A.OnDeath(false);
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyDead;
	FBSClipCommand Out;
	BS_FALSE("Aucun clip demandé", A.Tick(In, Out));
	BS_EQ("Rien en file", A.ConsumeCommands().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAnimEnemyHoldLoopTest, "BestSlayer.Animation.EnemyHeldWalkKeepsLooping")
{
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 5, 50.f);
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyMove;
	In.GroundSpeedMS = 3.f;
	In.Health = 50.f;
	FBSClipCommand Out;
	BS_TRUE("Marche", A.Tick(In, Out) && Out.Clip == FString("move") && Out.bLoop);
	A.OnDealtHit();
	BS_TRUE("Figée, elle boucle toujours", A.Tick(In, Out) && Out.Rate == 0.f && Out.bLoop);
	BS_PASS;
}

BS_TEST(FBSAnimHeroCadenceTest, "BestSlayer.Animation.HeroGestureLastsTheSameAtAnyFrameRate")
{
	for (const float Fps : {30.f, 60.f, 144.f})
	{
		FBSHeroAnimator A(AnimTestHeroConfig());
		A.OnSwing(0, false, 3.f / 60.f, 14.f / 60.f);
		FBSHeroAnimInput In = AnimTestGround(6.f);
		In.Dt = 1.f / Fps;
		FBSClipCommand Out;
		float Elapsed = 0.f;
		while (Elapsed < 1.f && !A.Tick(In, Out))
		{
			Elapsed += In.Dt;
		}
		BS_TRUE("La course reprend", Out.Clip == FString("ual__Jog_Fwd_Loop"));
		BS_NEAR("Après la durée du coup, à une image près", Elapsed, 14.f / 60.f, In.Dt + 1e-4f);
	}
	BS_PASS;
}

BS_TEST(FBSAnimEnemyHoldTest, "BestSlayer.Animation.EnemyFreezesWhenItsBlowLands")
{
	FBSEnemyAnimator A(AnimTestEnemyConfig(), 9, 50.f);
	A.OnPhaseChanged(BSClipRules::EnemyActive, 0.5f);
	A.ConsumeCommands();
	A.OnDealtHit();
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyActive;
	In.Health = 50.f;
	FBSClipCommand Out;
	BS_TRUE("Coup porté : le geste se fige", A.Tick(In, Out) && Out.Rate == 0.f && !Out.bRestart);
	In.Phase = BSClipRules::EnemyRecover;
	for (int32 I = 0; I < 3; ++I)
	{
		A.Tick(In, Out);
	}
	BS_TRUE("Fin du gel", A.Tick(In, Out) && !A.IsHeld());
	BS_NEAR("Le retour au repos reprend, ralenti (recover_rate)", Out.Rate, 0.75f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAnimEnemyMoveTest, "BestSlayer.Animation.EnemyMoveRateFollowsSpeed")
{
	FBSEnemyAnimConfig Cfg = AnimTestEnemyConfig();
	Cfg.Variety.RateJitter = 0.f;
	FBSEnemyAnimator A(Cfg, 3, 50.f);
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyMove;
	In.Health = 50.f;
	In.GroundSpeedMS = 1.5f;
	In.MoveSpeedMS = 3.f;
	FBSClipCommand Out;
	BS_TRUE("Marche", A.Tick(In, Out) && Out.Clip == FString("move") && Out.bRestart);
	BS_NEAR("Allure bornée à 0,6", Out.Rate, 0.6f, 1e-6);
	BS_NEAR("Reprend sa boucle à sa propre phase", Out.Start, BSCrowdVariety::Unit(3, 32) * 1.f, 1e-6);
	In.GroundSpeedMS = 4.5f;
	BS_TRUE("Marche plus vite : vitesse seule", A.Tick(In, Out) && !Out.bRestart);
	BS_NEAR("Allure 1,5", Out.Rate, 1.5f, 1e-6);
	BS_TRUE("La petarde qui explose ne laisse pas de dépouille", !FBSEnemyAnimator::LeavesCorpse(FString("petard"), BSClipRules::EnemyActive));
	BS_TRUE("Le Faucheur, si", FBSEnemyAnimator::LeavesCorpse(FString("faucheur"), BSClipRules::EnemyActive));
	BS_PASS;
}

BS_TEST(FBSAnimEnemyWeightTest, "BestSlayer.Animation.EnemyWeightLeansBackThenStrikes")
{
	const FBSEnemyAnimConfig Cfg = AnimTestEnemyConfig();
	const FBSWeightPose End = BSAttackWeight::Pose(BSClipRules::EnemyWindup, 1.f, Cfg.Weight);
	BS_NEAR("Fin de préparation : buste en arrière de 14°", End.Lean, -FMath::DegreesToRadians(14.f), 1e-6);
	BS_NEAR("Accroupi de 12 cm", End.Crouch, 0.12f, 1e-6);
	const FBSWeightPose Strike = BSAttackWeight::Pose(BSClipRules::EnemyActive, 0.f, Cfg.Weight);
	BS_NEAR("Frappe : bascule de 22° vers l'avant", Strike.Lean, FMath::DegreesToRadians(22.f), 1e-6);
	const FBSWeightPose Hold = BSAttackWeight::Pose(BSClipRules::EnemyRecover, 0.3f, Cfg.Weight);
	BS_NEAR("Déséquilibre tenu au début de la récupération", Hold.Lean, FMath::DegreesToRadians(22.f) * 0.7f, 1e-6);
	const FBSWeightPose Back = BSAttackWeight::Pose(BSClipRules::EnemyRecover, 1.f, Cfg.Weight);
	BS_NEAR("Redressé à la fin", Back.Lean, 0.f, 1e-6);

	FBSEnemyAnimator A(Cfg, 11, 50.f);
	FBSEnemyAnimInput In;
	In.Dt = 1.f / 60.f;
	In.Phase = BSClipRules::EnemyWindup;
	In.WindupTime = 1.f;
	In.Health = 50.f;
	FBSClipCommand Out;
	for (int32 I = 0; I <= 60; ++I)
	{
		In.PhaseTime = I / 60.f;
		A.Tick(In, Out);
	}
	BS_TRUE("Au bout de l'armement le modèle est penché en arrière", A.GetPose().Pitch > 0.1f);
	BS_TRUE("Et accroupi", A.GetPose().Offset.Y < -0.05);
	const FBSStrikeStyle S = A.GetStrikeStyle();
	BS_NEAR("Buste enroulé de son côté", A.GetPose().Yaw, S.Twist * S.Side, 0.05);
	BS_PASS;
}

BS_TEST(FBSAnimEnemyFlinchSpringTest, "BestSlayer.Animation.EnemyFlinchSpringSettles")
{
	const FBSEnemyAnimConfig Cfg = AnimTestEnemyConfig();
	const FBSFlinchKick Front = BSCrowdVariety::FlinchKick(Cfg.Variety, FVector(0.0, 0.0, 1.0), false, false);
	BS_NEAR("Coup de face : buste en arrière", Front.Spin.X, 3.6, 1e-6);
	const FBSFlinchKick Heavy = BSCrowdVariety::FlinchKick(Cfg.Variety, FVector(1.0, 0.0, 0.0), true, false);
	BS_NEAR("Coup lourd de gauche : roulis vers la gauche négatif", Heavy.Spin.Y, -7.5, 1e-6);
	BS_NEAR("Recul d'un pas", Heavy.Step.X, 0.35, 1e-6);
	BS_TRUE("Chancelle", Heavy.bSoft);
	const FBSFlinchKick Tele = BSCrowdVariety::FlinchKick(Cfg.Variety, FVector(0.0, 0.0, 1.0), true, true);
	BS_NEAR("Pendant le télégraphe : réaction à 20 %", Tele.Spin.X, 7.5 * 0.2, 1e-6);
	BS_FALSE("Ni recul ni chancellement", Tele.bSoft);
	FVector2D X(0.0, 0.0);
	FVector2D V(3.6, 0.0);
	float Peak = 0.f;
	for (int32 I = 0; I < 120; ++I)
	{
		BSCrowdVariety::FlinchStep(Cfg.Variety, X, V, 1.f / 60.f, false);
		Peak = FMath::Max(Peak, static_cast<float>(X.X));
	}
	BS_TRUE("Le buste part", Peak > 0.1f);
	BS_NEAR("Puis revient au repos", X.X, 0.0, 1e-3);
	BS_PASS;
}

// --- Boss --------------------------------------------------------------------------------------------------------

BS_TEST(FBSAnimBossTimingTest, "BestSlayer.Animation.BossWindupAndIntroFitTheirDuration")
{
	FBSBossAnimator A(AnimTestBossConfig(), 1000.f);
	FBSClipCommand Out;
	BS_TRUE("Entrée", A.Tick(AnimTestBossIn(BSClipRules::BossIntro, 1000.f), Out) && Out.Clip == FString("intro"));
	BS_NEAR("Étirée sur intro_time", Out.Rate, 3.f / 2.5f, 1e-6);
	TArray<FBSBossAnimCue> Cues = A.ConsumeCues();
	BS_TRUE("Son et réplique d'entrée", Cues.Num() == 1 && Cues[0].SoundEvent == FString("bos_contremaitre_intro") && Cues[0].bVoice);
	FBSBossAnimInput W = AnimTestBossIn(BSClipRules::BossWindup, 1000.f, "leap");
	W.WindupS = 0.75f;
	BS_TRUE("Préparation du bond (alias windup_furnace)", A.Tick(W, Out) && Out.Clip == FString("windup_furnace"));
	BS_NEAR("Pose maximale à la fin de la préparation", Out.Rate, 1.5f / 0.75f, 1e-6);
	BS_FALSE("Rien de plus tant que la préparation dure", A.Tick(W, Out));
	FBSBossAnimInput Ram = AnimTestBossIn(BSClipRules::BossActive, 1000.f, "ram");
	BS_TRUE("Charge", A.Tick(Ram, Out) && Out.Clip == FString("attack_ram") && Out.bLoop);
	FBSBossAnimInput Rec = AnimTestBossIn(BSClipRules::BossRecover, 1000.f, "ram");
	BS_TRUE("La récupération coupe l'attaque en boucle", A.Tick(Rec, Out) && Out.Clip == FString("idle"));
	BS_PASS;
}

BS_TEST(FBSAnimBossStagingTest, "BestSlayer.Animation.BossBreathesAfterStaging")
{
	FBSBossAnimator A(AnimTestBossConfig(), 1000.f);
	A.OnSpawn();
	FBSClipCommand Out;
	FBSBossAnimInput In;
	In.Dt = 1.f / 60.f;
	In.State = BSClipRules::BossChoose;
	In.Health = 1000.f;
	A.Tick(In, Out);
	A.ConsumeCommands();
	BS_FALSE("Garde déjà en cours : rien à relancer", A.Tick(In, Out));
	A.OnStagingEnded(); // la mise en scène a joué son cri sans passer par l'animateur
	In.bClipFinished = true;
	BS_TRUE("La garde repart", A.Tick(In, Out));
	BS_TRUE("Garde", A.GetCurrent() == FString("idle"));
	BS_PASS;
}

BS_TEST(FBSAnimBossHitCooldownTest, "BestSlayer.Animation.BossHitDoesNotStutter")
{
	FBSBossAnimator A(AnimTestBossConfig(), 1000.f);
	FBSClipCommand Out;
	FBSBossAnimInput In = AnimTestBossIn(BSClipRules::BossChoose, 1000.f);
	for (int32 I = 0; I < 60; ++I)
	{
		A.Tick(In, Out);
	}
	A.ConsumeCommands();
	In.Health = 990.f;
	A.Tick(In, Out);
	BS_EQ("Touché en choisissant : « hit »", A.ConsumeCommands().Num(), 1);
	int32 Hits = 0;
	for (int32 I = 0; I < 60; ++I)   // un combo d'une seconde : 1 coup par image
	{
		In.Health -= 1.f;
		A.Tick(In, Out);
		Hits += A.ConsumeCommands().Num();
	}
	BS_EQ("Pas de nouveau « hit » avant clip + 0,6 s", Hits, 0);
	for (int32 I = 0; I < 10; ++I)
	{
		In.Health -= 1.f;
		A.Tick(In, Out);
		Hits += A.ConsumeCommands().Num();
	}
	BS_EQ("Puis un seul", Hits, 1);
	FBSBossAnimInput Windup = AnimTestBossIn(BSClipRules::BossWindup, In.Health - 5.f, "ram");
	A.Tick(AnimTestBossIn(BSClipRules::BossChoose, In.Health), Out);
	A.ConsumeCommands();
	for (int32 I = 0; I < 120; ++I)
	{
		Windup.Health -= 1.f;
		A.Tick(Windup, Out);
	}
	BS_EQ("Jamais pendant une préparation", A.ConsumeCommands().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAnimBossForcedAndStepsTest, "BestSlayer.Animation.BossForcedClipAndFootsteps")
{
	FBSBossAnimator A(AnimTestBossConfig(), 1000.f);
	FBSClipCommand Out;
	FBSBossAnimInput In = AnimTestBossIn(BSClipRules::BossChoose, 1000.f);
	In.ForcedClip = FString("windup_ram");
	In.ForcedClipS = 0.5f;
	BS_TRUE("Clip imposé par le script du boss", A.Tick(In, Out) && Out.Clip == FString("windup_ram"));
	BS_NEAR("Joué dans la durée voulue", Out.Rate, 2.f, 1e-6);
	BS_FALSE("Pas relancé", A.Tick(In, Out));
	In.ForcedClip = FString();
	In.GroundSpeedMS = 3.f;
	In.MoveSpeedMS = 3.f;
	A.Tick(In, Out);
	A.ConsumeCues();
	int32 Steps = 0;
	for (int32 I = 0; I < 60; ++I)
	{
		A.Tick(In, Out);
		for (const FBSBossAnimCue& C : A.ConsumeCues())
		{
			Steps += C.Kind == FBSBossAnimCue::EKind::Step ? 1 : 0;
		}
	}
	BS_EQ("Un pas toutes les 0,5 s à vitesse 1", Steps, 2);
	BS_PASS;
}

#endif

// --- Données : copie fidèle des constantes du jeu Godot (cloud seulement : fixture générée par animation.fixture.sh) --

#if defined(BS_CLOUD_TESTS) && __has_include("BSAnimParityFixture.h")
#include <cstring>
#include "BSAnimParityFixture.h"

BS_TEST(FBSAnimDataParityTest, "BestSlayer.Animation.DataMatchesGodot")
{
	using namespace BSAnimParityFixture;
	BS_TRUE("KIT_CLIPS lus dans hero_animator.gd", StringCount >= 20);
	for (const FStr& S : Strings)
	{
		if (std::strcmp(S.Godot, S.Json) != 0)
		{
			BSCloud::Fail(S.Name, std::string(S.Godot) + " (Godot) ≠ " + S.Json + " (animation.json)");
		}
	}
	for (const FNum& N : Numbers)
	{
		BS_NEAR(N.Name, N.Json, N.Godot, 1e-9);
	}
	BS_EQ("Une clé de clip par pièce du kit", HeroKeyCount, static_cast<int>(EBSHeroAnim::Count));
	for (int32 I = 0; I < static_cast<int32>(EBSHeroAnim::Count); ++I)
	{
		bool bFound = false;
		for (const char* K : HeroKeys)
		{
			bFound = bFound || std::strcmp(K, BSHeroAnim::Key(static_cast<EBSHeroAnim>(I))) == 0;
		}
		if (!bFound)
		{
			BSCloud::Fail("Clé absente de animation.json", BSHeroAnim::Key(static_cast<EBSHeroAnim>(I)));
		}
	}
	BS_PASS;
}
#endif
