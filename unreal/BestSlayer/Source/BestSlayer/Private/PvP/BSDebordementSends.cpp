#include "PvP/BSDebordementSends.h"

namespace BSDebordementSendsImpl
{
	/** posmod de Godot : reste toujours positif. */
	int32 PosMod(int32 A, int32 B)
	{
		const int32 R = A % B;
		return R < 0 ? R + B : R;
	}
}

bool BSDebordementSends::SendIsMiniboss(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	const FBSPvpSendSpec* Spec = Cfg.FindSend(Kind);
	return Spec && Spec->bMiniboss;
}

float BSDebordementSends::SendArriveDelay(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	const FBSPvpSendSpec* Spec = Cfg.FindSend(Kind);
	return Spec ? Spec->ArriveDelayS : -1.f;
}

TArray<FBSPvpSendEntry> BSDebordementSends::SendEntries(const FString& Kind, int32 Units, const FBSDebordementConfig& Cfg, const FString& Affix)
{
	TArray<FBSPvpSendEntry> Out;
	const FBSPvpSendSpec* Spec = Cfg.FindSend(Kind);
	if (!Spec)
	{
		return Out;
	}
	if (Spec->bMiniboss)
	{
		FBSPvpSendEntry& E = Out.AddDefaulted_GetRef();
		E.Type = Spec->bHasType ? Spec->Type : FString(TEXT("fissureur"));
		E.bElite = true;
		E.Affix = Spec->Affix;
		E.Affix2 = Spec->Affix2;
		E.bMiniboss = true;
		E.MinibossHp = Spec->HpMult;
		E.MinibossScale = Spec->ScaleMult;
		E.MarkerTime = Spec->ArriveDelayS;
		E.bNoPool = true;
		return Out;
	}
	const FString Type = Spec->bHasType ? Spec->Type : FString(TEXT("faucheur"));
	if (Spec->bElite)
	{
		FBSPvpSendEntry& E = Out.AddDefaulted_GetRef();
		E.Type = Type;
		E.bElite = true;
		E.Affix = Spec->Affixes.Contains(Affix) ? Affix : (Spec->Affixes.Num() > 0 ? Spec->Affixes[0] : FString());
		return Out;
	}
	for (int32 I = 0; I < FMath::Max(Units, 1); ++I)
	{
		FBSPvpSendEntry& E = Out.AddDefaulted_GetRef();
		E.Type = Type;
	}
	return Out;
}

float BSDebordementSends::SendCooldownS(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	const float Common = Cfg.TrollCooldownS;
	if (SendIsMiniboss(Kind, Cfg))
	{
		return FMath::Max(Common, Cfg.bHasMinibossCooldown ? Cfg.MinibossCooldownS : Common);
	}
	return Common;
}

float BSDebordementSends::SendReadyIn(const FString& Kind, float Now, float LastAny, float LastKind, const FBSDebordementConfig& Cfg)
{
	const float Common = Cfg.TrollCooldownS - (Now - LastAny);
	// seul le mini-boss a une recharge propre
	const float Own = SendIsMiniboss(Kind, Cfg) ? SendCooldownS(Kind, Cfg) - (Now - LastKind) : 0.f;
	return FMath::Max(FMath::Max(Common, Own), 0.f);
}

TArray<FString> BSDebordementSends::SendAffixes(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	const FBSPvpSendSpec* Spec = Cfg.FindSend(Kind);
	if (!Spec || !Spec->bElite)
	{
		return TArray<FString>();
	}
	return Spec->Affixes;
}

FString BSDebordementSends::SendAffix(const FString& Kind, const FString& Affix, const FBSDebordementConfig& Cfg)
{
	const TArray<FString> Allowed = SendAffixes(Kind, Cfg);
	if (Allowed.Num() == 0)
	{
		return FString();
	}
	return Allowed.Contains(Affix) ? Affix : Allowed[0];
}

bool BSDebordementSends::SendNeedsConfirm(float Price, int32 TeamSize, const FBSDebordementConfig& Cfg)
{
	return TeamSize >= 2 && Price > Cfg.ConfirmAboveRancune;
}

bool BSDebordementSends::ConfirmOpen(float AskedAt, float Now, const FBSDebordementConfig& Cfg)
{
	return Now - AskedAt < Cfg.ConfirmWindowS;
}

EBSPvpSendNature BSDebordementSends::SendNature(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	bool bCurse = false;
	BSPvpFindNamed(Cfg.CurseDurations, Kind, 0.f, &bCurse);
	if (bCurse)
	{
		return EBSPvpSendNature::Curse;
	}
	if (Kind == FString(TEXT("gift")) && Cfg.bHasGift)
	{
		return EBSPvpSendNature::Gift;
	}
	return Cfg.FindSend(Kind) ? EBSPvpSendNature::Monsters : EBSPvpSendNature::Unknown;
}

float BSDebordementSends::CurseDuration(const FString& Kind, const FBSDebordementConfig& Cfg)
{
	return BSPvpFindNamed(Cfg.CurseDurations, Kind, 0.f);
}

FBSPvpGiftOutcome BSDebordementSends::GiftOutcome(float Roll, float AvgLevel, const FBSDebordementConfig& Cfg)
{
	FBSPvpGiftOutcome Out;
	if (Roll < Cfg.GiftGoldChance)
	{
		const double Gold = static_cast<double>(Cfg.GiftGoldPerLevel) * FMath::Max(AvgLevel, 1.f);
		Out.bGold = true;
		Out.Gold = FMath::Max(1, static_cast<int32>(Gold + 0.5));
		return Out;
	}
	Out.Petards = FMath::Max(1, Cfg.GiftPetards);
	return Out;
}

FVector2D BSDebordementSends::GiftDrop(EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half)
{
	const TArray<float>& Lanes = Cfg.GiftDropLanesZ;
	const float Z = Lanes.Num() > 0 ? Lanes[BSDebordementSendsImpl::PosMod(SendIndex, Lanes.Num())] : 0.f;
	return BSDebordementRules::Fold(FVector2D(Cfg.GiftDropX * BSDebordementRules::Side(Target), Z), Target, Cfg, Half);
}

FVector2D BSDebordementSends::SendArrival(EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half)
{
	const float Edge = Cfg.SendsArriveEdge;
	static const float Lanes[5] = {0.f, 0.5f, -0.5f, 0.25f, -0.25f};
	const double Reach = static_cast<double>(Half) - Edge;
	const double Z = Lanes[BSDebordementSendsImpl::PosMod(SendIndex, 5)] * Reach * 1.6;
	const FVector2D Raw(Reach * BSDebordementRules::Side(Target), FMath::Clamp(Z, -Reach, Reach));
	return BSDebordementRules::Fold(Raw, Target, Cfg, Half);
}

FVector2D BSDebordementSends::SendArrivalFor(const FString& Kind, EBSPvpTeam Target, int32 SendIndex, const FBSDebordementConfig& Cfg, float Half)
{
	FVector2D Pos = SendArrival(Target, SendIndex, Cfg, Half);
	const FBSPvpSendSpec* Spec = Cfg.FindSend(Kind);
	const float Inset = Spec ? Spec->ArriveInsetM : 0.f;
	if (Inset > 0.f)
	{
		Pos.X -= BSDebordementRules::Side(Target) * Inset;
		Pos = BSDebordementRules::Fold(Pos, Target, Cfg, Half);
	}
	return ClearOfFanal(Pos, Target, Cfg, Half);
}

FVector2D BSDebordementSends::ClearOfFanal(const FVector2D& Ground, EBSPvpTeam Target, const FBSDebordementConfig& Cfg, float Half)
{
	const double Need = BSDebordementRules::FanalReach(Cfg) + Cfg.SendsSpread + Cfg.SendsFanalClearM;
	const FVector2D Fanal = BSDebordementRules::FanalPos(Target, Cfg);
	const double Dz = FMath::Abs(Ground.Y - Fanal.Y);
	if (FVector2D(Ground.X - Fanal.X, Dz).Size() >= Need)
	{
		return Ground;
	}
	FVector2D Pos = Ground;
	Pos.X = Fanal.X - BSDebordementRules::Side(Target) * FMath::Sqrt(static_cast<float>(FMath::Max(Need * Need - Dz * Dz, 0.0)));
	return BSDebordementRules::Fold(Pos, Target, Cfg, Half);
}

bool FBSFanalHitLimiter::Admit(int32 Key, float T, int32 PerS)
{
	FAttacker* Found = nullptr;
	for (FAttacker& A : Attackers)
	{
		if (A.Key == Key)
		{
			Found = &A;
			break;
		}
	}
	if (!Found)
	{
		Found = &Attackers.AddDefaulted_GetRef();
		Found->Key = Key;
	}
	Found->Times.RemoveAll([T](float X) { return !(T - X < 1.f); });
	if (Found->Times.Num() >= PerS)
	{
		return false;
	}
	Found->Times.Add(T);
	return true;
}
