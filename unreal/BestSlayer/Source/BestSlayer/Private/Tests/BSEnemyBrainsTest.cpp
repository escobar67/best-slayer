// Tests des 4 ennemis de base (Faucheur, Tireur, Tank, Pétard) et de l'orbe du Tireur, sur les valeurs de enemies.json.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Enemies; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh
// Chaque scénario fait tourner le cerveau à 60 Hz contre une cible simulée, comme ABSEnemyBase::StepAI :
// le temps de phase avance avant la décision, un pas sur decision_interval est un pas de décision.

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSEnemyTestData.h"
#include "Combat/BSHitGeometry.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemyRules.h"

namespace BSEnemyBrainsTest
{
	constexpr float Dt = 1.f / 60.f;
	constexpr float Cm = 100.f;

	/** Hasard scripté : Range renvoie le milieu (ou la fraction imposée), Chance la réponse imposée. */
	class FScriptedDice final : public IBSEnemyDice
	{
	public:
		/** Position dans [Lo ; Hi] (0 = bas, 1 = haut). */
		float Fraction = 0.5f;
		bool bChance = false;
		int32 RangeCalls = 0;
		int32 ChanceCalls = 0;
		virtual float Range(float Lo, float Hi) override { ++RangeCalls; return Lo + (Hi - Lo) * Fraction; }
		virtual bool Chance(float P) override { ++ChanceCalls; return bChance; }
	};

	FBSEnemyAITuning AITuning() { return FBSEnemyAITuning::FromData(BSEnemyTestData::FRootGetter{}); }
	int32 DecisionInterval() { return FMath::RoundToInt(BSEnemyTestData::Root(TEXT("decision_interval"), 3.f)); }
	/** Lecture d'une valeur de enemies.json > types > Type > Key, en m converti en cm si bMeters. */
	float Val(const TCHAR* Type, const TCHAR* Key, bool bMeters = false)
	{
		return BSEnemyTestData::Number(Type, Key, -1.f) * (bMeters ? Cm : 1.f);
	}

	/** Un ennemi simulé : position, orientation instantanée, phase, tick de décision. */
	struct FSim
	{
		FBSEnemyBrain& Brain;
		FScriptedDice Dice;
		EBSEnemyPhase Phase = EBSEnemyPhase::Move;
		float PhaseTime = 0.f;
		int32 Ticks = 0;
		int32 Interval = 3;
		FVector Pos = FVector::ZeroVector;
		FVector Target = FVector(1000, 0, 0);
		FVector Forward = FVector(1, 0, 0);
		bool bHasTarget = true;
		bool bLineOfSight = true;
		float MoveSpeed = 0.f;
		float Recover = 0.f;
		bool bBadTransition = false;

		explicit FSim(FBSEnemyBrain& InBrain, const TCHAR* Type) : Brain(InBrain)
		{
			Brain.AI = AITuning();
			Interval = DecisionInterval();
			MoveSpeed = Val(Type, TEXT("speed"), true);
			Recover = Val(Type, TEXT("recover"));
		}

		FBSEnemyIntent Step()
		{
			++Ticks;
			PhaseTime += Dt;
			FBSEnemySense S;
			S.Phase = Phase;
			S.PhaseTime = PhaseTime;
			S.bHasTarget = bHasTarget;
			S.ToTarget = bHasTarget ? FVector(Target.X - Pos.X, Target.Y - Pos.Y, 0.0) : FVector::ZeroVector;
			S.Forward = Forward;
			S.bDecisionTick = BSEnemyRules::IsDecisionTick(Ticks, Interval);
			S.bLineOfSight = bLineOfSight;
			S.MoveSpeed = MoveSpeed;
			S.Recover = Recover;
			const FBSEnemyIntent I = Brain.Step(S, Dt, Dice);
			Pos += I.Velocity * Dt;
			if (!I.FaceDir.IsNearlyZero())
			{
				Forward = I.FaceDir.GetSafeNormal2D();
			}
			for (int32 i = 0; i < I.NumPhases; ++i)
			{
				bBadTransition |= !BSEnemyRules::CanTransition(Phase, I.Phases[i]);
				Phase = I.Phases[i];
				PhaseTime = 0.f;
			}
			return I;
		}

		/** Avance jusqu'à entrer dans la phase P (au plus Max pas) ; renvoie le nombre de pas, −1 si jamais. */
		int32 RunUntil(EBSEnemyPhase P, int32 Max = 1200)
		{
			for (int32 n = 1; n <= Max; ++n)
			{
				if (Step().Enters(P))
				{
					return n;
				}
			}
			return -1;
		}
	};

	/** Ticks de 60 Hz d'une durée (s), arrondis. */
	int32 Ticks(float Seconds) { return FMath::RoundToInt(Seconds * 60.f); }
}

// Pas de « using namespace » : les fichiers de test sont fusionnés en un seul (unity build) sur le PC.
namespace BT = BSEnemyBrainsTest;

// --- Données : chaque réglage vient de enemies.json -------------------------------------------------------------

BS_TEST(FBSEnemyTuningFromJsonTest, "BestSlayer.Enemies.Data.TuningMatchesJson")
{
	BS_TRUE("Les 4 fiches existent", BSEnemyTestData::HasType(TEXT("faucheur")) && BSEnemyTestData::HasType(TEXT("tireur"))
		&& BSEnemyTestData::HasType(TEXT("tank")) && BSEnemyTestData::HasType(TEXT("petard")));

	const FBSFaucheurTuning F = FBSFaucheurTuning::FromData(BSEnemyTestData::FGetter{TEXT("faucheur")});
	BS_NEAR("Faucheur : portée de déclenchement (cm)", F.TriggerRange, BT::Val(TEXT("faucheur"), TEXT("attack_trigger_range"), true), 1e-3);
	BS_NEAR("Faucheur : vitesse du bond (cm/s)", F.LungeSpeed, BT::Val(TEXT("faucheur"), TEXT("lunge_speed"), true), 1e-3);
	BS_NEAR("Faucheur : préparation (s)", F.Windup, BT::Val(TEXT("faucheur"), TEXT("windup")), 1e-6);

	const FBSTankTuning T = FBSTankTuning::FromData(BSEnemyTestData::FGetter{TEXT("tank")});
	BS_NEAR("Tank : portée du coup = slam_range + slam_hit_margin (cm)", T.SlamReach(),
		BT::Val(TEXT("tank"), TEXT("slam_range"), true) + BT::Val(TEXT("tank"), TEXT("slam_hit_margin"), true), 1e-3);
	BS_NEAR("Tank : bouclier", T.ShieldReduction, BT::Val(TEXT("tank"), TEXT("shield_reduction")), 1e-6);

	const FBSPetardTuning P = FBSPetardTuning::FromData(BSEnemyTestData::FGetter{TEXT("petard")});
	BS_NEAR("Pétard : rayon (cm)", P.Radius, BT::Val(TEXT("petard"), TEXT("radius"), true), 1e-3);
	BS_NEAR("Pétard : mèche (s)", P.Fuse, BT::Val(TEXT("petard"), TEXT("fuse")), 1e-6);

	const FBSTireurTuning R = FBSTireurTuning::FromData(BSEnemyTestData::FGetter{TEXT("tireur")});
	BS_NEAR("Tireur : distance mini (cm)", R.MinDistance, BT::Val(TEXT("tireur"), TEXT("min_distance"), true), 1e-3);
	BS_NEAR("Tireur : vitesse de l'orbe (cm/s)", R.ProjectileSpeed, BT::Val(TEXT("tireur"), TEXT("projectile_speed"), true), 1e-3);
	// first_shot_delay est une liste [min, max] : aplatie en first_shot_delay_0 / _1 par le lecteur.
	BS_TRUE("Tireur : liste first_shot_delay lue", BT::Val(TEXT("tireur"), TEXT("first_shot_delay_0")) >= 0.f
		&& BT::Val(TEXT("tireur"), TEXT("first_shot_delay_1")) >= BT::Val(TEXT("tireur"), TEXT("first_shot_delay_0")));
	BS_NEAR("Tireur : premier tir au plus tôt", R.FirstShotMin, BT::Val(TEXT("tireur"), TEXT("first_shot_delay_0")), 1e-6);
	BS_NEAR("Tireur : premier tir au plus tard", R.FirstShotMax, BT::Val(TEXT("tireur"), TEXT("first_shot_delay_1")), 1e-6);
	BS_NEAR("Tireur : renvoi, dégâts ×", R.ReflectDamageMult, BT::Val(TEXT("tireur"), TEXT("reflect_damage_mult")), 1e-6);
	BS_PASS;
}

// --- Faucheur ----------------------------------------------------------------------------------------------------

BS_TEST(FBSFaucheurChaseTest, "BestSlayer.Enemies.Faucheur.ChasesAndStopsAtStopDistance")
{
	FBSFaucheurBrain B;
	B.T = FBSFaucheurTuning::FromData(BSEnemyTestData::FGetter{TEXT("faucheur")});
	BT::FSim Sim(B, TEXT("faucheur"));
	Sim.Target = FVector(1000, 0, 0);
	const FBSEnemyIntent Far = Sim.Step();
	BS_NEAR("Fonce vers le héros à sa vitesse (cm/s)", Far.Velocity.X, Sim.MoveSpeed, 1e-2);
	BS_NEAR("Droit sur lui", Far.Velocity.Y, 0.0, 1e-3);
	BS_EQ("Pas de préparation à 10 m", static_cast<int32>(Sim.Phase), static_cast<int32>(EBSEnemyPhase::Move));

	// Plus près que stop_distance : il s'arrête (pas de poussée dans le héros) mais garde l'attaque.
	BT::FSim Close(B, TEXT("faucheur"));
	Close.Target = FVector(B.T.StopDistance * 0.8f, 0, 0);
	BS_NEAR("Arrêté sous stop_distance", Close.Step().Velocity.Size(), 0.0, 1e-3);

	BT::FSim Lost(B, TEXT("faucheur"));
	Lost.bHasTarget = false;
	BS_NEAR("Sans cible, il ne bouge pas", Lost.Step().Velocity.Size(), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSFaucheurDecisionTickTest, "BestSlayer.Enemies.Faucheur.WindupOnlyOnDecisionTick")
{
	FBSFaucheurBrain B;
	B.T = FBSFaucheurTuning::FromData(BSEnemyTestData::FGetter{TEXT("faucheur")});
	BT::FSim Sim(B, TEXT("faucheur"));
	Sim.Target = FVector(B.T.TriggerRange * 0.9f, 0, 0);
	// R11 : décisions un pas sur decision_interval (répartit 60 ennemis sur les images).
	const int32 N = Sim.RunUntil(EBSEnemyPhase::Windup, 10);
	BS_EQ("Préparation au premier pas de décision", N, Sim.Interval);

	FBSFaucheurBrain B2;
	B2.T = B.T;
	BT::FSim Sim2(B2, TEXT("faucheur"));
	Sim2.Target = Sim.Target;
	FBSEnemyIntent Start;
	for (int32 n = 0; n < 10 && !Start.Enters(EBSEnemyPhase::Windup); ++n)
	{
		Start = Sim2.Step();
	}
	BS_NEAR("La préparation annonce sa durée (son, animation)", Start.WindupDuration,
		BSEnemyRules::PrepDuration(B.T.Windup, 1.f, 0.f, Sim2.Brain.AI.MinTelegraph), 1e-6);
	BS_FALSE("Transitions permises", Sim.bBadTransition);
	BS_PASS;
}

BS_TEST(FBSFaucheurLungeTest, "BestSlayer.Enemies.Faucheur.TelegraphThenSingleHitLunge")
{
	FBSFaucheurBrain B;
	B.T = FBSFaucheurTuning::FromData(BSEnemyTestData::FGetter{TEXT("faucheur")});
	BT::FSim Sim(B, TEXT("faucheur"));
	Sim.Target = FVector(B.T.TriggerRange * 0.9f, 0, 0);
	BS_TRUE("Entre en préparation", Sim.RunUntil(EBSEnemyPhase::Windup, 10) > 0);

	// F2 : préparation = windup × (1 + U), U au milieu du tirage = 0 → windup, arrondie au tick, ≥ min_telegraph.
	const float Expected = BSEnemyRules::PrepDuration(B.T.Windup, 1.f, 0.f, Sim.Brain.AI.MinTelegraph);
	BS_NEAR("Durée de préparation (F2)", B.CurrentWindup(), Expected, 1e-6);

	float LastTelegraph = -1.f;
	bool bMonotonic = true;
	int32 WindupTicks = 0;
	FBSEnemyIntent I;
	do
	{
		I = Sim.Step();
		++WindupTicks;
		bMonotonic &= I.bSetTelegraph && I.Telegraph >= LastTelegraph;
		LastTelegraph = I.Telegraph;
	} while (!I.Enters(EBSEnemyPhase::Active) && WindupTicks < 200);
	BS_EQ("Bond au bout de la préparation (ticks)", WindupTicks, BT::Ticks(Expected));
	BS_TRUE("La surbrillance monte sans retomber", bMonotonic);
	BS_NEAR("Surbrillance pleine au départ du bond", LastTelegraph, 1.0, 1e-6);

	// Le héros esquive sur le côté pendant le bond : la direction reste celle du départ.
	Sim.Target = FVector(0, 500, 0);
	const FVector Pos0 = Sim.Pos;
	int32 Sweeps = 0;
	int32 LungeTicks = 0;
	do
	{
		I = Sim.Step();
		++LungeTicks;
		if (I.Action == EBSEnemyAction::LungeSweep)
		{
			++Sweeps;
			if (Sweeps == 2)
			{
				B.NotifyLungeHit(); // touché au 2e pas : plus de balayage jusqu'au prochain bond
			}
		}
		BS_NEAR("Bond à lunge_speed", I.Velocity.Size(), B.T.LungeSpeed, 1e-2);
	} while (!I.Enters(EBSEnemyPhase::Recover) && LungeTicks < 100);
	BS_EQ("Un seul coup par bond (balayage arrêté après la touche)", Sweeps, 2);
	BS_EQ("Durée du bond (ticks)", LungeTicks, BT::Ticks(B.T.LungeTime));
	BS_NEAR("Direction figée au départ", (Sim.Pos - Pos0).GetSafeNormal().X, 1.0, 1e-6);

	const int32 RecoverTicks = Sim.RunUntil(EBSEnemyPhase::Move, 200);
	BS_EQ("Récupération (ticks)", RecoverTicks, BT::Ticks(Sim.Recover));
	BS_FALSE("Transitions permises", Sim.bBadTransition);
	BS_PASS;
}

BS_TEST(FBSFaucheurLungeTailTest, "BestSlayer.Enemies.Faucheur.SweepsTheLastLungeStep")
{
	// Le balayage couvre le déplacement du pas précédent : le dernier pas du bond se balaie au 1er pas de récupération
	FBSFaucheurBrain B;
	B.T = FBSFaucheurTuning::FromData(BSEnemyTestData::FGetter{TEXT("faucheur")});
	BT::FSim Sim(B, TEXT("faucheur"));
	Sim.Target = FVector(B.T.TriggerRange * 0.9f, 0, 0);
	BS_TRUE("Bond lancé", Sim.RunUntil(EBSEnemyPhase::Active, 400) > 0);
	FBSEnemyIntent I;
	int32 Guard = 0;
	do
	{
		I = Sim.Step();
	} while (!I.Enters(EBSEnemyPhase::Recover) && ++Guard < 100);
	I = Sim.Step();
	BS_TRUE("1er pas de récupération : balayage du dernier pas", I.Action == EBSEnemyAction::LungeSweep);
	I = Sim.Step();
	BS_TRUE("Puis plus rien", I.Action == EBSEnemyAction::None);
	BS_PASS;
}

// --- Tank --------------------------------------------------------------------------------------------------------

BS_TEST(FBSTankSlamTest, "BestSlayer.Enemies.Tank.TurnLockThenConeSlam")
{
	FBSTankBrain B;
	B.T = FBSTankTuning::FromData(BSEnemyTestData::FGetter{TEXT("tank")});
	BT::FSim Sim(B, TEXT("tank"));
	Sim.Target = FVector(1000, 0, 0);
	BS_NEAR("Avance lentement à sa vitesse", Sim.Step().Velocity.X, Sim.MoveSpeed, 1e-2);

	Sim.Target = Sim.Pos + FVector(B.T.TriggerRange * 0.9f, 0, 0);
	BS_TRUE("Entre en préparation à portée", Sim.RunUntil(EBSEnemyPhase::Windup, 10) > 0);

	int32 Turning = 0;
	int32 Locked = 0;
	int32 SlamAt = -1;
	FBSEnemyIntent I;
	for (int32 n = 1; n <= 200; ++n)
	{
		I = Sim.Step();
		BS_NEAR("Immobile pendant la préparation", I.Velocity.Size(), 0.0, 1e-6);
		if (!I.FaceDir.IsNearlyZero())
		{
			++Turning;
			BS_NEAR("Pivote à mi-vitesse", I.FaceRate, 0.5, 1e-6);
			BS_EQ("Pas de pivot après le verrou", Locked, 0);
		}
		else
		{
			++Locked;
		}
		if (I.Action == EBSEnemyAction::Slam)
		{
			SlamAt = n;
			break;
		}
	}
	const int32 WindupTicks = BT::Ticks(B.CurrentWindup());
	BS_EQ("Coup à la fin de la préparation", SlamAt, WindupTicks);
	BS_TRUE("Le coup entre en phase Active", I.Enters(EBSEnemyPhase::Active));
	// Orientation figée à turn_lock_fraction : le héros peut le contourner avant le coup.
	BS_NEAR("Verrou d'orientation à turn_lock_fraction", static_cast<float>(Turning) / WindupTicks, B.T.TurnLockFraction, 2.0 / WindupTicks);

	const int32 ActiveTicks = Sim.RunUntil(EBSEnemyPhase::Recover, 100);
	BS_EQ("Coup tenu slam_time", ActiveTicks, BT::Ticks(B.T.SlamTime));
	// Bouclier baissé pendant la récupération : un coup de face passe entier.
	BS_NEAR("Récupération vulnérable", BSEnemyRules::ShieldMultiplier(FVector(1, 0, 0), FVector(300, 0, 0), false,
		Sim.Phase == EBSEnemyPhase::Recover, B.T.ShieldHalfAngle, B.T.ShieldReduction), 1.0, 1e-6);
	BS_EQ("Retour à la marche après recover", Sim.RunUntil(EBSEnemyPhase::Move, 200), BT::Ticks(Sim.Recover));
	BS_FALSE("Transitions permises", Sim.bBadTransition);
	BS_PASS;
}

BS_TEST(FBSTankConeTest, "BestSlayer.Enemies.Tank.ConeReachAndAngle")
{
	const FBSTankTuning T = FBSTankTuning::FromData(BSEnemyTestData::FGetter{TEXT("tank")});
	const float Reach = T.SlamReach() / 100.f;
	const float Half = FMath::DegreesToRadians(T.SlamHalfAngle);
	const float Radius = 0.4f;
	const auto Hit = [&](float Dist, float AngleRad, float Up)
	{
		const FVector Feet(Dist * FMath::Cos(AngleRad), Dist * FMath::Sin(AngleRad), Up);
		return BSHitGeometry::WedgeHits(FVector(0, 0, 0), FVector(1, 0, 0), Reach, T.SlamHalfAngle, BSEnemyRules::WedgeMinZM, BSEnemyRules::WedgeMaxZM, Feet, Radius, 1.8f);
	};
	BS_TRUE("Devant, à portée", Hit(Reach - 0.1f, 0.f, 0.f));
	BS_TRUE("Le corps dépasse dans la zone", Hit(Reach + Radius - 0.1f, 0.f, 0.f));
	BS_FALSE("Trop loin pour le corps", Hit(Reach + Radius + 0.1f, 0.f, 0.f));
	BS_TRUE("Bord du cône", Hit(Reach * 0.5f, Half - 0.035f, 0.f));
	BS_FALSE("Bien hors du cône", Hit(Reach * 0.8f, Half + 0.6f, 0.f));
	BS_FALSE("Dans le dos", Hit(1.5f, PI, 0.f));
	BS_FALSE("Sauté par-dessus", Hit(1.f, 0.f, BSEnemyRules::WedgeMaxZM + 0.1f));
	BS_PASS;
}

// --- Pétard ------------------------------------------------------------------------------------------------------

BS_TEST(FBSPetardFuseTest, "BestSlayer.Enemies.Petard.FuseAcceleratesThenExplodes")
{
	FBSPetardBrain B;
	B.T = FBSPetardTuning::FromData(BSEnemyTestData::FGetter{TEXT("petard")});
	BT::FSim Sim(B, TEXT("petard"));
	Sim.Target = FVector(1000, 0, 0);
	BS_NEAR("Fonce (cm/s)", Sim.Step().Velocity.X, Sim.MoveSpeed, 1e-2);

	Sim.Target = Sim.Pos + FVector(B.T.FuseRange * 0.9f, 0, 0);
	BS_TRUE("Allume sa mèche à portée", Sim.RunUntil(EBSEnemyPhase::Windup, 10) > 0);

	int32 Explosions = 0;
	int32 FuseTicks = 0;
	int32 Beeps = 0;
	int32 FirstBeeps = 0;
	int32 LastBeepAt = 0;
	int32 FirstGap = -1;
	int32 LastGap = -1;
	bool bBlinkLow = false;
	bool bDies = false;
	FBSEnemyIntent I;
	for (int32 n = 1; n <= 300 && !bDies; ++n)
	{
		I = Sim.Step();
		++FuseTicks;
		BS_NEAR("Immobile mèche allumée", I.Velocity.Size(), 0.0, 1e-6);
		bBlinkLow |= I.bSetTelegraph && I.Telegraph < 0.5f;
		if (I.bFuseTick)
		{
			++Beeps;
			FirstBeeps += I.bFirstFuseTick ? 1 : 0;
			if (Beeps == 2) { FirstGap = n - LastBeepAt; }
			if (Beeps > 2) { LastGap = n - LastBeepAt; }
			LastBeepAt = n;
		}
		Explosions += I.Action == EBSEnemyAction::Explode ? 1 : 0;
		bDies = I.bDie;
	}
	BS_EQ("Explose au bout de la mèche (ticks)", FuseTicks, BT::Ticks(B.CurrentFuse()));
	BS_EQ("Une seule explosion", Explosions, 1);
	BS_TRUE("Meurt avec l'explosion", bDies);
	BS_EQ("La mèche s'allume une fois (premier tic)", FirstBeeps, 1);
	BS_TRUE("Plusieurs tics de minuterie", Beeps >= 4);
	BS_TRUE("Les tics accélèrent", LastGap > 0 && LastGap < FirstGap);
	BS_TRUE("Clignotement plein / faible", bBlinkLow);
	BS_NEAR("Intervalle des tics au début (s)", FBSPetardBrain::BeepInterval(0.f), 0.3, 1e-6);
	BS_NEAR("Intervalle des tics à la fin (s)", FBSPetardBrain::BeepInterval(1.f), 0.08, 1e-6);
	BS_FALSE("Transitions permises", Sim.bBadTransition);
	BS_PASS;
}

// --- Tireur ------------------------------------------------------------------------------------------------------

namespace BSEnemyBrainsTest
{
	FBSTireurBrain MakeTireur(FScriptedDice& Dice, float Fraction = 0.5f, bool bChance = true)
	{
		FBSTireurBrain B;
		B.T = FBSTireurTuning::FromData(BSEnemyTestData::FGetter{TEXT("tireur")});
		Dice.Fraction = Fraction;
		Dice.bChance = bChance;
		B.Begin(Dice);
		return B;
	}
}

BS_TEST(FBSTireurSpacingTest, "BestSlayer.Enemies.Tireur.KeepsHisDistance")
{
	BT::FScriptedDice D;
	FBSTireurBrain B = BT::MakeTireur(D);
	BS_NEAR("Premier tir au milieu de first_shot_delay", B.GetFireCooldown(), (B.T.FirstShotMin + B.T.FirstShotMax) * 0.5f, 1e-5);
	BS_NEAR("Sens de rotation tiré", B.GetStrafeSign(), 1.0, 1e-6);

	BT::FSim Near(B, TEXT("tireur"));
	Near.Target = FVector(B.T.MinDistance - 200.f, 0, 0);
	BS_NEAR("Trop près : il recule", Near.Step().Velocity.X, -Near.MoveSpeed, 1e-2);

	BT::FSim Far(B, TEXT("tireur"));
	Far.Target = FVector(B.T.MaxDistance + 200.f, 0, 0);
	BS_NEAR("Trop loin : il avance", Far.Step().Velocity.X, Far.MoveSpeed, 1e-2);

	BT::FSim Band(B, TEXT("tireur"));
	Band.Target = FVector((B.T.MinDistance + B.T.MaxDistance) * 0.5f, 0, 0);
	const FBSEnemyIntent I = Band.Step();
	BS_NEAR("À bonne distance : il tourne autour (perpendiculaire)", I.Velocity.X, 0.0, 1e-3);
	BS_NEAR("… à mi-vitesse", I.Velocity.Size(), Band.MoveSpeed * 0.5f, 1e-2);
	BS_TRUE("Il garde le héros en joue", I.FaceDir.X > 0.0);
	BS_PASS;
}

BS_TEST(FBSTireurFireGateTest, "BestSlayer.Enemies.Tireur.FiresOnlyWhenReadyInRangeAndInSight")
{
	BT::FScriptedDice D;
	const FBSTireurBrain Proto = BT::MakeTireur(D);
	const float Mid = (Proto.T.MinDistance + Proto.T.MaxDistance) * 0.5f;

	// Pas avant la fin du délai du premier tir.
	FBSTireurBrain B = Proto;
	BT::FSim Sim(B, TEXT("tireur"));
	Sim.Target = FVector(Mid, 0, 0);
	Sim.Dice.Fraction = 0.5f;
	const int32 N = Sim.RunUntil(EBSEnemyPhase::Windup, 600);
	const int32 Ready = BT::Ticks(Proto.GetFireCooldown());
	BS_TRUE("Pas de tir avant first_shot_delay", N >= Ready);
	BS_TRUE("Tir au premier pas de décision ensuite", N < Ready + Sim.Interval + 1);

	// Hors de portée de tir (max + 4 m) : il ne tire pas, il avance.
	// (le héros recule à mesure : il reste 1 m au-delà de la portée)
	FBSTireurBrain Out = Proto;
	BT::FSim Far(Out, TEXT("tireur"));
	bool bFiredFar = false;
	for (int32 n = 0; n < 300 && !bFiredFar; ++n)
	{
		Far.Target = Far.Pos + FVector(Proto.T.FireRange() + 100.f, 0, 0);
		bFiredFar = Far.Step().Enters(EBSEnemyPhase::Windup);
	}
	BS_FALSE("Pas de tir hors de portée", bFiredFar);

	// Sans ligne de vue : jamais de tir.
	FBSTireurBrain Blind = Proto;
	BT::FSim Wall(Blind, TEXT("tireur"));
	Wall.Target = FVector(Mid, 0, 0);
	Wall.bLineOfSight = false;
	BS_EQ("Pas de tir sans ligne de vue", Wall.RunUntil(EBSEnemyPhase::Windup, 300), -1);
	BS_PASS;
}

BS_TEST(FBSTireurNoSightTest, "BestSlayer.Enemies.Tireur.FlanksThenClosesInWithoutSight")
{
	BT::FScriptedDice D;
	FBSTireurBrain B = BT::MakeTireur(D);
	BT::FSim Sim(B, TEXT("tireur"));
	Sim.Target = FVector((B.T.MinDistance + B.T.MaxDistance) * 0.5f, 0, 0);
	Sim.bLineOfSight = false;
	FBSEnemyIntent I = Sim.Step();
	BS_NEAR("Contourne à pleine vitesse", I.Velocity.Size(), Sim.MoveSpeed, 1e-2);
	BS_NEAR("… sur le côté", I.Velocity.X, 0.0, 1e-3);
	// Après los_reposition_after s sans ligne de vue, il se rapproche franchement.
	for (int32 n = 0; n < BT::Ticks(B.T.LosRepositionAfter); ++n)
	{
		Sim.Target = Sim.Pos + FVector((B.T.MinDistance + B.T.MaxDistance) * 0.5f, 0, 0);
		I = Sim.Step();
	}
	BS_NEAR("Se rapproche après los_reposition_after", I.Velocity.GetSafeNormal().X, 1.0, 1e-3);
	Sim.bLineOfSight = true;
	Sim.Step();
	BS_NEAR("Ligne de vue retrouvée : compteur remis à zéro", B.GetLosBlockedTime(), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSTireurShotTest, "BestSlayer.Enemies.Tireur.TelegraphAimAtReleaseThenCooldown")
{
	BT::FScriptedDice D;
	FBSTireurBrain B = BT::MakeTireur(D);
	BT::FSim Sim(B, TEXT("tireur"));
	const float Mid = (B.T.MinDistance + B.T.MaxDistance) * 0.5f;
	Sim.Target = FVector(Mid, 0, 0);
	BS_TRUE("Prépare un tir", Sim.RunUntil(EBSEnemyPhase::Windup, 600) > 0);

	// Le héros se décale pendant la préparation : le tir vise sa position AU MOMENT du tir.
	Sim.Target = Sim.Pos + FVector(0, Mid, 0);
	int32 WindupTicks = 0;
	int32 Shots = 0;
	float LastTelegraph = -1.f;
	bool bMonotonic = true;
	FBSEnemyIntent I;
	do
	{
		I = Sim.Step();
		++WindupTicks;
		bMonotonic &= I.Telegraph >= LastTelegraph;
		LastTelegraph = I.Telegraph;
		Shots += I.Action == EBSEnemyAction::Fire ? 1 : 0;
	} while (I.Action != EBSEnemyAction::Fire && WindupTicks < 200);
	BS_EQ("Tir au bout de la préparation (ticks)", WindupTicks, BT::Ticks(B.CurrentWindup()));
	BS_TRUE("Lueur verte qui monte", bMonotonic && LastTelegraph > 0.99f);
	BS_EQ("Un tir", Shots, 1);
	BS_NEAR("Vise la position du héros au moment du tir", I.ActionDir.Y, 1.0, 1e-4);
	BS_TRUE("Active puis Récupération dans le même pas", I.NumPhases == 2 && I.Phases[0] == EBSEnemyPhase::Active
		&& I.Phases[1] == EBSEnemyPhase::Recover);

	// Récupération, puis recharge fire_interval × (1 ± fire_jitter) et changement de sens éventuel.
	Sim.Dice.Fraction = 1.f;     // tirage au plus haut : × (1 + jitter)
	Sim.Dice.bChance = true;     // le sens de rotation s'inverse
	const float SignBefore = B.GetStrafeSign();
	BS_EQ("Récupération (ticks)", Sim.RunUntil(EBSEnemyPhase::Move, 100), BT::Ticks(Sim.Recover));
	BS_NEAR("Recharge = fire_interval × (1 + fire_jitter)", B.GetFireCooldown(), B.T.FireInterval * (1.f + B.T.FireJitter), 1e-5);
	BS_NEAR("Sens de rotation inversé", B.GetStrafeSign(), -SignBefore, 1e-6);
	BS_FALSE("Transitions permises", Sim.bBadTransition);
	BS_PASS;
}

// --- Orbe du Tireur ----------------------------------------------------------------------------------------------

BS_TEST(FBSOrbFlightTest, "BestSlayer.Enemies.Orb.FliesThenExpires")
{
	const FBSTireurTuning T = FBSTireurTuning::FromData(BSEnemyTestData::FGetter{TEXT("tireur")});
	FBSOrbState Orb;
	Orb.Direction = FVector(1, 0, 0);
	Orb.Speed = T.ProjectileSpeed;
	Orb.Lifetime = T.ProjectileLifetime;
	bool bAlive = true;
	const FVector Step = Orb.Advance(BT::Dt, bAlive);
	BS_NEAR("Avance de vitesse × pas (cm)", Step.X, T.ProjectileSpeed * BT::Dt, 1e-3);
	int32 Life = 1;
	while (bAlive && Life < 1000)
	{
		Orb.Advance(BT::Dt, bAlive);
		++Life;
	}
	BS_EQ("S'éteint au bout de projectile_lifetime (ticks)", Life, BT::Ticks(T.ProjectileLifetime));
	BS_PASS;
}

BS_TEST(FBSOrbReflectTest, "BestSlayer.Enemies.Orb.SwordReflectsOnceFasterAndHarder")
{
	const FBSTireurTuning T = FBSTireurTuning::FromData(BSEnemyTestData::FGetter{TEXT("tireur")});
	FBSOrbState Orb;
	Orb.Direction = FVector(1, 0, 0);
	Orb.Speed = T.ProjectileSpeed;
	Orb.Damage = BT::Val(TEXT("tireur"), TEXT("damage"));
	Orb.Lifetime = 0.5f;
	Orb.ReflectSpeedMult = T.ReflectSpeedMult;
	Orb.ReflectDamageMult = T.ReflectDamageMult;

	BS_TRUE("Le coup d'épée renvoie", Orb.Reflect(FVector(-1, 0.2, 0.7)));
	BS_TRUE("Renvoyé", Orb.bReflected);
	BS_NEAR("Renvoyé à plat", Orb.Direction.Z, 0.0, 1e-9);
	BS_NEAR("… dans la direction du coup", Orb.Direction.X, -1.0 / FMath::Sqrt(1.04f), 1e-5);
	BS_NEAR("Vitesse × reflect_speed_mult", Orb.Speed, T.ProjectileSpeed * T.ReflectSpeedMult, 1e-2);
	BS_NEAR("Dégâts × reflect_damage_mult (F8 : base × 2)", Orb.Damage, BT::Val(TEXT("tireur"), TEXT("damage")) * T.ReflectDamageMult, 1e-4);
	BS_NEAR("3 s de vie après le renvoi", Orb.Lifetime, FBSOrbState::ReflectedLifetime, 1e-6);
	BS_FALSE("Une seule fois", Orb.Reflect(FVector(1, 0, 0)));
	BS_NEAR("Vitesse inchangée au 2e coup", Orb.Speed, T.ProjectileSpeed * T.ReflectSpeedMult, 1e-2);

	FBSOrbState Straight;
	Straight.Direction = FVector(1, 0, 0);
	Straight.Reflect(FVector(0, 0, 1));
	BS_NEAR("Coup vertical : l'orbe repart d'où il vient", Straight.Direction.X, -1.0, 1e-9);
	BS_PASS;
}

#endif
