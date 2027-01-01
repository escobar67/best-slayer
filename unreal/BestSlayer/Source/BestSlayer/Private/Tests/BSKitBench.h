#pragma once

// Banc des vrais kits : le héros du jeu, coup par coup, avec ses stats de partie (cadence, recharges, augments de kit, rangs
// d'arme, pouvoirs propres), devant 1 à 8 ennemis qui le suivent. Il rend les dégâts par seconde du combo et de la compétence,
// à dégâts, critique et compétence neutres : le modèle d'équilibre (BSBalanceSimTest.cpp) les multiplie ensuite.

#include "BSHeroReflexRig.h"
#include "Match/BSMatchPlay.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace BSKitBench
{
	/** Slow : il attend de voir le coup fini, clique une demi-seconde après, et perd souvent l'enchaînement. */
	enum class EHand : uint8 { Mash, Lazy, Rhythm, Slow };

	struct FFight
	{
		int32 Foes = 1;
		EHand Hand = EHand::Rhythm;
		bool bSkill = true;
		bool bUlt = true;
		/** Un dash toutes les trois secondes, un coup encaissé toutes les cinq. */
		bool bLively = true;
		int32 Seconds = 40;
		/** Mains jouées et moyennées : un clic décalé change tout un combat. */
		int32 Hands = 3;
		/** Images entre deux appuis sur la compétence : la relance (rappel de l'ancre, remparts jetés) vient donc après. */
		int32 SkillGap = 30;
		/** Maladroit : il presse la compétence n'importe quand, même au milieu d'un élan. */
		bool bClumsy = false;
		/** Images entre un coup et le clic suivant ; 0 : celles de la main (5 au rythme, 11 en retard, 26 très lent). */
		int32 Delay = 0;
		/** Où le héros se tient (m) : 0, sa place habituelle. Sévère seule se bat à toute distance, les autres sont au contact. */
		double Stand = 0.0;
		/** Il ne fait que dasher : dash dès qu'il est prêt, attaque de dash, et le combo dans les trous. */
		bool bDashSpam = false;
		/** … et pas plus d'un dash tous les tant de coups : le joueur qui mêle dash et combo. */
		int32 DashEvery = 0;
	};
	/** Par seconde, toutes cibles confondues. */
	struct FRate
	{
		double Melee = 0.0, Skill = 0.0, Blows = 0.0;
		/** D'où viennent les dégâts d'un combat seul (pas des moyennes). */
		std::map<std::string, double> Tags;
		/** Et combien de coups de chaque étiquette : la jauge de déséquilibre d'un boss les compte. */
		std::map<std::string, double> Hits;
		double Sum() const { return Melee + Skill; }
	};

	/** Stats que le kit lit : le reste (dégâts, critique, PV…) est neutre au banc. Arrondies, pour ne jouer chaque combat qu'une fois. */
	inline const std::vector<std::pair<const char*, float>>& KitStats()
	{
		static const std::vector<std::pair<const char*, float>> List = {
			{"dash_cooldown_mult", 0.25f}, {"sword_reach_mult", 0.05f},
			{"blade_count_add", 1.f}, {"blade_range_mult", 0.1f}, {"blade_return_mult", 0.1f}, {"rust_marks_add", 1.f}, {"recall_cut_mult", 0.1f}, {"recall_rust_marks", 1.f},
			{"ram_damage_mult", 0.1f}, {"ram_wave_mult", 0.05f}, {"rempart_range_mult", 0.04f}, {"rempart_guard_mult", 0.05f}, {"citadel_stock_mult", 1.f}, {"guard_armor_add", 1.f},
			{"perfect_guard_time", 0.05f}, {"seisme_radius_mult", 0.1f},
			{"crescent_count_add", 1.f}, {"ember_count_add", 1.f}, {"shard_count_add", 1.f}, {"braise_detonation_mult", 0.05f}, {"braise_pulses_add", 1.f}, {"braise_interval_mult", 0.05f},
			{"braise_radius_mult", 0.1f}, {"seal_contained_mult", 0.5f}, {"eruption_damage_mult", 0.2f}, {"couronne_echo_mult", 0.2f}, {"air_detonate", 1.f},
			{"echo_damage_mult", 0.1f}, {"kick_cooldown_cut", 0.05f}, {"runner_dash_refund", 0.05f}, {"return_skill_refund", 0.05f}, {"return_reserve", 1.f}, {"outbound_mark", 1.f},
			{"anchor_time_mult", 0.1f}, {"pique_damage_mult", 0.2f}};
		return List;
	}

	inline int32 WhichOf(const FString& Hero)
	{
		return Hero == FString(TEXT("fantassin")) ? 0 : Hero == FString(TEXT("severe")) ? 1 : Hero == FString(TEXT("demain_9")) ? 2 : 3;
	}

	using FOwned = std::vector<std::pair<std::string, int32>>;

	inline void Wear(BSReflexRig::FHero& H, int32 Which, const FBSHeroStats& S, const FOwned& Specials)
	{
		if (Which == 0)
		{
			BSReflexRig::FFantassin& F = static_cast<BSReflexRig::FFantassin&>(H);
			FBSHeroStats Seated = S;
			const FBSCombatConfig Base = F.Combat.GetConfig();
			F.Combat.Configure(BSMatchPlay::TuneFantassin(Base, Seated));
			F.Kit.Stats = BSMatchPlay::FantassinKitStats(S);
			for (const auto& P : Specials) { if (int32* N = F.Kit.Specials.Find(FString(P.first.c_str()))) { *N = P.second; } }
		}
		else if (Which == 1)
		{
			BSReflexRig::FSevere& F = static_cast<BSReflexRig::FSevere&>(H);
			F.Kit.GetStats() = S;
			F.Kit.SyncStats();
			for (const auto& P : Specials) { F.Kit.SetSpecialCount(FString(P.first.c_str()), P.second); }
		}
		else if (Which == 2)
		{
			BSReflexRig::FDemain9& F = static_cast<BSReflexRig::FDemain9&>(H);
			F.Kit.Stats = S;
			F.Kit.RefreshStats();
			for (const auto& P : Specials) { for (int32 I = 0; I < P.second; ++I) { F.Kit.AddSpecial(FString(P.first.c_str())); } }
		}
		else
		{
			BSReflexRig::FBreche& F = static_cast<BSReflexRig::FBreche&>(H);
			F.Kit.GetStats() = S;
			F.Kit.AddStatModifier(TEXT("max_health"), EBSStatLayer::Flat, 0.f, TEXT("banc")); // relit les PV et l'armure
			for (const auto& P : Specials) { F.Kit.SetSpecial(FString(P.first.c_str()), P.second); }
		}
	}

	/** Un combat, avec les stats telles quelles. */
	inline FRate Fight(int32 Which, bool bTuned, const FBSHeroStats& S, const FOwned& Specials, const FFight& Plan, uint32 Seed)
	{
		const auto Hero = BSReflexRig::Make(Which, bTuned);
		BSReflexRig::FHero& H = *Hero;
		H.bWalks = true;
		Wear(H, Which, S, Specials);
		// Sévère se tient loin : ses croissants s'écartent au bout de leur course. Un ennemi seul est un boss, large.
		const double Boss = Plan.Stand > 0.0 ? Plan.Stand : Which == 1 ? 6.0 : 2.4;
		const double Stand = Which == 1 ? FMath::Max(Boss - 2.4, 0.0) : 0.0;
		static const double Slots[8][2] = {{2.0, 0.0}, {2.2, 1.1}, {2.2, -1.1}, {0.9, 2.1}, {0.9, -2.1}, {3.3, 0.5}, {3.0, -1.7}, {-1.7, 0.6}};
		std::vector<FVector> At;
		for (int32 I = 0; I < Plan.Foes; ++I)
		{
			At.push_back(Plan.Foes == 1 ? FVector(Boss, 0, 0) : FVector(Slots[I][0] + Stand, Slots[I][1], 0));
			H.AddTarget(At.back(), Plan.Foes == 1 ? 0.9f : 0.4f);
		}
		std::vector<FVector> Feet = At;
		constexpr double Follow = 5.0 / 60.0;
		uint32 Dice = Seed;
		const auto Roll = [&Dice](int32 Lo, int32 Hi) { Dice = Dice * 1664525u + 1013904223u; return Lo + static_cast<int32>((Dice >> 16) % static_cast<uint32>(Hi - Lo + 1)); };
		int32 DashedAt = -100, NextMash = 0, Due = 0, LastStrike = -1, NextSkill = 0;
		const int32 Ticks = Plan.Seconds * 60;
		for (int32 T = 0; T < Ticks; ++T)
		{
			const FVector Here(H.Pos.X, H.Pos.Y, 0.0);
			const FVector Face = (Feet[0] - Here).GetSafeNormal();
			if (Face.SizeSquared() > 0.5) { H.AimDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Face.Y, Face.X))); }
			const int32 Since = H.Reflex().TicksSinceStrike();
			if (Plan.Hand == EHand::Mash)
			{
				if (T >= NextMash) { H.Keys.bAttack = true; NextMash = T + Roll(6, 9); }
			}
			else
			{
				// Humain : vise le milieu de la fenêtre, à 4 images près, plus souvent proche que loin
				if (Since == 0 && LastStrike != 0) { Due = T + (Plan.Delay > 0 ? Plan.Delay : Plan.Hand == EHand::Rhythm ? 5 : Plan.Hand == EHand::Slow ? 26 : 11) + (Roll(-4, 4) + Roll(-4, 4)) / 2; }
				if (T == Due || (!H.IsAttacking() && T > Due + (Plan.Hand == EHand::Slow ? 32 : 20))) { H.Keys.bAttack = true; Due = FMath::Max(Due, T); }
			}
			LastStrike = Since;
			// La compétence (et son rappel) part juste après un coup, jamais au milieu de son élan
			if (Plan.bSkill && T >= NextSkill && !(Plan.Hand == EHand::Rhythm && !Plan.bClumsy && Plan.SkillGap == 30 && H.ShouldWaitSkill()) && (Plan.bClumsy || Since == 4 || !H.IsAttacking())) { H.Keys.bSkill = true; NextSkill = T + Plan.SkillGap; }
			H.Keys.bUlt = Plan.bUlt && T % 60 == 40;
			if (Plan.bDashSpam)
			{
				if (H.IsDashing()) { H.Keys.bAttack = true; }
				else if (!H.IsLunging() && H.DashCooldown() <= 0 && (Plan.DashEvery == 0 || (H.Reflex().CurrentSwing() - DashedAt >= Plan.DashEvery && Since >= 1))) { H.Keys.bDash = true; H.MoveDir = Face; DashedAt = H.Reflex().CurrentSwing(); }
				else if (!H.IsLunging()) { H.MoveDir = FVector(0, 0, 0); }
			}
			if (Plan.bLively && T % 180 == 90)
			{
				H.Keys.bDash = true;
				H.MoveDir = Face * (Which == 1 ? -1.0 : 1.0);
			}
			else if (T % 180 == 110) { H.MoveDir = FVector(0, 0, 0); }
			if (Plan.bLively && T % 300 == 200) { H.Hurt(12.f); }
			H.Step();
			const FVector Now(H.Pos.X, H.Pos.Y, 0.0);
			// Demain-9 traverse la meute : elle se retourne sur elle et s'arrête du côté d'où elle arrive, sans la traverser à son tour
			double Turn = 0.0;
			if (Which == 2 && Plan.Foes > 1)
			{
				FVector Mean(0, 0, 0), Rest(0, 0, 0);
				for (size_t I = 0; I < Feet.size(); ++I) { Mean = Mean + (Feet[I] - Now); Rest = Rest + At[I]; }
				if (Mean.Size() > 0.5 * Rest.Size()) { Turn = FMath::Atan2(Mean.Y, Mean.X) - FMath::Atan2(Rest.Y, Rest.X); }
			}
			const double Cos = FMath::Cos(Turn), Sin = FMath::Sin(Turn);
			for (size_t I = 0; I < Feet.size(); ++I)
			{
				// Un boss marche vers le héros et s'arrête à portée ; une foule reprend ses places autour de lui
				FVector D = Now + FVector(At[I].X * Cos - At[I].Y * Sin, At[I].X * Sin + At[I].Y * Cos, 0.0) - Feet[I];
				if (Plan.Foes == 1)
				{
					const FVector To = Now - Feet[I];
					D = To.GetSafeNormal() * FMath::Max(To.Size() - At[I].X, 0.0);
				}
				Feet[I] = Feet[I] + D.GetSafeNormal() * FMath::Min(Follow, D.Size());
				H.PlaceTarget(static_cast<uint64>(I + 1), Feet[I]);
			}
		}
		FRate Out;
		H.Split(Out.Melee, Out.Skill);
		for (const auto& Tag : H.ByTag()) { Out.Tags[Tag.first] = Tag.second / Plan.Seconds; Out.Hits[Tag.first] = static_cast<double>(H.HitsTagged(Tag.first.c_str())) / Plan.Seconds; }
		Out.Blows = static_cast<double>(H.Reflex().CurrentSwing());
		Out.Melee /= Plan.Seconds; Out.Skill /= Plan.Seconds; Out.Blows /= Plan.Seconds;
		return Out;
	}

	/**
	 * La poursuite : dix ennemis partent en cercle, courent après le héros et s'arrêtent au contact sans se marcher dessus. Le héros
	 * vise le plus proche, le rejoint s'il est loin, dashe toutes les trois secondes (Sévère, en arrière) et lance son ultime dès qu'il est prêt. Rend les secondes pour tout nettoyer.
	 */
	inline double Chase(int32 Which, bool bTuned, const FBSHeroStats& S, const FFight& Plan, double Health, uint32 Seed)
	{
		const auto Hero = BSReflexRig::Make(Which, bTuned);
		BSReflexRig::FHero& H = *Hero;
		H.bWalks = true;
		Wear(H, Which, S, {});
		constexpr int32 Pack = 10;
		constexpr double Pace = 4.0 / 60.0, Apart = 1.2, Near = 1.6; // Faucheur : 4 m/s ; separation_distance : 1,2 m (enemies.json)
		const double Want = Which == 1 ? 5.0 : 2.0;
		uint32 Dice = Seed;
		const auto Roll = [&Dice](int32 Lo, int32 Hi) { Dice = Dice * 1664525u + 1013904223u; return Lo + static_cast<int32>((Dice >> 16) % static_cast<uint32>(Hi - Lo + 1)); };
		std::vector<FVector> Feet;
		std::vector<bool> Alive(Pack, true);
		for (int32 I = 0; I < Pack; ++I)
		{
			const double A = 2.0 * 3.14159265 * (I + 0.01 * Roll(-30, 30)) / Pack, R = 0.1 * Roll(50, 90);
			Feet.push_back(FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.0));
			H.AddTarget(Feet.back(), 0.4f);
		}
		std::map<uint64, double> Hurt;
		int32 Read = 0, Left = Pack, Due = 0, LastStrike = -1, NextSkill = 0;
		constexpr int32 Limit = 90 * 60;
		for (int32 T = 0; T < Limit; ++T)
		{
			const FVector Here(H.Pos.X, H.Pos.Y, 0.0);
			int32 Aim = -1;
			for (int32 I = 0; I < Pack; ++I) { if (Alive[I] && (Aim < 0 || (Feet[I] - Here).Size() < (Feet[Aim] - Here).Size())) { Aim = I; } }
			const FVector To = Feet[Aim] - Here, Face = To.GetSafeNormal();
			if (Face.SizeSquared() > 0.5) { H.AimDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Face.Y, Face.X))); }
			H.MoveDir = To.Size() > Want + 0.4 ? Face : FVector(0, 0, 0);
			const int32 Since = H.Reflex().TicksSinceStrike();
			if (Since == 0 && LastStrike != 0) { Due = T + (Plan.Hand == EHand::Rhythm ? 5 : 26) + (Roll(-4, 4) + Roll(-4, 4)) / 2; }
			const bool bReach = To.Size() < (Which == 1 ? 7.0 : 3.2);
			if (bReach && (T == Due || (!H.IsAttacking() && T > Due + (Plan.Hand == EHand::Rhythm ? 20 : 32)))) { H.Keys.bAttack = true; Due = FMath::Max(Due, T); }
			LastStrike = Since;
			if (Plan.bSkill && T >= NextSkill && !(Plan.Hand == EHand::Rhythm && H.ShouldWaitSkill()) && (Since == 4 || !H.IsAttacking())) { H.Keys.bSkill = true; NextSkill = T + Plan.SkillGap; }
			H.Keys.bUlt = Plan.bUlt && T % 60 == 40;
			if (Plan.bLively && T % 180 >= 90 && T % 180 < 110) { H.Keys.bDash = T % 180 == 90; H.MoveDir = Face * (Which == 1 ? -1.0 : 1.0); }
			if (Plan.bLively && T % 300 == 200) { H.Hurt(12.f); }
			H.Step();
			H.Collect(Read, Hurt);
			const FVector Now(H.Pos.X, H.Pos.Y, 0.0);
			for (int32 I = 0; I < Pack; ++I)
			{
				if (!Alive[I]) { continue; }
				if (Hurt[static_cast<uint64>(I + 1)] >= Health)
				{
					Alive[I] = false;
					H.PlaceTarget(static_cast<uint64>(I + 1), FVector(1e6, 1e6, 0.0));
					if (--Left == 0) { return (T + 1) / 60.0; }
					continue;
				}
				const FVector D = Now - Feet[I];
				if (D.Size() > Near) { Feet[I] = Feet[I] + D.GetSafeNormal() * FMath::Min(Pace, D.Size() - Near); }
				for (int32 K = 0; K < Pack; ++K)
				{
					const FVector Gap = Feet[I] - Feet[K];
					if (K != I && Alive[K] && Gap.Size() < Apart) { Feet[I] = Feet[I] + Gap.GetSafeNormal() * (0.25 * (Apart - Gap.Size())); }
				}
				H.PlaceTarget(static_cast<uint64>(I + 1), Feet[I]);
			}
		}
		return Limit / 60.0;
	}

	/** Catalogue neutre, avec les seules stats de kit de S (arrondies). La cadence et la recharge de compétence sont posées à part. */
	inline FBSHeroStats Neutral(bool bTuned, const FBSHeroStats* S, std::string* OutKey = nullptr)
	{
		static const auto Catalog = [](bool bT) { FBSHeroStats C; C.LoadCatalog(BSReflexRig::File("stats.json", bT)); return C; };
		static const FBSHeroStats Before = Catalog(false), After = Catalog(true);
		FBSHeroStats Out = bTuned ? After : Before;
		if (FBSStatValue* V = Out.Find(TEXT("max_health"))) { V->Def.Base = 1e6f; V->Def.Max = 1e7f; }
		for (const auto& K : KitStats())
		{
			FBSStatValue* V = Out.Find(FString(K.first));
			if (!V || !S) { continue; }
			const float Value = static_cast<float>(FMath::RoundToInt(S->GetOr(FString(K.first), V->Def.Base) / K.second)) * K.second;
			if (OutKey && FMath::Abs(Value - V->Def.Base) > 1e-4f) { *OutKey += std::string(K.first) + "=" + std::to_string(FMath::RoundToInt(Value * 100.f)) + ";"; }
			V->Def.Base = Value;
		}
		return Out;
	}

	/** Le même, gardé en mémoire. Owned : objets et cadeaux portés ; seuls ceux du kit changent son combat. */
	inline FRate Rate(const FString& Hero, bool bTuned, const FBSHeroStats* S, const FOwned& Owned, const FFight& Plan)
	{
		static std::map<std::string, FRate> Known;
		static const char* const Own[] = {"unique_recall_blades", "unique_guard_burst", "unique_seal_burst", "unique_anchor_burst", "storm_undertow", "citadel_gravity",
			"crown_pyres", "zero_point", "twin_boomerang", "storm_blades", "storm_rust", "echo_marks"};
		std::string Key = std::string(*Hero) + (bTuned ? "+" : "-") + std::to_string(Plan.Foes) + "/" + std::to_string(static_cast<int32>(Plan.Hand))
			+ (Plan.bSkill ? "s" : "") + (Plan.bUlt ? "u" : "") + (Plan.bLively ? "l" : "") + (Plan.bClumsy ? "m" : "") + (Plan.bDashSpam ? "p" + std::to_string(Plan.DashEvery) : std::string()) + (Plan.Delay > 0 ? "d" + std::to_string(Plan.Delay) : std::string()) + (Plan.SkillGap != 30 ? "g" + std::to_string(Plan.SkillGap) : std::string()) + std::to_string(Plan.Seconds) + "h" + std::to_string(Plan.Hands) + "@" + std::to_string(FMath::RoundToInt(static_cast<float>(Plan.Stand * 10.0))) + ":";
		FBSHeroStats Worn = Neutral(bTuned, S, &Key);
		FOwned Mine;
		for (const char* Id : Own)
		{
			int32 N = 0;
			for (const auto& P : Owned) { N += P.first == Id ? P.second : 0; }
			if (N > 0) { Mine.push_back({Id, N}); Key += std::string(Id) + "x" + std::to_string(N) + ";"; }
		}
		// Cadence et recharge : jouées sur une grille, le reste entre deux points est une droite
		const auto Axis = [S](const TCHAR* Name, float Step, float Lo, float Hi, float& OutLow, float& OutPart)
		{
			const float V = FMath::Clamp(S ? S->GetOr(Name, 1.f) : 1.f, Lo, Hi);
			OutLow = Lo + Step * static_cast<float>(FMath::FloorToInt((V - Lo) / Step + 1e-3f));
			OutPart = FMath::Clamp((V - OutLow) / Step, 0.f, 1.f);
			if (OutPart < 0.02f) { OutPart = 0.f; }
		};
		float Speed = 1.f, SpeedPart = 0.f, Skill = 1.f, SkillPart = 0.f;
		Axis(TEXT("attack_speed_mult"), 0.25f, 0.5f, 3.f, Speed, SpeedPart);
		Axis(TEXT("skill_cooldown_mult"), 0.1f, 0.3f, 2.f, Skill, SkillPart);
		const auto At = [&](float Sp, float Sk)
		{
			const std::string Mark = Key + "v" + std::to_string(FMath::RoundToInt(Sp * 100.f)) + "c" + std::to_string(FMath::RoundToInt(Sk * 100.f));
			const auto It = Known.find(Mark);
			if (It != Known.end()) { return It->second; }
			Worn.Find(TEXT("attack_speed_mult"))->Def.Base = Sp;
			Worn.Find(TEXT("skill_cooldown_mult"))->Def.Base = Sk;
			FRate Mean;
			for (int32 I = 0; I < Plan.Hands; ++I)
			{
				const FRate One = Fight(WhichOf(Hero), bTuned, Worn, Mine, Plan, 11u + 977u * static_cast<uint32>(I));
				Mean.Melee += One.Melee / Plan.Hands; Mean.Skill += One.Skill / Plan.Hands; Mean.Blows += One.Blows / Plan.Hands;
			}
			return Known[Mark] = Mean;
		};
		const auto Blend = [](const FRate& A, const FRate& B, double T)
		{
			FRate R;
			R.Melee = A.Melee + (B.Melee - A.Melee) * T; R.Skill = A.Skill + (B.Skill - A.Skill) * T; R.Blows = A.Blows + (B.Blows - A.Blows) * T;
			return R;
		};
		const auto Row = [&](float Sk) { const FRate Low = At(Speed, Sk); return SpeedPart > 0.f ? Blend(Low, At(Speed + 0.25f, Sk), SpeedPart) : Low; };
		const FRate Near = Row(Skill);
		return SkillPart > 0.f ? Blend(Near, Row(Skill + 0.1f), SkillPart) : Near;
	}
}
