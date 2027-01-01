// Tests du combat du Fantassin : chaque coup, le dash, la percée, l'estoc plongeant, les dégâts et le hit-stop.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Combat; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh
// Les durées attendues sont comptées en ticks de 60 Hz depuis le clic (tick 1), comme dans le jeu Godot.

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSAttackRunner.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSDashModel.h"
#include "Combat/BSFeedbackModels.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHitGeometry.h"
#include "BSCombatTestUtil.h"

using BSCombatTestUtil::FBody;
using BSCombatTestUtil::FantassinConfig;

// --- Formules (GDD Combat F1, F3, F5, F7, F9) ------------------------------------------------------------------

BS_TEST(FBSCombatMathDamageArmorTest, "BestSlayer.Combat.Math.DamageAppliesArmorAndCrit")
{
	// 12 × (1 − 10 / 110) = 10,9 → 11 ; critique ×2 → 22 ; base 0 → aucun dégât ; jamais moins de 1
	BS_EQ("Coup 1 contre 10 d'armure", BSCombatMath::ResolveDamage(12.f, 1.f, false, 2.f, 0.f, 10.f, true), 11);
	BS_EQ("Critique", BSCombatMath::ResolveDamage(12.f, 1.f, true, 2.f, 0.f, 10.f, true), 22);
	BS_EQ("Base nulle", BSCombatMath::ResolveDamage(0.f, 1.f, false, 2.f, 0.f, 0.f, true), 0);
	BS_EQ("Minimum de 1", BSCombatMath::ResolveDamage(0.2f, 1.f, false, 2.f, 0.f, 0.f, true), 1);
	BS_EQ("Armure plafonnée à 60 %", BSCombatMath::ResolveDamage(100.f, 1.f, false, 2.f, 0.f, 10000.f, true), 40);
	BS_EQ("Armure ignorée hors physique", BSCombatMath::ResolveDamage(30.f, 1.f, false, 2.f, 0.f, 50.f, false), 30);
	BS_PASS;
}

BS_TEST(FBSCombatMathKnockbackTest, "BestSlayer.Combat.Math.KnockbackDistanceAndInterrupt")
{
	// F5 : 14² / 60 = 3,27 m ; F7 : 14 m/s interrompt, 4 m/s non, un Élite jamais
	BS_NEAR("Recul du finisher (m)", BSCombatMath::KnockbackDistance(14.f, 0.f), 196.0 / 60.0, 1e-4);
	BS_NEAR("Résistance bornée à 80 %", BSCombatMath::EffectiveKnockback(10.f, 2.f), 2.0, 1e-5);
	BS_TRUE("Finisher interrompt", BSCombatMath::Interrupts(14.f, 0.f, false));
	BS_FALSE("Coup 1 n'interrompt pas", BSCombatMath::Interrupts(4.f, 0.f, false));
	BS_FALSE("Élite jamais interrompu", BSCombatMath::Interrupts(30.f, 0.f, true));
	BS_EQ("F9 : la pause en cours n'est pas raccourcie", BSCombatMath::HitstopEnd(20, 10, 5), 20);
	BS_EQ("F3 : vitesse ×2", BSCombatMath::PhaseTicks(22, 2.f), 11);
	BS_EQ("F3 : vitesse plancher 0,3", BSCombatMath::PhaseTicks(3, 0.1f), 10);
	BS_PASS;
}

// --- Déroulé d'un coup (F3, F4) --------------------------------------------------------------------------------

BS_TEST(FBSCombatRunnerPhasesTest, "BestSlayer.Combat.Runner.PhasesThenComboWindow")
{
	FBSAttackRunner R;
	R.ComboWindowTicks = 24;
	R.Start({3, 3, 8});
	int32 Actives = 0;
	int32 DoneAt = -1;
	int32 WindowAtRecovery = 0;
	for (int32 T = 1; T <= 20 && DoneAt < 0; ++T)
	{
		const FBSAttackRunner::EEvent E = R.Step();
		Actives += E == FBSAttackRunner::EEvent::Active ? 1 : 0;
		if (T == 6) { WindowAtRecovery = R.ComboWindowLeft; }
		if (E == FBSAttackRunner::EEvent::Done) { DoneAt = T; }
	}
	BS_EQ("3 ticks actifs", Actives, 3);
	BS_EQ("Fin au 14e tick (3 + 3 + 8)", DoneAt, 14);
	BS_EQ("Fenêtre de combo ouverte au début de la récupération", WindowAtRecovery, 24);
	BS_EQ("Fenêtre restante à la fin", R.ComboWindowLeft, 16);
	BS_PASS;
}

BS_TEST(FBSCombatRunnerSectorTest, "BestSlayer.Combat.Runner.SectorSweepsAndReverses")
{
	const FVector2D First = FBSAttackRunner::Sector(1, 3, 70.f, false);
	const FVector2D Last = FBSAttackRunner::Sector(3, 3, 70.f, false);
	const FVector2D Rev = FBSAttackRunner::Sector(1, 3, 70.f, true);
	BS_NEAR("Coup 1 commence à gauche", First.X, -70.0, 1e-4);
	BS_NEAR("Coup 1 finit à droite", Last.Y, 70.0, 1e-4);
	BS_NEAR("Coup 2 commence à droite", Rev.X, 70.0 * 1.0 / 3.0, 1e-3);
	BS_NEAR("Coup 2, premier tiers", Rev.Y, 70.0, 1e-4);
	BS_PASS;
}

// --- Combo : coup 1, coup 2, finisher, Moulinet ---------------------------------------------------------------

BS_TEST(FBSCombatCoup1Test, "BestSlayer.Combat.Combo.Coup1TimingDamageAndArc")
{
	FBody B;
	B.Attack();
	BS_TRUE("Le clic lance le coup", B.Combat.IsAttacking());
	BS_EQ("Coup 1", B.Combat.ComboStep(), 0);
	const FBSHitSpec Hit = B.Combat.CurrentHit();
	BS_NEAR("Dégâts du coup 1 (fantassin.json)", Hit.Damage, 12.0, 1e-5);
	BS_NEAR("Recul du coup 1", Hit.Knockback, 4.0, 1e-5);
	BS_TRUE("Étiquette combo", Hit.Tag == EBSHitTag::Combo);
	B.Run(2);
	BS_EQ("Rien ne frappe pendant la préparation (3 ticks)", B.Count(EBSCombatEvent::SwingActive), 0);
	B.Step(); // tick 4 : premier tick actif
	// Premier tick actif : secteur de gauche + cible collée (disque de close_range)
	BS_EQ("Tick actif 1 : secteur + disque collé", B.Count(EBSCombatEvent::SwingActive), 2);
	const FBSCombatEventData First = B.Log[1];
	BS_TRUE("Le premier tick actif s'annonce (son, traînée)", First.IsFirstActive());
	BS_NEAR("Portée du coup (m)", First.Reach, 2.8, 1e-5);
	BS_TRUE("Le premier tiers balaie à gauche (lacet négatif)", BSHitGeometry::YawFromDir(First.Dir) < -40.f);
	B.Run(2);
	BS_FALSE("Les suivants ne le sont plus", B.Last(EBSCombatEvent::SwingActive).IsFirstActive());
	BS_EQ("3 ticks actifs en tout (+ disque)", B.Count(EBSCombatEvent::SwingActive), 4);
	BS_TRUE("Le dernier tiers balaie à droite", BSHitGeometry::YawFromDir(B.Last(EBSCombatEvent::SwingActive).Dir) > 40.f);
	B.Run(7);
	BS_TRUE("Encore en récupération au tick 13", B.Combat.IsAttacking());
	B.Step();
	BS_FALSE("Coup fini au tick 14", B.Combat.IsAttacking());
	BS_EQ("Fin du coup signalée", B.Count(EBSCombatEvent::SwingEnd), 1);
	BS_PASS;
}

BS_TEST(FBSCombatOrbArcTest, "BestSlayer.Combat.Combo.OrbReflectedOnWholeArc")
{
	// hero_attack.gd > deal_hits : l'orbe est cherché sur tout l'arc du coup dès le premier tick actif, pas dans la
	// tranche balayée. Ici, un orbe à 80° à droite alors que le coup 1 commence à gauche.
	const FVector Orb(2.0 * FMath::Cos(FMath::DegreesToRadians(80.f)), 2.0 * FMath::Sin(FMath::DegreesToRadians(80.f)), 1.0);
	const auto Reflects = [&Orb](const FBody& B, const FVector& Feet)
	{
		FBSHeroCombat::FOrbSector Arc;
		return B.Combat.OrbSector(Arc) && BSHitGeometry::OrbWedgeHits(Feet, Arc.Dir, Arc.Reach, Arc.HalfAngleDeg,
			FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ, Feet + Orb, 0.1f, 0.3f);
	};
	FBody B;
	B.Attack();
	B.Run(2);
	BS_FALSE("Rien pendant la préparation", Reflects(B, B.Pos));
	B.Step(); // premier tick actif
	const FBSCombatEventData Slice = B.Log[1];
	BS_FALSE("La tranche du premier tick n'y est pas", BSHitGeometry::OrbWedgeHits(B.Pos, Slice.Dir, Slice.Reach, Slice.HalfAngleDeg,
		FBSHeroCombat::SwingMinZ, FBSHeroCombat::SwingMaxZ, B.Pos + Orb, 0.1f, 0.3f));
	BS_TRUE("Orbe renvoyé dès le premier tick actif", Reflects(B, B.Pos));
	B.Run(2);
	BS_TRUE("Et jusqu'au dernier", Reflects(B, B.Pos));
	B.Step();
	BS_FALSE("Plus rien en récupération", Reflects(B, B.Pos));

	// Moulinet : le disque ne frappe qu'une fois, l'orbe se renvoie à chaque tick actif
	FBody M;
	M.Attack();
	M.Run(14);
	M.Attack();
	M.Run(33);
	M.Attack();
	BS_TRUE("Moulinet", M.Combat.IsMoulinet());
	M.Run(21);
	int32 Ticks = 0;
	for (int32 I = 0; I < 8; ++I)
	{
		M.Step();
		Ticks += Reflects(M, M.Pos) ? 1 : 0;
	}
	BS_EQ("Quatre ticks actifs", Ticks, 4);
	BS_PASS;
}

BS_TEST(FBSCombatCoup2Test, "BestSlayer.Combat.Combo.Coup2InWindowReversesArc")
{
	FBody B;
	B.Attack();
	B.Run(14); // tick 15
	B.Attack(); // tick 16 : fenêtre encore ouverte
	BS_EQ("Coup 2", B.Combat.ComboStep(), 1);
	BS_NEAR("Dégâts du coup 2", B.Combat.CurrentHit().Damage, 12.0, 1e-5);
	B.Run(13);
	TArray<float> Yaws; // lacet de chaque tick actif du coup 2 (secteurs, hors disque collé)
	for (const FBSCombatEventData& E : B.Log)
	{
		if (E.Type == EBSCombatEvent::SwingActive && E.Step == 1 && !E.bDisc) { Yaws.Add(BSHitGeometry::YawFromDir(E.Dir)); }
	}
	BS_EQ("3 ticks actifs balayés", Yaws.Num(), 3);
	BS_TRUE("Le coup 2 commence à droite", Yaws[0] > 40.f);
	BS_TRUE("Le coup 2 finit à gauche", Yaws[2] < -40.f);
	BS_PASS;
}

BS_TEST(FBSCombatFinisherTest, "BestSlayer.Combat.Combo.FinisherTimingDamageAndFeel")
{
	FBody B;
	B.Attack();
	B.Run(14);
	B.Attack();
	B.Run(14);
	B.Attack();
	BS_EQ("Finisher", B.Combat.ComboStep(), 2);
	BS_TRUE("C'est le finisher", B.Combat.IsFinisher());
	const FBSHitSpec Hit = B.Combat.CurrentHit();
	BS_NEAR("Dégâts du finisher", Hit.Damage, 30.0, 1e-5);
	BS_NEAR("Recul du finisher", Hit.Knockback, 14.0, 1e-5);
	BS_TRUE("Étiquette finisher", Hit.Tag == EBSHitTag::Finisher);
	BS_EQ("Préparation de 22 ticks", B.Combat.GetRunner().TotalTicks(), 22 + 4 + 14);
	const FBSHitFeedback Fb = B.Combat.ReportHits(EBSHitSource::Swing, 2, false);
	BS_EQ("Arrêt sur image du finisher (ms)", Fb.HitstopMs, 100);
	BS_NEAR("Secousse du finisher", Fb.Trauma, 0.55, 1e-5);
	BS_NEAR("Kick du finisher (m)", Fb.KickM, 0.09, 1e-5);
	B.Run(39); // fin du finisher (40 ticks)
	BS_FALSE("Finisher fini", B.Combat.IsAttacking());
	BS_EQ("Pas de fenêtre après le finisher", B.Combat.ComboWindowLeft(), 0);
	B.Attack();
	BS_EQ("Le combo repart au coup 1", B.Combat.ComboStep(), 0);
	BS_PASS;
}

BS_TEST(FBSCombatWindowExpiresTest, "BestSlayer.Combat.Combo.LateClickRestartsCombo")
{
	FBody B;
	B.Attack();
	B.Run(14 + 17); // fenêtre (16 ticks restants à la fin du coup) refermée
	B.Attack();
	BS_EQ("Clic tardif : coup 1", B.Combat.ComboStep(), 0);
	BS_PASS;
}

BS_TEST(FBSCombatBufferTest, "BestSlayer.Combat.Combo.ClickBufferedNearEndChains")
{
	FBody Early;
	Early.Attack();
	Early.Attack(); // tick 2 : 12 ticks restants > mémoire de 7 ticks, ignoré
	Early.Run(14);
	BS_FALSE("Clic trop tôt ignoré (audit, point 6)", Early.Combat.IsAttacking());

	FBody Late;
	Late.Attack();
	Late.Run(6);   // tick 7
	Late.Attack(); // tick 8 : 7 ticks restants, gardé en mémoire
	Late.Run(6);   // tick 14 : fin du coup 1, le coup 2 part tout seul
	BS_TRUE("Le coup 2 enchaîne seul", Late.Combat.IsAttacking());
	BS_EQ("Coup 2", Late.Combat.ComboStep(), 1);
	BS_PASS;
}

BS_TEST(FBSCombatMoulinetTest, "BestSlayer.Combat.Combo.PauseFinisherIsMoulinet")
{
	FBody B;
	B.Attack();
	B.Run(14);
	B.Attack();     // coup 2 au tick 16, fini au tick 29
	B.Run(33);      // tick 49 : fenêtre refermée, 20 ticks d'arrêt
	B.Attack();     // clic, clic, pause, clic
	BS_TRUE("Moulinet", B.Combat.IsMoulinet());
	BS_EQ("Pas du finisher", B.Combat.ComboStep(), 2);
	const FBSHitSpec Hit = B.Combat.CurrentHit();
	BS_NEAR("Dégâts : finisher × 1,25", Hit.Damage, 37.5, 1e-4);
	BS_NEAR("Recul du Moulinet", Hit.Knockback, 14.0, 1e-5);
	BS_TRUE("Étiquette Moulinet", Hit.Tag == EBSHitTag::Moulinet);
	B.Run(22);
	const FBSCombatEventData Spin = B.Last(EBSCombatEvent::SwingActive);
	BS_TRUE("Tour complet (disque)", Spin.bDisc);
	BS_TRUE("Le Moulinet s'annonce aussi une fois", Spin.IsFirstActive());
	BS_NEAR("Portée × 1,3", Spin.Reach, 2.8 * 1.3, 1e-4);
	B.Run(3);
	BS_EQ("Un seul disque pour le Moulinet (coups 1 et 2 : 3 secteurs + 1 disque collé chacun)", B.Count(EBSCombatEvent::SwingActive), 4 + 4 + 1);

	FBody Fast; // clic dans la fenêtre : finisher normal
	Fast.Attack();
	Fast.Run(14);
	Fast.Attack();
	Fast.Run(15); // tick 31
	Fast.Attack();
	BS_FALSE("Clic dans la fenêtre : pas de Moulinet", Fast.Combat.IsMoulinet());
	BS_EQ("Finisher normal", Fast.Combat.ComboStep(), 2);

	FBody Slow; // pause trop longue (> 40 ticks) : le combo repart
	Slow.Attack();
	Slow.Run(14);
	Slow.Attack();
	Slow.Run(60);
	Slow.Attack();
	BS_FALSE("Pause trop longue", Slow.Combat.IsMoulinet());
	BS_EQ("Coup 1", Slow.Combat.ComboStep(), 0);
	BS_PASS;
}

BS_TEST(FBSCombatOneHitPerSwingTest, "BestSlayer.Combat.Combo.TargetHitOncePerSwing")
{
	FBody B;
	B.Attack();
	BS_TRUE("Première touche", B.Combat.RegisterTarget(42));
	BS_FALSE("Même coup : pas de seconde touche", B.Combat.RegisterTarget(42));
	BS_TRUE("Autre cible", B.Combat.RegisterTarget(7));
	B.Run(14);
	B.Attack();
	BS_TRUE("Coup suivant : la cible peut reprendre un coup", B.Combat.RegisterTarget(42));
	BS_PASS;
}

BS_TEST(FBSCombatSwingFeedbackTest, "BestSlayer.Combat.Feel.SwingTiers")
{
	FBody B;
	B.Attack();
	const FBSHitFeedback Miss = B.Combat.ReportHits(EBSHitSource::Swing, 0, false);
	BS_EQ("Raté : pas d'arrêt", Miss.HitstopMs, 0);
	const FBSHitFeedback Hit = B.Combat.ReportHits(EBSHitSource::Swing, 1, false);
	BS_EQ("Coup : 50 ms", Hit.HitstopMs, 50);
	BS_NEAR("Coup : secousse 0,25", Hit.Trauma, 0.25, 1e-5);
	BS_NEAR("Coup : kick 3 cm", Hit.KickM, 0.03, 1e-5);
	const FBSHitFeedback Crit = B.Combat.ReportHits(EBSHitSource::Swing, 1, true);
	BS_EQ("Critique : 90 ms", Crit.HitstopMs, 90);
	BS_NEAR("Critique : secousse 0,4", Crit.Trauma, 0.4, 1e-5);
	BS_NEAR("Critique : kick 6 cm", Crit.KickM, 0.06, 1e-5);
	BS_PASS;
}

BS_TEST(FBSCombatReflectFeedbackTest, "BestSlayer.Combat.Feel.ReflectOnlyFreezesAndShakes")
{
	// hero_attack.gd > deal_hits : un coup qui ne fait que renvoyer une orbe gèle et secoue au palier du coup
	// (finisher ou coup), sans kick ; le renvoi n'est pas une touche, le combo n'en sait rien
	FBody B;
	B.Attack();
	const int32 StepBefore = B.Combat.ComboStep();
	const FBSHitFeedback Fb = B.Combat.ReflectFeedback();
	BS_EQ("Renvoi : arrêt du coup (feedback.json > hit)", Fb.HitstopMs, B.Combat.GetConfig().HitstopHitMs);
	BS_EQ("Renvoi : 50 ms", Fb.HitstopMs, 50);
	BS_NEAR("Renvoi : secousse du coup", Fb.Trauma, B.Combat.GetConfig().ShakeHit, 1e-6);
	BS_NEAR("Renvoi : pas de kick", Fb.KickM, 0.0, 1e-6);
	BS_EQ("Le combo ne bouge pas", B.Combat.ComboStep(), StepBefore);
	BS_TRUE("La cible du coup reste libre", B.Combat.RegisterTarget(7));

	FBody F;
	F.Attack();
	F.Run(14);
	F.Attack();
	F.Run(14);
	F.Attack();
	BS_TRUE("C'est le finisher", F.Combat.IsFinisher());
	const FBSHitFeedback Fin = F.Combat.ReflectFeedback();
	BS_EQ("Renvoi au finisher : 100 ms", Fin.HitstopMs, F.Combat.GetConfig().HitstopFinisherMs);
	BS_NEAR("Renvoi au finisher : secousse du finisher", Fin.Trauma, F.Combat.GetConfig().ShakeFinisher, 1e-6);
	BS_NEAR("Renvoi au finisher : pas de kick", Fin.KickM, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSCombatSwingMovementTest, "BestSlayer.Combat.Combo.StepForwardAndSlowWalk")
{
	FBody Idle;
	Idle.Attack();
	BS_NEAR("Élan du coup (2,5 m/s, freiné de 1 m/s au tick)", Idle.Vel.X, 1.5, 1e-4);

	FBody Run;
	Run.Next.MoveDir = FVector(1, 0, 0);
	Run.Run(30);
	BS_NEAR("Course à 7 m/s", Run.Vel.X, 7.0, 1e-4);
	Run.Attack();
	Run.Run(10);
	BS_NEAR("Pendant le coup : 7 × 0,35 m/s", Run.Vel.X, 2.45, 1e-4);
	BS_PASS;
}

// --- Dash ----------------------------------------------------------------------------------------------------------

BS_TEST(FBSCombatDashTest, "BestSlayer.Combat.Dash.DistanceInvulnerabilityCooldown")
{
	FBody B;
	B.Next.MoveDir = FVector(0, 1, 0);
	B.DashPress();
	BS_TRUE("Dash lancé", B.Combat.IsDashing());
	BS_TRUE("Invulnérable pendant le dash", B.Combat.IsInvulnerable());
	const double Y0 = B.Pos.Y;
	B.Next.MoveDir = FVector(0, 0, 0);
	B.Run(9);
	BS_FALSE("Dash fini après 9 ticks", B.Combat.IsDashing());
	// Comme Godot : au 9e tick, end_dash remet la vitesse de course avant le déplacement.
	BS_NEAR("Distance : 8 ticks à 24 m/s + 1 à 7 m/s", B.Pos.Y - Y0, 8.0 * 24.0 / 60.0 + 7.0 / 60.0, 0.02);
	BS_NEAR("Sortie à la vitesse de course", B.Vel.Y, 7.0, 1.01);
	BS_EQ("Recharge de 42 ticks (0,7 s)", B.Combat.GetDash().CooldownTicksTotal, 42);
	B.Run(19);
	B.DashPress(); // tick 30 : encore en recharge, et la mémoire d'entrée expire avant la fin
	B.Run(10);
	BS_EQ("Pas de second dash pendant la recharge", B.Count(EBSCombatEvent::DashStart), 1);
	B.Run(5);
	B.DashPress();
	BS_EQ("Dash prêt après la recharge", B.Count(EBSCombatEvent::DashStart), 2);
	BS_PASS;
}

BS_TEST(FBSCombatDashCancelTest, "BestSlayer.Combat.Dash.CancelKeepsCombo")
{
	FBody B;
	B.Attack();
	B.Run(3);
	B.DashPress(); // tick 5 : en plein coup 1
	BS_FALSE("Le dash coupe le coup", B.Combat.IsAttacking());
	BS_TRUE("L'animation de coup est prévenue", B.Fired(EBSCombatEvent::AttackCancelled));
	BS_TRUE("Dash", B.Combat.IsDashing());
	B.Run(15);     // tick 20 : dash fini depuis 6 ticks
	B.Attack();    // tick 21 : hors fenêtre de percée, dans la fenêtre de combo
	BS_EQ("Le combo continue : coup 2", B.Combat.ComboStep(), 1);
	BS_FALSE("Pas de percée", B.Combat.IsLunging());
	BS_PASS;
}

BS_TEST(FBSCombatAirDashTest, "BestSlayer.Combat.Dash.OneAirDash")
{
	FBody B;
	B.Jump();
	B.Run(3);
	B.DashPress();
	BS_TRUE("Dash en l'air", B.Combat.IsDashing());
	B.Run(50);
	BS_FALSE("Retombé au sol", !B.bGrounded);
	BS_EQ("Un dash", B.Count(EBSCombatEvent::DashStart), 1);
	B.Jump();
	B.Run(2);
	B.DashPress();
	BS_EQ("Dash aérien rendu à l'atterrissage", B.Count(EBSCombatEvent::DashStart), 2);
	B.Run(50);
	B.Jump();
	B.Run(2);
	B.DashPress();
	B.Run(15);
	B.DashPress();
	BS_EQ("Un seul dash par envol", B.Count(EBSCombatEvent::DashStart), 3);
	BS_PASS;
}

// --- Percée (attaque en dash) --------------------------------------------------------------------------------------

BS_TEST(FBSCombatDashAttackTest, "BestSlayer.Combat.DashAttack.LungeDamageFeelAndFollowUp")
{
	FBody B;
	B.Next.MoveDir = FVector(1, 0, 0);
	B.DashPress();
	B.Next.MoveDir = FVector(0, 0, 0);
	B.Step();
	B.Attack(); // tick 3 : pendant le dash
	BS_TRUE("Percée", B.Combat.IsLunging());
	BS_FALSE("Le dash s'arrête", B.Combat.IsDashing());
	BS_TRUE("Invulnérable pendant la ruée", B.Combat.IsInvulnerable());
	const FBSHitSpec Hit = B.Combat.CurrentHit();
	BS_NEAR("Dégâts de la percée", Hit.Damage, 20.0, 1e-5);
	BS_NEAR("Recul de la percée", Hit.Knockback, 10.0, 1e-5);
	BS_TRUE("Étiquette percée", Hit.Tag == EBSHitTag::DashAttack);
	const FBSCombatEventData Sweep = B.Last(EBSCombatEvent::LungeSweep);
	BS_NEAR("Rayon balayé 1,3 m", Sweep.Reach, 1.3, 1e-5);
	BS_NEAR("Segment d'un tick à 26 m/s", (Sweep.To - Sweep.From).Size(), 26.0 / 60.0, 1e-4);
	const FBSHitFeedback Fb = B.Combat.ReportHits(EBSHitSource::Lunge, 1, false);
	BS_EQ("Coup lourd : 80 ms", Fb.HitstopMs, 80);
	BS_NEAR("Secousse de finisher", Fb.Trauma, 0.55, 1e-5);
	B.Run(9);
	BS_EQ("10 ticks de ruée", B.Count(EBSCombatEvent::LungeSweep), 10);
	BS_FALSE("Ruée finie", B.Combat.IsLunging());
	B.Attack(); // tick 13 : pendant la récupération, gardé
	B.Run(7);   // tick 20 : fin de la récupération (8 ticks)
	BS_TRUE("Le clic gardé enchaîne sur le coup 2", B.Combat.IsAttacking());
	BS_EQ("Coup 2 après une percée qui touche", B.Combat.ComboStep(), 1);
	BS_PASS;
}

BS_TEST(FBSCombatDashAttackWindowTest, "BestSlayer.Combat.DashAttack.ShortWindowAfterDash")
{
	FBody In;
	In.DashPress();
	In.Run(13); // tick 14 : dash fini au tick 10, 4 ticks plus tard
	In.Attack();
	BS_TRUE("Clic juste après le dash : percée", In.Combat.IsLunging());

	FBody Out;
	Out.DashPress();
	Out.Run(16); // tick 17 : 7 ticks après la fin du dash
	Out.Attack();
	BS_FALSE("Trop tard : pas de percée", Out.Combat.IsLunging());
	BS_EQ("Coup 1", Out.Combat.ComboStep(), 0);
	BS_PASS;
}

BS_TEST(FBSCombatDashAttackMissTest, "BestSlayer.Combat.DashAttack.MissOpensNothing")
{
	FBody B;
	B.DashPress();
	B.Attack();
	B.Run(30);
	B.Attack();
	BS_EQ("Percée ratée : le combo repart au coup 1", B.Combat.ComboStep(), 0);
	BS_PASS;
}

// --- Estoc plongeant ----------------------------------------------------------------------------------------------

namespace BSCombatTestUtil
{
	/** Saute, attend 5 ticks, clique : renvoie le tick de réception (événement PlungeLand), -1 sinon. */
	inline int32 PlungeAndLand(FBody& B, int32 HitsAtLanding)
	{
		B.Jump();
		B.Run(4);
		B.Attack(); // tick 6 : en l'air depuis 4 ticks
		for (int32 i = 0; i < 120; ++i)
		{
			B.Step();
			if (B.Fired(EBSCombatEvent::PlungeLand))
			{
				B.Combat.ReportHits(EBSHitSource::Plunge, HitsAtLanding, false);
				return B.Ticks;
			}
		}
		return -1;
	}
}

BS_TEST(FBSCombatPlungeTest, "BestSlayer.Combat.Plunge.WindupFallLandAndDamage")
{
	FBody B;
	B.Jump();
	B.Run(4);
	B.Attack();
	BS_TRUE("Estoc plongeant", B.Combat.IsPlunging());
	BS_EQ("Départ signalé", B.Count(EBSCombatEvent::PlungeStart), 1);
	BS_NEAR("Suspension : il monte à 2,2 m/s", B.Vel.Z, 2.2, 1e-4);
	B.Run(7);
	BS_EQ("Toujours suspendu au 8e tick", B.Count(EBSCombatEvent::PlungeDive), 0);
	B.Step();
	BS_EQ("Chute après 9 ticks de suspension", B.Count(EBSCombatEvent::PlungeDive), 1);
	B.Step();
	BS_NEAR("Chute à 24 m/s", B.Vel.Z, -24.0, 1e-4);
	for (int32 i = 0; i < 60 && B.Count(EBSCombatEvent::PlungeLand) == 0; ++i) { B.Step(); }
	const FBSCombatEventData Land = B.Last(EBSCombatEvent::PlungeLand);
	BS_EQ("Réception", B.Count(EBSCombatEvent::PlungeLand), 1);
	BS_NEAR("Onde de 2,6 m", Land.Reach, 2.6, 1e-5);
	BS_NEAR("Pointe 0,6 m devant lui", (Land.To - Land.From).Size(), 0.6, 1e-4);
	BS_NEAR("Estoc : 26 dégâts", B.Combat.PlungeStabHit().Damage, 26.0, 1e-5);
	BS_NEAR("Onde : 20 dégâts", B.Combat.PlungeWaveHit().Damage, 20.0, 1e-5);
	BS_TRUE("L'onde est un coup de zone", B.Combat.PlungeWaveHit().bArea);
	BS_NEAR("Recul 10 m/s", B.Combat.PlungeStabHit().Knockback, 10.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSCombatPlungeHitTest, "BestSlayer.Combat.Plunge.HitOpensFinisherAfterRecovery")
{
	FBody B;
	BS_TRUE("Réception", BSCombatTestUtil::PlungeAndLand(B, 1) > 0);
	const FBSHitFeedback Fb = FBody().Combat.ReportHits(EBSHitSource::Plunge, 1, false);
	BS_EQ("Arrêt lourd 80 ms", Fb.HitstopMs, 80);
	BS_NEAR("Secousse de réception", Fb.Trauma, 0.6, 1e-5);
	B.Attack();
	BS_FALSE("Pas de coup pendant la récupération (18 ticks)", B.Combat.IsAttacking());
	B.Run(17);
	B.Attack();
	BS_TRUE("Coup après la récupération", B.Combat.IsAttacking());
	BS_EQ("Plongée qui touche : le finisher", B.Combat.ComboStep(), 2);
	BS_PASS;
}

BS_TEST(FBSCombatPlungeMissTest, "BestSlayer.Combat.Plunge.MissStillShakesNoFollowUp")
{
	FBody B;
	BS_TRUE("Réception", BSCombatTestUtil::PlungeAndLand(B, 0) > 0);
	const FBSHitFeedback Fb = FBody().Combat.ReportHits(EBSHitSource::Plunge, 0, false);
	BS_EQ("Pas d'arrêt sans touche", Fb.HitstopMs, 0);
	BS_NEAR("La réception secoue quand même", Fb.Trauma, 0.6, 1e-5);
	B.Run(20);
	B.Attack();
	BS_EQ("Plongée ratée : coup 1", B.Combat.ComboStep(), 0);
	BS_PASS;
}

BS_TEST(FBSCombatPlungeRetargetTest, "BestSlayer.Combat.Plunge.SameTargetAfterSwingIsHit")
{
	FBody B;
	B.Attack();
	B.Run(3); // coup 1 actif
	BS_TRUE("La cible prend le coup 1", B.Combat.RegisterTarget(7));
	BS_FALSE("Une seule touche par coup", B.Combat.RegisterTarget(7));
	B.Run(11); // coup 1 fini
	B.Jump();
	B.Run(4);
	B.Attack();
	BS_TRUE("Plongée", B.Combat.IsPlunging());
	BS_TRUE("La même cible prend l'estoc et l'onde (relecture AAA, bloquant 1)", B.Combat.RegisterTarget(7));
	BS_PASS;
}

BS_TEST(FBSCombatGroundClickNoPlungeTest, "BestSlayer.Combat.Plunge.NeedsFourAirborneTicks")
{
	FBody B;
	B.Jump();
	B.Attack(); // tick 2 : à peine décollé
	BS_FALSE("Trop tôt pour plonger", B.Combat.IsPlunging());
	BS_PASS;
}

BS_TEST(FBSCombatJumpTest, "BestSlayer.Combat.Move.SingleJump")
{
	FBody B;
	B.Jump();
	BS_NEAR("Saut à 8 m/s", B.Vel.Z, 8.0, 1e-4);
	B.Run(5);
	B.Jump();
	BS_EQ("Pas de double saut", B.Count(EBSCombatEvent::Jump), 1);
	BS_PASS;
}

// --- Formes de coup ----------------------------------------------------------------------------------------------

BS_TEST(FBSCombatGeometryWedgeTest, "BestSlayer.Combat.Geometry.WedgeDiscSweep")
{
	const FVector O(0, 0, 0);
	const FVector Fwd(1, 0, 0);
	BS_TRUE("Devant, à portée", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(2.5, 0, 0), 0.4f, 1.8f));
	BS_TRUE("Bord de capsule à portée", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(3.1, 0, 0), 0.4f, 1.8f));
	BS_FALSE("Trop loin", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(3.5, 0, 0), 0.4f, 1.8f));
	BS_TRUE("Orbe : un demi-mètre de plus", BSHitGeometry::OrbWedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(3.5, 0, 0), 0.4f, 0.4f));
	const FVector Wide(2.0 * FMath::Cos(FMath::DegreesToRadians(80.f)), 2.0 * FMath::Sin(FMath::DegreesToRadians(80.f)), 1.0);
	BS_FALSE("Ennemi à 80° d'un coup de 70° : manqué", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 70.f, -0.4f, 2.2f, Wide, 0.1f, 0.3f));
	BS_TRUE("Orbe à 80° : renvoyé", BSHitGeometry::OrbWedgeHits(O, Fwd, 2.8f, 70.f, -0.4f, 2.2f, Wide, 0.1f, 0.3f));
	BS_FALSE("Derrière", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(-1.5, 0, 0), 0.4f, 1.8f));
	BS_FALSE("Hors de l'angle", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(1.0, 2.0, 0), 0.3f, 1.8f));
	BS_FALSE("Trop haut (sur une passerelle)", BSHitGeometry::WedgeHits(O, Fwd, 2.8f, 25.f, -0.4f, 2.2f, FVector(2.0, 0, 3.0), 0.4f, 1.8f));
	BS_TRUE("Disque autour", BSHitGeometry::DiscHits(O, 3.64f, 2.4f, FVector(-3.5, 0, 0), 0.4f, 1.8f));
	// Une cible fine entre deux ticks de ruée est quand même touchée
	BS_TRUE("Balayage continu", BSHitGeometry::SweepHits(FVector(0, 0, 0.9), FVector(0.43, 0, 0.9), 1.3f, FVector(0.2, 1.5, 0), 0.3f, 1.8f));
	BS_FALSE("Balayage : trop à côté", BSHitGeometry::SweepHits(FVector(0, 0, 0.9), FVector(0.43, 0, 0.9), 1.3f, FVector(0.2, 2.0, 0), 0.3f, 1.8f));
	BS_PASS;
}

BS_TEST(FBSCombatGeometryYawTest, "BestSlayer.Combat.Geometry.YawRightIsPositive")
{
	const FVector Right = BSHitGeometry::RotateYaw(FVector(1, 0, 0), 90.f);
	BS_NEAR("Lacet +90 : vers +Y (droite dans Unreal)", Right.Y, 1.0, 1e-5);
	BS_NEAR("Aller-retour lacet / direction", BSHitGeometry::YawFromDir(BSHitGeometry::DirFromYaw(-35.f)), -35.0, 1e-3);
	TArray<FVector> Enemies = {FVector(3.0, 0.4, 0), FVector(2.0, 2.0, 0)};
	const float Snap = BSHitGeometry::MeleeSnapYaw(FVector(0, 0, 0), 0.f, Enemies, 10.f, 4.5f);
	BS_NEAR("Aide à la visée : vers l'ennemi à 7,6°", Snap, 7.595, 0.01);
	BS_NEAR("Hors du cône : visée inchangée", BSHitGeometry::MeleeSnapYaw(FVector(0, 0, 0), -90.f, Enemies, 10.f, 4.5f), -90.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSCombatAimAssistIgnoresOrbsTest, "BestSlayer.Combat.Geometry.AimAssistIgnoresEnemyOrbs")
{
	// Une orbe pile dans l'axe et un ennemi à 7,6° : la frappe s'aimante à l'ennemi, jamais à l'orbe
	TArray<BSHitGeometry::FAimCandidate> Candidates;
	BSHitGeometry::FAimCandidate Orb;
	Orb.Feet = FVector(1.5, 0.05, 0);
	Orb.bEnemyProjectile = true;
	BSHitGeometry::FAimCandidate Enemy;
	Enemy.Feet = FVector(3.0, 0.4, 0);
	Candidates.Add(Orb);
	Candidates.Add(Enemy);
	const TArray<FVector> Points = BSHitGeometry::AimAssistPoints(Candidates);
	BS_EQ("Seul l'ennemi aimante", Points.Num(), 1);
	BS_NEAR("Vers l'ennemi, pas l'orbe", BSHitGeometry::MeleeSnapYaw(FVector(0, 0, 0), 0.f, Points, 10.f, 4.5f), 7.595, 0.01);
	TArray<BSHitGeometry::FAimCandidate> OnlyOrb;
	Orb.Feet = FVector(2.0, 0.3, 0);
	OnlyOrb.Add(Orb);
	BS_NEAR("Une orbe seule : visée inchangée", BSHitGeometry::MeleeSnapYaw(FVector(0, 0, 0), 0.f, BSHitGeometry::AimAssistPoints(OnlyOrb), 10.f, 4.5f), 0.0, 1e-5);
	BS_PASS;
}

// --- Ressenti : arrêt sur image, secousse, kick ---------------------------------------------------------------------

BS_TEST(FBSCombatGeometryPitchTest, "BestSlayer.Combat.Geometry.SwingTiltsTowardAim")
{
	const FVector O(0, 0, 0);
	const FVector F(1, 0, 0);
	// Fantassin : portée 2,8 m, demi-angle 70°, bande de −0,4 à 2,2 m, pivot à 1,2 m (hit_query.gd > wedge)
	auto Hits = [&](float Pitch, const FVector& Target, float Height)
	{
		return BSHitGeometry::PitchedWedgeHits(O, F, 2.8f, 70.f, -0.4f, 2.2f, Pitch, 1.2f, Target, 0.5f, Height);
	};
	BS_TRUE("À plat : ennemi au sol à 2,6 m touché", Hits(0.f, FVector(2.6, 0, 0), 1.8f));
	BS_FALSE("Viseur vers le ciel (60°) : le même ennemi n'est plus touché", Hits(60.f, FVector(2.6, 0, 0), 1.8f));
	BS_FALSE("À plat : cible en l'air (2,6 m de haut) ratée", Hits(0.f, FVector(2, 0, 2.6), 0.8f));
	BS_TRUE("Viseur levé (45°) : cible en l'air touchée", Hits(45.f, FVector(2, 0, 2.6), 0.8f));
	BS_TRUE("Tangage nul = secteur à plat",
		Hits(0.f, FVector(2, 1, 0), 1.8f) == BSHitGeometry::WedgeHits(O, F, 2.8f, 70.f, -0.4f, 2.2f, FVector(2, 1, 0), 0.5f, 1.8f));
	BS_PASS;
}

BS_TEST(FBSCombatHitstopTest, "BestSlayer.Combat.Feel.HitstopExtendsWithinBudget")
{
	FBSHitstopModel H(160);
	BS_EQ("Premier arrêt : 100 ms", H.Request(1000, 100), 100);
	BS_TRUE("Gelé", H.IsFrozen(1050));
	BS_EQ("Un arrêt plus court pendant le gel n'ajoute rien", H.Request(1020, 50), 0);
	BS_EQ("Un plus long prolonge (sans s'additionner)", H.Request(1050, 80), 30);
	BS_EQ("Budget : 160 ms par seconde", H.Request(1200, 100), 30);
	BS_FALSE("Libéré", H.IsFrozen(1300));
	BS_EQ("Budget rendu une seconde plus tard", H.Request(2300, 100), 100);
	FBSHitstopModel::bAllowed = false;
	BS_EQ("Option éteinte : aucun gel", H.Request(9000, 100), 0);
	FBSHitstopModel::bAllowed = true;
	BS_EQ("Option rallumée", H.Request(9000, 100), 100);
	BS_PASS;
}

BS_TEST(FBSCombatShakeKickTest, "BestSlayer.Combat.Feel.ShakeAndKickEnvelopes")
{
	FBSShakeModel S;
	S.Add(0.55f);
	S.Add(0.7f);
	BS_NEAR("Trauma plafonné à 1", S.Trauma, 1.0, 1e-6);
	S.Step(0.2f);
	BS_NEAR("Décroît de 2,5 par seconde", S.Trauma, 0.5, 1e-5);
	const FVector O = S.Offset(0.37f, 1.f);
	BS_TRUE("Décalage ≤ trauma² × 0,35 m", FMath::Abs(O.X) <= 0.25 * 0.35 + 1e-6 && FMath::Abs(O.Y) <= 0.25 * 0.35 + 1e-6);
	BS_NEAR("Réglage à 0 : aucune secousse", S.Offset(0.37f, 0.f).Size(), 0.0, 1e-9);

	FBSCameraKickModel K;
	K.Kick(0.f, 0.09f, FVector2D(1, 0));
	BS_NEAR("Pic du kick à in_s", K.Offset(0.03f, 1.f).X, 0.09, 1e-5);
	BS_NEAR("Retour fini à in_s + out_s", K.Offset(0.15f, 1.f).X, 0.0, 1e-6);
	K.Kick(0.031f, 0.03f, FVector2D(-1, 0));
	BS_TRUE("Un kick plus faible ne remplace pas le plus fort", K.Offset(0.032f, 1.f).X > 0.08);

	BS_NEAR("Retour du corps figé : rien d'un coup", BSHitstopReturn::Remaining(FVector(0.3, 0, 0), 0.f, 0.08f, 1.5f).X, 0.3, 1e-6);
	BS_NEAR("Retour du corps figé : fini en 80 ms", BSHitstopReturn::Remaining(FVector(0.3, 0, 0), 0.08f, 0.08f, 1.5f).Size(), 0.0, 1e-6);
	BS_NEAR("Gel : le héros qui file reste à 40 cm de sa capsule", BSHitstopReturn::Held(FVector(0, 0, 0), FVector(278, 0, 0), true).X, 238.0, 1e-6);
	BS_NEAR("Gel : près de sa capsule, le héros ne bouge pas", BSHitstopReturn::Held(FVector(0, 0, 0), FVector(30, 0, 0), true).Size(), 0.0, 1e-6);
	BS_NEAR("Gel : la cible reste où elle a pris le coup", BSHitstopReturn::Held(FVector(0, 0, 0), FVector(278, 0, 0), false).Size(), 0.0, 1e-6);
	BS_NEAR("Écart > 1,5 m : retour sec", BSHitstopReturn::Remaining(FVector(2.0, 0, 0), 0.f, 0.08f, 1.5f).Size(), 0.0, 1e-6);
	BS_PASS;
}

// --- Réglages : la copie des tests = les vrais JSON (Unreal seulement) --------------------------------------------

// --- Coups reçus (hero_hurt.gd) -------------------------------------------------------------------------------------

namespace BSCombatTestUtil
{
	inline FBSIncomingHit EnemyHit(float Damage, bool bInterrupts = true)
	{
		FBSIncomingHit Hit;
		Hit.Damage = Damage;
		Hit.Knockback = 8.f;
		Hit.From = FVector(-1, 0, 0); // l'ennemi est derrière : recul vers +X
		Hit.bInterrupts = bInterrupts;
		return Hit;
	}
}

BS_TEST(FBSCombatHurtTest, "BestSlayer.Combat.Hurt.ArmorKnockbackStaggerIframes")
{
	FBody B;
	const FBSHurtResult R = B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f));
	const int32 Expected = BSCombatMath::ResolveDamage(20.f, 1.f, false, 1.f, 0.f, 10.f, true);
	BS_TRUE("L'armure (10) réduit le coup", Expected < 20);
	BS_EQ("Dégâts après armure", R.Taken, Expected);
	BS_NEAR("PV restants", B.Combat.GetHealth(), 100.0 - Expected, 1e-4);
	BS_TRUE("Étourdi", R.bStaggered);
	BS_EQ("Arrêt « hurt » (feedback.json)", R.HitstopMs, 80);
	BS_NEAR("Secousse « hurt »", R.Trauma, 0.7, 1e-5);
	B.Step();
	BS_NEAR("Recul loin de l'ennemi, freiné à 30 m/s²", B.Vel.X, 8.0 - 30.0 / 60.0, 1e-3);
	BS_TRUE("Petit bond", B.Vel.Z > 0.f);
	B.Attack();
	BS_FALSE("Pas d'attaque pendant l'étourdissement", B.Combat.IsAttacking());
	B.DashPress();
	BS_FALSE("Pas de dash pendant l'étourdissement", B.Combat.IsDashing());
	BS_TRUE("Invulnérable juste après le coup", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f)).bEvaded);
	B.Run(33); // 36 ticks d'invulnérabilité (player.gd > hurt_iframes_ticks)
	BS_FALSE("Invulnérabilité finie après 36 ticks", B.Combat.IsInvulnerable());
	B.Attack();
	BS_TRUE("On rattaque une fois remis", B.Combat.IsAttacking());
	BS_PASS;
}

BS_TEST(FBSCombatHurtKnockbackTest, "BestSlayer.Combat.Hurt.ReportsKnockbackOnlyWhenPushed")
{
	FBody Pushed;
	BS_NEAR("Recul du coup transmis (m/s)", Pushed.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f)).Knockback, 8.0, 1e-5);
	BS_NEAR("Coup ignoré (invulnérable) : aucun recul", Pushed.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f)).Knockback, 0.0, 1e-6);
	FBody Armored;
	Armored.Attack();
	const FBSHurtResult Kept = Armored.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f, false));
	BS_TRUE("Super-armure : l'attaque continue", Kept.bKeptAttack);
	BS_NEAR("Et aucun recul", Kept.Knockback, 0.0, 1e-6);
	FBody Burned;
	FBSIncomingHit Burn = BSCombatTestUtil::EnemyHit(20.f);
	Burn.bSoft = true;
	const FBSHurtResult Soft = Burned.Combat.ReceiveHit(Burn);
	BS_TRUE("Brûlure encaissée", Soft.Taken > 0 && Soft.bSoft);
	BS_NEAR("Sans recul", Soft.Knockback, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSCombatHurtDodgeTest, "BestSlayer.Combat.Hurt.DashDodgesAndDeathStopsAll")
{
	FBody B;
	B.DashPress();
	BS_TRUE("Coup esquivé pendant le dash", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(500.f)).bEvaded);
	BS_NEAR("PV intacts", B.Combat.GetHealth(), 100.0, 1e-4);
	B.Run(10);
	const FBSHurtResult R = B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(500.f));
	BS_TRUE("Coup mortel", R.bDied);
	BS_TRUE("Mort", B.Combat.IsDead());
	BS_NEAR("PV à 0", B.Combat.GetHealth(), 0.0, 1e-4);
	B.Run(40);
	B.Attack();
	BS_FALSE("Aucune attaque une fois mort", B.Combat.IsAttacking());
	B.DashPress();
	BS_FALSE("Aucun dash une fois mort", B.Combat.IsDashing());
	BS_EQ("Un mort ne reprend pas de coup", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(10.f)).Taken, 0);
	B.Combat.Reset();
	BS_FALSE("Réapparition", B.Combat.IsDead());
	BS_NEAR("PV pleins", B.Combat.GetHealth(), 100.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSCombatReadDodgeTest, "BestSlayer.Combat.Hurt.ReadDodgeRefillsDashAndEmpowers")
{
	FBody B;
	B.DashPress();
	const int32 DashLeft = B.Combat.GetDash().TicksLeft;
	const FBSHurtResult R = B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f));
	BS_TRUE("Coup traversé en dash : esquive lue", R.bReadDodge);
	BS_EQ("Dash prêt 0,25 s après la fin du dash", B.Combat.GetDash().CooldownTicksLeft, DashLeft + 15);
	BS_TRUE("Prochain coup renforcé", B.Combat.IsEmpowered());
	BS_NEAR("Bonus de dégâts +50 %", B.Combat.EmpoweredDamageFactor(), 1.5, 1e-5);
	BS_FALSE("Une seule esquive lue par dash", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f)).bReadDodge);
	B.Run(3);
	B.Combat.SpendEmpowered(); // le coup renforcé a touché
	B.Step();
	BS_FALSE("Le bonus tombe au tick suivant", B.Combat.IsEmpowered());

	FBody C; // invulnérabilité après un coup : esquivé, mais pas « lu »
	C.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f));
	const FBSHurtResult R2 = C.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f));
	BS_TRUE("Esquivé par l'invulnérabilité", R2.bEvaded);
	BS_FALSE("Pas d'esquive lue hors dash", R2.bReadDodge);
	BS_PASS;
}

BS_TEST(FBSCombatHurtSuperArmorTest, "BestSlayer.Combat.Hurt.SuperArmorKeepsCombo")
{
	const FBSCombatConfig Cfg = FantassinConfig();
	BS_FALSE("Faucheur : n'interrompt pas le combo", FBSHeroCombat::Interrupts(Cfg, TEXT("faucheur"), false));
	BS_TRUE("Tank : interrompt", FBSHeroCombat::Interrupts(Cfg, TEXT("tank"), false));
	BS_TRUE("Pétard : interrompt", FBSHeroCombat::Interrupts(Cfg, TEXT("petard"), false));
	BS_TRUE("Boss : interrompt", FBSHeroCombat::Interrupts(Cfg, TEXT("contremaitre"), true));
	BS_TRUE("Source inconnue : interrompt (prudence)", FBSHeroCombat::Interrupts(Cfg, TEXT(""), false));

	FBody B;
	B.Attack();
	B.Run(2);
	const FBSHurtResult R = B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(10.f, false));
	BS_TRUE("Encaissé sous super-armure", R.bKeptAttack);
	BS_FALSE("Pas d'étourdissement", R.bStaggered);
	BS_TRUE("Le coup continue", B.Combat.IsAttacking());
	BS_EQ("Pas de gel du héros", R.HitstopMs, 0);
	BS_NEAR("Demi-secousse", R.Trauma, 0.35, 1e-5);
	BS_TRUE("Blessé quand même", R.Taken > 0);
	B.Run(12);
	BS_EQ("Le coup 1 va au bout", B.Count(EBSCombatEvent::SwingEnd), 1);

	FBody C;
	C.Attack();
	C.Run(2);
	const FBSHurtResult R2 = C.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(10.f, true));
	BS_TRUE("Un interrupteur étourdit", R2.bStaggered);
	BS_TRUE("Le coup coupé est signalé", R2.bCancelledAttack);
	BS_FALSE("Et coupe le coup", C.Combat.IsAttacking());
	BS_PASS;
}

BS_TEST(FBSCombatRetuneTest, "BestSlayer.Combat.RetuneKeepsTheFight")
{
	FBody H;
	FBSIncomingHit Hit;
	Hit.Damage = 40.f;
	Hit.bSoft = true;
	H.Combat.ReceiveHit(Hit);
	const float Hurt = H.Combat.GetHealth();
	BS_TRUE("Blessé", Hurt < 100.f);
	H.Next.bAttackPressed = true;
	H.Step();
	BS_TRUE("Coup lancé", H.Combat.IsAttacking());

	FBSCombatConfig C = H.Combat.GetConfig();
	C.MaxHealth = 130.f;
	C.DashCooldown = C.DashCooldown * 0.5f;
	H.Combat.Retune(C);
	BS_TRUE("Le coup continue", H.Combat.IsAttacking());
	BS_NEAR("La hausse donne ses PV", H.Combat.GetHealth(), Hurt + 30.f, 1e-3);
	BS_NEAR("Recharge du dash suivie", H.Combat.GetDash().CooldownSeconds, C.DashCooldown, 1e-5);
	C.MaxHealth = 50.f;
	H.Combat.Retune(C);
	BS_NEAR("La baisse borne", H.Combat.GetHealth(), FMath::Min(Hurt + 30.f, 50.f), 1e-3);

	H.Combat.Reset(0.5f, 2.f);
	BS_NEAR("Relevé à la moitié", H.Combat.GetHealth(), 25.f, 1e-3);
	BS_EQ("Protégé 2 s", H.Combat.HurtIframesLeft(), 120);
	BS_TRUE("Intouchable", H.Combat.IsInvulnerable());
	H.Combat.Reset();
	BS_NEAR("Par défaut : PV pleins", H.Combat.GetHealth(), 50.f, 1e-3);
	BS_FALSE("Sans protection", H.Combat.IsInvulnerable());
	BS_PASS;
}

BS_TEST(FBSCombatHurtSoftTest, "BestSlayer.Combat.Hurt.SoftBurnHurtsWithoutReaction")
{
	// Brûlure continue (Coulée du Contremaître) : `hero_hurt.gd > on_damage`, branche `soft`
	FBody B;
	B.Attack();
	B.Run(2);
	FBSIncomingHit Burn = BSCombatTestUtil::EnemyHit(15.f, true);
	Burn.bSoft = true;
	const FBSHurtResult R = B.Combat.ReceiveHit(Burn);
	BS_EQ("Dégâts après armure", R.Taken, BSCombatMath::ResolveDamage(15.f, 1.f, false, 1.f, 0.f, 10.f, true));
	BS_FALSE("Pas d'étourdissement", R.bStaggered);
	BS_FALSE("Pas d'attaque coupée", R.bCancelledAttack);
	BS_TRUE("Le coup continue", B.Combat.IsAttacking());
	BS_EQ("Pas de gel", R.HitstopMs, 0);
	BS_NEAR("Pas de secousse", R.Trauma, 0.0, 1e-6);
	BS_FALSE("Pas d'invulnérabilité après coup", B.Combat.IsInvulnerable());
	B.Step();
	BS_NEAR("Pas de recul", B.Vel.X, 0.0, 1e-4);
	BS_TRUE("La brûlure suivante blesse aussi", B.Combat.ReceiveHit(Burn).Taken > 0);
	BS_TRUE("Un vrai coup juste après n'est pas esquivé", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(10.f)).Taken > 0);

	FBody C; // en dash : esquivée, mais jamais « lue »
	C.DashPress();
	const FBSHurtResult R2 = C.Combat.ReceiveHit(Burn);
	BS_TRUE("Esquivée en dash", R2.bEvaded);
	BS_FALSE("Pas d'esquive lue sur une brûlure", R2.bReadDodge);
	BS_TRUE("Le coup suivant peut encore être lu", C.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(10.f)).bReadDodge);

	FBody D; // une brûlure peut tuer
	FBSIncomingHit Lethal = Burn;
	Lethal.Damage = 500.f;
	BS_TRUE("Brûlure mortelle", D.Combat.ReceiveHit(Lethal).bDied);
	BS_PASS;
}

#ifndef BS_CLOUD_TESTS
#include "Combat/BSCombatDataLoader.h"
#include "Dom/JsonObject.h"
#include "Data/BSGameDataSubsystem.h"

BS_TEST(FBSCombatDataMatchesJsonTest, "BestSlayer.Combat.Data.FixtureMatchesJson")
{
	FBSCombatConfig Loaded;
	TArray<FString> Errors;
	const bool bOk = FBSCombatDataLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("fantassin"), Loaded, Errors);
	for (const FString& E : Errors)
	{
		AddError(E);
	}
	BS_TRUE("Les JSON de combat du Fantassin se lisent", bOk);
	const FBSCombatConfig F = FantassinConfig();
	for (int32 i = 0; i < F.ComboDamage.Num() && i < Loaded.ComboDamage.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("Dégâts du coup %d"), i + 1), Loaded.ComboDamage[i], F.ComboDamage[i]);
		TestEqual(*FString::Printf(TEXT("Recul du coup %d"), i + 1), Loaded.ComboKnockback[i], F.ComboKnockback[i]);
	}
	for (int32 i = 0; i < 3 && i < Loaded.Phases.Num() && i < Loaded.FinisherPhases.Num(); ++i)
	{
		TestEqual(*FString::Printf(TEXT("Phase %d"), i), Loaded.Phases[i], F.Phases[i]);
		TestEqual(*FString::Printf(TEXT("Phase %d du finisher"), i), Loaded.FinisherPhases[i], F.FinisherPhases[i]);
	}
	BS_EQ("Portée", Loaded.Range, F.Range);
	BS_EQ("Demi-angle", Loaded.HalfAngleDeg, F.HalfAngleDeg);
	BS_EQ("Fenêtre de combo", Loaded.ComboWindowTicks, F.ComboWindowTicks);
	BS_EQ("Pas en avant", Loaded.StepForward, F.StepForward);
	BS_EQ("Pas du finisher", Loaded.FinisherStepForward, F.FinisherStepForward);
	BS_EQ("Percée : dégâts", Loaded.DashAttackDamage, F.DashAttackDamage);
	BS_EQ("Percée : ticks", Loaded.DashAttackStrikeTicks, F.DashAttackStrikeTicks);
	BS_EQ("Percée : fenêtre", Loaded.DashAttackWindowTicks, F.DashAttackWindowTicks);
	BS_EQ("Plongée : estoc", Loaded.PlungeStabDamage, F.PlungeStabDamage);
	BS_EQ("Plongée : récupération", Loaded.PlungeRecoverTicks, F.PlungeRecoverTicks);
	BS_EQ("Moulinet : pause max", Loaded.PauseMaxTicks, F.PauseMaxTicks);
	BS_EQ("Moulinet : dégâts", Loaded.PauseDamageMult, F.PauseDamageMult);
	BS_EQ("Charge : clic maintenu", Loaded.ChargeHoldTicks, F.ChargeHoldTicks);
	BS_EQ("Charge : seuil", Loaded.ChargeMinTicks, F.ChargeMinTicks);
	BS_EQ("Charge : pleine", Loaded.ChargeFullTicks, F.ChargeFullTicks);
	BS_EQ("Charge : marche", Loaded.ChargeMoveFactor, F.ChargeMoveFactor);
	BS_EQ("Estoc chargé : dégâts minimum", Loaded.ChargeDamageMin, F.ChargeDamageMin);
	BS_EQ("Estoc chargé : dégâts maximum", Loaded.ChargeDamageMax, F.ChargeDamageMax);
	BS_EQ("Estoc chargé : recul maximum", Loaded.ChargeKnockbackMax, F.ChargeKnockbackMax);
	BS_EQ("Estoc chargé : ticks maximum", Loaded.ChargeStrikeTicksMax, F.ChargeStrikeTicksMax);
	BS_EQ("Estoc chargé : vitesse", Loaded.ChargeStrikeSpeed, F.ChargeStrikeSpeed);
	BS_EQ("Estoc chargé : rayon", Loaded.ChargeHitRadius, F.ChargeHitRadius);
	BS_EQ("Estoc chargé : récupération", Loaded.ChargeRecoverTicks, F.ChargeRecoverTicks);
	BS_EQ("Lame montante : dégâts", Loaded.RisingDamage, F.RisingDamage);
	BS_EQ("Lame montante : recul", Loaded.RisingKnockback, F.RisingKnockback);
	BS_EQ("Lame montante : demi-angle", Loaded.RisingHalfAngleDeg, F.RisingHalfAngleDeg);
	BS_EQ("Lame montante : saut", Loaded.RisingJumpMult, F.RisingJumpMult);
	BS_EQ("Lame montante : après un finisher", Loaded.RisingFinisherMult, F.RisingFinisherMult);
	BS_EQ("Lame montante : fenêtre seulement", Loaded.bRisingWindowOnly, F.bRisingWindowOnly);
	BS_EQ("Estoc armé : bonus", Loaded.ArmedThrustBonusMult, F.ArmedThrustBonusMult);
	BS_EQ("Estoc armé : invulnérable", Loaded.ArmedThrustInvulnerableTicks, F.ArmedThrustInvulnerableTicks);
	BS_EQ("Dash : vitesse", Loaded.DashSpeed, F.DashSpeed);
	BS_EQ("Dash : ticks", Loaded.DashDurationTicks, F.DashDurationTicks);
	BS_EQ("Dash : recharge", Loaded.DashCooldown, F.DashCooldown);
	BS_EQ("Vitesse de course", Loaded.MoveSpeed, F.MoveSpeed);
	BS_EQ("Saut", Loaded.JumpVelocity, F.JumpVelocity);
	BS_EQ("Arrêt : coup", Loaded.HitstopHitMs, F.HitstopHitMs);
	BS_EQ("Arrêt : lourd", Loaded.HitstopHeavyMs, F.HitstopHeavyMs);
	BS_EQ("Arrêt : finisher", Loaded.HitstopFinisherMs, F.HitstopFinisherMs);
	BS_EQ("Budget d'arrêt", Loaded.HitstopBudgetMsPerS, F.HitstopBudgetMsPerS);
	BS_EQ("Secousse : finisher", Loaded.ShakeFinisher, F.ShakeFinisher);
	BS_EQ("Kick : finisher", Loaded.KickFinisherM, F.KickFinisherM);
	BS_EQ("Critique : chance", Loaded.CritChance, F.CritChance);
	BS_EQ("PV max", Loaded.MaxHealth, F.MaxHealth);
	BS_EQ("Armure", Loaded.Armor, F.Armor);
	BS_EQ("Super-armure", Loaded.bSuperArmor, F.bSuperArmor);
	BS_EQ("Super-armure : interrupteurs", Loaded.SuperArmorInterrupters.Num(), F.SuperArmorInterrupters.Num());
	BS_EQ("Arrêt : coup reçu", Loaded.HitstopHurtMs, F.HitstopHurtMs);
	BS_EQ("Secousse : coup reçu", Loaded.ShakeHurt, F.ShakeHurt);
	BS_EQ("Pivot de visée", Loaded.AimOriginHeight, F.AimOriginHeight);
	BS_EQ("Multiplicateur de dégâts", Loaded.DamageMult, F.DamageMult);
	BS_EQ("Portée de l'épée", Loaded.SwordReachMult, F.SwordReachMult);
	BS_EQ("Esquive lue", Loaded.bReadDodge, F.bReadDodge);
	BS_EQ("Esquive lue : recharge", Loaded.ReadRefillAfterDashS, F.ReadRefillAfterDashS);
	BS_EQ("Esquive lue : durée", Loaded.ReadEmpoweredS, F.ReadEmpoweredS);
	BS_EQ("Esquive lue : bonus", Loaded.ReadDamageBonus, F.ReadDamageBonus);
	BS_PASS;
}

BS_TEST(FBSCombatDataMissingKeyTest, "BestSlayer.Combat.Data.MissingKeyIsNamed")
{
	TArray<FString> Errors;
	FBSCombatConfig Out;
	const TSharedPtr<FJsonObject> Empty = MakeShared<FJsonObject>();
	BS_FALSE("JSON vides refusés", FBSCombatDataLoader::Parse(Empty, Empty, Empty, Empty, Out, Errors));
	bool bNamed = false;
	for (const FString& E : Errors)
	{
		bNamed |= E.Contains(TEXT("attack"));
	}
	BS_TRUE("L'erreur nomme le bloc manquant", bNamed);
	BS_PASS;
}
#endif

BS_TEST(FBSCombatHealTest, "BestSlayer.Combat.Hurt.HealIsCappedAndNeverRevives")
{
	FBody B;
	const float Full = B.Combat.GetMaxHealth();
	BS_NEAR("Plein : rien à soigner", B.Combat.Heal(10.f), 0.0, 1e-5);
	B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f));
	const float Lost = Full - B.Combat.GetHealth();
	BS_TRUE("Le coup a porté", Lost > 5.f);
	BS_NEAR("Soin entier", B.Combat.Heal(5.f), 5.0, 1e-4);
	BS_NEAR("Borné aux PV max", B.Combat.Heal(1000.f), static_cast<double>(Lost) - 5.0, 1e-3);
	BS_NEAR("PV pleins", B.Combat.GetHealth(), static_cast<double>(Full), 1e-3);
	BS_NEAR("Soin négatif ignoré", B.Combat.Heal(-3.f), 0.0, 1e-6);
	FBody Dead;
	Dead.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(100000.f));
	BS_NEAR("Un mort n'est pas soigné", Dead.Combat.Heal(50.f), 0.0, 1e-6);
	BS_PASS;
}

// --- Estoc chargé, Lame montante, Tranche de retour, rattrapage en dash, ultime ---------------------------------------

namespace BSCombatTestUtil
{
	/** Garde le clic enfoncé Held ticks (le premier est l'appui), puis relâche. */
	inline void HoldAttack(FBody& B, int32 Held)
	{
		for (int32 I = 0; I < Held; ++I)
		{
			B.Next.bAttackPressed = I == 0;
			B.Next.bAttackHeld = true;
			B.Step();
		}
		B.Step();
	}
	/** Ticks de clic avant que la charge commence (le premier coup doit avoir frappé). */
	inline int32 TicksToCharge()
	{
		FBody B;
		for (int32 I = 0; I < 200; ++I)
		{
			B.Next.bAttackPressed = I == 0;
			B.Next.bAttackHeld = true;
			B.Step();
			if (B.Combat.IsCharging()) { return I + 1; }
		}
		return -1;
	}
}

BS_TEST(FBSCombatChargeTest, "BestSlayer.Combat.Charge.RatioGivesDamageAndReach")
{
	const int32 Start = BSCombatTestUtil::TicksToCharge();
	const FBSCombatConfig C = BSCombatTestUtil::FantassinConfig();
	BS_TRUE("La charge commence", Start >= C.ChargeHoldTicks);
	{
		FBody B;
		BSCombatTestUtil::HoldAttack(B, Start + C.ChargeMinTicks - 2);
		BS_EQ("Sous le seuil : perdue", B.Count(EBSCombatEvent::ChargeCancel), 1);
		BS_EQ("Sous le seuil : pas de ruée", B.Count(EBSCombatEvent::LungeStart), 0);
	}
	{
		FBody B;
		BSCombatTestUtil::HoldAttack(B, Start + C.ChargeFullTicks + 20);
		const FBSCombatEventData E = B.Last(EBSCombatEvent::LungeStart);
		BS_TRUE("Ruée de charge", E.bCharge);
		BS_NEAR("Pleine charge", E.Ratio, 1.0, 1e-5);
		BS_EQ("Pleine une fois", B.Count(EBSCombatEvent::ChargeFull), 1);
		BS_NEAR("Dégâts max", B.Combat.CurrentHit().Damage, C.ChargeDamageMax, 1e-4);
		BS_NEAR("Longueur", E.Reach, C.ChargeStrikeSpeed * C.ChargeStrikeTicksMax / 60.0, 1e-3);
		BS_FALSE("Un engagement : pas d'invulnérabilité", B.Combat.IsInvulnerable());
		B.Combat.ReportHits(EBSHitSource::Lunge, 1, false);
		B.Run(static_cast<int32>(C.ChargeStrikeTicksMax) + C.ChargeRecoverTicks + 2);
		B.Attack();
		BS_TRUE("Touchée : le clic suivant est le finisher", B.Combat.IsFinisher());
	}
	{
		FBody B;
		BSCombatTestUtil::HoldAttack(B, Start + C.ChargeFullTicks);
		B.Run(1);
		B.DashPress();
		BS_TRUE("Le dash annule la ruée", B.Combat.IsDashing() && !B.Combat.IsLunging());
	}
	BS_PASS;
}

BS_TEST(FBSCombatArmedThrustTest, "BestSlayer.Combat.Charge.RecallArmsTheThrust")
{
	const FBSCombatConfig C = BSCombatTestUtil::FantassinConfig();
	FBody B;
	const int32 Held = BSCombatTestUtil::TicksToCharge() + C.ChargeFullTicks;
	for (int32 I = 0; I < Held; ++I)
	{
		B.Next.bAttackPressed = I == 0;
		B.Next.bAttackHeld = true;
		B.Step();
	}
	B.Combat.OpenReturnCut(18, 6.f);
	B.Step();
	BS_NEAR("Bonus de rappel multiplié", B.Combat.CurrentHit().Damage, C.ChargeDamageMax + 6.f * C.ArmedThrustBonusMult, 1e-4);
	BS_TRUE("Début invulnérable", B.Combat.IsInvulnerable());
	B.Run(C.ArmedThrustInvulnerableTicks);
	BS_FALSE("Puis exposé", B.Combat.IsInvulnerable());
	BS_PASS;
}

BS_TEST(FBSCombatRisingTest, "BestSlayer.Combat.Rising.OnlyInTheComboWindow")
{
	const FBSCombatConfig C = BSCombatTestUtil::FantassinConfig();
	{
		FBody B;
		B.Jump();
		BS_EQ("Saut simple", B.Count(EBSCombatEvent::RisingSlash), 0);
	}
	{
		FBody B;
		B.Attack();
		while (B.Combat.IsAttacking()) { B.Step(); }
		B.Jump();
		BS_EQ("Après un coup", B.Count(EBSCombatEvent::RisingSlash), 1);
		BS_NEAR("Dégâts", B.Combat.RisingHit().Damage, C.RisingDamage, 1e-4);
		BS_TRUE("Saut plus haut", B.Combat.GetMove().Velocity.Z > C.JumpVelocity);
	}
	{
		// Une plongée réussie ouvre aussi une fenêtre, mais pas pour la Lame montante
		FBody B;
		B.Jump();
		B.Run(8);
		B.Attack();
		while (B.Combat.IsPlunging()) { B.Step(); }
		B.Combat.ReportHits(EBSHitSource::Plunge, 1, false);
		B.Run(C.PlungeRecoverTicks + 1);
		B.Jump();
		BS_EQ("Pas après une plongée", B.Count(EBSCombatEvent::RisingSlash), 0);
	}
	BS_PASS;
}

BS_TEST(FBSCombatUltWindupTest, "BestSlayer.Combat.Ultimate.WindupProtects")
{
	FBody B;
	B.Attack();
	B.Combat.BeginUltimateWindup(5.f);
	BS_FALSE("Le coup est coupé", B.Combat.IsAttacking());
	BS_TRUE("Invulnérable", B.Combat.IsInvulnerable());
	BS_TRUE("Coup ignoré", B.Combat.ReceiveHit(BSCombatTestUtil::EnemyHit(20.f)).bEvaded);
	B.Combat.EndUltimateWindup(3);
	B.Run(2);
	BS_TRUE("Encore un peu", B.Combat.IsInvulnerable());
	B.Run(1);
	BS_FALSE("Fini", B.Combat.IsInvulnerable());
	BS_PASS;
}

#endif
