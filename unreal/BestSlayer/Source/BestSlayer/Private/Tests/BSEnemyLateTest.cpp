// Prise de coup, jauge de rupture, deuxièmes attaques et affixes, joués sur enemies.json réglé pour Unreal.
// Cloud seulement : bash unreal/tools/cloud-tests/run.sh ennemis_tard (les tests du PC tournent sans Data/reglages).

#include <cstdio>
#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSEnemyTunedFixture.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemyReaction.h"
#include "Enemies/BSLateAttack.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include <random>
#include <set>

namespace BSEnemyLateTest
{
	constexpr float Dt = 1.f / 60.f;
	/** Marche du Fantassin (heroes/fantassin.json > stats.move_speed), cm/s. */
	constexpr double HeroWalk = 700.0;

	template <size_t N>
	FBSFlatJson Read(const BSEnemyTunedFixture::FEntry (&From)[N])
	{
		FBSFlatJson Out;
		for (const BSEnemyTunedFixture::FEntry& E : From)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return Out;
	}
	const FBSFlatJson& Json(bool bTuned)
	{
		static const FBSFlatJson Before = Read(BSEnemyTunedFixture::Before), After = Read(BSEnemyTunedFixture::After);
		return bTuned ? After : Before;
	}
	/** Clé d'un type ou de « ai » ; « range_0 » lit la liste, comme FBSGameDataLoader. */
	struct FGet
	{
		std::string Root;
		bool bTuned = true;
		float operator()(const TCHAR* Key, float Default) const
		{
			std::string K = Root + "." + Key;
			float Out = Default;
			if (Json(bTuned).Number(K.c_str(), Out)) { return Out; }
			if (K.size() > 2 && K[K.size() - 2] == '_') { K[K.size() - 2] = '.'; }
			return Json(bTuned).NumberOr(K.c_str(), Default);
		}
	};
	FGet Of(const char* Type, bool bTuned = true) { return FGet{std::string("types.") + Type, bTuned}; }
	FGet Ai(bool bTuned = true) { return FGet{"ai", bTuned}; }

	class FDice final : public IBSEnemyDice
	{
	public:
		explicit FDice(unsigned Seed) : Rng(Seed) {}
		virtual float Range(float Lo, float Hi) override { ++Draws; return Lo + (Hi - Lo) * static_cast<float>(Rng() % 10001) / 10000.f; }
		virtual bool Chance(float P) override { return Range(0.f, 1.f) < P; }
		int32 Draws = 0;
	private:
		std::mt19937 Rng;
	};

	struct FKind { const char* Type; EBSLateKind Kind; };
	const FKind Kinds[] = {{"faucheur", EBSLateKind::LongReap}, {"tank", EBSLateKind::Recall}, {"petard", EBSLateKind::FourFuses}, {"tireur", EBSLateKind::GuardOrb},
		{"fissureur", EBSLateKind::Vise}, {"volant", EBSLateKind::Gust}, {"soigneur", EBSLateKind::PearlWire}};
	FBSLateTuning Late(const char* Type, bool bTuned = true)
	{
		for (const FKind& K : Kinds)
		{
			if (std::string(K.Type) == Type) { return FBSLateTuning::FromData(K.Kind, Of(Type, bTuned)); }
		}
		return FBSLateTuning();
	}

	bool Inside(const TArray<FBSAttackZone>& Zones, const FVector& P)
	{
		for (const FBSAttackZone& Z : Zones) { if (Z.Contains(P)) { return true; } }
		return false;
	}

	/** Un ennemi suivi par sa deuxième attaque seule, héros à Hero. */
	struct FSolo
	{
		FBSLateAttack Attack;
		FDice Dice{7};
		EBSEnemyPhase Phase = EBSEnemyPhase::Move;
		float PhaseTime = 0.f;
		int32 Ticks = 0;
		FVector Forward = FVector(1, 0, 0);
		FVector Hero = FVector(300, 0, 0);
		int32 Strikes = 0;
		float LockedFor = 0.f;

		void Step()
		{
			++Ticks;
			PhaseTime += Dt;
			FBSEnemySense S;
			S.Phase = Phase;
			S.PhaseTime = PhaseTime;
			S.bHasTarget = true;
			S.ToTarget = Hero;
			S.Forward = Forward;
			S.bDecisionTick = Ticks % 3 == 0;
			FBSEnemyIntent I;
			if (!Attack.Step(S, Dt, Dice, true, I)) { return; }
			if (Attack.IsLocked() && Phase == EBSEnemyPhase::Windup) { LockedFor += Dt; }
			if (!I.FaceDir.IsNearlyZero()) { Forward = I.FaceDir.GetSafeNormal2D(); }
			Strikes += I.Action == EBSEnemyAction::Late ? 1 : 0;
			for (int32 N = 0; N < I.NumPhases; ++N)
			{
				BS_TRUE("phase permise", BSEnemyRules::CanTransition(Phase, I.Phases[N]));
				Phase = I.Phases[N];
				PhaseTime = 0.f;
			}
		}
	};

	/** Foule de Faucheurs contre un héros qui enchaîne sans esquiver : coups reçus par minute. */
	struct FCrowdResult { float HitsPerMin = 0.f; float KillsPerMin = 0.f; float LongestGapS = 0.f; };
	FCrowdResult Crowd(bool bTuned, int32 Foes, float Health, bool bLate, float Seconds = 300.f)
	{
		const FBSHitReactionTuning React = FBSHitReactionTuning::FromData(Ai(bTuned));
		const float Threshold = Ai(bTuned)(TEXT("interrupt_threshold"), 10.f);
		const float Speed = Of("faucheur", bTuned)(TEXT("speed"), 5.f) * 100.f, Recover = Of("faucheur", bTuned)(TEXT("recover"), 0.7f);
		struct FFoe
		{
			FBSFaucheurBrain Brain;
			FBSLateAttack Late;
			FBSFlinch Flinch;
			EBSEnemyPhase Phase = EBSEnemyPhase::Move;
			float PhaseTime = 0.f, Hp = 0.f;
			FVector Pos, Push = FVector::ZeroVector, Forward = FVector(1, 0, 0);
			bool bLateNow = false;
		};
		FDice Dice(42);
		std::vector<FFoe> All(static_cast<size_t>(Foes));
		const auto Enter = [&](FFoe& F)
		{
			const double A = Dice.Range(0.f, 6.2831f);
			F = FFoe();
			F.Brain.T = FBSFaucheurTuning::FromData(Of("faucheur", bTuned));
			F.Brain.AI = FBSEnemyAITuning::FromData(FGet{"", bTuned});
			F.Late.T = Late("faucheur", bTuned);
			F.Late.Arm(bLate ? 12 : 1, Dice);
			F.Pos = FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * 900.0;
			F.Hp = Health;
		};
		for (FFoe& F : All) { Enter(F); }
		const auto Go = [](FFoe& F, EBSEnemyPhase P) { F.Phase = P; F.PhaseTime = 0.f; };
		// Combo du Fantassin : 12, 12, 30 de dégâts, recul 4, 4, 14, portée 2,8 m, ±70°
		const float Damage[] = {12.f, 12.f, 30.f}, Knock[] = {4.f, 4.f, 14.f};
		int32 Combo = 0, Hits = 0, Kills = 0;
		float NextSwing = 0.f, Safe = 0.f, SinceHit = 0.f;
		FCrowdResult Out;
		const int32 Steps = static_cast<int32>(Seconds * 60.f);
		for (int32 N = 0; N < Steps; ++N)
		{
			Safe -= Dt;
			NextSwing -= Dt;
			SinceHit += Dt;
			bool bHurt = false;
			if (NextSwing <= 0.f)
			{
				const FFoe* Near = nullptr;
				for (const FFoe& F : All) { if (!Near || F.Pos.Size() < Near->Pos.Size()) { Near = &F; } }
				if (Near && Near->Pos.Size() < 280.0)
				{
					const FVector Aim = Near->Pos.GetSafeNormal();
					for (FFoe& F : All)
					{
						if (F.Pos.Size() > 280.0 || FVector::DotProduct(F.Pos.GetSafeNormal(), Aim) < 0.342) { continue; }
						const float K = Knock[Combo];
						F.Hp -= Damage[Combo];
						if (F.Hp <= 0.f) { ++Kills; Enter(F); continue; }
						const FVector Fresh = F.Pos.GetSafeNormal() * static_cast<double>(K * 100.f);
						if (BSEnemyRules::PushWins(F.Push, Fresh, React.bStrongestPush)) { F.Push = Fresh; }
						if (F.Phase == EBSEnemyPhase::Move || F.Phase == EBSEnemyPhase::Recover) { F.Flinch.Take(React, K, Combo == 2); }
						else if (F.Phase == EBSEnemyPhase::Windup && ((React.bHeavyInterrupts && Combo == 2 && F.Flinch.Take(React, K, true) > 0.f) || K >= Threshold))
						{
							Go(F, EBSEnemyPhase::Recover);
						}
					}
					NextSwing = Combo == 2 ? 0.55f : 0.28f;
					Combo = (Combo + 1) % 3;
				}
				else { Combo = 0; }
			}
			for (FFoe& F : All)
			{
				F.PhaseTime += Dt;
				F.Flinch.Step(React, Dt);
				const double Left = FMath::Max(F.Push.Size() - 3000.0 * Dt, 0.0);
				F.Push = F.Push.GetSafeNormal() * Left;
				FBSEnemyIntent I;
				if (!(F.Phase == EBSEnemyPhase::Move && F.Flinch.IsFlinching()))
				{
					FBSEnemySense S;
					S.Phase = F.Phase;
					S.PhaseTime = F.PhaseTime;
					S.bHasTarget = true;
					S.ToTarget = F.Pos * -1.0;
					S.Forward = F.Forward;
					S.bDecisionTick = N % 3 == 0;
					S.bLineOfSight = true;
					S.MoveSpeed = Speed;
					S.Recover = Recover;
					if (!F.Late.Step(S, Dt, Dice, true, I)) { I = F.Brain.Step(S, Dt, Dice); }
				}
				if (!I.FaceDir.IsNearlyZero()) { F.Forward = I.FaceDir.GetSafeNormal2D(); }
				FVector Apart = FVector::ZeroVector;
				for (const FFoe& Other : All)
				{
					const FVector Gap = F.Pos - Other.Pos;
					const double Far = Gap.Size();
					if (&Other != &F && Far > 0.1 && Far < 120.0) { Apart += Gap * ((120.0 - Far) / Far * 6.0); }
				}
				F.Pos += (I.Velocity + F.Push + Apart) * static_cast<double>(Dt);
				if (F.Pos.Size() < 80.0) { F.Pos = F.Pos.GetSafeNormal() * 80.0; }
				const bool bLunge = I.Action == EBSEnemyAction::LungeSweep && F.Pos.Size() < static_cast<double>(F.Brain.T.HitRadius);
				const bool bReap = I.Action == EBSEnemyAction::Late && Inside(BSLateRules::Zones(F.Late.T, F.Pos, F.Forward), FVector::ZeroVector);
				if (bLunge) { F.Brain.NotifyLungeHit(); }
				bHurt |= bLunge || bReap;
				for (int32 P = 0; P < I.NumPhases; ++P) { Go(F, I.Phases[P]); }
			}
			if (bHurt && Safe <= 0.f)
			{
				++Hits;
				Safe = 0.6f; // invulnérabilité après un coup (BSHeroHealth)
				Out.LongestGapS = FMath::Max(Out.LongestGapS, SinceHit);
				SinceHit = 0.f;
			}
		}
		Out.LongestGapS = FMath::Max(Out.LongestGapS, SinceHit);
		Out.HitsPerMin = static_cast<float>(Hits) * 60.f / Seconds;
		Out.KillsPerMin = static_cast<float>(Kills) * 60.f / Seconds;
		return Out;
	}
}

namespace LT = BSEnemyLateTest;

BS_TEST(FBSLateOffTest, "BestSlayer.EnemiesLate.OffWithoutTuning")
{
	BS_FALSE("sans réglage : pas de sursaut", FBSHitReactionTuning::FromData(LT::Ai(false)).IsOn());
	BS_FALSE("ni de poussée la plus forte", FBSHitReactionTuning::FromData(LT::Ai(false)).bStrongestPush);
	BS_NEAR("ni de jauge d'Élite", FBSPoiseTuning::FromData(LT::Ai(false), LT::Of("tank", false)(TEXT("poise.max"), 0.f), true).Max, 0.0, 1e-6);
	for (const LT::FKind& K : LT::Kinds)
	{
		FBSLateAttack A;
		A.T = LT::Late(K.Type, false);
		LT::FDice Dice(1);
		A.Arm(20, Dice);
		BS_FALSE("ni de deuxième attaque", A.IsArmed());
		BS_EQ("et le hasard des ennemis ne bouge pas", Dice.Draws, 0);
	}
	BS_PASS;
}

BS_TEST(FBSFlinchTest, "BestSlayer.EnemiesLate.FlinchThenSteady")
{
	const FBSHitReactionTuning T = FBSHitReactionTuning::FromData(LT::Ai());
	FBSFlinch Light, Heavy, Tiny;
	BS_TRUE("un coup léger fait sursauter brièvement", Light.Take(T, 4.f, false) > 0.1f && Light.GetLeft() < 0.25f);
	BS_TRUE("un coup final, plus longtemps", Heavy.Take(T, 14.f, true) > 2.f * Light.GetLeft());
	BS_NEAR("une brûlure ne fait pas sursauter", Tiny.Take(T, 0.f, false), 0.0, 1e-6);
	// Enchaînement sans fin : un coup toutes les 0,3 s pendant 10 s, un sur trois est final
	FBSFlinch F;
	float Held = 0.f, FirstSteady = -1.f;
	for (int32 N = 0; N < 600; ++N)
	{
		if (N % 18 == 0) { F.Take(T, (N / 18) % 3 == 2 ? 14.f : 4.f, (N / 18) % 3 == 2); }
		if (F.IsSteady() && FirstSteady < 0.f) { FirstSteady = N / 60.f; }
		F.Step(T, LT::Dt);
		Held += F.IsFlinching() ? LT::Dt : 0.f;
	}
	std::printf("  mesure : enchaîné 10 s, il est tenu %.1f s ; il prend le pli après %.1f s\n", Held, FirstSteady);
	BS_TRUE("il prend le pli avant deux combos", FirstSteady > 0.5f && FirstSteady < 1.9f);
	BS_TRUE("tenu moins du tiers du temps", Held < 10.f / 3.f);
	for (int32 N = 0; N < 240; ++N) { F.Step(T, LT::Dt); }
	BS_TRUE("laissé tranquille, il sursaute à nouveau", F.Take(T, 4.f, false) > 0.f);
	BS_PASS;
}

BS_TEST(FBSPoiseTest, "BestSlayer.EnemiesLate.PoiseBreaks")
{
	const auto HitsToBreak = [](bool bElite, bool bGuarded, float Knock, float EveryS)
	{
		FBSPoise P;
		P.Begin(FBSPoiseTuning::FromData(LT::Ai(), LT::Of("tank")(TEXT("poise.max"), 0.f), bElite));
		int32 Plates = 0;
		for (int32 Hit = 1; Hit <= 60; ++Hit)
		{
			const bool bBroke = P.Take(Knock, false, bGuarded);
			BS_TRUE("les plaques tombent dans l'ordre", P.LostPlates() >= Plates);
			Plates = EveryS < 1.f ? P.LostPlates() : 0;
			if (bBroke) { BS_EQ("rompu : quatre plaques tombées", P.LostPlates(), FBSPoise::Plates); return Hit; }
			for (float S = 0.f; S < EveryS; S += LT::Dt) { P.Step(LT::Dt); }
		}
		return 999;
	};
	const int32 Back = HitsToBreak(false, false, 4.f, 0.3f), Shield = HitsToBreak(false, true, 4.f, 0.3f), Elite = HitsToBreak(true, false, 4.f, 0.3f);
	std::printf("  mesure : coups légers pour rompre un Tank %d, à travers le bouclier %d, une Élite %d\n", Back, Shield, Elite);
	BS_TRUE("le Tank cède en 4 à 8 coups", Back >= 4 && Back <= 8);
	BS_TRUE("le bouclier double l'effort", Shield >= 2 * Back - 1);
	BS_TRUE("l'Élite tient plus longtemps", Elite > Back);
	BS_EQ("trois coups espacés de 5 s ne rompent jamais", HitsToBreak(false, false, 4.f, 5.f), 999);
	FBSPoise P;
	P.Begin(FBSPoiseTuning::FromData(LT::Ai(), 20.f, false));
	BS_TRUE("rompu", P.Take(14.f, true, false));
	BS_FALSE("pas de deuxième rupture aussitôt", P.Take(14.f, true, false));
	for (int32 N = 0; N < 600; ++N) { P.Step(LT::Dt); }
	BS_EQ("la jauge se reforme", P.LostPlates(), 0);
	BS_PASS;
}

BS_TEST(FBSHitRankTest, "BestSlayer.EnemiesLate.HitRankNotHeroStrength")
{
	FBSHitReactionTuning T = FBSHitReactionTuning::FromData(LT::Ai());
	for (const FString& Tag : LT::Json(true).Texts(TEXT("ai.hit_reaction.heavy_tags"))) { T.HeavyTags.Add(FName(*Tag)); }
	BS_TRUE("la liste est lue", T.HeavyTags.Num() >= 10);
	BS_FALSE("deuxième coup de Brèche (recul 9) : pas un coup final", T.IsFinal(TEXT("combo"), 9.f));
	BS_TRUE("dernier coup de Demain-9 (recul 5,5)", T.IsFinal(TEXT("finisher"), 5.5f));
	BS_TRUE("coup chargé et plongée", T.IsFinal(TEXT("estoc_charge"), 10.f) && T.IsFinal(TEXT("poussee"), 16.f) && T.IsFinal(TEXT("elan"), 6.f) && T.IsFinal(TEXT("plunge"), 10.f));
	BS_TRUE("explosion sans étiquette : le recul tranche", T.IsFinal(NAME_None, 10.f) && !T.IsFinal(NAME_None, 4.f));
	// Reculs du combo (heroes/*.json > attack > combo_knockback) et temps de chaque coup (phases, finisher_phases), en ticks
	struct FCombo { const char* Hero; float Knock[3]; int32 Ticks[3]; };
	const FCombo Combos[] = {{"fantassin", {4.f, 4.f, 14.f}, {14, 14, 40}}, {"severe", {3.f, 4.f, 10.f}, {16, 16, 24}}, {"breche", {7.f, 9.f, 20.f}, {21, 21, 34}},
		{"demain_9", {1.2f, 1.8f, 5.5f}, {13, 13, 25}}};
	for (const FCombo& C : Combos)
	{
		int32 Hits[2] = {0, 0};
		float Seconds[2] = {0.f, 0.f};
		for (int32 Kind = 0; Kind < 2; ++Kind) // 0 : Tank de dos, 1 : Élite
		{
			FBSPoise P;
			P.Begin(FBSPoiseTuning::FromData(LT::Ai(), Kind == 0 ? LT::Of("tank")(TEXT("poise.max"), 0.f) : 0.f, Kind == 1));
			for (bool bBroke = false; !bBroke && Hits[Kind] < 60;)
			{
				const int32 Step = Hits[Kind]++ % 3;
				bBroke = P.Take(C.Knock[Step], T.IsFinal(Step == 2 ? TEXT("finisher") : TEXT("combo"), C.Knock[Step]), false);
				for (int32 N = 0; !bBroke && N < C.Ticks[Step]; ++N, Seconds[Kind] += LT::Dt) { P.Step(LT::Dt); }
			}
		}
		// Avant : usure = 4 + 3 × recul, sans rang
		int32 Was = 0;
		for (float Left = 95.f; Left > 0.f; ++Was) { Left -= 4.f + 3.f * C.Knock[Was % 3]; }
		std::printf("  mesure : %-9s rompt un Tank en %d coups (avant %d), %.1f s ; une Élite en %d coups, %.1f s\n", C.Hero, Hits[0], Was, Seconds[0], Hits[1], Seconds[1]);
		BS_TRUE("un seul combo ne suffit jamais", Hits[0] > 3 && Hits[1] > 3);
		BS_TRUE("deux combos suffisent pour un Tank", Hits[0] <= 6);
		BS_TRUE("trois pour une Élite", Hits[1] <= 9);
	}
	BS_PASS;
}

BS_TEST(FBSStrongestPushTest, "BestSlayer.EnemiesLate.StrongestPushWins")
{
	// Coup final (14 m/s), puis un coup léger 0,1 s plus tard : distance parcourue en 0,5 s
	const auto Travel = [](bool bStrongest)
	{
		FVector V = FVector(1400, 0, 0);
		double Far = 0.0;
		for (int32 N = 0; N < 30; ++N)
		{
			if (N == 6 && BSEnemyRules::PushWins(V, FVector(400, 0, 0), bStrongest)) { V = FVector(400, 0, 0); }
			V = V.GetSafeNormal() * FMath::Max(V.Size() - 3000.0 * LT::Dt, 0.0);
			Far += V.X * LT::Dt;
		}
		return Far;
	};
	std::printf("  mesure : projeté sur %.1f m avant, %.1f m après\n", Travel(false) / 100.0, Travel(true) / 100.0);
	BS_TRUE("la grande poussée va au bout", Travel(true) > 1.8 * Travel(false));
	BS_TRUE("le réglage est posé", FBSHitReactionTuning::FromData(LT::Ai()).bStrongestPush);
	BS_PASS;
}

BS_TEST(FBSCrowdPressureTest, "BestSlayer.EnemiesLate.CrowdKeepsPressure")
{
	for (const int32 Foes : {1, 4, 8, 12})
	{
		const LT::FCrowdResult Before = LT::Crowd(false, Foes, 90.f, false), After = LT::Crowd(true, Foes, 90.f, false), Late = LT::Crowd(true, Foes, 90.f, true);
		std::printf("  mesure : %2d Faucheurs, coups reçus par minute %.1f -> %.1f (vague 12 : %.1f) ; tués par minute %.0f -> %.0f\n", Foes, Before.HitsPerMin,
			After.HitsPerMin, Late.HitsPerMin, Before.KillsPerMin, After.KillsPerMin);
		if (Foes >= 8)
		{
			BS_TRUE("en foule, le héros reste touché", After.HitsPerMin >= 0.7f * Before.HitsPerMin);
			BS_TRUE("jamais tranquille plus de 8 s", After.LongestGapS < 8.f);
		}
	}
	// Un corps qu'on ne peut pas tuer : l'enchaînement seul ne l'empêche pas d'attaquer
	BS_TRUE("seul, il finit toujours par frapper", LT::Crowd(true, 1, 1.0e9f, false).HitsPerMin >= 4.f);
	BS_PASS;
}

BS_TEST(FBSLateUnlockTest, "BestSlayer.EnemiesLate.UnlockWaves")
{
	std::set<int> Waves;
	for (const LT::FKind& K : LT::Kinds)
	{
		const FBSLateTuning T = LT::Late(K.Type);
		BS_TRUE("vague de 9 à 18", T.Wave >= 9 && T.Wave <= 18);
		Waves.insert(T.Wave);
		FBSLateAttack Early;
		Early.T = T;
		LT::FDice Dice(3);
		Early.Arm(T.Wave - 1, Dice);
		BS_FALSE("inconnue la vague d'avant", Early.IsArmed());
		LT::FSolo Solo;
		Solo.Attack.T = T;
		Solo.Attack.T.Chance = 1.f;
		Solo.Attack.Arm(T.Wave, Solo.Dice);
		Solo.Hero = FVector((T.RangeMin + T.RangeMax) * 0.5, 0, 0);
		for (int32 N = 0; N < 60 * 60 && !(Solo.Strikes > 0 && Solo.Phase == EBSEnemyPhase::Move) && Solo.Phase != EBSEnemyPhase::Dead; ++N) { Solo.Step(); }
		BS_TRUE("elle part", Solo.Strikes > 0);
		BS_TRUE("préparation d'au moins 0,5 s", Solo.Attack.CurrentWindup() >= 0.49f);
	}
	BS_EQ("une nouveauté à la fois : sept vagues différentes", static_cast<int32>(Waves.size()), 7);
	BS_PASS;
}

BS_TEST(FBSLateZonesTest, "BestSlayer.EnemiesLate.ZonesTeachPlacement")
{
	const FVector O = FVector::ZeroVector, X(1, 0, 0);
	const auto Hit = [&](const char* Type, const FVector& P) { return LT::Inside(BSLateRules::Zones(LT::Late(Type), O, X), P); };
	BS_FALSE("fauche : collé à lui, à l'abri", Hit("faucheur", FVector(130, 0, 0)));
	BS_TRUE("fauche : reculer de deux pas, touché", Hit("faucheur", FVector(320, 0, 0)));
	BS_TRUE("fauche : glisser sur le côté ne suffit pas", Hit("faucheur", FVector(150, 260, 0)));
	BS_FALSE("fauche : dans son dos, à l'abri", Hit("faucheur", FVector(-300, 0, 0)));
	BS_TRUE("rappel : dans l'axe à 7 m", Hit("tank", FVector(700, 40, 0)));
	BS_FALSE("rappel : un pas de côté suffit", Hit("tank", FVector(700, 90, 0)));
	BS_TRUE("mèches : devant", Hit("petard", FVector(400, 0, 0)));
	BS_TRUE("mèches : derrière aussi", Hit("petard", FVector(-400, 30, 0)));
	BS_FALSE("mèches : la diagonale est sûre, même tout près", Hit("petard", FVector(110, 110, 0)));
	BS_FALSE("étau : le milieu du couloir est sûr", Hit("fissureur", FVector(350, 0, 0)));
	BS_TRUE("étau : en sortir de côté blesse", Hit("fissureur", FVector(350, 190, 0)));
	BS_TRUE("coup d'aile : devant", Hit("volant", FVector(600, 0, 0)));
	BS_FALSE("coup d'aile : sur le flanc", Hit("volant", FVector(300, 400, 0)));
	BS_FALSE("un étage au-dessus n'est pas touché", Hit("tank", FVector(400, 0, 300)));
	BS_PASS;
}

namespace BSEnemyLateTest
{
	/** GapCm contre la vraie distance au point blessé le plus proche, sur une grille autour de la zone. */
	bool GapIsTrue(const TArray<FBSAttackZone>& Zones)
	{
		std::vector<FVector> Hurt;
		for (int32 X = -1300; X <= 1300; X += 10) { for (int32 Y = -1300; Y <= 1300; Y += 10) { if (Inside(Zones, FVector(X, Y, 0))) { Hurt.push_back(FVector(X, Y, 0)); } } }
		if (Hurt.empty()) { return false; }
		for (int32 X = -1200; X <= 1200; X += 170)
		{
			for (int32 Y = -1200; Y <= 1200; Y += 170)
			{
				double Best = 1.0e9;
				for (const FVector& H : Hurt) { Best = FMath::Min(Best, (H - FVector(X, Y, 0)).Size()); }
				if (FMath::Abs(Best - static_cast<double>(FBSAttackZone::GapTo(Zones, FVector(X, Y, 0)))) > 15.0) { return false; }
			}
		}
		return true;
	}
}

/** La bande annoncée contre la vraie règle : une sphère balayée par le corps du Volant, et un héros debout (capsule). */
BS_TEST(FBSDiveBandTest, "BestSlayer.EnemiesLate.LaBandeDuPiqueEstCeQuiTouche")
{
	for (const float EliteMult : {1.f, 1.3f})
	{
		for (const double Far : {300.0, 650.0, 1400.0})
		{
			FBSVolantTuning Fly = FBSVolantTuning::FromData(LT::Of("volant"));
			Fly.HitRadius *= EliteMult;
			const FVector Aim(Far, 0, 0), From(0, 0, static_cast<double>(Fly.FlyHeight + Fly.WindupRise));
			const FVector End = BSVolantRules::DiveEnd(From, Aim, Fly.DiveMaxDistance);
			const FBSAttackZone Band = BSDangerRules::OfDive(From, Aim, Fly);
			const double Bottom = BSDangerRules::HeroRadiusCm, Top = BSDangerRules::HeroTallCm - BSDangerRules::HeroRadiusCm;
			int32 Hurt = 0, Missed = 0;
			double Worst = 0.0;
			std::vector<FVector> Hit, Told;
			for (double X = -200.0; X <= End.X + 220.0; X += 7.0)
			{
				for (double Y = 0.0; Y <= 200.0; Y += 7.0)
				{
					double Best = 1.0e9;
					for (int32 S = 0; S <= 200; ++S)
					{
						const FVector Body = From + (End - From) * (S / 200.0) + FVector(0, 0, Fly.CenterOffset);
						const double Up = Body.Z - FMath::Clamp(Body.Z, Bottom, Top);
						Best = FMath::Min(Best, (Body.X - X) * (Body.X - X) + Y * Y + Up * Up);
					}
					const bool bHit = Best <= FMath::Square(static_cast<double>(Fly.HitRadius) + BSDangerRules::HeroRadiusCm);
					const bool bTold = Band.Contains(FVector(X, Y, 0));
					Hurt += bHit ? 1 : 0;
					Missed += bHit && !bTold ? 1 : 0;
					if (bHit) { Hit.push_back(FVector(X, Y, 0)); }
					else if (bTold) { Told.push_back(FVector(X, Y, 0)); }
				}
			}
			for (const FVector& P : Told)
			{
				double Off = 1.0e9;
				for (const FVector& H : Hit) { Off = FMath::Min(Off, (H - P).Size()); }
				Worst = FMath::Max(Worst, Off);
			}
			std::printf("  mesure : piqué de %.0f cm, sphère de %.0f : %d points touchés dont %d hors de la bande, %.0f cm de trop au plus\n", Far, Fly.HitRadius, Hurt, Missed, Worst);
			BS_TRUE("des points touchés", Hurt > 500);
			BS_EQ("aucun coup hors de la bande", Missed, 0);
			BS_TRUE("elle n'annonce presque rien de trop", Worst <= 40.0);
		}
	}
	BS_PASS;
}

/** La bande du Faucheur d'Élite contre son vrai cerveau : à chaque pas du bond, une sphère balayée depuis le pas d'avant. */
BS_TEST(FBSLungeBandTest, "BestSlayer.EnemiesLate.LaBandeDuFaucheurDEliteEstCeQuiTouche")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("tables", FBSEliteTables::Build(LT::Json(true), T, Errors));
	for (const TCHAR* Affix : {BSEliteRules::Armored, BSEliteRules::Fast})
	{
		FBSEliteAffixPair Worn;
		Worn.First = Affix;
		FBSFaucheurBrain Brain;
		Brain.T = FBSFaucheurTuning::FromData(LT::Of("faucheur"));
		BSEliteRules::Tune(Brain.T, T.ModsOf(TEXT("faucheur")), Worn, T);
		LT::FDice Dice(5);
		constexpr float Dt = 1.f / 60.f;
		const FVector Hero(180, 240, 0);
		FBSEnemySense S;
		S.bHasTarget = S.bDecisionTick = true;
		S.Forward = FVector(1, 0, 0);
		S.Phase = EBSEnemyPhase::Windup;
		FVector Feet = FVector::ZeroVector, Prev = Feet;
		std::vector<std::pair<FVector, FVector>> Swept;
		const FBSAttackZone Band = BSDangerRules::OfLunge(Feet, Hero, Brain.T);
		for (int32 I = 0; I < 240 && S.Phase != EBSEnemyPhase::Move; ++I)
		{
			S.PhaseTime += Dt;
			S.Recover = 0.1f;
			S.ToTarget = Hero - Feet;
			const FBSEnemyIntent Intent = Brain.Step(S, Dt, Dice);
			if (Intent.Action == EBSEnemyAction::LungeSweep) { Swept.push_back({Prev, Feet}); }
			Prev = Feet;
			Feet = Feet + Intent.Velocity * Dt;
			if (Intent.NumPhases > 0) { S.Phase = Intent.Phases[Intent.NumPhases - 1]; S.PhaseTime = 0.f; }
		}
		const double Reach = BSDangerRules::LungeSweepCm(Brain.T) + BSDangerRules::HeroRadiusCm;
		const auto FromStep = [](const FVector& P, const FVector& A, const FVector& B)
		{
			const FVector Run = B - A;
			const double Share = Run.IsNearlyZero() ? 0.0 : FMath::Clamp(FVector::DotProduct(P - A, Run) / Run.SizeSquared(), 0.0, 1.0);
			return static_cast<double>((P - A - Run * Share).Size());
		};
		int32 Hurt = 0, Missed = 0, Extra = 0;
		for (double X = -300.0; X <= 600.0; X += 6.0)
		{
			for (double Y = -300.0; Y <= 600.0; Y += 6.0)
			{
				const FVector P(X, Y, 0);
				double Best = 1.0e9;
				for (const auto& Step : Swept) { Best = FMath::Min(Best, FromStep(P, Step.first, Step.second)); }
				Hurt += Best <= Reach ? 1 : 0;
				Missed += Best <= Reach - 0.5 && !Band.Contains(P) ? 1 : 0;
				Extra += Best > Reach + 6.0 && Band.Contains(P) ? 1 : 0;
			}
		}
		std::printf("  mesure : bond d'Élite de %.0f cm, touche jusqu'à %.0f cm ; %d points touchés, %d hors de la bande, %d annoncés pour rien\n",
			Feet.Size(), Band.FarCm, Hurt, Missed, Extra);
		BS_TRUE("des points touchés", Hurt > 2000 && Swept.size() > 8);
		BS_TRUE("environ cinq mètres", Band.FarCm > 450.f && Band.FarCm < 580.f);
		BS_EQ("aucun coup hors de la bande", Missed, 0);
		BS_EQ("rien annoncé pour rien", Extra, 0);
	}
	BS_PASS;
}

BS_TEST(FBSDangerGapTest, "BestSlayer.EnemiesLate.AmbienceYieldsToEveryDanger")
{
	const FVector O = FVector::ZeroVector, X(1, 0, 0);
	BS_NEAR("rien d'annoncé : aucun danger", FBSAttackZone::GapTo(TArray<FBSAttackZone>(), O), FBSAttackZone::NoGap, 1.f);
	BS_TRUE("de l'annonce au coup, pas après", BSDangerRules::IsLive(EBSEnemyPhase::Windup) && BSDangerRules::IsLive(EBSEnemyPhase::Active)
		&& !BSDangerRules::IsLive(EBSEnemyPhase::Recover) && !BSDangerRules::IsLive(EBSEnemyPhase::Move));
	// Deuxième attaque de chaque type
	for (const char* Type : {"faucheur", "tank", "petard", "fissureur", "volant", "soigneur"})
	{
		BS_TRUE(Type, LT::GapIsTrue(BSLateRules::Zones(LT::Late(Type), O, FVector(3, 1, 0), 700.f)));
	}
	const auto One = [](const FBSAttackZone& Z) { TArray<FBSAttackZone> Out; Out.Add(Z); return Out; };
	// Fissureur : sa fissure ordinaire
	const FBSFissure Crack = FBSFissure::Make(FBSFissureurTuning::FromData(LT::Of("fissureur")), FVector(100, 50, 0), X);
	const FBSAttackZone CrackZone = BSDangerRules::OfFissure(Crack);
	int32 Apart = 0;
	for (int32 Px = -600; Px <= 900; Px += 19) { for (int32 Py = -400; Py <= 400; Py += 19) { Apart += CrackZone.Contains(FVector(Px, Py, 0)) != Crack.Contains(FVector(Px, Py, 0), Crack.LengthCm) ? 1 : 0; } }
	BS_EQ("fissure : le danger lu est celui qui blesse", Apart, 0);
	BS_TRUE("fissure", LT::GapIsTrue(One(CrackZone)));
	// Volant : ligne de piqué, bornée comme le piqué
	const FBSVolantTuning Fly = FBSVolantTuning::FromData(LT::Of("volant"));
	const FBSAttackZone Dive = BSDangerRules::OfDive(FVector(-300, 0, 140), FVector(300, 0, 0), Fly);
	BS_TRUE("piqué", LT::GapIsTrue(One(Dive)));
	BS_NEAR("piqué : au milieu de la ligne", Dive.GapCm(O), 0.f, 0.1f);
	BS_NEAR("piqué : quatre mètres à côté", Dive.GapCm(FVector(0, 400, 0)), 400.f - Fly.HitRadius - BSDangerRules::HeroRadiusCm, 1.f);
	BS_NEAR("piqué : pas plus loin que sa portée", BSDangerRules::OfDive(O, FVector(5000, 0, 0), Fly).FarCm, Fly.DiveMaxDistance + Fly.HitRadius + BSDangerRules::HeroRadiusCm, 1.f);
	BS_TRUE("visé sur place, il ne couvre pas l'arène", BSDangerRules::OfDive(O, O, Fly).GapCm(FVector(900, 0, 0)) > 750.f);
	// Tank : cône ; Pétard : boule de feu
	const FBSTankTuning Tank = FBSTankTuning::FromData(LT::Of("tank"));
	BS_TRUE("cône du Tank", LT::GapIsTrue(One(FBSAttackZone::Arc(O, X, 0.f, Tank.SlamReach(), Tank.SlamHalfAngle))));
	const float Blast = FBSPetardTuning::FromData(LT::Of("petard")).Radius;
	BS_NEAR("mèche : deux mètres hors de la boule de feu", BSDangerRules::OfBlast(O, Blast).GapCm(FVector(0, static_cast<double>(Blast) + 200.0, 0)), 200.f, 0.1f);
	BS_PASS;
}

BS_TEST(FBSLateDodgeTest, "BestSlayer.EnemiesLate.DodgeableOnFoot")
{
	// Axe figé, le héros marche vers l'abri le plus proche : il doit sortir sans dash, partant du milieu de la zone
	struct FCase { const char* Type; FVector From; FVector Way; };
	const FCase Cases[] = {{"faucheur", FVector(280, 0, 0), FVector(-1, 0, 0)}, {"tank", FVector(600, 0, 0), FVector(0, 1, 0)}, {"petard", FVector(300, 0, 0), FVector(0, 1, 0)}};
	for (const FCase& C : Cases)
	{
		LT::FSolo Solo;
		Solo.Attack.T = LT::Late(C.Type);
		Solo.Attack.T.Chance = 1.f;
		Solo.Attack.Arm(20, Solo.Dice);
		Solo.Hero = C.From;
		FVector Feet = C.From;
		for (int32 N = 0; N < 3600 && Solo.Strikes == 0; ++N)
		{
			Solo.Step();
			if (Solo.Attack.IsLocked()) { Feet += C.Way * (LT::HeroWalk * LT::Dt); }
		}
		BS_EQ("elle a frappé", Solo.Strikes, 1);
		BS_TRUE("immobile, il est touché", LT::Inside(BSLateRules::Zones(Solo.Attack.T, FVector::ZeroVector, Solo.Forward), C.From));
		BS_FALSE("en marchant, il est sorti", LT::Inside(BSLateRules::Zones(Solo.Attack.T, FVector::ZeroVector, Solo.Forward), Feet));
		std::printf("  mesure : %s, %.2f s pour sortir après l'arrêt de l'axe\n", C.Type, Solo.LockedFor);
	}
	BS_PASS;
}

BS_TEST(FBSGuardOrbTest, "BestSlayer.EnemiesLate.GuardOrbComesBack")
{
	const FBSLateTuning T = LT::Late("tireur");
	// Le héros esquive l'aller à 8 m du Tireur, puis reste ou se décale pendant l'arrêt
	const auto Fly = [&T](double Aside, bool bStep, bool bParry, float& OutHold)
	{
		FBSOrbState Orb;
		Orb.GuardTravel = 800.f + T.Gap;
		Orb.GuardHold = T.HoldS;
		Orb.GuardReturnSpeed = T.ReturnSpeed;
		FVector At = FVector::ZeroVector, Hero(800, Aside, 0);
		bool bAlive = true, bBack = false;
		double Closest = 1.0e9;
		OutHold = 0.f;
		for (int32 N = 0; N < 600 && bAlive; ++N)
		{
			At += Orb.Advance(LT::Dt, bAlive);
			if (Orb.bStopped) { Orb.AimBack(Hero - At); BS_TRUE("elle s'arrête derrière lui", At.X > Hero.X + 300.0); }
			OutHold += Orb.bHolding ? LT::Dt : 0.f;
			if (Orb.bHolding && bParry) { BS_TRUE("renvoyée à l'arrêt", Orb.Reflect(FVector(1, 0, 0))); }
			if (Orb.bHolding && bStep) { Hero.Y += LT::HeroWalk * LT::Dt * 0.3; }
			bBack |= Orb.bReleased;
			if (bBack) { Closest = FMath::Min(Closest, (At - Hero).Size()); }
		}
		return bBack ? Closest : -1.0;
	};
	float Hold = 0.f;
	BS_TRUE("immobile, elle le prend dans le dos", Fly(150.0, false, false, Hold) < 30.0);
	BS_NEAR("arrêt lisible de 0,9 s", Hold, 0.9, 0.03);
	BS_TRUE("un petit pas de côté pendant l'arrêt suffit", Fly(150.0, true, false, Hold) > 120.0);
	BS_NEAR("frappée à l'arrêt, elle ne revient pas", Fly(150.0, false, true, Hold), -1.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSLateDuoTest, "BestSlayer.EnemiesLate.Duos")
{
	const FVector Hero(1000, 0, 0);
	TArray<FBSLateAlly> Allies;
	FBSLateAlly Tank;
	Tank.Index = 4;
	Tank.Feet = FVector(1000, 700, 0);
	Tank.bShooter = true;
	Allies.Add(Tank);
	// Étau + Rappel du Tank : le couloir du Fissureur est la ligne du Tank, l'abri de l'un est la cible de l'autre
	const FBSLateTuning Vise = LT::Late("fissureur"), Recall = LT::Late("tank");
	FVector Origin, Dir;
	BSLateRules::ViseAxis(Vise, FVector::ZeroVector, Hero, Allies, Origin, Dir);
	BS_FALSE("le héros n'est pas dans l'étau", LT::Inside(BSLateRules::Zones(Vise, Origin, Dir), Hero));
	BS_TRUE("mais il est dans l'axe du Tank", LT::Inside(BSLateRules::Zones(Recall, Tank.Feet, Hero - Tank.Feet), Hero));
	BS_TRUE("un pas de côté le met dans la fissure", LT::Inside(BSLateRules::Zones(Vise, Origin, Dir), Hero + FVector(190, 0, 0)));
	BSLateRules::ViseAxis(Vise, FVector::ZeroVector, Hero, TArray<FBSLateAlly>(), Origin, Dir);
	BS_NEAR("sans allié, le couloir part du Fissureur", Dir.X, 1.0, 1e-6);
	// Fil de perle : il choisit l'allié dont le fil passe sur le héros
	const FBSLateTuning Wire = LT::Late("soigneur");
	Allies.Reset();
	for (const FVector& P : {FVector(300, 500, 0), FVector(900, 60, 0), FVector(3000, 0, 0)})
	{
		FBSLateAlly A;
		A.Index = Allies.Num();
		A.Feet = P;
		Allies.Add(A);
	}
	BS_EQ("l'allié qui met le héros sous le fil", BSLateRules::WireAlly(Wire, FVector::ZeroVector, FVector(500, 0, 0), Allies), 1);
	BS_TRUE("le Soigneur blesse avec son fil, pas avec ses soins", Wire.OwnDamage > 0.f);
	Allies.RemoveAt(0);
	Allies.RemoveAt(0);
	BS_EQ("trop loin : pas de fil", BSLateRules::WireAlly(Wire, FVector::ZeroVector, FVector(500, 0, 0), Allies), -1);
	BS_PASS;
}

BS_TEST(FBSViseShownTest, "BestSlayer.EnemiesLate.ViseDrawnIsOpened")
{
	const FBSLateTuning T = LT::Late("fissureur");
	const FBSFissureurTuning Ground = FBSFissureurTuning::FromData(LT::Of("fissureur"));
	TArray<FBSLateAlly> Allies;
	FBSLateAlly Tank;
	Tank.Feet = FVector(900, 800, 0);
	Tank.bShooter = true;
	Allies.Add(Tank);
	const FVector Self(100, -400, 0), Hero(700, 0, 0);
	BS_EQ("rien n'est dessiné aux pieds du Fissureur", BSLateRules::BodyZones(T, Self, Hero - Self).Num(), 0);
	const TArray<FBSFissure> Jaws = BSLateRules::ViseJaws(T, Ground, Self, Hero, Allies);
	BS_EQ("deux fissures", Jaws.Num(), 2);
	FBSFloorPatch Floor;
	for (const FBSFissure& Jaw : Jaws)
	{
		BS_FALSE("le héros est entre les deux", Jaw.Contains(Hero, Jaw.LengthCm));
		BS_TRUE("annoncée au moins 0,75 s", Jaw.Telegraph >= 0.75f);
		// Les liserés lumineux touchent les quatre bords de ce qui s'ouvre (la suie autour se fond, elle ne dit pas le bord)
		FBSFissure Seen = Jaw;
		Seen.Age = 0.6f * Seen.Telegraph;
		FBSVfxMesh Glow, Dust;
		BSEnemyFx::Fissure(Glow, Dust, Seen, Floor, 3, BSEnemyFx::FView{FVector(-400, 0, 300), 0.4f, 1.f}, BSEnemyFx::FFissureLook());
		double Lo = 1.0e9, Hi = -1.0e9, Wide = 0.0, Narrow = 0.0;
		for (const FVector& P : Glow.Vertices)
		{
			const FVector Rel = P - Jaw.Origin;
			const double Along = Rel.X * Jaw.Dir.X + Rel.Y * Jaw.Dir.Y, Across = Rel.Y * Jaw.Dir.X - Rel.X * Jaw.Dir.Y;
			Lo = FMath::Min(Lo, Along);
			Hi = FMath::Max(Hi, Along);
			Wide = FMath::Max(Wide, Across);
			Narrow = FMath::Min(Narrow, Across);
		}
		std::printf("  mesure : fissure de %.0f x %.0f cm, dessinée de %.0f à %.0f en long, de %.0f à %.0f en travers\n", Jaw.LengthCm, 2.f * Jaw.HalfWidthCm, Lo, Hi, Narrow, Wide);
		BS_NEAR("départ dessiné = départ ouvert", Lo, 0.0, 15.0);
		BS_NEAR("bout dessiné = bout ouvert", Hi, Jaw.LengthCm, 15.0);
		BS_NEAR("bord droit", Wide, Jaw.HalfWidthCm, 15.0);
		BS_NEAR("bord gauche", Narrow, -Jaw.HalfWidthCm, 15.0);
	}
	// Même forme que la règle de l'attaque, point par point
	FVector From, Along;
	BSLateRules::ViseAxis(T, Self, Hero, Allies, From, Along);
	const TArray<FBSAttackZone> Rule = BSLateRules::Zones(T, From, Along);
	int32 Apart = 0, Hurt = 0;
	for (int32 X = -600; X <= 1500; X += 23)
	{
		for (int32 Y = -900; Y <= 900; Y += 23)
		{
			const FVector P(X, Y, 0);
			bool bOpen = false;
			for (const FBSFissure& Jaw : Jaws) { bOpen |= Jaw.Contains(P, Jaw.LengthCm); }
			Hurt += bOpen ? 1 : 0;
			Apart += bOpen != LT::Inside(Rule, P) ? 1 : 0;
		}
	}
	BS_TRUE("des points blessent", Hurt > 100);
	BS_EQ("aucun écart entre la règle et ce qui s'ouvre", Apart, 0);
	BS_PASS;
}

BS_TEST(FBSLateEliteTest, "BestSlayer.EnemiesLate.EliteSecondAttack")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("tables", FBSEliteTables::Build(LT::Json(true), T, Errors));
	const auto Elite = [&T](const char* Type, const TCHAR* Affix)
	{
		FBSLateTuning L = LT::Late(Type);
		FBSEliteAffixPair Worn;
		Worn.First = Affix;
		BSEliteRules::Tune(L, T.ModsOf(Type), Worn, T);
		return L;
	};
	for (const LT::FKind& K : LT::Kinds)
	{
		const FBSLateTuning Base = LT::Late(K.Type), Slow = Elite(K.Type, BSEliteRules::Armored), Fast = Elite(K.Type, BSEliteRules::Fast);
		std::printf("  mesure : %s d'Élite, préparation %.2f -> %.2f s, Rapide %.2f s ; portée %.1f -> %.1f m\n", K.Type, Base.Windup, Slow.Windup, Fast.Windup, Base.Far / 100.f, Slow.Far / 100.f);
		BS_NEAR("Rapide la prépare 15 % plus vite", Fast.Windup, 0.85f * Slow.Windup, 1e-4);
		BS_TRUE("jamais sous 0,4 s", Fast.Windup >= 0.4f);
	}
	const FBSLateTuning Reap = Elite("faucheur", BSEliteRules::Armored), Vise = Elite("fissureur", BSEliteRules::Armored), Vise0 = LT::Late("fissureur");
	BS_NEAR("grand Faucheur : même lenteur que son bond", Reap.Windup, 0.75f * 1.4f, 1e-4);
	BS_TRUE("l'abri contre lui existe encore, hors de son corps", Reap.Near > 1.5f * 100.f && Reap.Near < 0.6f * Reap.Far);
	const FBSLateTuning Reap0 = LT::Late("faucheur");
	BS_NEAR("il la lance à la même distance de son abri", Reap.RangeMin / Reap.Near, Reap0.RangeMin / Reap0.Near, 1e-4);
	BS_TRUE("et il lui reste de la place pour la lancer", Reap.RangeMin + 100.f < Reap.RangeMax);
	BS_NEAR("étau plus large, couloir sûr intact", Vise.Gap - Vise.HalfWidth, Vise0.Gap - Vise0.HalfWidth, 1e-3);
	BS_TRUE("et plus long", Vise.Far > 1.2f * Vise0.Far);
	BS_PASS;
}

BS_TEST(FBSEchoFromAirTest, "BestSlayer.EnemiesLate.EchoOfFlyingElite")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("tables", FBSEliteTables::Build(LT::Json(true), T, Errors));
	// Volant d'Élite à sa hauteur de vol, au-dessus d'un sol à 2 m : héros au sol dans l'entaille, puis un pas à côté
	const double Floor = 200.0, Feet = Floor + LT::Of("volant")(TEXT("fly_height"), 0.f) * 100.0;
	const FVector Struck(400, 0, Feet), Hero(400, 30, Floor), Aside(400, 120, Floor);
	const FBSAttackZone Before = BSEliteRules::EchoZone(T.Affixes, Struck, Feet, FVector(1, 0, 0)), After = BSEliteRules::EchoZone(T.Affixes, Struck, Floor, FVector(1, 0, 0));
	BS_FALSE("posée à ses pieds, elle passait au-dessus du héros", Before.Contains(Hero));
	BS_TRUE("posée au sol, elle blesse", After.Contains(Hero));
	BS_FALSE("un pas de côté l'évite", After.Contains(Aside));
	BS_NEAR("elle est centrée là où il a frappé", After.Middle().X, Struck.X, 1e-3);
	BS_PASS;
}

BS_TEST(FBSGustFuseTest, "BestSlayer.EnemiesLate.GustThrowsLitFuses")
{
	const FBSLateTuning T = LT::Late("volant");
	constexpr float Decay = 30.f; // ABSEnemyBase::KnockbackDecayMS2
	BS_NEAR("mèche éteinte : il reste où il est", BSLateRules::GustPushMS(T, -1.f, Decay), 0.0, 1e-6);
	BS_NEAR("sur le point d'exploser : il n'est pas lancé", BSLateRules::GustPushMS(T, 0.39f, Decay), 0.0, 1e-6);
	for (const float Fuse : {0.4f, 0.7f, 1.05f})
	{
		float V = BSLateRules::GustPushMS(T, Fuse, Decay), Far = 0.f, S = 0.f;
		BS_TRUE("allumé, il part", V > 0.f && V <= T.AllyPushMS);
		for (; V > 0.f; S += LT::Dt) { V = FMath::Max(V - Decay * LT::Dt, 0.f); Far += V * LT::Dt; }
		std::printf("  mesure : mèche de %.2f s, lancé à %.1f m, arrêté %.2f s avant d'exploser\n", Fuse, Far, Fuse - S);
		BS_TRUE("arrêté avant d'exploser", Fuse - S >= 0.2f);
	}
	BS_PASS;
}

BS_TEST(FBSWireLookTest, "BestSlayer.EnemiesLate.WireIsNotABond")
{
	const FBSLateTuning T = LT::Late("soigneur");
	const FVector From(0, 0, 0), Along(1, 0, 0);
	const BSEnemyFx::FView View{FVector(300, -500, 250), 0.7f, 1.f};
	FBSFloorPatch Floor;
	FBSVfxMesh Wire, Brace;
	const FBSAttackZone Band = BSLateRules::BodyZones(T, From, Along, 700.f)[0];
	BSEnemyFx::AttackZone(Wire, Band, Floor, 1.f, EBSLateKind::PearlWire, View, FLinearColor(1.f, 0.05f, 0.02f));
	const FVector Up(0, 0, BSEnemyFx::BondLiftCm);
	BSEnemyFx::Bond(Brace, From + Up, From + Along * 700.0 + Up, BSEnemyFx::EBond::Brace, View, FLinearColor(0.5f, 0.6f, 0.4f));
	int32 Ground = 0, Middle = 0;
	double Wide = 0.0;
	for (const FVector& P : Wire.Vertices)
	{
		if (P.Z < 6.0) { ++Ground; Wide = FMath::Max(Wide, FMath::Abs(P.Y)); }
	}
	for (const FVector& P : Brace.Vertices) { Middle += P.X > 175.0 && P.X < 525.0 ? 1 : 0; }
	std::printf("  mesure : fil, %d sommets au sol sur ±%.0f cm (zone ±%.0f)\n", Ground, Wide, Band.HalfWidthCm);
	BS_TRUE("la bande au sol est dessinée", Ground > 200);
	BS_TRUE("à la largeur qui blesse, au débord d'une dalle près", Wide >= Band.HalfWidthCm && Wide <= Band.HalfWidthCm + 0.28f * Band.HalfWidthCm + 0.1f);
	BS_TRUE("le Galvanisant étaie son voisin", Brace.Vertices.Num() > 0);
	BS_EQ("sans rien tendre entre les deux corps", Middle, 0);
	BS_PASS;
}

BS_TEST(FBSLateGaitTest, "BestSlayer.EnemiesLate.GaitIsSteady")
{
	using EGait = BSEnemyRules::EGait;
	const FVector F(1, 0, 0);
	BS_TRUE("il recule en regardant le héros", BSEnemyRules::GaitOf(FVector(-300, 0, 0), F, 0.f, EGait::Still) == EGait::Back);
	BS_TRUE("il tourne autour, à droite", BSEnemyRules::GaitOf(FVector(0, 300, 0), F, 0.f, EGait::Still) == EGait::Right);
	BS_TRUE("il pivote sur place", BSEnemyRules::GaitOf(FVector::ZeroVector, F, -120.f, EGait::Still) == EGait::TurnLeft);
	BS_TRUE("il se tient", BSEnemyRules::GaitOf(FVector(10, 0, 0), F, 5.f, EGait::Still) == EGait::Still);
	// Marche en diagonale qui tremble de ±5° autour de 45° : le clip ne clignote pas
	int32 Changes = 0;
	EGait Was = EGait::Still;
	for (int32 N = 0; N < 120; ++N)
	{
		const double A = FMath::DegreesToRadians(45.0 + (N % 2 ? 5.0 : -5.0));
		const EGait Now = BSEnemyRules::GaitOf(FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * 300.0, F, 0.f, Was);
		Changes += Now != Was ? 1 : 0;
		Was = Now;
	}
	BS_EQ("un seul changement", Changes, 1);
	BS_PASS;
}

BS_TEST(FBSItemStunRestTest, "BestSlayer.EnemiesLate.ItemStunNeedsRest")
{
	float Ready = 0.f;
	BS_NEAR("premier arrêt entier", BSEnemyRules::ItemStun(0.9f, 2.f, 0.5f, false, 10.f, Ready), 0.9, 1e-5);
	BS_NEAR("pendant et juste après : rien", BSEnemyRules::ItemStun(0.8f, 2.f, 0.5f, false, 12.5f, Ready), 0.0, 1e-6);
	BS_NEAR("deux secondes de repos passées : il reprend", BSEnemyRules::ItemStun(0.8f, 2.f, 0.5f, false, 13.f, Ready), 0.8, 1e-5);
	float Elite = 0.f;
	BS_NEAR("moitié sur une élite", BSEnemyRules::ItemStun(0.8f, 2.f, 0.5f, true, 0.f, Elite), 0.4, 1e-5);
	// Point mort et Temps mort relancés sans arrêt : la foule bouge les deux tiers du temps
	float Next = 0.f;
	float Held = 0.f;
	for (int32 I = 0; I < 600; ++I) { Held += BSEnemyRules::ItemStun(I % 2 == 0 ? 0.9f : 0.8f, 2.f, 0.5f, false, 0.1f * static_cast<float>(I), Next); }
	BS_TRUE("jamais figée en continu", Held > 10.f && Held < 0.34f * 60.f);
	BS_PASS;
}

BS_TEST(FBSNewAffixesTest, "BestSlayer.EnemiesLate.NewAffixes")
{
	FBSEliteTables Old, T;
	TArray<FString> Errors;
	BS_TRUE("tables", FBSEliteTables::Build(LT::Json(false), Old, Errors) && FBSEliteTables::Build(LT::Json(true), T, Errors));
	BS_EQ("quatre affixes dans les données communes", Old.Affixes.Ids.Num(), 4);
	BS_EQ("huit avec les réglages", T.Affixes.Ids.Num(), 8);
	for (const TCHAR* Id : {BSEliteRules::Swapping, BSEliteRules::Echoing, BSEliteRules::Leeching, BSEliteRules::Bracing})
	{
		BS_TRUE("connu et nommé", T.Affixes.Has(Id) && !(T.Affixes.LabelOf(Id) == FString(Id)));
		FBSEliteBody Base;
		Base.Health = 100.0;
		Base.Damage = 10.0;
		Base.Speed = 5.0;
		FBSEliteAffixPair Worn, None;
		Worn.First = Id;
		const FBSEliteBody A = BSEliteRules::ApplyBody(Base, FBSEliteTypeMods(), Worn, T), B = BSEliteRules::ApplyBody(Base, FBSEliteTypeMods(), None, T);
		BS_TRUE("aucun pourcentage caché", A.Health == B.Health && A.Damage == B.Damage && A.Speed == B.Speed && A.Armor == B.Armor);
	}
	// Un Volant ne reçoit jamais Permutant : deux Volants ne peuvent presque jamais échanger leur place
	FBSGameRng Rng(5);
	const uint64 Seeded = Rng.GetState();
	const FBSEliteAffixPair Flyer = BSEliteRules::ResolveAffixes(BSEliteRules::Swapping, TEXT(""), T.Affixes, &Rng, TEXT("volant"));
	BS_TRUE("Volant : le suivant de la liste, un seul affixe", !Flyer.First.IsEmpty() && Flyer.First != BSEliteRules::Swapping && Flyer.Second.IsEmpty());
	BS_TRUE("sans tirage : l'aléatoire des vagues ne bouge pas", Rng.GetState() == Seeded);
	const FBSEliteAffixPair Two = BSEliteRules::ResolveAffixes(Flyer.First, BSEliteRules::Swapping, T.Affixes, &Rng, TEXT("volant"));
	BS_TRUE("second affixe aussi, jamais en double", !Two.Second.IsEmpty() && Two.Second != BSEliteRules::Swapping && Two.Second != Two.First);
	const FBSEliteAffixPair Walker = BSEliteRules::ResolveAffixes(BSEliteRules::Swapping, TEXT(""), T.Affixes, &Rng, TEXT("faucheur"));
	BS_TRUE("les autres types le gardent", Walker.First == BSEliteRules::Swapping);
	FBSEliteSwapCount Swap;
	int32 Swaps = 0;
	for (int32 N = 0; N < 20; ++N) { Swaps += Swap.Hit(T.Affixes, N * 0.4) ? 1 : 0; }
	BS_EQ("20 coups enchaînés en 8 s : il part deux fois", Swaps, 2);
	FBSEliteSwapCount Slow;
	Swaps = 0;
	for (int32 N = 0; N < 20; ++N) { Swaps += Slow.Hit(T.Affixes, N * 1.0) ? 1 : 0; }
	BS_EQ("frappé doucement, il ne part jamais", Swaps, 0);
	TArray<BSEliteRules::FNear> Around;
	for (const double Far : {3.0, 9.0, 14.0, 2.0})
	{
		BSEliteRules::FNear N;
		N.DistM = Far;
		N.bFit = Far > 2.5;
		Around.Add(N);
	}
	BS_EQ("Permutant : le plus loin à portée", BSEliteRules::Farthest(Around, T.Affixes.SwapRange), 1);
	BS_EQ("Permutant : sans la place, il prend le suivant", BSEliteRules::FarthestWithRoom(Around, T.Affixes.SwapRange, [](int32 I) { return I != 1; }), 0);
	BS_EQ("Permutant : aucune place, il reste là", BSEliteRules::FarthestWithRoom(Around, T.Affixes.SwapRange, [](int32) { return false; }), -1);
	BS_TRUE("refusé, il réessaie au coup suivant", [&T]() { FBSEliteSwapCount C; int32 N = 0; while (!C.Hit(T.Affixes, 0.1 * N)) { ++N; } C.Refund(); int32 More = 0; while (!C.Hit(T.Affixes, 0.1 * (N + ++More))) {} return More <= T.Affixes.SwapHits; }());
	BS_EQ("Parasite : le plus proche valable", BSEliteRules::Nearest(Around, T.Affixes.LeechRange), 0);
	Around.Reset();
	BS_EQ("isolé, le Parasite encaisse tout", BSEliteRules::Nearest(Around, T.Affixes.LeechRange), -1);
	// Rémanent : assez de temps pour sortir de la fente à pied
	BS_TRUE("entaille évitable", T.Affixes.EchoDelay * LT::HeroWalk > 1.5 * T.Affixes.EchoWidth * 100.0);
	BS_PASS;
}

#endif
