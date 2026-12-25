#pragma once

// Banc commun des tests du bestiaire (cloud seulement) : données réglées pour Unreal et corps qui obéit à son cerveau.

#include "BSBestiaryFixture.h"
#include "Enemies/BSBestiaryBrains.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWaveTables.h"
#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <type_traits>

namespace BSBestiaryTest
{
	constexpr float Dt = 1.f / 60.f;
	/** Marche du Fantassin (heroes/fantassin.json > stats.move_speed), cm/s. */
	constexpr double HeroWalk = 700.0;

	template <size_t N>
	FBSFlatJson Read(const BSBestiaryFixture::FEntry (&From)[N])
	{
		FBSFlatJson Out;
		for (const BSBestiaryFixture::FEntry& E : From)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return Out;
	}
	inline const FBSFlatJson& Foes(bool bTuned = true)
	{
		static const FBSFlatJson Before = Read(BSBestiaryFixture::enemiesBefore), After = Read(BSBestiaryFixture::enemiesAfter);
		return bTuned ? After : Before;
	}
	inline const FBSFlatJson& WavesJson(bool bTuned = true)
	{
		static const FBSFlatJson Before = Read(BSBestiaryFixture::arena_wavesBefore), After = Read(BSBestiaryFixture::arena_wavesAfter);
		return bTuned ? After : Before;
	}
	inline const FBSFlatJson& Maps()
	{
		static const FBSFlatJson All = Read(BSBestiaryFixture::arena_mapsAfter);
		return All;
	}
	struct FGet
	{
		std::string Type;
		float operator()(const TCHAR* Key, float Default) const { return Foes().NumberOr((std::string("types.") + Type + "." + Key).c_str(), Default); }
	};

	class FDice final : public IBSEnemyDice
	{
	public:
		explicit FDice(unsigned Seed = 7) : Rng(Seed) {}
		virtual float Range(float Lo, float Hi) override { return Lo + (Hi - Lo) * static_cast<float>(Rng() % 10001) / 10000.f; }
		virtual bool Chance(float P) override { return Range(0.f, 1.f) < P; }
	private:
		std::mt19937 Rng;
	};

	inline bool Inside(const TArray<FBSAttackZone>& Zones, const FVector& P)
	{
		for (const FBSAttackZone& Z : Zones) { if (Z.Contains(P)) { return true; } }
		return false;
	}

	/** Un corps qui obéit à son cerveau, contre un héros posé où le test le veut. */
	template <typename FBrain>
	struct FBody
	{
		FBrain Brain;
		FDice Dice{7};
		EBSEnemyPhase Phase = EBSEnemyPhase::Move;
		float PhaseTime = 0.f;
		int32 Ticks = 0;
		float Speed = 340.f;
		FVector At = FVector::ZeroVector;
		FVector Forward = FVector(1, 0, 0);
		FVector Hero = FVector(300, 0, 0);
		bool bAllies = false;
		std::vector<EBSBestiaryAttack> Struck;
		TArray<FBSAttackZone> StruckAt;
		float LastWindup = 0.f;

		bool Step()
		{
			++Ticks;
			PhaseTime += Dt;
			if constexpr (std::is_same_v<FBrain, FBSArpenteurBrain>) { Brain.Age(Dt); }
			FBSEnemySense S;
			S.Phase = Phase;
			S.PhaseTime = PhaseTime;
			S.bHasTarget = true;
			S.Position = At;
			S.HeroPos = Hero;
			S.ToTarget = Hero - At;
			S.Forward = Forward;
			S.MoveSpeed = Speed;
			S.bHasAllies = bAllies;
			S.bDecisionTick = Ticks % 3 == 0;
			const FBSEnemyIntent I = Brain.Step(S, Dt, Dice);
			At = At + I.Velocity * static_cast<double>(Dt);
			if (!I.FaceDir.IsNearlyZero()) { Forward = I.FaceDir.GetSafeNormal2D(); }
			if (I.Enters(EBSEnemyPhase::Windup)) { LastWindup = I.WindupDuration; }
			const bool bHit = I.Action == EBSEnemyAction::StrikeZones;
			if (bHit)
			{
				Struck.push_back(Brain.GetAttack());
				StruckAt = Brain.Zones(At, Forward);
			}
			for (int32 N = 0; N < I.NumPhases; ++N)
			{
				BS_TRUE("phase permise", BSEnemyRules::CanTransition(Phase, I.Phases[N]));
				Phase = I.Phases[N];
				PhaseTime = 0.f;
			}
			return bHit;
		}
		void Run(float Seconds) { for (int32 i = 0; i < FMath::RoundToInt(Seconds * 60.f); ++i) { Step(); } }
		bool RunUntilStrike(float Seconds)
		{
			for (int32 i = 0; i < FMath::RoundToInt(Seconds * 60.f); ++i) { if (Step()) { return true; } }
			return false;
		}
	};

	inline FBody<FBSArpenteurBrain> Arpenteur()
	{
		FBody<FBSArpenteurBrain> B;
		B.Brain.T = FBSArpenteurTuning::FromData(FGet{"arpenteur"});
		B.Brain.Begin(B.Dice);
		B.Hero = FVector(800, 0, 0);
		return B;
	}
	inline FBody<FBSBourdonBrain> Bourdon()
	{
		FBody<FBSBourdonBrain> B;
		B.Brain.T = FBSBourdonTuning::FromData(FGet{"bourdon"});
		B.Hero = FVector(200, 0, 0);
		return B;
	}
	inline FBody<FBSGlaneurBrain> Glaneur()
	{
		FBody<FBSGlaneurBrain> B;
		B.Brain.T = FBSGlaneurTuning::FromData(FGet{"glaneur"});
		return B;
	}

	inline bool Tables(uint64 Seed, FBSWaveTables& Out, bool bTuned = true, const TCHAR* Difficulty = TEXT("normal"), const TCHAR* Mode = TEXT("complete"))
	{
		FBSWaveSelection Pick;
		Pick.Mode = Mode;
		Pick.Difficulty = Difficulty;
		Pick.Map = TEXT("fonderie");
		Pick.Seed = Seed;
		TArray<FString> Errors;
		return FBSWaveTables::Build(WavesJson(bTuned), Foes(bTuned), Maps(), Pick, Out, Errors);
	}
	inline int32 UnlockOf(const FBSWaveTables& T, const TCHAR* Id) { return static_cast<int32>(FBSWaveTables::ValueOf(T.TypeUnlock, Id, 0.0)); }
	const TCHAR* const NewIds[] = {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};

	/** Un geste reçu par la cloche. */
	inline FBSBellBlow Blow(uint32 Who = 1, EBSBellGesture Gesture = EBSBellGesture::Swing, float Share = 0.f)
	{
		FBSBellBlow Out;
		Out.Hero = Who;
		Out.Gesture = Gesture;
		Out.Share = Share;
		return Out;
	}
	/** Vrais PV d'un Bourdon de cette vague (seul, normal). */
	inline float BellHealth(int32 Wave)
	{
		FBSWaveTables T;
		return Tables(5, T) ? static_cast<float>(BSWaveCompose::HealthMultiplier(Wave, T)) * Foes().NumberOr("types.bourdon.health", 0.f) : 0.f;
	}
	/**
	 * Vraie puissance soutenue d'un héros à cette vague (production/audit : vagues 1, 10 et 20), entre deux points : progression régulière.
	 * 0 Fantassin, 1 Sévère, 2 Demain-9, 3 Brèche.
	 */
	inline float HeroDps(int32 Hero, int32 Wave)
	{
		static const float At[4][3] = {{89.f, 631.f, 1227.f}, {70.f, 508.f, 1149.f}, {116.f, 504.f, 931.f}, {68.f, 364.f, 719.f}};
		const bool bLate = Wave > 10;
		const float K = bLate ? static_cast<float>(Wave - 10) / 10.f : static_cast<float>(Wave - 1) / 9.f;
		const float A = At[Hero][bLate ? 1 : 0], B = At[Hero][bLate ? 2 : 1];
		return A * FMath::Pow(B / A, K);
	}
}
