#include "Net/BSNetCareer.h"

#include "Core/BSSaveJson.h"

namespace BSNetCareerDetail
{
	/** Numéros envoyés sur le réseau : ajouter à la fin de chaque groupe, et changer FBSNetBuild::ProtocolVersion. */
	const char* const Foes[] = {"faucheur", "tireur", "tank", "petard", "fissureur", "soigneur", "volant", "arpenteur", "bourdon", "glaneur",
		"contremaitre", "mere_crachat", "grand_recycleur", "astrarique"};
	constexpr int32 FoeCount = static_cast<int32>(sizeof(Foes) / sizeof(Foes[0]));
}

FBSSaveValue FBSNetCareer::RunOf(const FBSNetRun& Run, const FString& HeroId)
{
	FBSMatchMeasures M;
	M.Hero = BSSaveJson::ToUtf8(HeroId);
	M.Duration = static_cast<double>(Run.DurationS);
	M.Kills = Run.Kills;
	M.Level = Run.Level;
	M.DamageDealt = Run.Damage;
	M.Wave = Run.Wave;
	M.MaxStreak = Run.MaxStreak;
	M.BossesKilled = Run.BossesKilled;
	M.BestBossTime = static_cast<double>(Run.BestBossS);
	M.RespawnsUsed = Run.RespawnsUsed;
	M.Stamps = Run.Stamps;
	M.Killer = Run.Killer == DuelMark ? "duel" : NameOf(Run.Killer);
	for (int32 Bit = 0; Bit < 8; ++Bit)
	{
		const std::string Name = (Run.Bosses >> Bit) & 1 ? NameOf(FirstBoss + Bit) : std::string();
		if (!Name.empty()) { M.Bosses += (M.Bosses.empty() ? "" : ",") + Name; }
	}
	return M.ToRun();
}

std::string FBSNetCareer::NameOf(int32 Code)
{
	return Code > 0 && Code <= BSNetCareerDetail::FoeCount ? BSNetCareerDetail::Foes[Code - 1] : std::string();
}

int32 FBSNetCareer::CodeOf(const FString& Foe)
{
	const std::string Wanted = BSSaveJson::ToUtf8(Foe);
	for (int32 I = 0; I < BSNetCareerDetail::FoeCount; ++I)
	{
		if (Wanted == BSNetCareerDetail::Foes[I]) { return I + 1; }
	}
	return 0;
}

int32 FBSNetCareer::MaskOf(const TArray<FString>& BossIds)
{
	int32 Out = 0;
	for (const FString& BossId : BossIds)
	{
		const int32 Code = CodeOf(BossId);
		if (Code >= FirstBoss) { Out |= 1 << (Code - FirstBoss); }
	}
	return Out;
}

void FBSNetCareer::Begin(FBSProfileStore& Store, const FString& RunId, const FString& HeroId)
{
	if (RunId.IsEmpty() || (bOpen && Id == RunId))
	{
		return;
	}
	Id = RunId;
	Hero = HeroId;
	bOpen = true;
	NotedWave = NotedBosses = -1;
	Store.ResumeMulti(BSSaveJson::ToUtf8(RunId));
}

void FBSNetCareer::Note(FBSProfileStore& Store, const FBSNetRun& Run)
{
	if (!bOpen || Run.Wave <= 0 || (Run.Wave == NotedWave && Run.BossesKilled == NotedBosses))
	{
		return;
	}
	if (!Store.NoteMulti(RunOf(Run, Hero)))
	{
		return; // fichier tenu un instant par un autre programme : l'état suivant réessaie
	}
	NotedWave = Run.Wave;
	NotedBosses = Run.BossesKilled;
}

bool FBSNetCareer::Finish(FBSProfileStore& Store, EBSMatchResult Result, const FBSNetRun& Run)
{
	if (!bOpen)
	{
		return false;
	}
	bOpen = false;
	return Store.RecordMulti(Result, RunOf(Run, Hero)).bValid;
}
