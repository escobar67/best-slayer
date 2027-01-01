// Modèle d'équilibre d'Unreal (E8) : parties complètes jouées avec les vraies classes, avant (données de Godot) et après
// (réglages d'Unreal). Les coups sont ceux des vrais kits au combat (BSKitBench.h), avec les stats de la partie : cadence,
// recharges, augments de kit, rangs d'arme. Le plafond de chaîne, le niveau et la durée des vagues sont calculés. Au cloud seulement.
// Banc long, pour régler : BS_BANC_LONG=1 (36 parties, trois mains de 40 s). Rapport : BS_EQUILIBRE=200 bash unreal/tools/cloud-tests/run.sh equilibre

#include "../../Tests/BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "../../Hub/Tests/BSForgeTestData.h"
#include "BSBalanceFixture.h"
#include "Match/BSMatchRules.h"
#include "Progression/BSRunProgression.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWaveSchedule.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "BSItemFightDouble.h"
#include "../../Tests/BSKitBench.h"
#include "../../Tests/BSArenaShiftBench.h"

namespace BSBalanceSim
{
	using BSForgeTestUtil::FForgeRun;
	const TCHAR* const Heroes[4] = {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")};

	/** Part du temps où le joueur frappe utilement. Vif : il nettoie au plus vite ; Lent : calé sur les 27 min du bot (2026-12-02). */
	constexpr double UseFast = 0.60;
	constexpr double UseSlow = 0.20;
	/** PV de chaque ennemi de la poursuite : vingt secondes environ pour nettoyer la meute. */
	constexpr double ChaseHealth = 1200.0;
	/**
	 * Part utile sur un boss : 0,60 (boss_ttk_test.gd), et 8 % de mieux depuis l'exécution, qui rapporte plus que les étourdissements
	 * perdus (moyenne des 4 boss et des 4 héros en partie complète, BestSlayer.BossExecution.AvantApres). Leurs PV montent d'autant.
	 */
	constexpr double UseBoss = 0.645;
	/** Chemin pour aller à l'ennemi et ramasser (m par vague) : un héros lent met plus longtemps. */
	constexpr double WalkM = 28.0;

	/** BS_ESSAI="wave_duration=65 health_growth_per_wave=0.58" : essayer des nombres d'Unreal sans recompiler (les clés telles qu'écrites dans le fichier). */
	double Tried(const char* Key, double Value)
	{
		static const std::string Asked = std::string(" ") + (std::getenv("BS_ESSAI") ? std::getenv("BS_ESSAI") : "");
		const size_t At = Asked.find(" " + std::string(Key) + "=");
		return At == std::string::npos ? Value : std::atof(Asked.c_str() + At + std::strlen(Key) + 2);
	}

	FBSFlatJson Read(const std::string& File, bool bTuned)
	{
		FBSFlatJson Out;
		const std::string Name = (bTuned ? "reglages/" : "") + File;
		static const bool bPlain = std::getenv("BS_SANS_RYTHME") != nullptr; // mesurer l'avant : les vagues sans modes.<id>.rhythm
		for (const BSBalanceFixture::FEntry& E : BSBalanceFixture::Entries)
		{
			if (bPlain && std::strstr(E.Key, ".rhythm.")) { continue; }
			if (Name == E.File) { if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, bTuned ? Tried(E.Key, E.Number) : E.Number); } }
		}
		return Out;
	}

	struct FWorld
	{
		FBSProgressionData Data;
		FBSWaveTables Tables;
		FBSMatchConfig Match;
		TArray<FBSResourceAmount> Rift;
		FBSFlatJson Enemies;
		FBSFlatJson Stats;
		std::map<std::string, FBSFlatJson> Kits;
		TArray<FString> Errors;
		explicit FWorld(bool bTuned)
		{
			Stats = Read("stats.json", bTuned);
			Enemies = Read("enemies.json", bTuned);
			const FBSFlatJson Waves = Read("arena_waves.json", bTuned);
			Data.Load(Read("loot_items.json", bTuned), Read("progression.json", bTuned), Read("currencies.json", bTuned), Read("mutators.json", bTuned), Stats, Errors);
			FBSWaveSelection S;
			S.Mode = TEXT("complete");
			S.Difficulty = TEXT("normal");
			FBSWaveTables::Build(Waves, Enemies, FBSFlatJson(), S, Tables, Errors);
			for (const FBSFlatJson::FEntry& E : Waves.Entries)
			{
				const FString Key(TEXT("rift.reward."));
				if (E.bIsNumber && E.Key.StartsWith(Key)) { Rift.Add(FBSResourceAmount{E.Key.Mid(Key.Len(), 64), FMath::RoundToInt(E.Number)}); }
			}
			Match.Load(Waves, TEXT("complete"), TEXT("normal"), Errors);
			for (const TCHAR* H : Heroes) { Kits[std::string(*FString(H))] = Read("heroes/" + std::string(*FString(H)) + ".json", bTuned); }
		}
	};
	const FWorld& World(bool bTuned)
	{
		static const FWorld Before(false), After(true);
		return bTuned ? After : Before;
	}

	// --- Effets d'objets : mesurés au combat type, un à la fois, avec la vraie cadence du héros -------------------------------
	using BSItemFightUtil::FYield;
	struct FGesture { FYield Boss, Wave; };

	FGesture Weigh(const FString& Hero, const FString& Special, bool bTuned)
	{
		static std::map<std::string, FGesture> Known;
		const std::string Key = std::string(*Hero) + ":" + std::string(*Special) + (bTuned ? "+" : "-");
		const auto It = Known.find(Key);
		if (It != Known.end()) { return It->second; }
		const FBSFlatJson& Kit = World(bTuned).Kits.at(std::string(*Hero));
		FGesture Out;
		for (int32 Case = 0; Case < 4; ++Case)
		{
			// Les effets « sous x % de PV » ne comptent qu'une moitié du temps
			BSItemFightUtil::FPlan Plan;
			Plan.Foes = Case % 2 == 1 ? 6 : 1;
			Plan.bKills = Case % 2 == 1;
			Plan.HealthRatio = Case < 2 ? 0.35f : 0.8f;
			const FYield With = BSItemFightUtil::Fight(Hero, Kit, Special, Plan, bTuned), Bare = BSItemFightUtil::Fight(Hero, Kit, FString(), Plan, bTuned);
			FYield& Y = Case % 2 == 1 ? Out.Wave : Out.Boss;
			Y.Effect += 0.5 * With.Effect;
			Y.Life += 0.5 * FMath::Max(With.Life - Bare.Life, 0.0) / FMath::Max(With.Taken, 0.1);
			Y.SkillCut += 0.5 * With.SkillCut;
			Y.DashCut += 0.5 * With.DashCut / FMath::Max(static_cast<double>(Kit.NumberOr(TEXT("stats.dash_cooldown"), 0.8f)), 0.2);
			Y.Stunned += 0.5 * With.Stunned;
			Y.Pulls += 0.5 * With.Pulls;
		}
		Known[Key] = Out;
		return Out;
	}
	/** Esquive : part des coups évités par dash de plus à la seconde (dash : 10 images d'invulnérabilité, un coup toutes les 1,5 s). */
	constexpr double DodgeWorth = 0.55;
	/** Un ennemi figé ne frappe pas ; un boss ne se fige pas. */
	constexpr double StunWorth = 0.8;
	/** Un ennemi ramené au centre reste sous le combo : part du temps de frappe gagnée par attraction à la seconde. */
	constexpr double PullWorth = 0.35;

	/** Dette de la Faille : la vie rendue après le coup mortel effacé (`dette_faille.heal`). */
	constexpr double SecondLife = 0.35;
	const FBSItemEffectsConfig& Any(bool bTuned)
	{
		static const FForgeRun Before(TEXT("fantassin"), false), After(TEXT("fantassin"), true);
		return bTuned ? After.Data.Items.Effects : Before.Data.Items.Effects;
	}

	// --- Dégâts du kit ---------------------------------------------------------------------------------------------------------
	struct FPower { double Wave = 0.0; double Boss = 0.0; double Ehp = 0.0; double Value() const { return std::pow(Ehp, 0.4) * std::pow(0.5 * Wave + 0.5 * Boss, 0.6); } };

	/** Un combo complet, coup par coup : durée et dégâts. bRhythm : clics au bon moment, chaleur puis Trempe. */
	double ComboDps(const FBSFlatJson& Kit, double Haste, bool bRhythm)
	{
		const auto N = [&Kit](const TCHAR* K, float D = 0.f) { return static_cast<double>(Kit.NumberOr(K, D)); };
		const double Heat = bRhythm ? N(TEXT("attack.heat_bonus")) : 0.0, Temper = bRhythm ? N(TEXT("attack.temper_bonus")) : 0.0;
		double Sum = 0.0, Time = 0.0;
		int32 Hot = 0;
		for (int32 Loop = 0; Loop < 6; ++Loop)
		{
			for (int32 I = 0; I < 3; ++I)
			{
				const FString Phase = I == 2 ? TEXT("attack.finisher_phases.") : TEXT("attack.phases.");
				for (int32 K = 0; K < 3; ++K) { Time += N(*(Phase + FString::FromInt(K)), 5.f) / 60.0 / Haste; }
				const bool bTemper = I == 2 && Hot >= 3;
				Sum += N(*(FString(TEXT("attack.combo_damage.")) + FString::FromInt(I))) * (1.0 + Heat * Hot) * (bTemper ? 1.0 + Temper : 1.0);
				Hot = bTemper ? 0 : FMath::Min(Hot + 1, 3);
			}
		}
		return Sum / FMath::Max(Time, 0.01);
	}
	/** Banc long (BS_BANC_LONG=1) : trois mains de 40 s par mesure et 36 parties par héros, pour régler. Sinon une main de 24 s et 12 parties : la suite reste courte. */
	bool Long()
	{
		static const bool bLong = std::getenv("BS_BANC_LONG") != nullptr;
		return bLong;
	}
	/** Foule : le vrai kit devant trois ennemis, puis huit (l'arène se vide). Boss : un seul, large. Toutes cibles confondues. */
	struct FKitPower { BSKitBench::FRate Boss, Few, Many; };
	/** Sévère se bat à toute distance : un joueur passe la moitié du temps au fil, le reste trop près ou trop loin. */
	struct FReach { double At, Share; };
	const FReach Reaches[3] = {{3.0, 0.3}, {6.0, 0.5}, {8.0, 0.2}};
	/** Non nul : une seule distance pour Sévère, le temps d'une mesure. */
	double StandsAt = 0.0;
	FKitPower KitOf(const FString& Hero, bool bTuned, BSKitBench::EHand Hand, const FBSHeroStats* S, const FBSInventory& Specials, double Stand = 0.0)
	{
		if (bTuned && Stand <= 0.0 && Hero == FString(TEXT("severe")))
		{
			FKitPower Mix;
			for (const FReach& R : Reaches)
			{
				const FKitPower One = KitOf(Hero, bTuned, Hand, S, Specials, R.At);
				for (const auto& Part : {std::pair<BSKitBench::FRate*, const BSKitBench::FRate*>{&Mix.Boss, &One.Boss}, {&Mix.Few, &One.Few}, {&Mix.Many, &One.Many}})
				{
					Part.first->Melee += R.Share * Part.second->Melee; Part.first->Skill += R.Share * Part.second->Skill; Part.first->Blows += R.Share * Part.second->Blows;
				}
			}
			return Mix;
		}
		BSKitBench::FOwned Owned;
		for (const auto& E : Specials.Entries) { if (E.Count > 0) { Owned.push_back({std::string(*E.Id), E.Count}); } }
		FKitPower Out;
		BSKitBench::FFight Plan;
		Plan.Hand = Hand;
		Plan.Stand = Stand;
		if (!Long()) { Plan.Hands = Tried("mains", 1); Plan.Seconds = Tried("secondes", 24); }
		Out.Boss = BSKitBench::Rate(Hero, bTuned, S, Owned, Plan);
		Plan.Foes = 3;
		Out.Few = BSKitBench::Rate(Hero, bTuned, S, Owned, Plan);
		Plan.Foes = 8;
		Out.Many = BSKitBench::Rate(Hero, bTuned, S, Owned, Plan);
		return Out;
	}
	/** Part du banc qu'un joueur garde dans une vraie partie : une seule pour les quatre héros, calée sur la moyenne de leurs mesures du jeu Godot. */
	struct FScale { double Boss = 1.0, Wave = 1.0; };
	const FScale& Scale()
	{
		static const FScale Known = []()
		{
			double BenchBoss = 0.0, BenchWave = 0.0, RealBoss = 0.0, RealWave = 0.0;
			for (const TCHAR* H : Heroes)
			{
				const FBSFlatJson& Ref = World(false).Kits.at(std::string(*FString(H)));
				const FKitPower K = KitOf(H, false, BSKitBench::EHand::Mash, nullptr, FBSInventory());
				BenchBoss += K.Boss.Sum();
				BenchWave += 0.5 * (K.Few.Sum() + K.Many.Sum());
				RealBoss += Ref.NumberOr(TEXT("balance.measured.boss_melee_dps_l1"), 50.f) + Ref.NumberOr(TEXT("balance.measured.boss_skill_dps_l1"), 10.f);
				RealWave += 38.0 * 9.0 / static_cast<double>(Ref.NumberOr(TEXT("balance.measured.expert_clear_s_l1"), 8.f));
			}
			FScale Out;
			Out.Boss = RealBoss / BenchBoss;
			Out.Wave = RealWave / BenchWave;
			return Out;
		}();
		return Known;
	}

	FPower Measure(const FString& Hero, bool bTuned, bool bRhythm, const FBSHeroStats& S, const FBSInventory& Specials, const TArray<FString>& Gifts, bool bCap = true, int32 AtWave = 1)
	{
		const std::string Id(*Hero);
		const FBSFlatJson& Kit = World(bTuned).Kits.at(Id);
		const auto Of = [&S](const TCHAR* K) { return static_cast<double>(S.GetOr(K, 1.f)); };
		const FKitPower K = KitOf(Hero, bTuned, bRhythm ? BSKitBench::EHand::Rhythm : BSKitBench::EHand::Mash, &S, Specials, StandsAt);
		double Damage = Of(TEXT("damage_mult"));
		if (Hero == FString(TEXT("breche")))
		{
			const double Points = FMath::Max(S.GetOr(TEXT("armor"), 0.f) - 32.f, 0.f) * Kit.NumberOr(TEXT("passive.armor_damage_per_point"), 0.f);
			Damage *= 1.0 + FMath::Min(Points, static_cast<double>(Kit.NumberOr(TEXT("passive.armor_damage_cap"), 1.f))) * Of(TEXT("armor_power_mult"));
		}
		const double Chance = FMath::Clamp(static_cast<double>(S.GetOr(TEXT("crit_chance"), 0.f)), 0.0, 1.0), Crit = S.GetOr(TEXT("crit_damage"), 2.f), Sdm = Of(TEXT("skill_damage_mult"));
		const FBSFlatJson& Rules = World(bTuned).Stats;
		const auto Chain = [&](double C) { return bCap ? C * FBSStatValue::ChainFactor(static_cast<float>(C), Rules.NumberOr(TEXT("damage_chain.free_until"), 4.f), Rules.NumberOr(TEXT("damage_chain.soft_cap"), 3.f)) : C; };
		const auto Mean = [&](double C) { return Chain(C) * (1.0 - Chance) + Chain(C * Crit) * Chance; };
		const double MeleeX = Mean(Damage), SkillX = Mean(Damage * Sdm);
		FGesture G;
		const auto Count = [&](const FString& Sp, int32 Times)
		{
			// Le combo type tape au niveau 1 : ce que l'effet ajoute est donc à l'échelle du banc
			const FGesture One = Weigh(Hero, Sp, bTuned);
			const auto Sum = [Times](FYield& To, const FYield& From)
			{
				To.Effect += From.Effect * Times; To.Life += From.Life * Times; To.SkillCut += From.SkillCut * Times;
				To.DashCut += From.DashCut * Times; To.Stunned += From.Stunned * Times; To.Pulls += From.Pulls * Times;
			};
			Sum(G.Boss, One.Boss);
			Sum(G.Wave, One.Wave);
		};
		for (const auto& E : Specials.Entries) { if (E.Count > 0) { Count(E.Id, E.Count); } }
		for (const FString& Gift : Gifts) { if (!Gift.StartsWith(TEXT("-"))) { Count(Gift, 1); } }
		// Les gestes montent avec la vague (FBSItemEffectsConfig::GestureGrowth)
		const FBSItemEffectsConfig& Rules2 = Any(bTuned);
		const double Grown = 1.0 + static_cast<double>(Rules2.GestureGrowth) * FMath::Max(AtWave - 1, 0);
		G.Boss.Effect *= Grown;
		G.Wave.Effect *= Grown;
		FPower P;
		P.Boss = Scale().Boss * (K.Boss.Melee * MeleeX + K.Boss.Skill * SkillX * (1.0 + G.Boss.SkillCut) + G.Boss.Effect * Damage);
		const double Melee = 0.5 * (K.Few.Melee + K.Many.Melee), Skill = 0.5 * (K.Few.Skill + K.Many.Skill);
		// L'effet est mesuré par ennemi, devant six
		P.Wave = Scale().Wave * (Melee * MeleeX * (1.0 + FMath::Min(PullWorth * G.Wave.Pulls, 0.25)) + Skill * SkillX * (1.0 + G.Wave.SkillCut) + 6.0 * G.Wave.Effect * Damage);
		P.Ehp = S.GetOr(TEXT("max_health"), 100.f) / FMath::Max(S.GetOr(TEXT("damage_taken_mult"), 1.f), 0.1f) * (1.0 + FMath::Max(S.GetOr(TEXT("armor"), 0.f), 0.f) / 100.0) * (1.0 + FMath::Min(0.5 * (G.Wave.Life + G.Boss.Life), 1.0))
			* (Gifts.Contains(TEXT("dette_faille")) ? 1.0 + SecondLife : 1.0) * (1.0 + FMath::Min(DodgeWorth * 0.5 * (G.Wave.DashCut + G.Boss.DashCut), 0.5)) * (1.0 + FMath::Min(StunWorth * 0.5 * G.Wave.Stunned, 0.5));
		return P;
	}

	FBSInventory Worn(const TArray<FBSItemDef>& Picked, const TArray<FString>& Forms, const FBSTransformations& Rules)
	{
		FBSInventory Out;
		for (const FBSItemDef& I : Picked) { if (!I.Special.IsEmpty()) { Out.Add(I.Special); } }
		for (const FString& Id : Forms) { const FBSTransformationDef* T = Rules.Find(Id); if (T && !T->Special.IsEmpty()) { Out.Add(T->Special); } }
		return Out;
	}

	// --- Partie --------------------------------------------------------------------------------------------------------------------
	/** Trois façons d'acheter : finir l'arme ; deux mutations ; des cartes (arme +4, une mutation, relances). */
	enum class EPlan : uint8 { Weapon, Mutations, Cards, /** Achète au hasard tout ce qu'il peut. */ Random, /** Tout sauf l'arme. */ NoWeapon };
	const char* const PlanNames[5] = {"arme", "mutations", "cartes", "hasard", "sans arme"};

	/** Ce que les pièges laissés par les boss changent (Data/arena_mue.json), mesuré par la foule de BSArenaShiftBench. */
	struct FTraps
	{
		/** Part de vie perdue par ennemi debout et par seconde, et par un boss ; part du temps que le héros passe à s'écarter. */
		double Foe = 0.0, Boss = 0.0, Busy = 0.0;
		/** Ce qu'une Élite perd à côté d'un ennemi ordinaire, poussée ou non. */
		double Elite = 0.5;
	};
	/** Un écart : le pas de côté et le retour au contact (s). */
	constexpr double DodgeS = 0.7;
	/** Paires de boss de mi-partie, donc de pièges : 0 à 2 ; 4 à 6 : un seul piège, jusqu'à la fin. Laid : combien sont déjà sortis. Hero : ce que ses coups poussent. */
	const FTraps& TrapsOf(int32 Pair, int32 Laid, const TCHAR* Hero)
	{
		static const FTraps None;
		static std::map<int32, FTraps> Known;
		if (Pair < 0 || Laid <= 0) { return None; }
		const BSArenaShiftBench::FHands* Of = &BSArenaShiftBench::Hands[0];
		for (const BSArenaShiftBench::FHands& H : BSArenaShiftBench::Hands) { if (FString(H.Hero) == FString(Hero)) { Of = &H; } }
		const bool bLone = Pair > 3;
		const int32 First = bLone ? Pair - 4 : Pair;
		Laid = FMath::Min(Laid, bLone ? 1 : 2);
		const int32 Key = static_cast<int32>(Of - BSArenaShiftBench::Hands) * 100 + First * 10 + Laid;
		if (const auto Found = Known.find(Key); Found != Known.end()) { return Found->second; }
		const TCHAR* const Bosses[3] = {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("astrarique")};
		FBSArenaShift Shift;
		TArray<FString> Errors;
		Shift.Load(Read("arena_mue.json", true), Errors);
		for (int32 I = 0; I < Laid; ++I)
		{
			Shift.Add(FString(Bosses[(First + I) % 3]), 3, [](const FVector2D& P) { return FMath::Abs(P.X) < 22.5 && FMath::Abs(P.Y) < 22.5; }, TArray<FVector2D>(), true);
		}
		BSArenaShiftBench::FPlan Plan;
		Plan.Play = BSArenaShiftBench::EPlay::Fight;
		BSArenaShiftBench::Take(Plan, *Of);
		const auto Mean = BSArenaShiftBench::Everywhere(Shift, Plan, 3.0).Mean;
		FTraps Out;
		Out.Foe = Mean.Loss;
		Out.Busy = FMath::Min(Mean.Dodges * DodgeS / 60.0, 0.5);
		// Le boss suit le héros partout : la moyenne des places, sans plafond ; le combat applique le sien
		int32 Seen = 0;
		for (double X = -9.0; X <= 9.0; X += 3.0) { for (double Y = -9.0; Y <= 9.0; Y += 3.0) { ++Seen; Out.Boss += BSArenaShiftBench::BossLoss(Shift, FVector2D(X, Y), 1.6, 150.0, false) / 150.0; } }
		Out.Boss /= Seen;
		Out.Elite = 0.0;
		for (const FBSTrapSet& Set : Shift.GetSets()) { const FBSTrapTuning& T = *Shift.TuningOf(Set.Kind); Out.Elite += static_cast<double>(T.Elites / T.Foes) / Shift.GetSets().Num(); }
		// Ce que la poussée ajoute compte trois fois sur un ennemi, une fois et demie sur une Élite
		const double Pushed = Mean.Loss > 0.0 ? Mean.Shoved / Mean.Loss : 0.0;
		Out.Elite *= 1.0 - Pushed + Pushed * static_cast<double>(Shift.PushedElites / Shift.PushedMult);
		return Known[Key] = Out;
	}
	double BossCap() { return static_cast<double>(Read("arena_mue.json", true).NumberOr(TEXT("boss_fight_max"), 1.f)); }

	struct FResult
	{
		double Minutes = 0.0, BossS[3] = {0, 0, 0}, UncappedS = 0.0, FinalAt = 0.0, Crowd20 = 0.0, Tier20 = 0.0, WaveS = 0.0;
		double FinalValue = 0.0;
		/** Vagues finies au chrono (part) ; ennemis encore là quand la suivante arrive, au pire, en part du plafond ; ennemis jamais apparus (part). */
		double Late = 0.0, Pile = 0.0, Skipped = 0.0;
		/** Temps des vagues 1, 5 et 10 ; boss final de Sévère tenue à 3, 6 et 8 m. */
		double Early[3] = {0, 0, 0}, At[3] = {0, 0, 0};
		std::string Ending;
		int32 Both = 0;
		int32 Level = 0, Gold = 0, Ash = 0, Dust = 0, Mutations = 0, Burned = 0, Debts = 0, Rerolls = 0, WeaponMaxWave = 0;
		std::map<std::string, int32> Seen, Taken, Forged;
		/** Puissance gagnée à chaque achat (rapport cumulé en log) : boss, vague. */
		std::map<std::string, std::pair<double, double>> Gain;
	};

	int32 RunsAsked()
	{
		const char* Asked = std::getenv("BS_EQUILIBRE");
		return Asked ? FMath::Max(std::atoi(Asked), 1) : 0;
	}

	FResult Simulate(const TCHAR* Hero, uint64 Seed, bool bTuned, double Use, bool bRhythm, EPlan Plan, bool bShadow, int32 Pair)
	{
		const FWorld& W = World(bTuned);
		const bool bSay = RunsAsked() > 0; // ce que rapporte chaque achat ne sert qu'au rapport
		FResult Out;
		FForgeRun R(Hero, bTuned);
		const FBSFlatJson& Kit = W.Kits.at(std::string(*FString(Hero)));
		for (const TCHAR* K : {TEXT("max_health"), TEXT("armor"), TEXT("crit_chance"), TEXT("move_speed")})
		{
			FBSStatValue* V = R.Stats.Find(K);
			if (V) { V->Def.Base = Kit.NumberOr(FString(TEXT("stats.")) + K, V->Def.Base); }
		}
		FBSRunProgression Run(W.Data);
		Run.Begin(Seed, TEXT("complete"));
		Run.SetMutators({});
		Run.AddPlayer(1, Hero);
		Run.AttachStats(1, &R.Stats);
		FBSRngStreams Rng;
		Rng.SetAuthority(true);
		Rng.BeginMatch(Seed);
		FBSGameRng Coin(Seed * 7919u + 13u);
		int32 Pending = 0, AtWave = 1;
		Run.Events.LeveledUp = [&Pending](int32, int32) { ++Pending; };
		Run.Events.ItemTaken = [&R](int32, const FBSItemDef& Item) { R.Match.Add(Item, R.Stats, true); R.Session.NoteItem(Item); };
		const auto Now = [&](bool bCap = true) { return Measure(Hero, bTuned, bRhythm, R.Stats, Worn(R.Match.Picked(), R.Match.Transformations(), R.Data.Items.Transformations), R.Session.GetForge().Snapshot().Gifts, bCap, AtWave); };
		// Valeur d'une carte : la puissance du héros une fois prise, sur une copie de ses stats
		const auto Worth = [&](const FBSItemDef& Item)
		{
			FBSHeroStats Copy = R.Stats;
			R.Data.Items.StatMap.Apply(Copy, Item.Stats, FString(TEXT("essai")));
			TArray<FString> Forms = R.Match.Transformations();
			TArray<FBSItemDef> Picked = R.Match.Picked();
			Picked.Add(Item);
			for (const FBSTransformationDef& T : R.Data.Items.Transformations.NewlyReached(Picked, Hero, R.Match.Transformations()))
			{
				R.Data.Items.StatMap.Apply(Copy, T.Stats, T.Source());
				Forms.Add(T.Id);
			}
			return Measure(Hero, bTuned, bRhythm, Copy, Worn(Picked, Forms, R.Data.Items.Transformations), R.Session.GetForge().Snapshot().Gifts, true, AtWave).Value();
		};
		// Joueur moyen : sept fois sur dix la meilleure carte, sinon celle qui lui plaît ; il relance une main faible
		const auto Offer = [&](bool bBoss, const TCHAR* Floor)
		{
			const int32 Id = Run.OpenOffer(1, bBoss, Run.Player(1)->Level, Floor);
			for (int32 Try = 0; Try < (Plan == EPlan::Cards ? 6 : 2); ++Try)
			{
				const FBSLootOffer* O = Run.Offers().Find(Id);
				if (!O || O->Cards.Num() == 0) { return; }
				bool bWeak = !bBoss && Run.Player(1)->Level >= 6;
				for (const FBSItemDef& C : O->Cards) { bWeak = bWeak && (C.Rarity == FString(TEXT("commun")) || C.Rarity == FString(TEXT("rare"))); }
				if ((Try > 0 && Plan != EPlan::Cards) || !bWeak || Run.RerollsLeft(1) <= 0) { break; }
				Run.Reroll(1, Id);
			}
			const FBSLootOffer* O = Run.Offers().Find(Id);
			if (!O || O->Cards.Num() == 0) { return; }
			int32 Best = 0;
			double Top = -1.0;
			for (int32 I = 0; I < O->Cards.Num(); ++I)
			{
				++Out.Seen[std::string(*O->Cards[I].Id)];
				const double V = Worth(O->Cards[I]);
				if (V > Top) { Top = V; Best = I; }
			}
			if (Coin.Float01() >= 0.7) { Best = Coin.IntRange(0, O->Cards.Num() - 1); }
			const std::string Name(*O->Cards[Best].Id);
			if (Run.Choose(1, Id, Best).IsOk()) { ++Out.Taken[Name]; }
		};
		struct FTill : IBSForgeTill
		{
			FBSRunProgression& Run;
			explicit FTill(FBSRunProgression& In) : Run(In) {}
			virtual const FBSWallet& Held() const override { return Run.Player(1)->Wallet; }
			virtual bool Pay(const TArray<FBSResourceAmount>& Price) override { return Run.Spend(1, Price); }
			virtual void GiveBack(const TArray<FBSResourceAmount>&) override {}
			virtual void GrantReroll() override { Run.RerollState().GrantBonus(1, 1, 9999); }
		} Till(Run);
		const auto Shop = [&](int32 Wave)
		{
			for (int32 Guard = 0; Guard < 40; ++Guard)
			{
				const FBSForgeSheet Sheet = R.Session.Build(R.Access, R.Stats, Run.Player(1)->Wallet, Rng.Stream(TEXT("craft"), 1));
				const int32 Held = Sheet.MutationsHeld, Rank5 = Sheet.WeaponRank;
				// Ce que ce joueur vise encore, et ce qu'il refuse pour garder son or
				const bool bTuned3 = bTuned;
				const auto Wants = [&](const FBSForgeSheetRow& Row)
				{
					// La Dette de l'ombre pèse 25 % à elle seule : au hasard aussi, une partie sur deux, sinon c'est le tirage qu'on mesure
					if (Plan == EPlan::Random) { return Row.Kind != EBSForgeRowKind::Debt || (Row.Action == FString(TEXT("pact"))) == bShadow; }
					if (Plan == EPlan::NoWeapon) { return Row.Kind != EBSForgeRowKind::Track; }
					if (!bTuned3) { return true; }
					if (Row.Kind == EBSForgeRowKind::Debt) { return (Row.Action == FString(TEXT("pact"))) == bShadow; }
					if (Row.Kind == EBSForgeRowKind::Track) { return Rank5 < 4 || Plan == EPlan::Weapon || (Plan == EPlan::Mutations && Held >= 2); }
					if (Row.Kind == EBSForgeRowKind::Mutation) { return Plan == EPlan::Weapon ? Rank5 >= Sheet.WeaponMax : Plan == EPlan::Mutations || Held < 1; }
					if (Row.Kind == EBSForgeRowKind::Reroll) { return Plan == EPlan::Cards ? Held >= 1 : Plan == EPlan::Weapon ? Rank5 >= Sheet.WeaponMax && Held >= 1 : Rank5 >= Sheet.WeaponMax; }
					return true;
				};
				// Dans l'ordre : l'arme, une mutation, le Brasier, la Dette, un bonus d'objet, une relance s'il reste de l'or
				TArray<FString> Found[7];
				const auto Sort = [&](const FBSForgeSheetRow& Row, const FString& Item)
				{
					if (!Row.CanBuy() || !Wants(Row)) { return; }
					const int32 Rank = Row.Kind == EBSForgeRowKind::Track ? 0 : Row.Kind == EBSForgeRowKind::Mutation ? 1 : Row.Kind == EBSForgeRowKind::Burn ? 2
						: Row.Kind == EBSForgeRowKind::Debt ? 3 : Row.Kind == EBSForgeRowKind::Enchant ? 4 : 5;
					Found[Rank].Add(Rank == 4 ? Item + TEXT("|") + Row.Action : Row.Action);
				};
				for (const FBSForgeSheetRow& Row : Sheet.Rows) { Sort(Row, FString()); }
				for (const FBSForgeSheetRow& Row : Sheet.Mutations) { Sort(Row, FString()); }
				for (const FBSForgeSheetItem& It : Sheet.Items) { for (const FBSForgeSheetRow& Row : It.Rows) { Sort(Row, It.Id); } }
				if (Out.WeaponMaxWave == 0 && Sheet.WeaponMax > 0 && Sheet.WeaponRank >= Sheet.WeaponMax) { Out.WeaponMaxWave = Wave; }
				if (Plan == EPlan::Random)
				{
					// Une ligne au hasard parmi tout ce qui s'achète
					TArray<FString> Any;
					for (int32 K = 0; K < 6; ++K) { for (const FString& Row : Found[K]) { Any.Add(Row); } }
					if (Any.Num() == 0) { break; }
					const FString Pick = Any[Coin.IntRange(0, Any.Num() - 1)];
					for (int32 K = 0; K < 6; ++K) { if (!Found[K].Contains(Pick)) { Found[K].Reset(); } else { Found[K] = {Pick}; } }
				}
				int32 Kind = 0;
				while (Kind < 6 && Found[Kind].Num() == 0) { ++Kind; }
				if (Kind == 6) { break; }
				FString Wanted = Found[Kind][Coin.IntRange(0, Found[Kind].Num() - 1)];
				if (bTuned && Plan != EPlan::Random && Kind == 0)
				{
					// Suivre un plan : finir la voie commencée avant d'en ouvrir une autre
					int32 Most = 0;
					for (const FString& Row : Found[0])
					{
						const int32 Ranks = R.Session.GetForge().TrackRank(Row.Mid(6, Row.Len() - 6));
						if (Ranks > Most) { Most = Ranks; Wanted = Row; }
					}
				}
				if (bTuned && Plan != EPlan::Random && Kind == 1 && Coin.Float01() < 0.7)
				{
					// … et prendre la mutation qui sert ce build (sept fois sur dix, comme pour les cartes)
					double Top = -1.0;
					for (const FString& Row : Found[1])
					{
						const FBSForgeMutation* M = R.Data.Items.Forge.FindMutation(Row);
						if (!M) { continue; }
						FBSHeroStats Copy = R.Stats;
						R.Data.Items.StatMap.Apply(Copy, M->Stats, FString(TEXT("essai")));
						TArray<FString> Gifts = R.Session.GetForge().Snapshot().Gifts;
						Gifts.Add(M->Special);
						const double V = Measure(Hero, bTuned, bRhythm, Copy, Worn(R.Match.Picked(), R.Match.Transformations(), R.Data.Items.Transformations), Gifts, true, AtWave).Value();
						if (V > Top) { Top = V; Wanted = Row; }
					}
				}
				const FPower Before = bSay ? Now() : FPower();
				if (!R.Session.Ask(Wanted, R.Access, R.Stats, Till).bOk) { break; }
				const FPower After = bSay ? Now() : FPower();
				auto& Gain = Out.Gain[std::string(*Wanted)];
				if (bSay) { Gain.first += std::log(After.Boss / Before.Boss); Gain.second += std::log(After.Wave / Before.Wave); }
				++Out.Forged[std::string(*Wanted)];
				Out.Mutations += Kind == 1; Out.Burned += Kind == 2; Out.Debts += Kind == 3; Out.Rerolls += Kind == 5;
			}
		};
		double Clock = W.Tables.PrepTime;
		// Boss final : la moyenne du tirage, lue dans les réglages
		double Final = 0.0;
		for (const FString& Id : W.Match.Mode.FinalBossPool) { Final += W.Match.Mode.FinalBossHealth[Id] / W.Match.Mode.FinalBossPool.Num(); }
		if (Final <= 0.0) { Final = 94000.0; } // réglages Godot : pas de PV par boss final
		const double BossHealth[3] = {W.Match.Mode.MidBossHealth[0], W.Match.Mode.MidBossHealth[1], Final};
		int32 Boss = 0;
		// Ce qu'une vague coupée au chrono laisse en vie : en jeu, ces ennemis restent et la suivante arrive par-dessus (ABSWaveDirector)
		struct FRest { double Health = 0.0, Count = 0.0, Xp = 0.0; } Rest;
		double Came = 0.0;
		const auto Fight = [&](int32 Wave)
		{
			AtWave = Wave;
			const FPower P = Now();
			// Chaque boss vaincu a laissé son piège : le second en a un dans les jambes, le boss final deux
			const FTraps& Laid = TrapsOf(bTuned ? Pair : -1, Boss, Hero);
			const double Hand = UseBoss * (1.0 - Laid.Busy);
			static const double Most = BossCap();
			const double Alone = BossHealth[Boss] / (P.Boss * Hand);
			const double Eased = 1.0 - FMath::Min(Laid.Boss * Alone, Most);
			Out.BossS[Boss] = Alone * Eased;
			if (Boss == 2) { Out.FinalAt = Clock / 60.0; Out.UncappedS = BossHealth[2] * Eased / (Now(false).Boss * Hand); }
			if (Boss == 2 && bTuned && FString(Hero) == FString(TEXT("severe")))
			{
				for (int32 I = 0; I < 3; ++I) { StandsAt = Reaches[I].At; Out.At[I] = BossHealth[2] * Eased / (Now().Boss * Hand); }
				StandsAt = 0.0;
			}
			Clock += Out.BossS[Boss] + 6.0;
			Run.Grant(1, Run.RollDrops(1, TEXT("boss"), Wave));
			if (Boss < 2) { Offer(true, TEXT("epique")); }
			++Boss;
		};
		for (int32 Wave = 1; Wave <= 20; ++Wave)
		{
			AtWave = Wave;
			const double Pace = BSMatchRules::ProgressMinutes(Clock, Wave, W.Match.Mode);
			const double Tier = W.Data.Xp.ValueTier(static_cast<float>(Pace));
			const int32 Cap = BSWaveSchedule::MaxAlive(Pace, 1, 1.0, W.Tables);
			if (Wave == 20) { Out.Crowd20 = Cap; Out.Tier20 = Tier; }
			const TArray<FBSWaveEntry> Queue = BSWaveCompose::Compose(Wave, FString(), 1, W.Tables, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns")));
			double Health = Rest.Health, Xp = Rest.Xp, Count = Rest.Count + Queue.Num();
			std::vector<double> Lives, Gems;
			double Soft = Rest.Health; // vie d'ennemi, une Élite comptée pour la part que les pièges lui prennent
			for (const FBSWaveEntry& E : Queue)
			{
				const FString Type = FString(TEXT("types.")) + E.TypeId;
				// Une vague plus peuplée : PV, XP et butin de chaque ennemi ordinaire en proportion (FBSWaveRhythm)
				const double Mult = BSWaveCompose::HealthMultiplier(Wave, W.Tables) * (E.bElite ? W.Tables.Rhythm.EliteHealth : BSWaveCompose::CrowdHealth(Wave, W.Tables));
				const double Worthy = E.bElite ? 1.0 : BSWaveCompose::CrowdShare(Wave, W.Tables);
				Lives.push_back(W.Enemies.NumberOr(Type + TEXT(".health"), 20.f) * Mult * (E.bElite ? W.Enemies.NumberOr(TEXT("elite.health_mult"), 5.f) : 1.f));
				Gems.push_back(FMath::Max(1, FMath::RoundToInt(W.Enemies.NumberOr(Type + TEXT(".xp"), 1.f) * static_cast<float>(BSWaveSchedule::XpScale(Tier, 1, W.Tables)))) * (E.bElite ? W.Enemies.NumberOr(TEXT("elite.xp_mult"), 8.f) : 1.f));
				Health += Lives.back();
				Soft += Lives.back() * (E.bElite ? TrapsOf(bTuned ? Pair : -1, Boss, Hero).Elite : 1.0);
				Gems.back() *= Worthy;
				Xp += Gems.back();
			}
			// La foule limite aussi l'aire d'effet : à 6 vivants, un coup de zone ne touche pas 30 ennemis
			const double Dense = std::pow(FMath::Min(static_cast<double>(Cap), Count) / 9.0, 0.35);
			const double Spawn = static_cast<double>(Queue.Num()) / 4.0 * (W.Tables.Rhythm.RefillBelow > 0.0 ? W.Tables.Rhythm.RefillInterval : 0.7);
			const FTraps& Laid = TrapsOf(bTuned ? Pair : -1, Boss, Hero);
			const double Rate = Now().Wave * Use * Dense * (1.0 - Laid.Busy) + Laid.Foe * Soft * FMath::Min(static_cast<double>(Cap) / FMath::Max(Count, 1.0), 1.0), Walk = WalkM / static_cast<double>(R.Stats.GetOr(TEXT("move_speed"), 7.f));
			const double Whole = FMath::Max(Health / Rate, Spawn) + Walk;
			// La dernière vague se vide en entier ; les autres s'arrêtent au chrono
			const bool bLate = Wave < 20 && Whole > W.Tables.WaveDuration;
			const double Last = bLate ? W.Tables.WaveDuration : Whole;
			Rest = FRest();
			size_t Shown = Lives.size();
			if (bLate)
			{
				// Les plus anciens tombent d'abord. Au-delà du plafond de vivants, la file n'est jamais apparue : elle est annulée
				double Kill = Rate * (Last - Walk);
				const double Stay = FMath::Max(Health - Kill, 0.0) / FMath::Max(Health / Count, 1e-6);
				Shown -= static_cast<size_t>(FMath::Clamp(static_cast<int32>(Stay) - Cap, 0, static_cast<int32>(Shown)));
				for (size_t I = Shown; I < Lives.size(); ++I) { Health -= Lives[I]; Xp -= Gems[I]; Count -= 1.0; }
				// La pause ne l'arrête pas : il continue à frapper
				Kill += Rate * W.Tables.BreakTime;
				const double Part = FMath::Clamp(1.0 - Kill / Health, 0.0, 1.0);
				Rest.Health = Health * Part; Rest.Count = Count * Part; Rest.Xp = Xp * Part;
				Xp -= Rest.Xp;
				Out.Late += 1.0 / 20.0;
				Out.Pile = FMath::Max(Out.Pile, Rest.Count / Cap);
			}
			Out.Skipped += static_cast<double>(Lives.size() - Shown);
			Came += static_cast<double>(Lives.size());
			for (size_t I = 0; I < Shown; ++I) { const FBSWaveEntry& E = Queue[static_cast<int32>(I)]; Run.Grant(1, Run.RollDrops(1, E.bElite ? TEXT("elite") : TEXT("normal"), Wave, E.Affix, E.bElite ? 1.0 : BSWaveCompose::CrowdShare(Wave, W.Tables))); }
			Out.WaveS += Last / 20.0;
			if (Wave == 1 || Wave == 5 || Wave == 10) { Out.Early[Wave / 5] = Last; }
			Clock += Last;
			Run.AddXp(1, FMath::RoundToInt(static_cast<float>(Xp * 0.95)));
			while (Pending > 0) { --Pending; Offer(false, TEXT("")); }
			Clock += W.Tables.BreakTime;
			if (Wave == 6 || Wave == 11 || Wave == 15)
			{
				// Un joueur moyen ouvre trois Failles : leur récompense et leur carte
				Run.Grant(1, W.Rift);
				Offer(true, TEXT("rare"));
			}
			if (Wave == 8 || Wave == 16)
			{
				// Le boss arrive sur ce qui reste : il faut le finir aussi
				Clock += Rest.Health / Rate;
				Run.AddXp(1, FMath::RoundToInt(static_cast<float>(Rest.Xp * 0.95)));
				Rest = FRest();
				Fight(Wave);
			}
			while (Pending > 0) { --Pending; Offer(false, TEXT("")); }
			Shop(Wave);
		}
		Fight(20);
		Out.Minutes = Clock / 60.0;
		Out.Skipped /= FMath::Max(Came, 1.0);
		Out.FinalValue = Now().Value();
		{
			// La fin de partie en un mot : mutations, rang d'arme, dette, relances
			const FBSForgeSnapshot& End = R.Session.GetForge().Snapshot();
			std::vector<std::string> Cuts;
			for (const FString& M : End.Mutations) { Cuts.push_back(*M); }
			std::sort(Cuts.begin(), Cuts.end());
			for (const std::string& M : Cuts) { Out.Ending += M + "+"; }
			Out.Ending += "a" + std::to_string(R.Session.GetForge().WeaponRank()) + (End.Debts > 0 ? "+vie" : R.Session.GetForge().HasPact() ? "+ombre" : "") + (End.Rerolls > 2 ? "+cartes" : "");
			// Une arme finie et deux mutations dans la même partie : la forge n'a plus demandé de choisir
			Out.Both = End.Mutations.Num() >= 2 && R.Session.GetForge().WeaponRank() >= R.Session.GetForge().GetConfig().MaxRank;
		}
		Out.Level = Run.Player(1)->Level;
		Out.Gold = Run.Player(1)->Wallet.Amount(TEXT("gold"));
		Out.Ash = Run.Player(1)->Wallet.Amount(TEXT("ash"));
		Out.Dust = Run.Player(1)->Wallet.Amount(TEXT("rift_dust"));
		return Out;
	}

	struct FMeanOf
	{
		FResult Sum;
		std::vector<double> Final;
		std::map<std::string, int32> Endings;
		int32 N = 0;
		void Add(const FResult& R)
		{
			++N;
			Sum.Minutes += R.Minutes; Sum.UncappedS += R.UncappedS; Sum.FinalAt += R.FinalAt; Sum.Crowd20 += R.Crowd20; Sum.Tier20 += R.Tier20; Sum.WaveS += R.WaveS;
			for (int32 I = 0; I < 3; ++I) { Sum.BossS[I] += R.BossS[I]; Sum.Early[I] += R.Early[I]; Sum.At[I] += R.At[I]; }
			Final.push_back(R.BossS[2]);
			Sum.FinalValue += std::log(R.FinalValue);
			Sum.Both += R.Both;
			++Endings[R.Ending];
			Sum.Late += R.Late; Sum.Pile += R.Pile; Sum.Skipped += R.Skipped;
			Sum.Level += R.Level; Sum.Gold += R.Gold; Sum.Ash += R.Ash; Sum.Dust += R.Dust; Sum.Mutations += R.Mutations; Sum.Burned += R.Burned; Sum.Debts += R.Debts;
			Sum.Rerolls += R.Rerolls; Sum.WeaponMaxWave += R.WeaponMaxWave;
			for (const auto& E : R.Seen) { Sum.Seen[E.first] += E.second; }
			for (const auto& E : R.Taken) { Sum.Taken[E.first] += E.second; }
			for (const auto& E : R.Forged) { Sum.Forged[E.first] += E.second; }
			for (const auto& E : R.Gain) { Sum.Gain[E.first].first += E.second.first; Sum.Gain[E.first].second += E.second.second; }
		}
		double Of(double V) const { return V / FMath::Max(N, 1); }
	};
	/** Pair : paire de pièges (TrapsOf) ; 3, comme en jeu : elles se relaient ; -1 : aucune. */
	FMeanOf Many(const TCHAR* Hero, int32 Runs, bool bTuned, double Use, bool bRhythm, const EPlan* Fixed = nullptr, int32 bShadow = -1, int32 Pair = 3)
	{
		FMeanOf M;
		for (int32 I = 0; I < Runs; ++I) { M.Add(Simulate(Hero, 7000u + static_cast<uint64>(I), bTuned, Use, bRhythm, Fixed ? *Fixed : static_cast<EPlan>(I % 3), bShadow < 0 ? (I / 3) % 2 == 1 : bShadow > 0, Pair == 3 ? (I + I / 3) % 3 : Pair)); }
		std::sort(M.Final.begin(), M.Final.end());
		return M;
	}
}

using namespace BSBalanceSim;

BS_TEST(FBSBalancePace, "BestSlayer.Equilibre.Rythme")
{
	const FBSMatchModeRules& Old = World(false).Match.Mode;
	const FBSMatchModeRules& Now = World(true).Match.Mode;
	// Sans les clés : l'horloge seule, rage à 30:00 comme Godot
	BS_NEAR("sans réglage, l'horloge seule", BSMatchRules::ProgressMinutes(600.0, 20, Old), 10.0, 1e-6);
	BS_NEAR("sans réglage, rage à 30:00 même après le boss", BSMatchRules::EnrageMultiplier(1980.0, Old, 900.0), BSMatchRules::EnrageMultiplier(1980.0, Old), 1e-6);
	BS_NEAR("rapide : les vagues comptent", BSMatchRules::ProgressMinutes(600.0, 20, Now), 19.0 * static_cast<double>(Now.WaveMinutes), 1e-4);
	BS_NEAR("lent : l'horloge compte", BSMatchRules::ProgressMinutes(1500.0, 20, Now), 25.0, 1e-6);
	BS_NEAR("première vague : départ inchangé", BSMatchRules::ProgressMinutes(0.0, 1, Now), 0.0, 1e-6);
	for (const double At : {840.0, 1500.0})
	{
		BS_NEAR("pas de rage tant que le boss final a son temps", BSMatchRules::EnrageMultiplier(At + static_cast<double>(Now.RageAfterFinal) - 1.0, Now, At), 1.0, 1e-6);
		BS_TRUE("rage ensuite, partie rapide ou lente", BSMatchRules::EnrageMultiplier(At + static_cast<double>(Now.RageAfterFinal) + 90.0, Now, At) > 1.1f);
	}
	BS_PASS;
}

BS_TEST(FBSBalanceCrowd, "BestSlayer.Equilibre.Foule")
{
	// Ce qu'une braise ajoute au combo, par ennemi, devant 1, 3, 6 et 10 cibles ; puis les paires de mutations
	const FForgeRun Any(TEXT("fantassin"), true);
	const auto& Data = Any.Data.Items;
	const bool bSay = RunsAsked() > 0;
	for (const TCHAR* Hero : Heroes)
	{
		const FBSFlatJson& Kit = World(true).Kits.at(std::string(*FString(Hero)));
		for (const auto& Item : Data.Effects.Gestures)
		{
			if (Item.Every <= 1 || Item.On != FBSItemGesture::EOn::Attack) { continue; }
			if (bSay) { std::printf("foule %-10s %-24s", *FString(Hero), *Item.Id); }
			for (const int32 Copies : {1, 2})
			{
				for (const int32 Foes : {1, 3, 6, 10})
				{
					BSItemFightUtil::FPlan Plan;
					Plan.Foes = Foes;
					Plan.bFull = false;
					Plan.Copies = Copies;
					const FYield Y = BSItemFightUtil::Fight(Hero, Kit, Item.Id, Plan);
					const double Share = Y.Effect / FMath::Max(Y.Combo, 0.1);
					if (bSay) { std::printf(" %d:%+.0f%%", Foes, 100.0 * Share); }
					// L'ombre se paie en PV max et ne se signe qu'une fois : elle a le droit de peser plus
					const bool bShadow = Item.Id == Data.Forge.PactSpecial;
					BS_TRUE("jamais plus d'un quart du combo, même en foule", bShadow ? Copies > 1 || Share <= 0.6 : Share <= (Copies == 1 ? 0.25 : 0.38));
					if (Item.Id.StartsWith(TEXT("geste_braise")) && Copies == 1 && Foes == 6) { BS_TRUE("une braise se sent", Share >= 0.05); }
				}
				if (bSay) { std::printf(Copies == 1 ? "  | deux :" : "\n"); }
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceBlows, "BestSlayer.Equilibre.Frappes")
{
	// Une frappe = un compte : six cibles ou une seule, vitesse simple ou double, vol long ou lame au contact
	for (const TCHAR* Hero : Heroes)
	{
		const FBSFlatJson& Kit = World(true).Kits.at(std::string(*FString(Hero)));
		for (const float Haste : {1.f, 1.8f, 2.f, 2.5f})
		{
			for (const int32 Foes : {1, 6, 10})
			{
				BSItemFightUtil::FPlan Plan;
				Plan.Foes = Foes;
				Plan.bFull = false;
				Plan.Haste = Haste;
				const FYield Y = BSItemFightUtil::Fight(Hero, Kit, TEXT("geste_braise_puissance"), Plan);
				if (RunsAsked() > 0) { std::printf("frappes %-10s x%.1f %2d cibles : %.2f/s, comptées %.2f/s\n", *FString(Hero), Haste, Foes, Y.Blows, Y.Fires * 6.0); }
				BS_NEAR("chaque frappe qui touche compte une fois", Y.Fires * 6.0, Y.Blows, 6.5 / Plan.Seconds);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceKits, "BestSlayer.Equilibre.Kits")
{
	// Le banc voit les vrais kits : une carte de kit ou un rang d'arme change bien la puissance (I3)
	const bool bSay = RunsAsked() > 0;
	for (const TCHAR* Hero : Heroes)
	{
		if (bSay)
		{
			for (const auto& Play : {std::pair<const char*, int32>{"combo", 0}, {"+ compétence", 1}, {"+ ultime, dash, coups", 2}})
			{
				BSKitBench::FFight Plan;
				Plan.bSkill = Play.second > 0;
				Plan.bUlt = Plan.bLively = Play.second > 1;
				std::printf("kit %-10s %-24s", *FString(Hero), Play.first);
				for (const auto Hand : {BSKitBench::EHand::Mash, BSKitBench::EHand::Rhythm})
				{
					for (const int32 Foes : {1, 3, 8}) { Plan.Hand = Hand; Plan.Foes = Foes; const auto R = BSKitBench::Rate(Hero, true, nullptr, {}, Plan); std::printf(" %d:%.0f+%.0f", Foes, R.Melee, R.Skill); }
					std::printf(" |");
				}
				std::printf("\n");
			}
		}
		{
			// Compétence : au bon rythme, une cible seule suffit à la rentabiliser (I5), et la foule aussi
			for (const int32 Foes : {1, 3, 8})
			{
				BSKitBench::FFight Plan;
				Plan.Foes = Foes;
				Plan.Hand = BSKitBench::EHand::Rhythm;
				Plan.bUlt = Plan.bLively = false;
				const double With = BSKitBench::Rate(Hero, true, nullptr, {}, Plan).Sum();
				Plan.SkillGap = 12; // la même main, qui rappelle ou relâche aussitôt
				const double Hasty = BSKitBench::Rate(Hero, true, nullptr, {}, Plan).Sum();
				Plan.SkillGap = 30;
				Plan.bSkill = false;
				const double Without = BSKitBench::Rate(Hero, true, nullptr, {}, Plan).Sum();
				if (bSay) { std::printf("compétence %-10s sur %d : %+.0f %%, aussitôt %+.0f %%\n", *FString(Hero), Foes, 100.0 * (With / Without - 1.0), 100.0 * (Hasty / Without - 1.0)); }
				BS_TRUE("au bon rythme, la compétence rapporte 20 %", With >= 1.2 * Without);
				if (FString(Hero) == FString(TEXT("demain_9"))) { BS_TRUE("Demain-9 : attendre l'écho mûr paie", With - Without >= 1.15 * (Hasty - Without)); }
			}
		}
		FForgeRun R(Hero, true);
		if (bSay)
		{
			// Fin de partie type : cadence, recharge, trois cartes de kit et l'arme aux deux tiers
			FBSHeroStats Late = BSKitBench::Neutral(true, nullptr);
			const auto Set = [&Late](const TCHAR* K, float V) { Late.Find(K)->Def.Base = V; };
			Set(TEXT("attack_speed_mult"), 1.5f); Set(TEXT("skill_cooldown_mult"), 0.6f); Set(TEXT("dash_cooldown_mult"), 0.75f);
			Set(TEXT("ember_count_add"), 3.f); Set(TEXT("shard_count_add"), 4.f); Set(TEXT("crescent_count_add"), 2.f); Set(TEXT("braise_detonation_mult"), 1.5f); Set(TEXT("braise_pulses_add"), 1.f);
			Set(TEXT("seal_contained_mult"), 1.f); Set(TEXT("sword_reach_mult"), 1.3f); Set(TEXT("recall_cut_mult"), 1.6f); Set(TEXT("rust_marks_add"), 1.f); Set(TEXT("rempart_range_mult"), 1.24f);
			Set(TEXT("rempart_guard_mult"), 1.5f); Set(TEXT("ram_wave_mult"), 1.18f); Set(TEXT("echo_damage_mult"), 1.4f); Set(TEXT("kick_cooldown_cut"), 0.3f); Set(TEXT("runner_dash_refund"), 0.3f); Set(TEXT("outbound_mark"), 1.f);
			for (const int32 Foes : {1, 8})
			{
				BSKitBench::FFight Plan;
				Plan.Foes = Foes;
				const auto One = BSKitBench::Fight(BSKitBench::WhichOf(Hero), true, Late, {}, Plan, 11u);
				std::printf("tard %-10s %d :", *FString(Hero), Foes);
				for (const auto& Tag : One.Tags) { std::printf(" %s %.0f", Tag.first.c_str(), Tag.second); }
				std::printf("\n");
			}
		}
		const FPower Bare = Measure(Hero, true, true, R.Stats, FBSInventory(), {});
		for (const FBSItemDef& Item : R.Data.Items.Catalog.Items)
		{
			if (Item.Hero != FString(Hero) || !Item.Special.IsEmpty()) { continue; }
			FBSHeroStats Copy = R.Stats;
			R.Data.Items.StatMap.Apply(Copy, Item.Stats, FString(TEXT("essai")));
			const FPower With = Measure(Hero, true, true, Copy, FBSInventory(), {});
			if (bSay) { std::printf("  carte %-10s %-30s boss %+.0f %% vague %+.0f %%\n", *FString(Hero), *Item.Id, 100.0 * (With.Boss / Bare.Boss - 1.0), 100.0 * (With.Wave / Bare.Wave - 1.0)); }
		}
		double Slow = 0.0;
		for (const float Haste : {1.f, 1.5f, 2.f, 2.5f})
		{
			FBSHeroStats Fast = BSKitBench::Neutral(true, nullptr);
			Fast.Find(TEXT("attack_speed_mult"))->Def.Base = Haste;
			BSKitBench::FFight Plan;
			Plan.bSkill = Plan.bUlt = Plan.bLively = false;
			Plan.Hand = BSKitBench::EHand::Mash;
			const auto Y = BSKitBench::Rate(Hero, true, &Fast, {}, Plan);
			if (bSay) { std::printf("  cadence %-10s x%.1f : %.2f frappes/s, %.0f dégâts/s\n", *FString(Hero), Haste, Y.Blows, Y.Melee); }
			if (Haste <= 1.f) { Slow = Y.Blows; }
			else if (FMath::Abs(Haste - 2.f) < 0.01f) { BS_TRUE("à cadence double, au moins 60 % de frappes en plus pour chacun (I2)", Y.Blows >= 1.6 * Slow); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceChase, "BestSlayer.Equilibre.Poursuite")
{
	// Dix ennemis qui courent après le héros : le banc des places fixes ne voit pas ce qu'un kit perd quand la meute bouge
	double Clear[2][4] = {};
	for (int32 H = 0; H < 4; ++H)
	{
		const FString Hero(Heroes[H]);
		const FBSHeroStats S = BSKitBench::Neutral(true, nullptr);
		for (int32 Slow = 0; Slow < 2; ++Slow)
		{
			BSKitBench::FFight Plan;
			Plan.Hand = Slow ? BSKitBench::EHand::Slow : BSKitBench::EHand::Rhythm;
			Plan.SkillGap = Slow ? 240 : 30;
			for (uint32 Seed = 0; Seed < 12; ++Seed) { Clear[Slow][H] += BSKitBench::Chase(BSKitBench::WhichOf(Hero), true, S, Plan, Tried("pv", ChaseHealth), 31u + 977u * Seed) / 12.0; }
		}
		if (RunsAsked() > 0) { std::printf("poursuite %-10s 10 ennemis : %.1f s au rythme, %.1f s lent\n", *Hero, Clear[0][H], Clear[1][H]); }
	}
	const auto Spread = [](const double (&Of)[4]) { return FMath::Max(FMath::Max(Of[0], Of[1]), FMath::Max(Of[2], Of[3])) / FMath::Min(FMath::Min(Of[0], Of[1]), FMath::Min(Of[2], Of[3])); };
	if (RunsAsked() > 0) { std::printf("poursuite, écart entre héros : %.2f au rythme, %.2f lent\n", Spread(Clear[0]), Spread(Clear[1])); }
	BS_TRUE("ennemis qui poursuivent : 1,3 au plus entre deux héros", Spread(Clear[0]) <= 1.3);
	// Main très lente : Demain-9, faite pour le rythme, y reste derrière ; l'écart ne doit pas se rouvrir (1,74 avec un écho à 26)
	BS_TRUE("… et 1,6 au plus pour une main très lente", Spread(Clear[1]) <= 1.6);
	BS_PASS;
}

BS_TEST(FBSBalanceReach, "BestSlayer.Equilibre.Distances")
{
	// Sévère touche de près comme de loin : aucune distance ne lui coûte plus d'un sixième de sa puissance
	for (const bool bLate : {false, true})
	{
		FBSHeroStats S = BSKitBench::Neutral(true, nullptr);
		if (bLate)
		{
			for (const auto& K : {std::pair<const TCHAR*, float>{TEXT("attack_speed_mult"), 1.5f}, {TEXT("skill_cooldown_mult"), 0.6f}, {TEXT("dash_cooldown_mult"), 0.75f},
				{TEXT("ember_count_add"), 3.f}, {TEXT("shard_count_add"), 3.f}, {TEXT("crescent_count_add"), 2.f}, {TEXT("braise_detonation_mult"), 1.5f}}) { S.Find(K.first)->Def.Base = K.second; }
		}
		for (const int32 Foes : {1, 3, 8})
		{
			BSKitBench::FFight Plan;
			Plan.Foes = Foes;
			double Mix = 0.0;
			for (const FReach& R : Reaches) { Plan.Stand = R.At; Mix += R.Share * BSKitBench::Rate(TEXT("severe"), true, &S, {}, Plan).Sum(); }
			if (RunsAsked() > 0) { std::printf("distance severe %-4s %d :", bLate ? "tard" : "nue", Foes); }
			for (const double At : {2.4, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0})
			{
				Plan.Stand = At;
				const double One = BSKitBench::Rate(TEXT("severe"), true, &S, {}, Plan).Sum();
				if (RunsAsked() > 0) { std::printf("  %.1f m %.0f (%+.0f %%)", At, One, 100.0 * (One / Mix - 1.0)); }
				if (Foes == 1 && At < 8.5) { BS_TRUE("aucune distance ne casse Sévère", One > 0.84 * Mix && One < 1.16 * Mix); }
			}
			if (RunsAsked() > 0) { std::printf("\n"); }
		}
	}
	// Le signe de bonne distance : ses croissants s'allument au fil, et seulement là
	for (const auto& Put : {std::pair<double, float>{3.0, 0.f}, {6.0, 1.f}, {7.5, 1.f}, {11.0, 0.f}})
	{
		const auto Hero = BSReflexRig::Make(1, true);
		Hero->AddTarget(FVector(Put.first, 0.0, 0.0), 0.9f);
		for (int32 T = 0; T < 40; ++T) { Hero->Step(); }
		BS_NEAR("les croissants disent la bonne distance", static_cast<BSReflexRig::FSevere&>(*Hero).Kit.GetEdgeLit(), Put.second, 0.01f);
	}
	BS_PASS;
}

BS_TEST(FBSBalanceSlow, "BestSlayer.Equilibre.JoueurLent")
{
	// Un joueur qui laisse filer le rythme ne perd jamais à lancer sa compétence : boss ou foule, kit nu ou monté, clic en retard ou à contretemps
	for (const TCHAR* Hero : Heroes)
	{
		for (const bool bLate : {false, true})
		{
			FBSHeroStats S = BSKitBench::Neutral(true, nullptr);
			if (bLate) { S.Find(TEXT("attack_speed_mult"))->Def.Base = 1.5f; S.Find(TEXT("skill_cooldown_mult"))->Def.Base = 0.7f; }
			for (const int32 Foes : {1, 3, 8})
			{
				if (RunsAsked() > 0) { std::printf("lent %-10s %-4s %d :", *FString(Hero), bLate ? "tard" : "nu", Foes); }
				// Clic du suivant, puis relance (rappel, lancer) : de la main vive à celle qui oublie
				for (const auto& Late : {std::pair<int32, int32>{8, 30}, {11, 60}, {11, 90}, {17, 90}, {20, 150}, {26, 60}, {26, 240}})
				{
					BSKitBench::FFight Plan;
					Plan.Hand = BSKitBench::EHand::Slow;
					Plan.Delay = Late.first;
					Plan.SkillGap = Late.second;
					Plan.Foes = Foes;
					Plan.Hands = 4;
					Plan.bUlt = Plan.bLively = false;
					Plan.bClumsy = Late.first % 2 == 0;
					const double With = BSKitBench::Rate(Hero, true, &S, {}, Plan).Sum();
					Plan.bSkill = Plan.bClumsy = false;
					Plan.SkillGap = 30;
					const double Gain = With / BSKitBench::Rate(Hero, true, &S, {}, Plan).Sum() - 1.0;
					if (RunsAsked() > 0) { std::printf("  %d/%d:%+.0f", Late.first, Late.second, 100.0 * Gain); }
					BS_TRUE("la compétence ne fait jamais perdre", Gain > 0.0);
				}
				if (RunsAsked() > 0) { std::printf("\n"); }
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceWeapon, "BestSlayer.Equilibre.RangsArme")
{
	// Chaque rang de chaque voie se sent (I6) : au moins 4 % de puissance, boss et vague réunis
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		const FBSForgeHero* Of = R.Session.GetForge().GetConfig().FindHero(Hero);
		BS_TRUE("sa forge", Of != nullptr);
		const FPower Bare = Measure(Hero, true, true, R.Stats, FBSInventory(), {});
		for (const FBSForgeTrack& Track : Of->Tracks)
		{
			FBSHeroStats Copy = R.Stats;
			TArray<FString> Lost;
			R.Data.Items.StatMap.Apply(Copy, Track.Stats, FString(TEXT("essai")), 1, &Lost);
			BS_TRUE("chaque gain écrit agit vraiment", Lost.IsEmpty());
			const FPower With = Measure(Hero, true, true, Copy, FBSInventory(), {});
			const double Gain = 0.5 * (With.Boss / Bare.Boss + With.Wave / Bare.Wave) * std::pow(With.Ehp / Bare.Ehp, 0.67) - 1.0;
			if (RunsAsked() > 0) { std::printf("rang %-10s %-10s boss %+.1f %% vague %+.1f %% tenue %+.1f %% : %+.1f %%\n", *FString(Hero), *Track.Id, 100.0 * (With.Boss / Bare.Boss - 1.0), 100.0 * (With.Wave / Bare.Wave - 1.0), 100.0 * (With.Ehp / Bare.Ehp - 1.0), 100.0 * Gain); }
			BS_TRUE("chaque rang se sent", Gain > 0.04);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceDash, "BestSlayer.Equilibre.Dash")
{
	// Dasher dès que possible, avec les deux mutations les plus fortes pour ce jeu, ne bat jamais le combo joué en rythme
	const FForgeRun Any(TEXT("fantassin"), true);
	const auto& Data = Any.Data.Items;
	const bool bSay = RunsAsked() > 0;
	for (const TCHAR* Hero : Heroes)
	{
		const FBSFlatJson& Kit = World(true).Kits.at(std::string(*FString(Hero)));
		const double Rhythm = ComboDps(Kit, 1.0, true) / ComboDps(Kit, 1.0, false);
		for (const int32 Foes : {1, 3, 6})
		{
			BSItemFightUtil::FPlan Plan;
			Plan.Foes = Foes;
			Plan.bFull = false;
			// Le vrai kit, sans compétence ni ultime : combo en rythme, le même avec un dash toutes les trois secondes, et le dash martelé.
			// Sévère au contact : c'est là que sa Comète touche.
			BSKitBench::FFight Real;
			Real.Foes = Foes; Real.bSkill = false; Real.bUlt = false; Real.bLively = false;
			Real.Stand = FString(Hero) == FString(TEXT("severe")) ? 3.0 : 0.0;
			const FBSHeroStats Nude = BSKitBench::Neutral(true, nullptr);
			const double RealCombo = BSKitBench::Rate(Hero, true, &Nude, {}, Real).Melee / Foes;
			Real.bLively = true;
			const double RealPlay = BSKitBench::Rate(Hero, true, &Nude, {}, Real).Melee / Foes;
			// Le même joueur, touché aussi souvent, mais qui martèle son dash
			Real.bDashSpam = true;
			const double RoughDash = BSKitBench::Rate(Hero, true, &Nude, {}, Real).Melee / Foes;
			Real.bLively = false;
			const double RealDash = BSKitBench::Rate(Hero, true, &Nude, {}, Real).Melee / Foes;
			BS_TRUE("vrai kit : le combo passe devant le dash martelé", RealDash <= 0.95 * RealCombo);
			// Et mêlé de coups : un dash dès qu'il est prêt, mais pas avant le énième coup. Tous les quatre coups, ce n'est plus marteler.
			for (int32 Every = 1; Every <= 4; ++Every)
			{
				Real.DashEvery = Every;
				const double Mixed = BSKitBench::Rate(Hero, true, &Nude, {}, Real).Melee / (Foes * RealCombo);
				if (bSay) { std::printf("dash %-10s %d cibles, un dash tous les %d coups : %.0f %% du combo\n", *FString(Hero), Foes, Every, 100.0 * Mixed); }
				BS_TRUE("dash martelé mêlé de coups : sous le combo", Mixed <= (Every == 4 ? 1.02 : FString(Hero) == FString(TEXT("severe")) ? 0.85 : 0.95));
			}
			Real.DashEvery = 0;
			// Le banc simplifié ne joue pas le retour des croissants de Sévère : son combo vient du vrai kit
			const double Ceiling = FString(Hero) == FString(TEXT("severe")) ? RealCombo : BSItemFightUtil::Fight(Hero, Kit, FString(), Plan).Combo * Rhythm;
			Plan.bDashSpam = true;
			// Brèche : la foule recule sous l'onde, ou reste coincée contre un mur (le pire cas)
			for (const bool bRecoil : {true, false})
			{
				if (!bRecoil && !(FString(Hero) == FString(TEXT("breche")))) { continue; }
				Plan.bRecoil = bRecoil;
				const double Bare = BSItemFightUtil::Fight(Hero, Kit, FString(), Plan).Combo;
				std::vector<std::pair<double, std::string>> Extra;
				std::map<std::string, std::string> PairOf;
				for (const FBSItemGesture& G : Data.Effects.Gestures)
				{
					if (!(G.AfterDashTicks > 0 || G.On == FBSItemGesture::EOn::DashStart || G.On == FBSItemGesture::EOn::DashEnd) || G.On == FBSItemGesture::EOn::Kill) { continue; }
					BS_TRUE("un geste de dash a son propre délai", G.CooldownTicks >= 120);
					bool bMine = true;
					for (const FBSForgeMutation& M : Data.Forge.Mutations) { if (M.Special == G.Id) { bMine = M.Hero == FString(Hero); PairOf[std::string(*G.Id)] = std::string(*M.Pair); } }
					if (bMine) { Extra.push_back({BSItemFightUtil::Fight(Hero, Kit, G.Id, Plan).Effect, std::string(*G.Id)}); }
				}
				std::sort(Extra.rbegin(), Extra.rend());
				const double One = Bare + Extra[0].first;
				// Une paire est exclusive : la deuxième vient d'ailleurs
				size_t Next = 1;
				while (Next + 1 < Extra.size() && PairOf.count(Extra[0].second) && PairOf.count(Extra[Next].second) && PairOf[Extra[0].second] == PairOf[Extra[Next].second]) { ++Next; }
				const double Two = One + Extra[Next].first;
				// Tout ce qui peut vraiment s'empiler : une seule mutation par paire, la plus forte
				double All = Bare, Worn = 0.0;
				BSItemFightUtil::FPlan Calm = Plan;
				Calm.bDashSpam = false; Calm.bFull = true;
				std::set<std::string> Taken;
				for (const auto& E : Extra) { if (!PairOf.count(E.second) || Taken.insert(PairOf[E.second]).second) { All += E.first; Worn += BSItemFightUtil::Fight(Hero, Kit, FString(E.second.c_str()), Calm).Effect; } }
				if (bSay) { std::printf("dash %-10s %d cibles%s : combo en rythme %.0f/s, dash seul %.0f, + %s %.0f, + %s %.0f, tout empilé %.0f ; vrai kit : combo %.0f, dash %.0f, mêmes mutations %.0f contre %.0f\n", *FString(Hero), Foes, bRecoil ? "" : " au mur", Ceiling, Bare, Extra[0].second.c_str(), One, Extra[Next].second.c_str(), Two, All, RealCombo, RealDash, RealPlay + Worn, RoughDash + All - Bare); }
				BS_TRUE("une mutation de dash ne fait pas du dash la meilleure attaque", One <= FMath::Max(Ceiling, 1.25 * Bare));
				BS_TRUE("deux non plus", Two <= FMath::Max(1.15 * Ceiling, 1.45 * Bare));
				BS_TRUE("dasher en boucle, tous les effets empilés, reste derrière le combo", All <= 0.98 * Ceiling);
				BS_TRUE("vrai kit, mêmes mutations : le combo reste devant", RoughDash + All - Bare <= 0.98 * (RealPlay + Worn));
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalancePairs, "BestSlayer.Equilibre.Paires")
{
	// Une paire est un choix : aucune des deux mutations ne vaut nettement mieux, et chacune vaut quelque chose
	const FForgeRun Any(TEXT("fantassin"), true);
	const auto& Data = Any.Data.Items;
	const bool bSay = RunsAsked() > 0;
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		const FBSFlatJson& Kit = World(true).Kits.at(std::string(*FString(Hero)));
		for (const TCHAR* K : {TEXT("max_health"), TEXT("armor"), TEXT("crit_chance"), TEXT("move_speed")})
		{
			if (FBSStatValue* V = R.Stats.Find(K)) { V->Def.Base = Kit.NumberOr(FString(TEXT("stats.")) + K, V->Def.Base); }
		}
		const FPower Bare = Measure(Hero, true, true, R.Stats, FBSInventory(), {});
		std::map<std::string, std::pair<double, std::string>> First;
		for (const FBSForgeMutation& M : Data.Forge.Mutations)
		{
			if (M.Hero != FString(Hero)) { continue; }
			// La contrepartie compte : elle est posée sur les stats comme dans la forge
			FBSHeroStats Tolled = R.Stats;
			TArray<FString> Lost;
			R.Data.Items.StatMap.Apply(Tolled, M.Stats, FBSWeaponForge::Source(), 1, &Lost);
			BS_TRUE("la contrepartie agit vraiment", Lost.IsEmpty() && M.Stats.Num() > 0);
			const FPower With = Measure(Hero, true, true, Tolled, FBSInventory(), {M.Special});
			BS_TRUE("une contrepartie écrite et posée", !M.Toll.IsEmpty() && Tolled.Get(*FString(TEXT("max_health"))) + 1e-3f >= 0.f && Measure(Hero, true, true, Tolled, FBSInventory(), {}).Value() <= 1.001 * Bare.Value());
			const double Gain = With.Value() / Bare.Value() - 1.0;
			if (bSay) { std::printf("paire %-10s %-9s %-18s boss %+.0f %% vague %+.0f %% tenue %+.0f %% valeur %+.1f %%\n", *FString(Hero), *M.Pair, *M.Id, 100.0 * (With.Boss / Bare.Boss - 1.0), 100.0 * (With.Wave / Bare.Wave - 1.0), 100.0 * (With.Ehp / Bare.Ehp - 1.0), 100.0 * Gain); }
			BS_TRUE("la mutation vaut quelque chose", Gain > 0.055 && Gain < 0.14);
			const std::string Pair(*M.Pair);
			const auto It = First.find(Pair);
			if (It == First.end()) { First[Pair] = {Gain, std::string(*M.Id)}; }
			else { BS_TRUE("les deux côtés de la paire se valent", It->second.first / Gain > 0.68 && It->second.first / Gain < 1.48); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSBalanceChoice, "BestSlayer.Equilibre.Choix")
{
	// Une mutation change la partie : la meilleure forge pour le boss final et la meilleure pour les vagues ne sont pas les mêmes
	const FForgeRun Any(TEXT("fantassin"), true);
	std::map<std::string, int32> Prices;
	for (const FBSForgeMutation& M : Any.Data.Items.Forge.Mutations) { ++Prices[*M.Toll]; }
	for (const auto& P : Prices) { BS_TRUE("un même prix, quatre fois au plus", P.second <= 4); }
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		std::vector<const FBSForgeMutation*> Mine;
		for (const FBSForgeMutation& M : Any.Data.Items.Forge.Mutations) { if (M.Hero == FString(Hero)) { Mine.push_back(&M); } }
		FPower ForBoss, ForWave;
		std::string Names[2];
		for (const FBSForgeMutation* A : Mine)
		{
			for (const FBSForgeMutation* B : Mine)
			{
				if (!(A->Pair < B->Pair)) { continue; } // une seule mutation par paire
				FBSHeroStats Tolled = R.Stats;
				R.Data.Items.StatMap.Apply(Tolled, A->Stats, TEXT("a"));
				R.Data.Items.StatMap.Apply(Tolled, B->Stats, TEXT("b"));
				const FPower P = Measure(Hero, true, true, Tolled, FBSInventory(), {A->Special, B->Special}, true, 10);
				if (P.Boss > ForBoss.Boss) { ForBoss = P; Names[0] = std::string(*A->Id) + "+" + *B->Id; }
				if (P.Wave > ForWave.Wave) { ForWave = P; Names[1] = std::string(*A->Id) + "+" + *B->Id; }
			}
		}
		const double OnBoss = ForBoss.Boss / ForWave.Boss - 1.0, OnWave = ForWave.Wave / ForBoss.Wave - 1.0;
		if (RunsAsked() > 0) { std::printf("choix %-10s boss : %s (%+.0f %%) ; vagues : %s (%+.0f %%)\n", *FString(Hero), Names[0].c_str(), 100.0 * OnBoss, Names[1].c_str(), 100.0 * OnWave); }
		BS_TRUE("le bon choix pour le boss raccourcit vraiment le boss", OnBoss >= 0.12);
		BS_TRUE("le bon choix pour les vagues vide vraiment les vagues", OnWave >= 0.12);
	}
	BS_PASS;
}

BS_TEST(FBSBalancePlans, "BestSlayer.Equilibre.Plans")
{
	// La forge demande de choisir : trois plans d'achat se valent, aucun ne finit l'arme et deux mutations, les fins diffèrent (I6)
	const bool bSay = RunsAsked() > 0;
	const int32 Runs = bSay ? RunsAsked() : Long() ? 36 : 12;
	if (std::getenv("BS_SANS_PLANS")) { BS_PASS; }
	// Le hasard, tous héros confondus : 1 + ce qu'il coûte sur le boss final, et la puissance qu'il laisse
	double Longer = 1.0, Weaker = 1.0;
	int32 Seen = 0;
	for (const TCHAR* Hero : Heroes)
	{
		if (bSay && std::getenv("BS_HERO") && FString(Hero) != FString(std::getenv("BS_HERO"))) { continue; }
		++Seen;
		double Low = 1e9, High = 0.0, Mean = 1.0, BossTime = 0.0;
		std::map<std::string, int32> Endings;
		for (int32 P = 0; P < 5; ++P)
		{
			const EPlan Plan = static_cast<EPlan>(P);
			const FMeanOf M = Many(Hero, Runs, true, UseFast, true, &Plan);
			const double Value = std::exp(M.Of(M.Sum.FinalValue));
			if (P < 3) { Low = FMath::Min(Low, Value); High = FMath::Max(High, Value); Mean *= std::pow(Value, 1.0 / 3.0); }
			if (P < 3) { BossTime += M.Of(M.Sum.BossS[2]) / 3.0; }
			else if (P == 3)
			{
				// Une partie sur l'autre, un tirage pèse ±10 % : chaque héros se juge à 36 parties, moins que cela on juge leur moyenne
				BS_TRUE("acheter au hasard rend le boss final 5 % plus long que suivre un plan", M.Of(M.Sum.BossS[2]) > (Runs >= 36 ? 1.05 : 1.0) * BossTime);
				if (Runs >= 36) { BS_TRUE("acheter au hasard rend plus faible, à 36 parties", Value < Mean); }
				Longer *= M.Of(M.Sum.BossS[2]) / BossTime;
				Weaker *= Value / Mean;
			}
			else { BS_TRUE("sans son arme, le boss final dure 15 % de plus", M.Of(M.Sum.BossS[2]) > 1.15 * BossTime); }
			if (P < 3) { for (const auto& E : M.Endings) { Endings[E.first] += E.second; } }
			BS_TRUE("jamais l'arme finie et deux mutations dans la même partie", M.Sum.Both == 0);
			if (bSay) { std::printf("plan %-10s %-9s valeur %.0f  %.1f min  boss %.0f s  arme max v%.1f  mut %.1f  relances %.1f  brûlés %.1f  or %.0f\n", *FString(Hero), PlanNames[P], Value, M.Of(M.Sum.Minutes), M.Of(M.Sum.BossS[2]), M.Of(M.Sum.WeaponMaxWave), M.Of(M.Sum.Mutations), M.Of(M.Sum.Rerolls), M.Of(M.Sum.Burned), M.Of(M.Sum.Gold)); }
		}
		if (bSay)
		{
			std::printf("plan %-10s écart %.0f %%, %d fins différentes sur %d parties :", *FString(Hero), 100.0 * (High / Low - 1.0), static_cast<int32>(Endings.size()), 3 * Runs);
			for (const auto& E : Endings) { std::printf(" %s(%d)", E.first.c_str(), E.second); }
			std::printf("\n");
			for (const int32 Shadow : {0, 1})
			{
				const EPlan Plan = EPlan::Weapon;
				const FMeanOf M = Many(Hero, Runs, true, UseFast, true, &Plan, Shadow);
				std::printf("dette %-10s %-6s valeur %.0f\n", *FString(Hero), Shadow ? "ombre" : "vie", std::exp(M.Of(M.Sum.FinalValue)));
			}
		}
		if (Runs >= 36 && High / Low > 1.08)
		{
			// À 36 parties, l'écart entre deux plans varie de ±2 points selon le tirage (±1 à 108) : près de la borne, on rejoue plus longtemps
			Low = 1e9; High = 0.0;
			for (const EPlan Plan : {EPlan::Weapon, EPlan::Mutations, EPlan::Cards})
			{
				const FMeanOf M = Many(Hero, 3 * Runs, true, UseFast, true, &Plan);
				const double Value = std::exp(M.Of(M.Sum.FinalValue));
				Low = FMath::Min(Low, Value);
				High = FMath::Max(High, Value);
			}
			if (bSay) { std::printf("plan %-10s écart %.1f %% sur %d parties\n", *FString(Hero), 100.0 * (High / Low - 1.0), 3 * Runs); }
		}
		BS_TRUE("trois plans viables, à 10 % près", High / Low <= 1.10);
		BS_TRUE("huit fins de partie différentes au moins", static_cast<int32>(Endings.size()) >= 8);
	}
	Longer = std::pow(Longer, 1.0 / FMath::Max(Seen, 1));
	if (bSay) { std::printf("hasard, tous héros : boss final %+.1f %%, puissance %+.1f %%\n", 100.0 * (Longer - 1.0), 100.0 * (std::pow(Weaker, 1.0 / FMath::Max(Seen, 1)) - 1.0)); }
	BS_TRUE("acheter au hasard rend le boss final 5 % plus long, tous héros confondus", Longer > 1.05);
	BS_TRUE("acheter au hasard rend plus faible, tous héros confondus", Weaker < 1.0);
	BS_PASS;
}

BS_TEST(FBSBalanceTraps, "BestSlayer.Equilibre.Pieges")
{
	// Les mêmes parties sans piège, avec chaque paire (un piège dès la vague 9, deux du second boss à la fin), puis avec un seul
	const bool bSay = RunsAsked() > 0;
	const auto Goal = [](const char* Key) { return static_cast<double>(Read("arena_waves.json", true).NumberOr(FString(TEXT("modes.complete.targets.")) + FString(Key), 0.f)); };
	const char* const Names[8] = {"sans piège", "marteaux + fosses", "fosses + pylônes", "pylônes + marteaux", "", "marteaux seuls", "fosses seules", "pylônes seuls"};
	const int32 Runs = RunsAsked() > 0 ? RunsAsked() : 3;
	double Bare[4] = {}, Long0[4] = {};
	for (const BSArenaShiftBench::FHands& Of : BSArenaShiftBench::Hands)
	{
		const FBSFlatJson Kit = Read("heroes/" + std::string(*FString(Of.Hero)) + ".json", true);
		for (int32 I = 0; I < 3; ++I)
		{
			const FString At = FString(TEXT("attack.combo_knockback.")) + FString::FromInt(I);
			BS_NEAR("le banc des pièges pousse comme le héros", Kit.NumberOr(At, -1.f), Of.Combo[I], 1.e-4);
		}
	}
	for (int32 Pair = -1; Pair < 7; ++Pair)
	{
		if (Pair == 3) { continue; } // 3 : les paires à tour de rôle, c'est Rapport
		if (bSay && Pair >= 0)
		{
			for (int32 Laid = 1; Laid <= (Pair > 3 ? 1 : 2); ++Laid)
			{
				for (const TCHAR* Hero : Heroes)
				{
					const FTraps& T = TrapsOf(Pair, Laid, Hero);
					std::printf("pièges %-20s %-9s %d sorti(s) : un ennemi perd %.2f %%/s, un boss %.3f %%/s, le héros s'écarte %.1f %% du temps\n", Names[Pair + 1], *FString(Hero), Laid, 100.0 * T.Foe, 100.0 * T.Boss, 100.0 * T.Busy);
				}
			}
		}
		double Least = 1.e9, Most = 0.0;
		if (bSay) { std::printf("banc %-20s", Names[Pair + 1]); }
		for (int32 H = 0; H < 4; ++H)
		{
			const FMeanOf M = Many(Heroes[H], Runs, true, UseFast, true, nullptr, -1, Pair);
			const double Final = M.Of(M.Sum.BossS[2]), Minutes = M.Of(M.Sum.Minutes);
			if (bSay) { std::printf(" | %-9s boss %3.0f/%3.0f/%3.0f s, partie %5.2f min", *FString(Heroes[H]), M.Of(M.Sum.BossS[0]), M.Of(M.Sum.BossS[1]), Final, Minutes); }
			BS_TRUE("boss final dans ses bornes, quels que soient les pièges", Final >= Goal("final_boss_min_s") && Final <= Goal("final_boss_max_s"));
			// Trois parties ne font pas une moyenne : les bornes de la partie se jugent à douze (et dans Rapport), le banc court compare
			BS_TRUE("partie dans ses bornes, quels que soient les pièges", Runs < 12 || (Minutes >= Goal("run_min_min") && Minutes <= Goal("run_max_min")));
			if (Pair < 0) { Bare[H] = Final; Long0[H] = Minutes; }
			// Pousser dans un piège paie : Brèche, qui pousse le plus, y gagne 11 % de son temps de combat (0,74 min avant le rythme dense, 0,79 depuis :
			// la partie compte plus de combat et moins d'attente). La borne suit, de 0,75 à 0,85 min
			else { BS_TRUE("les pièges raccourcissent la partie de 0,85 minute au plus", Long0[H] - Minutes <= 0.85 && Minutes <= Long0[H] + 0.85); }
			BS_TRUE("les pièges changent le combat, pas sa durée", FMath::Abs(Final / Bare[H] - 1.0) <= 0.1);
			Least = FMath::Min(Least, Final);
			Most = FMath::Max(Most, Final);
		}
		if (bSay) { std::printf(" | écart %.2f\n", Most / Least); }
		// Trois parties par héros au lieu de trente-six : la marge du banc court, 1,3 comme dans les premières vagues
		BS_TRUE("écart entre héros tenu", Most / Least <= 1.3);
	}
	BS_PASS;
}

BS_TEST(FBSBalanceReport, "BestSlayer.Equilibre.Rapport")
{
	const int32 Asked = RunsAsked();
	const int32 Runs = Asked > 0 ? Asked : Long() ? 36 : 12;
	const auto Goal = [](const char* Key) { return static_cast<double>(Read("arena_waves.json", true).NumberOr(FString(TEXT("modes.complete.targets.")) + FString(Key), 0.f)); };
	double Wave[4][4] = {}, Boss[4][4] = {}, Early[3][4] = {}, Stands[3] = {}, Total = 0.0;
	// BS_HERO=severe : un seul héros ; BS_CAS=3 : un seul joueur (0 à 3), pour régler vite
	const char* const Lone = Asked > 0 ? std::getenv("BS_HERO") : nullptr;
	const char* const Only = Asked > 0 ? std::getenv("BS_CAS") : nullptr;
	// BS_PIEGES=-1 : sans pièges ; 0 à 2 : une seule paire ; sinon les trois se relaient, comme en jeu
	const int32 Pair = std::getenv("BS_PIEGES") ? std::atoi(std::getenv("BS_PIEGES")) : 3;
	int32 H = -1;
	for (const TCHAR* Hero : Heroes)
	{
		++H;
		double GoldBefore = 0.0;
		for (int32 Case = 0; Case < 4; ++Case)
		{
			if ((Lone && FString(Hero) != FString(Lone)) || (Only && std::atoi(Only) != Case)) { continue; }
			// Le jeu Godot ne sert qu'à comparer l'or : quatre parties suffisent
			const FMeanOf M = Many(Hero, Case > 0 ? Runs : FMath::Min(Runs, 4), Case > 0, Case == 2 ? UseSlow : UseFast, Case > 1, nullptr, -1, Pair);
			const FResult& S = M.Sum;
			if (Asked > 0)
			{
				static const char* Names[4] = {"avant, vif", "après, vif, sans rythme", "après, lent, Trempe", "après, vif, Trempe"};
				std::printf("%-10s %-24s %4.1f min  vague %4.1f s  boss %3.0f/%3.0f/%3.0f s (p10-p90 %3.0f-%3.0f, sans plafond %3.0f)  niv %4.1f  foule v20 %4.1f  xp x%.2f  or %4.0f  cendre %.1f  poussière %.1f  mut %.1f  brûlés %.1f  dettes %.1f  relances %.1f  arme max v%.1f  | v1 %.1f v5 %.1f v10 %.1f  | au chrono %.0f%% restes %.0f%% du plafond, jamais apparus %.0f%%  | 3m %.0f 6m %.0f 8m %.0f\n",
					*FString(Hero), Names[Case], M.Of(S.Minutes), M.Of(S.WaveS), M.Of(S.BossS[0]), M.Of(S.BossS[1]), M.Of(S.BossS[2]), M.Final[M.Final.size() / 10], M.Final[M.Final.size() * 9 / 10],
					M.Of(S.UncappedS), M.Of(S.Level), M.Of(S.Crowd20), M.Of(S.Tier20), M.Of(S.Gold), M.Of(S.Ash), M.Of(S.Dust), M.Of(S.Mutations), M.Of(S.Burned), M.Of(S.Debts), M.Of(S.Rerolls), M.Of(S.WeaponMaxWave), M.Of(S.Early[0]), M.Of(S.Early[1]), M.Of(S.Early[2]), 100.0 * M.Of(S.Late), 100.0 * M.Of(S.Pile), 100.0 * M.Of(S.Skipped), M.Of(S.At[0]), M.Of(S.At[1]), M.Of(S.At[2]));
				if (Case == 3 || Case == 0)
				{
					std::vector<std::pair<double, std::string>> Rows;
					for (const auto& E : S.Seen) { const auto T = S.Taken.find(E.first); Rows.push_back({T == S.Taken.end() ? 0.0 : 100.0 * T->second / E.second, E.first + "(" + std::to_string(E.second) + ")"}); }
					std::sort(Rows.rbegin(), Rows.rend());
					std::printf("   prises %%:");
					for (const auto& Row : Rows) { std::printf(" %s %.0f", Row.second.c_str(), Row.first); }
					std::printf("\n   forge (achats, puissance boss %% / vague %%):");
					for (const auto& E : S.Forged)
					{
						const auto& Gain = S.Gain.at(E.first);
						std::printf(" %s(%d) %+.0f/%+.0f", E.first.c_str(), E.second, 100.0 * (std::exp(Gain.first / E.second) - 1.0), 100.0 * (std::exp(Gain.second / E.second) - 1.0));
					}
					std::printf("\n");
				}
			}
			BS_TRUE("un niveau calculé crédible", M.Of(S.Level) >= 12.0 && M.Of(S.Level) <= 30.0);
			BS_TRUE("le plafond de chaîne ne raccourcit jamais un boss", M.Of(S.BossS[2]) + 0.01 >= M.Of(S.UncappedS));
			Wave[Case][H] = M.Of(S.WaveS);
			Boss[Case][H] = M.Of(S.BossS[2]);
			if (Case == 0) { GoldBefore = M.Of(S.Gold); }
			else
			{
				BS_TRUE("il reste moins d'or qu'avant la forge d'Unreal", GoldBefore <= 0.0 || M.Of(S.Gold) < 0.75 * GoldBefore);
				// Durées voulues : reglages/arena_waves.json > modes.complete.targets
				BS_TRUE("le boss final tient sa durée voulue, pour chaque joueur", M.Of(S.BossS[2]) >= Goal("final_boss_min_s") && M.Of(S.BossS[2]) <= Goal("final_boss_max_s"));
				BS_TRUE("la partie tient sa durée voulue, pour chaque joueur", M.Of(S.Minutes) >= Goal("run_min_min") && M.Of(S.Minutes) <= Goal("run_max_min"));
				Total += M.Of(S.BossS[2]) / 12.0;
				for (int32 I = 0; I < 3; ++I)
				{
					Early[I][H] += M.Of(S.Early[I]) / 3.0;
					Stands[I] += M.Of(S.At[I]) / 3.0;
					if (S.At[I] > 0.0) { BS_TRUE("à toute distance, Sévère tient la durée voulue", M.Of(S.At[I]) >= Goal("final_boss_min_s") && M.Of(S.At[I]) <= Goal("final_boss_max_s")); }
				}
				// Le joueur lent n'est jamais noyé : ce qui reste d'une vague ne remplit pas l'arène, et toute la suivante apparaît
				BS_TRUE("les restes d'une vague ne prennent pas le quart de l'arène", M.Of(S.Pile) <= 0.25);
				BS_TRUE("une vague sur trois au plus s'arrête au chrono", M.Of(S.Late) <= 0.34);
				BS_TRUE("tous les ennemis apparaissent", M.Of(S.Skipped) <= 0.01);
				BS_TRUE("la cendre sert", M.Of(S.Ash) < 3.0 && M.Of(S.Burned) > 1.0);
				BS_TRUE("vite ou lentement, la foule est complète à la vague 20", M.Of(S.Crowd20) > 29.5);
			}
		}
	}
	// Quatre héros à égalité de jeu, moyenne des trois joueurs types : le plus lent met au plus 1,25 fois le temps du plus rapide (I4)
	double Waves[4] = {}, Finals[4] = {};
	for (int32 Of = 0; Of < 4; ++Of)
	{
		double W = 0.0, B = 0.0;
		int32 Seen = 0;
		for (const int32 Case : {1, 2, 3}) { if (Boss[Case][Of] > 0.0) { W += std::log(Wave[Case][Of]); B += std::log(Boss[Case][Of]); ++Seen; } }
		if (Seen == 0) { Finals[Of] = Waves[Of] = 0.0; if (Asked > 0) { BS_PASS; } }
		Waves[Of] = std::exp(W / Seen);
		Finals[Of] = std::exp(B / Seen);
	}
	const auto Spread = [](const double (&Of)[4]) { return FMath::Max(FMath::Max(Of[0], Of[1]), FMath::Max(Of[2], Of[3])) / FMath::Min(FMath::Min(Of[0], Of[1]), FMath::Min(Of[2], Of[3])); };
	if (Asked > 0) { std::printf("écart entre héros : vague %.2f, boss final %.2f\n", Spread(Waves), Spread(Finals)); }
	if (Asked > 0)
	{
		std::printf("boss final, moyenne de tous les joueurs %.0f s ; vagues 1, 5, 10 : écart %.2f %.2f %.2f ; Sévère à 3, 6, 8 m : %.0f %.0f %.0f s\n", Total, Spread(Early[0]), Spread(Early[1]), Spread(Early[2]), Stands[0], Stands[1], Stands[2]);
	}
	BS_TRUE("en moyenne, la durée voulue à 10 % près", FMath::Abs(Total / Goal("final_boss_s") - 1.0) <= 0.10);
	for (const auto& Of : Early) { BS_TRUE("dès les vagues 1, 5 et 10 : 1,3 au plus entre deux héros", Spread(Of) <= 1.3); }
	for (const double Alone : Stands)
	{
		double With[4] = {Finals[0], Finals[1], Alone, Finals[3]};
		BS_TRUE("Sévère à une seule distance : 1,3 au plus entre deux héros", Spread(With) <= 1.3);
	}
	BS_TRUE("vagues : 1,25 au plus entre deux héros", Spread(Waves) <= 1.25);
	BS_TRUE("boss final : 1,25 au plus entre deux héros", Spread(Finals) <= 1.25);
	BS_PASS;
}

#endif
