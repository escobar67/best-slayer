#include "PvP/BSPvpForgeSeat.h"

namespace BSPvpForgeSeatImpl
{
	/** Empreinte de la bourse : sans signe, elle déborde sans danger. */
	uint64 Mark(const FBSWallet& Purse)
	{
		uint64 Sum = 1;
		for (const FBSResourceAmount& A : Purse.Snapshot().Amounts) { Sum = Sum * 10007u + static_cast<uint64>(FMath::Max(A.Amount, 0)); }
		return Sum;
	}
}

FBSPvpForgeSeat::FBSPvpForgeSeat(int32 InSlot, bool bInAuto, FBSForgeSession& InSession, const FBSPvpForgeConfig& InCfg)
	: Slot(InSlot), bAuto(bInAuto), Cfg(InCfg), Session(InSession)
{
	Session.SetBasic(true); // une manche est trop courte pour le Brasier, la dette et les mutations de héros
	BotIn = Cfg.BotEveryS * (1.f + 0.25f * static_cast<float>(Slot)); // jamais tous au même pas
}

void FBSPvpForgeSeat::See(const FBSPvpForgeSeen& Now)
{
	const float Since = Seen.SinceHurtS;
	Seen = Now;
	Seen.SinceHurtS = Since;
}

FBSForgeSheet FBSPvpForgeSeat::Look(const FHand& Hand)
{
	return Session.Build(Access(), Hand.Stats, Hand.Purse, Hand.Craft);
}

FBSPvpForgeSeat::FNews FBSPvpForgeSeat::Follow(const FHand& Hand)
{
	FNews Out;
	if (Noted != Hand.Picked.Num())
	{
		Noted = Hand.Picked.Num();
		Session.NoteAll(Hand.Picked);
		const TArray<FString>& All = Session.GetItems().Transformations();
		for (; Formed < All.Num(); ++Formed)
		{
			if (const FBSTransformationDef* Def = Session.GetData().Items.Transformations.Find(All[Formed])) { Out.Forms.Add(*Def); }
			Out.bStats = true;
		}
		Look(Hand); // les renforts proposés pour un objet neuf se tirent une fois, ici
		++Stamped;
	}
	if (Stats != &Hand.Stats)
	{
		// Héros recréé : ce qu'il avait forgé lui est rendu sans rien repayer
		Out.bStats |= Stats != nullptr;
		Stats = &Hand.Stats;
		++Stamped;
	}
	if (Out.bStats) { Session.Reattach(Hand.Stats); }
	const uint64 Now = BSPvpForgeSeatImpl::Mark(Hand.Purse);
	if (PurseMark != Now)
	{
		PurseMark = Now;
		++Stamped;
	}
	return Out;
}

FBSForgeAnswer FBSPvpForgeSeat::Ask(const FString& Request, const FHand& Hand, IBSForgeTill& Till)
{
	const FBSForgeAnswer Answer = Session.Ask(Request, Access(), Hand.Stats, Till);
	if (Answer.bOk) { ++Stamped; }
	return Answer;
}

FString FBSPvpForgeSeat::BotWant(float Dt, const FHand& Hand)
{
	BotIn -= Dt;
	if (!bAuto || BotIn > 0.f || !Access().IsOpen())
	{
		return FString();
	}
	BotIn = Cfg.BotEveryS;
	return BSPvpForgeRules::NextBuy(Look(Hand));
}

bool FBSPvpForgeSeat::HasOffer(const FHand& Hand)
{
	FBSPvpForgeSeen Calm = Seen;
	Calm.SinceHurtS = Cfg.CalmS;
	const FBSForgeAccess Then = BSPvpForgeRules::Access(Calm, Cfg);
	return Then.IsOpen() && Session.CanAffordSomething(Then, Hand.Stats, Hand.Purse);
}
