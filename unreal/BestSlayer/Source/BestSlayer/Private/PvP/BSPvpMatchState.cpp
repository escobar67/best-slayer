#include "PvP/BSPvpMatchState.h"

#include "PvP/BSDebordementSends.h"
#include "PvP/BSPvpEconomy.h"


float FBSPvpMatchState::WindowSum(TArray<FTimed>& List) const
{
	const float Now = Clock;
	List.RemoveAll([Now](const FTimed& E) { return Now - E.At >= 60.f; });
	float Total = 0.f;
	for (const FTimed& E : List)
	{
		Total += E.Amount;
	}
	return Total;
}

void FBSPvpMatchState::AddKill(EBSPvpTeam Team, float Xp, bool bElite, float AgeS)
{
	const float Gain = BSPvpEconomy::KillRancune(Xp, bElite, AgeS, Eco);
	Rancune[BSPvpTeams::Index(Team)] += Gain;
	Income[BSPvpTeams::Index(Team)].Add({Clock, Gain});
}

void FBSPvpMatchState::AddCleanWave(EBSPvpTeam Team, float KillSum, float ClearedAfterS)
{
	const float Gain = BSPvpEconomy::CleanWaveBonus(KillSum, ClearedAfterS, Eco);
	if (Gain > 0.f)
	{
		Rancune[BSPvpTeams::Index(Team)] += Gain;
		Income[BSPvpTeams::Index(Team)].Add({Clock, Gain});
	}
}

int32 FBSPvpMatchState::SendMonsters(const FString& Kind, int32 Wave) const
{
	bool bCurse = false;
	BSPvpFindNamed(Deb.CurseDurations, Kind, 0.f, &bCurse);
	if (bCurse || Kind == FString(TEXT("gift")))
	{
		return 0;
	}
	bool bCounted = false;
	BSPvpFindNamed(Eco.SendUnits, Kind, 1.f, &bCounted);
	return bCounted ? BSPvpEconomy::SendUnits(Kind, Wave, Eco) : 1;
}

EBSPvpRefusal FBSPvpMatchState::SendRefusal(EBSPvpTeam Team, const FString& Kind, float NowS, int32 Wave, int32 Room) const
{
	if (!BSPvpEconomy::SendUnlocked(Kind, NowS, Eco))
	{
		return EBSPvpRefusal::Locked;
	}
	const int32 Units = SendMonsters(Kind, Wave);
	const int32 Foe = BSPvpTeams::Index(BSDebordementRules::Other(Team));
	if (!BSPvpEconomy::SendAllowed(SendTimes[BSPvpTeams::Index(Team)], NowS, SentAlive[Foe] + Units, Eco))
	{
		return EBSPvpRefusal::Cap;
	}
	if (!BSPvpEconomy::SendFits(Units, Room))
	{
		return EBSPvpRefusal::Full;
	}
	if (Rancune[BSPvpTeams::Index(Team)] < static_cast<double>(BSPvpEconomy::SendPrice(Kind, Wave, Eco)))
	{
		return EBSPvpRefusal::Funds;
	}
	return EBSPvpRefusal::None;
}

FBSPvpSendResult FBSPvpMatchState::TrySend(EBSPvpTeam Team, const FString& Kind, float NowS, int32 Wave, int32 Room)
{
	Clock = NowS;
	FBSPvpSendResult Out;
	Out.Reason = SendRefusal(Team, Kind, NowS, Wave, Room);
	if (Out.Reason != EBSPvpRefusal::None)
	{
		return Out;
	}
	Out.bOk = true;
	Out.Price = BSPvpEconomy::SendPrice(Kind, Wave, Eco);
	Out.Units = SendMonsters(Kind, Wave);
	Out.Tier = Tier[BSPvpTeams::Index(Team)];
	Rancune[BSPvpTeams::Index(Team)] -= Out.Price;
	TArray<float>& Times = SendTimes[BSPvpTeams::Index(Team)];
	Times.RemoveAll([NowS](float At) { return NowS - At >= 60.f; });
	Times.Add(NowS);
	SentAlive[BSPvpTeams::Index(BSDebordementRules::Other(Team))] += Out.Units;
	return Out;
}

float FBSPvpMatchState::OnSentKilled(EBSPvpTeam Sender, float PriceShare, int32 SenderTier)
{
	ReleaseSent(Sender);
	const int32 Victim = BSPvpTeams::Index(BSDebordementRules::Other(Sender));
	const float Paid = BSPvpEconomy::Bounty(SenderTier, PriceShare, WindowSum(BountyPaid[Victim]), WindowSum(Income[Victim]), Eco);
	if (Paid > 0.f)
	{
		Rancune[Victim] += Paid;
		BountyPaid[Victim].Add({Clock, Paid});
	}
	return Paid;
}

void FBSPvpMatchState::ReleaseSent(EBSPvpTeam Sender)
{
	int32& Alive = SentAlive[BSPvpTeams::Index(BSDebordementRules::Other(Sender))];
	Alive = FMath::Max(Alive - 1, 0);
}

void FBSPvpMatchState::UpdateTiers(float CoreRouge, float CoreBleu, float LevelRouge, float LevelBleu)
{
	const float D = BSPvpEconomy::LeadIndex(CoreRouge, CoreBleu, LevelRouge, LevelBleu, Eco);
	Tier[0] = BSPvpEconomy::LeadTier(D, Tier[0], Eco);
	Tier[1] = BSPvpEconomy::LeadTier(-D, Tier[1], Eco);
}

FBSPvpPlayerSummary& FBSPvpMatchStats::Entry(int32 Slot)
{
	for (FBSPvpPlayerSummary& P : Players)
	{
		if (P.Slot == Slot)
		{
			return P;
		}
	}
	FBSPvpPlayerSummary& Added = Players.AddDefaulted_GetRef();
	Added.Slot = Slot;
	return Added;
}

void FBSPvpMatchStats::AddHeroDamage(int32 Slot, int32 Amount)
{
	if (Slot > 0 && Amount > 0)
	{
		Entry(Slot).HeroDamage += Amount;
	}
}

void FBSPvpMatchStats::AddFanalDamage(int32 Slot, float Amount)
{
	if (Slot > 0 && Amount > 0.f)
	{
		Entry(Slot).FanalDamage += Amount;
	}
}

void FBSPvpMatchStats::AddKo(int32 KillerSlot, int32 VictimSlot)
{
	if (VictimSlot > 0)
	{
		++Entry(VictimSlot).Deaths;
	}
	if (KillerSlot > 0 && KillerSlot != VictimSlot)
	{
		++Entry(KillerSlot).Kos;
	}
}

void FBSPvpMatchStats::AddSend(EBSPvpTeam InTeam, int32 Price)
{
	++Teams[BSPvpTeams::Index(InTeam)].Sends;
	Teams[BSPvpTeams::Index(InTeam)].Spent += FMath::Max(Price, 0);
}

void FBSPvpMatchStats::AddBoss(EBSPvpWinner InTeam)
{
	if (InTeam != EBSPvpWinner::Nul)
	{
		++Teams[InTeam == EBSPvpWinner::Rouge ? 0 : 1].Bosses;
	}
}

FBSPvpPlayerSummary FBSPvpMatchStats::Player(int32 Slot) const
{
	for (const FBSPvpPlayerSummary& P : Players)
	{
		if (P.Slot == Slot)
		{
			return P;
		}
	}
	FBSPvpPlayerSummary Blank;
	Blank.Slot = Slot;
	return Blank;
}

bool FBSPvpMatchStats::IsBlank() const
{
	return Players.IsEmpty() && Teams[0].Sends + Teams[1].Sends + Teams[0].Bosses + Teams[1].Bosses == 0;
}
