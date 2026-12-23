#include "Core/BSProfileStore.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BSProfileStoreDetail
{
	const char* const ProfileFile = "profile.json";
	/** Ancien profil, le temps du remplacement ; devient le premier secours. */
	const char* const PreviousFile = "profile.json.prev";
	const char* const SuspendFile = "suspend.json";
	const char* const MarkerFile = "match_in_progress.json";
	const char* const MultiFile = "multi_run.json";
	const char* const LockFile = "profile.lock";
	const char* const SoloMode = "arena_solo";

	std::string Backup(int32 K) { return std::string(ProfileFile) + ".bak" + std::to_string(K); }

	void Default(FBSSaveValue& V, const char* Key, const FBSSaveValue& D)
	{
		if (!V.Has(Key))
		{
			V.Set(Key, D);
		}
	}

	void Raise(FBSSaveValue& V, const char* Key, int64 Plus) { V.Set(Key, V[Key].AsInt() + Plus); }

	int32 Int(const FBSSaveValue& V) { return static_cast<int32>(std::clamp<int64>(V.AsInt(), -2147483647LL, 2147483647LL)); }

	/** Arrondi au dixième, comme snappedf(x, 0.1). */
	double Tenth(double V) { return std::floor(V / 0.1 + 0.5) * 0.1; }

	/** Meilleur temps : la plus petite durée d'une victoire. */
	void Best(FBSSaveValue& V, double Duration)
	{
		const double Before = V["best_time"].AsDouble();
		if (Before <= 0.0 || Duration < Before)
		{
			V.Set("best_time", Duration);
		}
	}
}

// --- Données ---------------------------------------------------------------------------------------------------------

FBSProfileConfig FBSProfileConfig::FromData(const FBSSaveValue& Progression, const FBSSaveValue& InMeta, const FBSSaveValue& ArenaWaves)
{
	FBSProfileConfig Out;
	Out.Meta = InMeta.IsObject() ? InMeta : FBSSaveValue::Object();
	Out.BackupCount = static_cast<int32>(std::clamp<int64>(Progression["profile"]["backup_count"].AsInt(3), 1, 9));
	Out.HistorySize = static_cast<int32>(std::clamp<int64>(Progression["profile"]["history_size"].AsInt(20), 1, 200));
	// Bornes de meta.json, resserrées par les règles du jeu : vague finale, nombre de boss, niveau maximal
	FBSSaveValue Limits = InMeta["run_limits"].IsObject() ? InMeta["run_limits"] : FBSSaveValue::Object();
	const FBSSaveValue& Modes = ArenaWaves["modes"];
	int64 Waves = 0;
	int64 Bosses = 0;
	for (int32 I = 0; I < Modes.Num(); ++I)
	{
		const FBSSaveValue& Mode = Modes.At(I);
		if (Mode.IsObject())
		{
			const FBSSaveValue& Mids = Mode.Has("mid_boss_after_waves") ? Mode["mid_boss_after_waves"] : Mode["mid_boss_times"];
			Waves = std::max(Waves, Mode["final_wave"].AsInt());
			Bosses = std::max(Bosses, static_cast<int64>(Mids.IsArray() ? Mids.Num() : 0) + 1);
		}
	}
	const auto Tighten = [&Limits](const char* Key, int64 Max)
	{
		if (Max > 0)
		{
			Limits.Set(Key, std::min(Limits[Key].AsInt(Max), Max));
		}
	};
	Tighten("wave", Waves);
	Tighten("bosses_killed", Bosses);
	Tighten("level", Progression["max_level"].AsInt());
	Out.RunLimits = Limits;
	return Out;
}

FBSSaveValue FBSMatchMeasures::ToRun() const
{
	FBSSaveValue Run = FBSSaveValue::Object();
	Run.Set("hero", Hero);
	Run.Set("duration", Duration);
	Run.Set("kills", Kills);
	Run.Set("level", Level);
	Run.Set("damage_dealt", DamageDealt);
	Run.Set("wave", Wave);
	Run.Set("max_streak", MaxStreak);
	Run.Set("bosses_killed", BossesKilled);
	Run.Set("best_boss_time", BestBossTime);
	Run.Set("respawns_used", RespawnsUsed);
	return Run;
}

// --- Fonctions pures ---------------------------------------------------------------------------------------------------

std::string FBSProfileStore::MakeUuid(IBSSaveDisk& From)
{
	uint8 B[16] = {};
	From.RandomBytes(B, 16);
	B[6] = static_cast<uint8>((B[6] & 0x0F) | 0x40);
	B[8] = static_cast<uint8>((B[8] & 0x3F) | 0x80);
	std::string Out;
	for (int32 I = 0; I < 16; ++I)
	{
		if (I == 4 || I == 6 || I == 8 || I == 10)
		{
			Out.push_back('-');
		}
		Out.push_back("0123456789abcdef"[B[I] >> 4]);
		Out.push_back("0123456789abcdef"[B[I] & 15]);
	}
	return Out;
}

FBSSaveValue FBSProfileStore::Migrate(const FBSSaveValue& In, const FBSSaveValue& Meta)
{
	using BSProfileStoreDetail::Default;
	FBSSaveValue Out = In;
	if (Out["schema_version"].AsInt(1) < 2)
	{
		// v1 → v2 : dégâts cumulés, mode et version des données dans l'historique
		Default(Out.Edit("stats"), "damage_dealt", 0);
		FBSSaveValue& History = Out.EditArray("history");
		for (int32 I = 0; I < History.Num(); ++I)
		{
			FBSSaveValue* const Entry = History.AtMutable(I);
			if (Entry->IsObject())
			{
				Default(*Entry, "mode", BSProfileStoreDetail::SoloMode);
				Default(*Entry, "data_version", 0);
				Default(*Entry, "damage_dealt", 0);
			}
		}
		Default(Out, "last_match_id", "");
		Default(Out, "save_count", 0);
		Out.Set("schema_version", 2);
	}
	if (Out["schema_version"].AsInt() == 2)
	{
		Out = BSMetaModel::MigrateProfile(Out, Meta);
		Out.Set("schema_version", 3);
	}
	return Out;
}

FBSSaveValue FBSProfileStore::CleanRun(const FBSSaveValue& Run)
{
	FBSSaveValue Out = FBSSaveValue::Object();
	for (int32 I = 0; Run.IsObject() && I < Run.Num(); ++I)
	{
		const FBSSaveValue& V = Run.At(I);
		if (V.IsNumber() || (V.IsText() && V.AsText().size() <= 64))
		{
			Out.Set(Run.KeyAt(I), V);
		}
	}
	return Out;
}

FBSSaveValue FBSProfileStore::BoundRun(const FBSSaveValue& Run, const FBSSaveValue& Limits)
{
	FBSSaveValue Out = FBSSaveValue::Object();
	for (int32 I = 0; Run.IsObject() && I < Run.Num(); ++I)
	{
		const std::string& Key = Run.KeyAt(I);
		const FBSSaveValue& V = Run.At(I);
		if (!Limits.Has(Key))
		{
			Out.Set(Key, V);
			continue;
		}
		// −1 : un nombre non fini est écarté comme une mesure négative
		const double N = V.AsDouble(-1.0);
		if (!V.IsNumber() || N < 0.0)
		{
			continue;
		}
		const double Bounded = std::min(N, Limits[Key].AsDouble());
		if (Key == "duration" || Key == "best_boss_time")
		{
			Out.Set(Key, Bounded);
		}
		else if (N == std::floor(N))
		{
			Out.Set(Key, static_cast<int64>(Bounded));
		}
	}
	return Out;
}

bool FBSProfileStore::IsRejoinPending(int64 TicketAliveUnix, int64 NowUnix, double WindowS)
{
	const int64 Age = NowUnix - TicketAliveUnix;
	return TicketAliveUnix > 0 && Age >= 0 && static_cast<double>(Age) <= WindowS;
}

// --- Messages ----------------------------------------------------------------------------------------------------------

void FBSProfileStore::Notify(const FString& Text) const
{
	if (OnNotice)
	{
		OnNotice(Text);
	}
}

void FBSProfileStore::Fail(const FString& Text) const
{
	if (OnSaveFailed)
	{
		OnSaveFailed(Text);
	}
}

// --- Verrou --------------------------------------------------------------------------------------------------------------

void FBSProfileStore::ReadLock(int32& OutPid, int64& OutStamp) const
{
	std::string Text;
	OutPid = 0;
	OutStamp = 0;
	if (Disk.Read(BSProfileStoreDetail::LockFile, Text))
	{
		char* Rest = nullptr;
		OutPid = static_cast<int32>(std::strtol(Text.c_str(), &Rest, 10));
		OutStamp = static_cast<int64>(std::strtoll(Rest, nullptr, 10));
	}
}

void FBSProfileStore::WriteLock()
{
	Disk.WriteNote(BSProfileStoreDetail::LockFile, std::to_string(Disk.ProcessId()) + " " + std::to_string(Disk.NowUnix()));
}

bool FBSProfileStore::AcquireLock()
{
	int32 Pid = 0;
	int64 Stamp = 0;
	ReadLock(Pid, Stamp);
	// L'heure compte autant que le numéro : après un plantage, Windows peut redonner ce numéro à un autre programme
	if (Pid > 0 && Pid != Disk.ProcessId() && Disk.NowUnix() - Stamp < LockStaleS && Disk.IsProcessAlive(Pid))
	{
		return false;
	}
	bOwnsLock = true;
	WriteLock();
	return true;
}

bool FBSProfileStore::StillOwner()
{
	int32 Pid = 0;
	int64 Stamp = 0;
	ReadLock(Pid, Stamp);
	if (Pid == Disk.ProcessId())
	{
		return true;
	}
	// Ce jeu est resté figé (veille) : un autre tient le profil, ou l'a tenu, écrit puis rendu. On garde le sien.
	FBSSaveValue Now;
	if (Pid <= 0 && (!ReadSealed(BSProfileStoreDetail::ProfileFile, Now) || Now["save_count"].AsInt() <= DiskCount))
	{
		return true;
	}
	bOwnsLock = false;
	bReadOnly = true;
	Notify(TEXT("Le jeu a été ouvert ailleurs pendant une pause : cette session ne sera plus enregistrée. Relance le jeu."));
	return false;
}

void FBSProfileStore::TouchLock()
{
	if (bOwnsLock && StillOwner())
	{
		WriteLock();
		RetrySave();
	}
}

void FBSProfileStore::RetrySave()
{
	if (bUnsaved)
	{
		Save("reprise");
	}
}

void FBSProfileStore::Close()
{
	if (bOwnsLock)
	{
		RetrySave();
		int32 Pid = 0;
		int64 Stamp = 0;
		ReadLock(Pid, Stamp);
		if (Pid == Disk.ProcessId())
		{
			ClearFile(BSProfileStoreDetail::LockFile);
		}
	}
	bOwnsLock = false;
}

// --- Lecture et écriture -------------------------------------------------------------------------------------------------

bool FBSProfileStore::ReadSealed(const std::string& Name, FBSSaveValue& Out) const
{
	std::string Bytes;
	return Disk.Read(Name, Bytes) && BSSaveJson::Unseal(Bytes, Out);
}

void FBSProfileStore::ClearFile(const std::string& Name)
{
	if (Disk.Exists(Name))
	{
		Disk.Remove(Name);
	}
}

FBSSaveValue FBSProfileStore::Blank() const
{
	FBSSaveValue P = FBSSaveValue::Object();
	P.Set("schema_version", SchemaVersion);
	P.Set("profile_id", "");
	P.Set("created_at", BSSaveFile::IsoTime(Disk.NowUnix()));
	P.Set("saved_at", "");
	P.EditArray("unlocks").Add(FBSSaveValue("fantassin"));
	P.EditArray("cosmetics");
	P.EditArray("titles");
	FBSSaveValue& Stats = P.Edit("stats");
	for (const char* Key : {"played", "won", "lost", "abandoned", "kills", "best_level", "damage_dealt"})
	{
		Stats.Set(Key, 0);
	}
	Stats.Set("time_played", 0.0);
	Stats.Set("best_time", 0.0);
	P.EditArray("history");
	P.Set("last_match_id", "");
	P.Set("save_count", 0);
	return P;
}

void FBSProfileStore::Complete()
{
	// Un champ absent ou d'un autre type reprend sa valeur de départ : aucune lecture ne peut échouer ensuite
	const FBSSaveValue Start = Blank();
	for (int32 I = 0; I < Start.Num(); ++I)
	{
		const std::string& Key = Start.KeyAt(I);
		const bool bSameKind = Start.At(I).IsNumber() ? Profile[Key].IsNumber() : Profile[Key].GetType() == Start.At(I).GetType();
		if (!bSameKind)
		{
			Profile.Set(Key, Start.At(I));
		}
	}
	if (Profile["profile_id"].AsText().empty())
	{
		Profile.Set("profile_id", MakeUuid(Disk));
	}
	Profile.Set("meta", BSMetaModel::Block(Profile, Config.Meta));
}

void FBSProfileStore::Load(const std::string* Foreign)
{
	using namespace BSProfileStoreDetail;
	bReadOnly = !AcquireLock();
	if (bReadOnly)
	{
		Notify(TEXT("Le jeu est déjà ouvert : ce profil est en lecture seule."));
	}
	else
	{
		BSSaveFile::RecoverTemp(Disk, ProfileFile, true);
		BSSaveFile::RecoverTemp(Disk, SuspendFile, true);
		if (!Disk.Exists(ProfileFile) && Disk.Exists(PreviousFile))
		{
			Disk.Rename(PreviousFile, ProfileFile);   // coupure au milieu du remplacement, sans copie neuve valable
		}
	}
	std::string Probe;
	const bool bHeld = Disk.Exists(ProfileFile) && !Disk.Read(ProfileFile, Probe);
	if (bHeld)
	{
		// Tenu par un autre programme, pas abîmé : écrire maintenant remplacerait un bon profil par un plus ancien
		bReadOnly = true;
		Notify(TEXT("Ta sauvegarde est tenue par un autre programme : cette session ne sera pas enregistrée. Relance le jeu."));
	}
	bool bAnyFile = false;
	bool bFound = false;
	for (int32 K = 0; K <= Config.BackupCount && !bFound; ++K)
	{
		const std::string Name = K == 0 ? std::string(ProfileFile) : Backup(K);
		bAnyFile |= Disk.Exists(Name);
		FBSSaveValue Data;
		if (!ReadSealed(Name, Data))
		{
			continue;
		}
		bFound = true;
		DiskCount = Data["save_count"].AsInt();
		const bool bLeft = !bReadOnly && TakeLeftover(Data);
		const int64 Before = Data["schema_version"].AsInt(1);
		if (Before > SchemaVersion)
		{
			// Rien n'est complété ni migré : ce jeu ne connaît pas ce format
			bReadOnly = true;
			Profile = Data;
			Notify(TEXT("Ce profil vient d'une version plus récente du jeu : il est ouvert en lecture seule."));
		}
		else
		{
			Profile = Migrate(Data, Config.Meta);
			Complete();
			if (Before < SchemaVersion || bLeft)
			{
				Save(bLeft ? "reprise" : "migration");
			}
		}
		if (K > 0 && !bHeld && !bLeft)
		{
			Notify(TEXT("Ta sauvegarde était abîmée : la copie de secours la plus récente a été restaurée."));
		}
	}
	if (!bFound)
	{
		FBSSaveValue Data;
		if (!bAnyFile && Foreign != nullptr && BSSaveJson::Unseal(*Foreign, Data) && Data["schema_version"].AsInt(1) <= SchemaVersion)
		{
			Profile = Migrate(Data, Config.Meta);
			Complete();
			Notify(TEXT("Ton profil de la version Godot a été repris : statistiques, maîtrise et déblocages sont là."));
			Save("import_godot");
		}
		else
		{
			if (Disk.Exists(ProfileFile) && !bReadOnly)
			{
				Disk.Copy(ProfileFile, "profile.corrupt-" + std::to_string(Disk.NowUnix()) + ".json");
				Notify(TEXT("Ta sauvegarde était illisible : un nouveau profil a été créé (l'ancien fichier est conservé)."));
			}
			Profile = Blank();
			Complete();
			Save("new_profile");
		}
	}
	// Le marqueur appartient à l'instance qui tient le verrou
	if (!bReadOnly)
	{
		CheckAbandon();
	}
}

bool FBSProfileStore::TakeLeftover(FBSSaveValue& InOut) const
{
	// Dernière sauvegarde écrite mais jamais mise en place (fichier tenu jusqu'à la fermeture du jeu) : c'est la bonne
	FBSSaveValue Left;
	if (!ReadSealed(std::string(BSProfileStoreDetail::ProfileFile) + ".tmp", Left) || Left["profile_id"].AsText().empty()
		|| Left["profile_id"].AsText() != InOut["profile_id"].AsText() || Left["save_count"].AsInt() <= InOut["save_count"].AsInt())
	{
		return false;
	}
	InOut = Left;
	return true;
}

bool FBSProfileStore::Replace(const std::string& Temp)
{
	using namespace BSProfileStoreDetail;
	// L'ancien s'écarte d'abord : s'il est tenu par un autre programme, rien n'a bougé et les secours restent entiers
	const bool bOld = Disk.Exists(ProfileFile);
	if (bOld)
	{
		ClearFile(PreviousFile);
		if (!Disk.Rename(ProfileFile, PreviousFile))
		{
			return false;
		}
	}
	if (!Disk.Rename(Temp, ProfileFile))
	{
		if (bOld)
		{
			Disk.Rename(PreviousFile, ProfileFile);
		}
		return false;
	}
	// Un secours qui ne tourne pas n'empêche pas la sauvegarde. Sans ancien fichier, rien ne tourne : un secours serait perdu.
	for (int32 K = bOld ? Config.BackupCount : 0; K >= 1; --K)
	{
		const std::string From = K == 1 ? std::string(PreviousFile) : Backup(K - 1);
		if (Disk.Exists(From))
		{
			ClearFile(Backup(K));
			Disk.Rename(From, Backup(K));
		}
	}
	return true;
}

bool FBSProfileStore::Save(const std::string& Reason)
{
	if (bReadOnly || !Profile.IsObject() || (bOwnsLock && !StillOwner()))
	{
		return false;
	}
	// Une seule plainte par panne : les reprises suivantes sont silencieuses jusqu'à la réussite
	const bool bAgain = bUnsaved;
	bUnsaved = true;
	Profile.Set("saved_at", BSSaveFile::IsoTime(Disk.NowUnix()));
	BSProfileStoreDetail::Raise(Profile, "save_count", 1);
	const std::string Temp = std::string(BSProfileStoreDetail::ProfileFile) + ".tmp";
	const TCHAR* Problem = nullptr;
	FBSSaveValue Back;
	if (!Disk.Write(Temp, BSSaveJson::Seal(Profile, true)))
	{
		Problem = TEXT("Impossible d'écrire la sauvegarde");
	}
	else if (!ReadSealed(Temp, Back))
	{
		Disk.Remove(Temp);
		Problem = TEXT("Sauvegarde illisible après écriture");
	}
	else if (!Replace(Temp))
	{
		Problem = TEXT("Impossible de remplacer la sauvegarde");
	}
	if (Problem != nullptr)
	{
		if (!bAgain)
		{
			Fail(Problem);
		}
		return false;
	}
	bUnsaved = false;
	DiskCount = Profile["save_count"].AsInt();
	if (OnSaved)
	{
		OnSaved(Reason);
	}
	if (bAgain)
	{
		Notify(TEXT("Ta progression est de nouveau enregistrée."));
	}
	return true;
}

FBSProfileSummary FBSProfileStore::Summary() const
{
	using BSProfileStoreDetail::Int;
	const FBSSaveValue& S = Profile["stats"];
	FBSProfileSummary Out;
	Out.Played = Int(S["played"]);
	Out.Won = Int(S["won"]);
	Out.Lost = Int(S["lost"]);
	Out.Abandoned = Int(S["abandoned"]);
	Out.Kills = S["kills"].AsInt();
	Out.DamageDealt = S["damage_dealt"].AsInt();
	Out.GoldEarned = S["gold_earned"].AsInt();
	Out.TimePlayed = S["time_played"].AsDouble();
	Out.BestTime = S["best_time"].AsDouble();
	Out.BestLevel = Int(S["best_level"]);
	Out.Pm = Int(Profile["meta"]["pm"]);
	Out.Rank = BSMetaModel::RankProgress(Out.Pm, Config.Meta);
	Out.Title = Profile["meta"]["title"].AsText();
	Out.SelectedHero = SelectedHero();
	return Out;
}

// --- Choix du joueur -------------------------------------------------------------------------------------------------------

void FBSProfileStore::Unlock(const std::string& Id)
{
	if (!Id.empty() && !IsUnlocked(Id))
	{
		Profile.EditArray("unlocks").Add(FBSSaveValue(Id));
		Save("unlock");
	}
}

std::string FBSProfileStore::SelectedHero(const std::string& Fallback) const
{
	const std::string Id = Profile["selected_hero"].AsText();
	return BSMetaModel::AllowedHero(Id.empty() ? Fallback : Id, Profile["unlocks"], Config.Meta);
}

void FBSProfileStore::SelectHero(const std::string& Id)
{
	if (Profile["selected_hero"].AsText() != Id)
	{
		Profile.Set("selected_hero", Id);
		Save("select_hero");
	}
}

void FBSProfileStore::EquipTitle(const std::string& Id)
{
	if ((Id.empty() || Profile["titles"].ContainsText(Id)) && Profile["meta"]["title"].AsText() != Id)
	{
		Profile.Edit("meta").Set("title", Id);
		Save("title");
	}
}

void FBSProfileStore::MarkGuideSeen(const std::string& Flag)
{
	if (!Flag.empty() && !IsGuideSeen(Flag))
	{
		Profile.EditArray("guides_seen").Add(FBSSaveValue(Flag));
		Save("guide");
	}
}

void FBSProfileStore::RememberLaunch(const FBSSaveValue& Launch)
{
	if (Profile["last_launch"] != Launch)
	{
		Profile.Set("last_launch", Launch);
		Save("last_launch");
	}
}

// --- Partie solo -------------------------------------------------------------------------------------------------------------

void FBSProfileStore::BeginMatch(int64 Seed, const std::string& Mode, const std::string& Hero)
{
	MatchMode = Mode;
	MatchId.clear();
	bMatchCounted = false;
	LastReport = FBSMetaReport();
	if (!IsSoloMode(Mode))
	{
		return;
	}
	const std::string Started = BSSaveFile::IsoTime(Disk.NowUnix());
	MatchId = std::to_string(Seed) + "@" + Started;
	if (bReadOnly)
	{
		return;   // le marqueur présent appartient à l'instance qui tient le verrou
	}
	FBSSaveValue Marker = FBSSaveValue::Object();
	Marker.Set("seed", Seed);
	Marker.Set("mode", Mode);
	Marker.Set("hero", Hero);
	Marker.Set("started", Started);
	Marker.Set("match_id", MatchId);
	Disk.WriteNote(BSProfileStoreDetail::MarkerFile, BSSaveJson::Write(BSSaveJson::EncodeBigInts(Marker)));
}

void FBSProfileStore::AddHeroStats(EBSMatchResult Result, const FBSMatchMeasures& M)
{
	if (M.Hero.empty())
	{
		return;
	}
	FBSSaveValue& H = Profile.Edit("hero_stats").Edit(M.Hero);
	BSProfileStoreDetail::Raise(H, "played", 1);
	BSProfileStoreDetail::Raise(H, "won", Result == EBSMatchResult::Won ? 1 : 0);
	BSProfileStoreDetail::Raise(H, "kills", M.Kills);
	H.Set("best_level", std::max<int64>(H["best_level"].AsInt(), M.Level));
	H.Set("best_time", H["best_time"].AsDouble());
	if (Result == EBSMatchResult::Won)
	{
		BSProfileStoreDetail::Best(H, M.Duration);
	}
}

void FBSProfileStore::RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& M)
{
	using namespace BSProfileStoreDetail;
	if (!IsSoloMode(MatchMode) || !Profile.IsObject() || (!MatchId.empty() && Profile["last_match_id"].AsText() == MatchId))
	{
		return;
	}
	bMatchCounted = true;
	const int64 Damage = std::max<int64>(M.DamageDealt, 0);
	FBSSaveValue& Stats = Profile.Edit("stats");
	Raise(Stats, "played", 1);
	Raise(Stats, "won", Result == EBSMatchResult::Won ? 1 : 0);
	Raise(Stats, "lost", Result == EBSMatchResult::Won ? 0 : 1);
	Raise(Stats, "abandoned", Result == EBSMatchResult::Abandoned ? 1 : 0);
	Raise(Stats, "kills", M.Kills);
	Raise(Stats, "damage_dealt", Damage);
	Raise(Stats, "gold_earned", std::max<int64>(M.GoldEarned, 0));
	Stats.Set("time_played", Stats["time_played"].AsDouble() + M.Duration);
	Stats.Set("best_level", std::max<int64>(Stats["best_level"].AsInt(), M.Level));
	if (Result == EBSMatchResult::Won)
	{
		Best(Stats, M.Duration);
	}
	AddHeroStats(Result, M);
	if (!MatchId.empty())
	{
		Profile.Set("last_match_id", MatchId);
	}
	FBSSaveValue Run = M.ToRun();
	Run.Set("result", BSMetaModel::ResultId(Result));
	LastReport = BSMetaModel::ApplyMatch(Profile, Run, Config.Meta);

	FBSSaveValue Entry = FBSSaveValue::Object();
	Entry.Set("seed", M.Seed);
	Entry.Set("hero", M.Hero);
	Entry.Set("result", BSMetaModel::ResultId(Result));
	Entry.Set("duration", Tenth(M.Duration));
	Entry.Set("kills", M.Kills);
	Entry.Set("level", M.Level);
	Entry.Set("mode", MatchMode);
	Entry.Set("damage_dealt", Damage);
	Entry.Set("data_version", Config.DataVersion);
	FBSSaveValue& Mutators = Entry.EditArray("mutators");
	for (const std::string& Id : M.Mutators)
	{
		Mutators.Add(FBSSaveValue(Id));
	}
	Entry.Set("date", BSSaveFile::IsoTime(Disk.NowUnix()));
	Entry.Set("pm", LastReport.Pm.Gained);
	FBSSaveValue& History = Profile.EditArray("history");
	History.AddFront(Entry);
	while (History.Num() > Config.HistorySize)
	{
		History.RemoveAt(History.Num() - 1);
	}
	// Même si l'écriture échoue, une partie finie ne doit pas revenir en abandon au prochain lancement
	Save("match_" + BSMetaModel::ResultId(Result));
	if (!bReadOnly)
	{
		ClearFile(MarkerFile);
	}
}

/** Partie jamais finie (jeu coupé, suspension refusée) : défaite avec la graine et le héros connus. */
void FBSProfileStore::CountUnplayed(const FBSSaveValue& Info)
{
	const std::string Mode = Info["mode"].AsText(BSProfileStoreDetail::SoloMode);
	MatchMode = IsSoloMode(Mode) ? Mode : std::string(BSProfileStoreDetail::SoloMode);
	MatchId = Info["match_id"].AsText();
	FBSMatchMeasures M;
	M.Hero = Info["hero"].AsText();
	M.Seed = Info["seed"].AsInt();
	RecordMatch(EBSMatchResult::Abandoned, M);
	MatchId.clear();
}

void FBSProfileStore::CheckAbandon()
{
	using namespace BSProfileStoreDetail;
	std::string Bytes;
	if (!Disk.Read(MarkerFile, Bytes))
	{
		return;
	}
	FBSSaveValue Info;
	// Arrêt entre l'écriture de la suspension et l'effacement du marqueur : la partie est suspendue, pas abandonnée
	if (ReadSealed(SuspendFile, Info))
	{
		ClearFile(MarkerFile);
		return;
	}
	BSSaveJson::Parse(Bytes, Info);
	Info = BSSaveJson::DecodeBigInts(Info);
	if (Info["match_id"].AsText() == Profile["last_match_id"].AsText() && !Info["match_id"].AsText().empty())
	{
		ClearFile(MarkerFile);   // déjà comptée : seul l'effacement avait manqué
		return;
	}
	CountUnplayed(Info);
}

// --- Partie suspendue ----------------------------------------------------------------------------------------------------------

FBSSaveValue FBSProfileStore::SuspendInfo() const
{
	std::string Bytes;
	FBSSaveValue V;
	if (!Disk.Read(BSProfileStoreDetail::SuspendFile, Bytes) || !BSSaveJson::Parse(Bytes, V) || !V.IsObject())
	{
		return FBSSaveValue();
	}
	return BSSaveJson::DecodeBigInts(V);
}

bool FBSProfileStore::SaveSuspend(const FBSSaveValue& Data)
{
	if (bReadOnly || !Data.IsObject())
	{
		Fail(TEXT("Impossible de suspendre : ce profil est en lecture seule"));
		return false;
	}
	FBSSaveValue Full = Data;
	Full.Set("engine", "unreal");
	Full.Set("format", SuspendFormat);
	Full.Set("data_version", Config.DataVersion);
	Full.Set("content_hash", Config.ContentHash);
	Full.Set("saved_at", BSSaveFile::IsoTime(Disk.NowUnix()));
	if (!BSSaveFile::WriteAtomic(Disk, BSProfileStoreDetail::SuspendFile, BSSaveJson::Seal(Full, false)))
	{
		// La partie continue : un « .tmp » complet ne doit pas revenir au prochain lancement
		ClearFile(std::string(BSProfileStoreDetail::SuspendFile) + ".tmp");
		Fail(TEXT("Impossible d'enregistrer la partie suspendue"));
		return false;
	}
	ClearFile(BSProfileStoreDetail::MarkerFile);
	MatchId.clear();
	return true;
}

FBSSaveValue FBSProfileStore::TakeSuspend()
{
	if (bReadOnly || !HasSuspend())
	{
		return FBSSaveValue();
	}
	FBSSaveValue Data;
	const bool bSound = ReadSealed(BSProfileStoreDetail::SuspendFile, Data);
	const FBSSaveValue Raw = SuspendInfo();
	const bool bSame = bSound && Data["engine"].AsText() == "unreal" && Data["format"].AsInt() == SuspendFormat
		&& Data["data_version"].AsInt(-1) == Config.DataVersion && Data["content_hash"].AsText() == Config.ContentHash;
	// Supprimé avant de rendre la partie ; s'il résiste, la reprise est refusée : elle pourrait être rejouée sans fin
	const bool bGone = Disk.Remove(BSProfileStoreDetail::SuspendFile);
	if (!bGone)
	{
		Fail(TEXT("La partie suspendue ne peut pas être reprise : son fichier est bloqué"));
		return FBSSaveValue();
	}
	if (!bSame)
	{
		CountUnplayed(Raw);
		Notify(TEXT("La partie suspendue ne peut pas être reprise (fichier modifié ou autre version du jeu) : elle compte comme une défaite."));
		return FBSSaveValue();
	}
	// De nouveau « en cours » : un plantage la comptera comme un abandon
	BeginMatch(Data["seed"].AsInt(), Data["mode"].AsText(BSProfileStoreDetail::SoloMode), Data["hero"].AsText());
	return Data;
}

void FBSProfileStore::AbandonSuspend()
{
	if (bReadOnly || !HasSuspend())
	{
		return;
	}
	const FBSSaveValue Raw = SuspendInfo();
	if (Disk.Remove(BSProfileStoreDetail::SuspendFile))
	{
		CountUnplayed(Raw);
	}
}

// --- Partie en réseau ------------------------------------------------------------------------------------------------------------

void FBSProfileStore::SettleMulti()
{
	std::string Bytes;
	if (!MultiId.empty() || bReadOnly || !Disk.Read(BSProfileStoreDetail::MultiFile, Bytes))
	{
		return;
	}
	FBSSaveValue Info;
	BSSaveJson::Parse(Bytes, Info);
	MultiId = Info["match_id"].AsText();
	if (MultiId.empty() || !Info["run"].IsObject())
	{
		MultiId.clear();
		ClearFile(BSProfileStoreDetail::MultiFile);
		return;
	}
	const FBSSaveValue Run = Info["run"];
	RecordMulti(EBSMatchResult::Lost, Run);
}

void FBSProfileStore::BeginMulti(const std::string& Id)
{
	MultiId.clear();
	SettleMulti();
	MultiId = Id;
	LastReport = FBSMetaReport();
}

void FBSProfileStore::ResumeMulti(const std::string& Id)
{
	std::string Bytes;
	FBSSaveValue Info;
	if (!Id.empty() && Disk.Read(BSProfileStoreDetail::MultiFile, Bytes) && BSSaveJson::Parse(Bytes, Info) && Info["match_id"].AsText() == Id)
	{
		MultiId = Id;
		LastReport = FBSMetaReport();
		return;
	}
	BeginMulti(Id);
}

void FBSProfileStore::NoteMulti(const FBSSaveValue& Run)
{
	if (MultiId.empty() || bReadOnly)
	{
		return;
	}
	FBSSaveValue Note = FBSSaveValue::Object();
	Note.Set("match_id", MultiId);
	Note.Set("run", BoundRun(CleanRun(Run), Config.RunLimits));
	if (!BSSaveFile::WriteAtomic(Disk, BSProfileStoreDetail::MultiFile, BSSaveJson::Write(Note)))
	{
		Fail(TEXT("Impossible de noter la progression de la partie en réseau"));
	}
}

FBSMetaReport FBSProfileStore::RecordMulti(EBSMatchResult Result, const FBSSaveValue& Run)
{
	if (MultiId.empty())
	{
		return FBSMetaReport();
	}
	const std::string Id = MultiId;
	MultiId.clear();
	if (!Profile.IsObject() || Profile["last_multi_match_id"].AsText() == Id)
	{
		if (!bReadOnly)
		{
			ClearFile(BSProfileStoreDetail::MultiFile);
		}
		return FBSMetaReport();
	}
	FBSSaveValue Bounded = BoundRun(CleanRun(Run), Config.RunLimits);
	Bounded.Set("result", BSMetaModel::ResultId(Result));
	LastReport = BSMetaModel::ApplyMatch(Profile, Bounded, Config.Meta);
	Profile.Set("last_multi_match_id", Id);
	if (Save("multi_" + BSMetaModel::ResultId(Result)))
	{
		ClearFile(BSProfileStoreDetail::MultiFile);
	}
	return LastReport;
}
