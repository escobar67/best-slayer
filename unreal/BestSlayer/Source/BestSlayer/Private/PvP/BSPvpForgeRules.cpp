#include "PvP/BSPvpForgeRules.h"

#include "Core/BSSaveJson.h"

#include <algorithm>

FBSPvpForgeConfig FBSPvpForgeConfig::Load(const FBSFlatJson& Json)
{
	FBSPvpForgeConfig C;
	C.CalmS = Json.NumberOr(TEXT("calm_s"), C.CalmS);
	C.BotEveryS = Json.NumberOr(TEXT("bot_every_s"), C.BotEveryS);
	C.LookEveryS = Json.NumberOr(TEXT("look_every_s"), C.LookEveryS);
	C.AgainS = Json.NumberOr(TEXT("again_s"), C.AgainS);
	C.ChimeEveryS = Json.NumberOr(TEXT("chime_every_s"), C.ChimeEveryS);
	return C;
}

bool FBSPvpWavePay::Close(EBSPvpTeam Team, int32 Wave)
{
	int32& Last = Paid[BSPvpTeams::Index(Team)];
	if (Wave <= Last)
	{
		return false;
	}
	Last = Wave;
	return true;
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

const TArray<const TCHAR*>& BSPvpForgeRules::HeroActions()
{
	static const TArray<const TCHAR*> All = {TEXT("move_forward"), TEXT("move_back"), TEXT("move_left"), TEXT("move_right"), TEXT("jump"),
		TEXT("dash"), TEXT("attack"), TEXT("skill"), TEXT("ultimate"), TEXT("lock_target"), TEXT("target_prev"), TEXT("target_next"), TEXT("look_left"), TEXT("look_right"), TEXT("look_up"), TEXT("look_down")};
	return All;
}

bool BSPvpForgeRules::IsHeroKey(const std::string& Key, const std::vector<FBSMappedKey>& Mapped)
{
	const std::string Twin = BSSettingsModel::TwinOf(Key);
	for (const FBSMappedKey& Line : Mapped)
	{
		if (Line.Key.empty() || (Line.Key != Key && Line.Key != Twin)) { continue; }
		if (Line.Action == "move" || Line.Action == "look") { return true; }
		for (const TCHAR* Id : HeroActions())
		{
			if (Line.Action == BSSaveJson::ToUtf8(Id)) { return true; }
		}
	}
	return false;
}

std::string BSPvpForgeRules::AcceptKey(const std::vector<FBSMappedKey>& Mapped)
{
	for (const char* Key : {"Enter", "BackSpace", "Insert", "End"})
	{
		// Toute action compte ici, pas seulement celles du héros : la touche de secours ne doit rien faire d'autre
		if (std::none_of(Mapped.begin(), Mapped.end(), [Key](const FBSMappedKey& Line) { return Line.Key == Key; })) { return Key; }
	}
	return std::string();
}

TArray<FBSResourceAmount> BSPvpForgeRules::Useful(const TArray<FBSResourceAmount>& Gains)
{
	TArray<FBSResourceAmount> Out;
	for (const FBSResourceAmount& G : Gains)
	{
		if (G.Id == TEXT("gold") || G.Id == TEXT("ferrite") || G.Id == TEXT("bones") || G.Id == TEXT("sap")) { Out.Add(G); }
	}
	return Out;
}
