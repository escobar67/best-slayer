#include "PvP/BSPvpForgeRules.h"

FBSPvpForgeConfig FBSPvpForgeConfig::Load(const FBSFlatJson& Json)
{
	FBSPvpForgeConfig C;
	C.CalmS = Json.NumberOr(TEXT("calm_s"), C.CalmS);
	C.BotEveryS = Json.NumberOr(TEXT("bot_every_s"), C.BotEveryS);
	return C;
}

FBSForgeAccess BSPvpForgeRules::Access(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg)
{
	FBSForgeAccess A;
	A.bForgeInMatch = Seen.bRunning;
	A.bMatchOver = Seen.bOver;
	A.bBetweenWaves = Seen.bHome && Seen.SinceHurtS >= Cfg.CalmS;
	A.bHeroAlive = Seen.bAlive;
	A.bSolo = false; // rien ne s'arrête : une réserve de cartes n'empêche pas de forger
	return A;
}

FString BSPvpForgeRules::WhyClosed(const FBSPvpForgeSeen& Seen, const FBSPvpForgeConfig& Cfg)
{
	if (!Seen.bRunning || Seen.bOver || !Seen.bAlive) { return FString(); }
	if (!Seen.bHome) { return TEXT("pvp.forge.away"); }
	return Seen.SinceHurtS < Cfg.CalmS ? FString(TEXT("pvp.forge.hurt")) : FString();
}

FString BSPvpForgeRules::NextBuy(const FBSForgeSheet& Sheet)
{
	for (const FBSForgeSheetRow& Row : Sheet.Rows)
	{
		if (Row.Kind == EBSForgeRowKind::Mutation && Row.CanBuy()) { return Row.Action; }
	}
	for (const FBSForgeSheetItem& Item : Sheet.Items)
	{
		for (const FBSForgeSheetRow& Row : Item.Rows)
		{
			if (Row.CanBuy()) { return Item.Id + TEXT("|") + Row.Action; }
		}
	}
	const FBSForgeSheetRow* Best = nullptr;
	for (const FBSForgeSheetRow& Row : Sheet.Rows)
	{
		if (Row.Kind == EBSForgeRowKind::Track && Row.CanBuy() && (!Best || Row.Rank > Best->Rank)) { Best = &Row; }
	}
	return Best ? Best->Action : FString();
}
