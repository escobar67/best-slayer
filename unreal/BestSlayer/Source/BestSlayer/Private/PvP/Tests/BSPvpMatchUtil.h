#pragma once

// Partie de Débordement jouée par les tests, sur les vraies données du jeu.

#include "../../Tests/BSWaveTestData.h"
#include "BSPvpTestData.h"
#include "PvP/BSPvpMatch.h"

namespace BSPvpMatchUtil
{
	constexpr float Dt = 1.f / 60.f;

	inline FBSPvpMatchSetup Setup(float Offset = 0.f, bool bAuto = false)
	{
		FBSPvpMatchSetup S;
		S.Debordement = BSPvpTestData::Debordement();
		S.Economy = BSPvpTestData::Economy();
		S.Combat = BSPvpTestData::Combat();
		S.Match = BSPvpTestData::Match();
		S.Waves = BSWaveTestData::Tables(TEXT("normal"), TEXT("debordement"), false, TEXT("debordement"));
		S.Half = BSPvpTestData::Half();
		S.Seed = 77;
		S.ClockOffsetS = Offset;
		S.bAutoSend[1] = bAuto;
		return S;
	}

	inline FBSPvpHero Hero(int32 Slot, const FVector2D& At, bool bBot = false)
	{
		FBSPvpHero H;
		H.Slot = Slot;
		H.Team = BSPvpTeams::ForSlot(Slot);
		H.At = At;
		H.bBot = bBot;
		return H;
	}

	/** Partie avec un héros par équipe devant son Fanal, sauf placement contraire. */
	struct FWorld
	{
		FBSPvpMatch Match;
		TArray<FBSPvpHero> Heroes;
		BSWaveTestData::FGround Ground;
		TArray<FBSPvpEvent> Log;

		explicit FWorld(const FBSPvpMatchSetup& S) : Match(S)
		{
			Heroes.Add(Hero(1, FVector2D(-25.0, 0.0)));
			Heroes.Add(Hero(2, FVector2D(25.0, 0.0), true));
		}
		void Run(float Seconds)
		{
			const int32 N = FMath::RoundToInt(Seconds * 60.f);
			for (int32 i = 0; i < N && !Match.IsFinished(); ++i)
			{
				Match.SetHeroes(Heroes);
				Match.Step(Dt, Ground, TArray<FVector2D>());
				for (const FBSPvpEvent& E : Match.TakeEvents())
				{
					if (E.Type == EBSPvpEventType::ReturnHero)
					{
						for (FBSPvpHero& H : Heroes) { if (H.Slot == E.Slot) { H.At = E.At; } }
					}
					Log.Add(E);
				}
			}
		}
		void Flush() { for (const FBSPvpEvent& E : Match.TakeEvents()) { Log.Add(E); } }
		int32 Count(EBSPvpEventType Type) const
		{
			int32 N = 0;
			for (const FBSPvpEvent& E : Log) { if (E.Type == Type) { ++N; } }
			return N;
		}
		const FBSPvpEvent* Last(EBSPvpEventType Type) const
		{
			const FBSPvpEvent* Out = nullptr;
			for (const FBSPvpEvent& E : Log) { if (E.Type == Type) { Out = &E; } }
			return Out;
		}
		/** Tue les monstres natifs de la moitié, par le héros de l'équipe. */
		void Clear(EBSPvpTeam Zone, int32 Slot)
		{
			const TArray<FBSPvpMonster> List = Match.Monsters();
			for (const FBSPvpMonster& M : List) { if (M.Zone == Zone) { Match.OnMonsterKilled(M.Id, Slot); } }
		}
	};
}
