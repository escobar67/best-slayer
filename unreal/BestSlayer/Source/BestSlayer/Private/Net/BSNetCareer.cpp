#include "Net/BSNetCareer.h"

#include "Core/BSSaveJson.h"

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
	return M.ToRun();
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
