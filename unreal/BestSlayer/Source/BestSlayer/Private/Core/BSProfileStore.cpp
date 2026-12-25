#include "Core/BSProfileStore.h"
#include "Core/BSLangue.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BSProfileStoreDetail
{
	const char* const ProfileFile = "profile.json";
	/** Ancien profil, le temps du remplacement ; devient le premier secours. */
	const char* const PreviousFile = "profile.json.prev";
	/** Sauvegarde neuve, relue puis mise en place. */
	const char* const TempFile = "profile.json.tmp";
	/** Écrite à part quand TempFile garde déjà une partie qui n'est nulle part ailleurs. */
	const char* const SpareTempFile = "profile.json.tmp2";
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

	int32 Int(const FBSSaveValue& V)
	{
		return static_cast<int32>(std::clamp<int64>(V.AsInt(), -2147483647LL, 2147483647LL));
	}

	/** Mesures d'une partie finie, gardées dans le marqueur tant que le profil n'est pas écrit. */
	FBSSaveValue Pack(const FBSMatchMeasures& M)
	{
		FBSSaveValue Out = FBSSaveValue::Object();
		Out.Set("hero", M.Hero);
		Out.Set("seed", M.Seed);
		Out.Set("duration", M.Duration);
		Out.Set("kills", M.Kills);
		Out.Set("level", M.Level);
		Out.Set("damage", M.DamageDealt);
		Out.Set("gold", M.GoldEarned);
		Out.Set("wave", M.Wave);
		Out.Set("streak", M.MaxStreak);
		Out.Set("bosses", M.BossesKilled);
		Out.Set("boss_time", M.BestBossTime);
		Out.Set("respawns", M.RespawnsUsed);
		FBSSaveValue& Mutators = Out.EditArray("mutators");
		for (const std::string& Id : M.Mutators)
		{
			Mutators.Add(FBSSaveValue(Id));
		}
		Out.Set("killer", M.Killer);
		Out.Set("boss_ids", M.Bosses);
		Out.Set("banc", M.Stamps);
		Out.Set("essais", M.Tried);
		if (!M.Stake.empty())
		{
			FBSSaveValue& Stake = Out.Edit("bourreau");
			Stake.Set("carte", M.Stake);
			Stake.Set("nom", M.StakeName);
			Stake.Set("rarete", M.StakeRarity);
		}
		if (M.bByNemesis) { Out.Set("par_bourreau", true); }
		if (M.bOffBook) { Out.Set("hors_bourreau", true); }
		if (M.Pace < 1.0) { Out.Set("pace", M.Pace); }
		return Out;
	}

	FBSMatchMeasures Unpack(const FBSSaveValue& V)
	{
		FBSMatchMeasures M;
		M.Hero = V["hero"].AsText();
		M.Seed = V["seed"].AsInt();
		M.Duration = V["duration"].AsDouble();
		M.Kills = Int(V["kills"]);
		M.Level = Int(V["level"]);
		M.DamageDealt = V["damage"].AsInt();
		M.GoldEarned = V["gold"].AsInt();
		M.Wave = Int(V["wave"]);
		M.MaxStreak = Int(V["streak"]);
		M.BossesKilled = Int(V["bosses"]);
		M.BestBossTime = V["boss_time"].AsDouble();
		M.RespawnsUsed = Int(V["respawns"]);
		for (int32 I = 0; I < V["mutators"].Num(); ++I)
		{
			M.Mutators.push_back(V["mutators"].At(I).AsText());
		}
		M.Killer = V["killer"].AsText();
		M.Bosses = V["boss_ids"].AsText();
		M.Stamps = Int(V["banc"]);
		M.Tried = V["essais"].AsText();
		M.Pace = V["pace"].AsDouble(1.0);
		M.Stake = V["bourreau"]["carte"].AsText();
		M.StakeName = V["bourreau"]["nom"].AsText();
		M.StakeRarity = V["bourreau"]["rarete"].AsText();
		M.bByNemesis = V["par_bourreau"].AsBool(false);
		M.bOffBook = V["hors_bourreau"].AsBool(false);
		return M;
	}

	bool ReadResult(const std::string& Id, EBSMatchResult& Out)
	{
		for (const EBSMatchResult R : {EBSMatchResult::Won, EBSMatchResult::Lost, EBSMatchResult::Abandoned})
		{
			if (BSMetaModel::ResultId(R) == Id)
			{
				Out = R;
				return true;
			}
		}
		return false;
	}

	void Raise(FBSSaveValue& V, const char* Key, int64 Plus) { V.Set(Key, V[Key].AsInt() + Plus); }

	/** Arrondi au dixième, comme snappedf(x, 0.1). */
	double Tenth(double V) { return std::floor(V / 0.1 + 0.5) * 0.1; }

	/**
	 * Meilleur temps : la plus petite durée d'une victoire. Une victoire à pleine vitesse passe toujours devant une partie
	 * ralentie, qui garde sa marque (« best_pace », écrite seulement quand elle existe).
	 */
	void Best(FBSSaveValue& V, const FBSMatchMeasures& M)
	{
		const double Before = V["best_time"].AsDouble();
		const bool bSlow = M.Pace < 0.999;
		const bool bWasSlow = V["best_pace"].AsDouble(1.0) < 0.999;
		if (Before > 0.0 && (bSlow != bWasSlow ? bSlow : M.Duration >= Before)) { return; }
		V.Set("best_time", M.Duration);
		if (bSlow || bWasSlow) { V.Set("best_pace", bSlow ? M.Pace : 1.0); }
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
	if (!Killer.empty()) { Run.Set("killer", Killer); }
	if (!Bosses.empty()) { Run.Set("bosses", Bosses); }
	if (Stamps > 0) { Run.Set("banc", Stamps); }
	if (!Tried.empty()) { Run.Set("essais", Tried); }
	return Run;
}

void FBSProfileConfig::SetHearth(const FBSSaveValue& InHearth)
{
	Hearth = InHearth;
	const auto AddTitles = [this](const FBSSaveValue& List, const std::string& Where)
	{
		for (int32 I = 0; I < List.Num(); ++I)
		{
			if (List.At(I)["type"].AsText() != "titre") { continue; }
			FBSSaveValue Title = FBSSaveValue::Object();
			Title.Set("id", List.At(I)["cible"].AsText());
			Title.Set("kind", "title");
			Title.Set("name", List.At(I)["nom"].AsText());
			Title.Set("label", Where);
			Meta.EditArray("unlocks").Add(Title);
		}
	};
	const FBSSaveValue& Works = Hearth["ouvrages"];
	for (int32 I = 0; I < Works.Num(); ++I) { AddTitles(Works.At(I)["paliers"], "Foyer : " + Works.At(I)["ouvrage"].AsText()); }
	AddTitles(Hearth["banc"], "Foyer : le Banc d'épreuve");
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
	if (OnNotice && !bQuiet)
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
	if (!IsLockFree())
	{
		return false;
	}
	int32 Pid = 0;
	int64 Stamp = 0;
	ReadLock(Pid, Stamp);
	bFrozenNeighbour = Pid > 0 && Pid != Disk.ProcessId() && Disk.IsProcessAlive(Pid);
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
	bMayRetake = true;
	Notify(BS_TR("Le jeu a été ouvert ailleurs pendant une pause : tes parties seront enregistrées quand l'autre sera fermé."));
	return false;
}

void FBSProfileStore::TouchLock()
{
	if (bOwnsLock && StillOwner())
	{
		WriteLock();
		if (!IsMatchOpen() && MultiId.empty())
		{
			RetrySave();   // jamais en plein combat : le marqueur garde déjà ce qui attend
		}
	}
	else if (!IsMatchOpen())
	{
		Retake();
	}
}

bool FBSProfileStore::IsLockFree() const
{
	int32 Pid = 0;
	int64 Stamp = 0;
	ReadLock(Pid, Stamp);
	// L'heure compte autant que le numéro : après un plantage, Windows peut redonner ce numéro à un autre programme
	return Pid <= 0 || Pid == Disk.ProcessId() || Disk.NowUnix() - Stamp >= LockStaleS || !Disk.IsProcessAlive(Pid);
}

bool FBSProfileStore::IsHeld() const
{
	std::string Bytes;
	FBSSaveValue Sound;
	for (int32 K = -1; K <= Config.BackupCount; ++K)
	{
		const std::string Name = K < 0 ? std::string(BSProfileStoreDetail::ProfileFile)
			: (K == 0 ? std::string(BSProfileStoreDetail::PreviousFile) : BSProfileStoreDetail::Backup(K));
		if (Disk.Exists(Name) && !Disk.Read(Name, Bytes))
		{
			return true;
		}
		if (Disk.Exists(Name) && BSSaveJson::Unseal(Bytes, Sound))
		{
			return false;
		}
	}
	return false;
}

void FBSProfileStore::Retake()
{
	if (!bReadOnly || !bMayRetake || !IsLockFree() || IsHeld())
	{
		return;
	}
	// Le profil du disque fait foi ; les parties finies et les choix faits entre-temps ici s'y ajoutent
	const std::vector<FUnkept> Mine = Unkept;
	const std::vector<FChange> MyChoices = Choices;
	const FBSMetaReport KeptReport = LastReport;
	OwnIds.assign(1, MatchId);
	for (const FUnkept& Match : Mine)
	{
		OwnIds.push_back(Match.Id);
	}
	bQuiet = true;   // essai de fond, chaque minute : seule la réussite se dit
	Load();
	OwnIds.clear();
	for (const FUnkept& Match : Mine)
	{
		if (Count(Match))
		{
			Unkept.push_back(Match);
		}
	}
	for (const FChange& Choice : MyChoices)
	{
		Choice(Profile);
	}
	Choices = MyChoices;
	if (!Mine.empty() || !MyChoices.empty())
	{
		KeepMatches("reprise");
	}
	LastReport = KeptReport;
	bQuiet = false;
	if (!bReadOnly)
	{
		Notify(BS_TR("Ta sauvegarde est de nouveau disponible : ta progression est enregistrée."));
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
	Retake();
	RetrySave();
	ReleaseLock();
}

void FBSProfileStore::ReleaseLock()
{
	int32 Pid = 0;
	int64 Stamp = 0;
	ReadLock(Pid, Stamp);
	if (bOwnsLock && Pid == Disk.ProcessId())
	{
		ClearFile(BSProfileStoreDetail::LockFile);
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
	if (BSHearth::IsOn(Config.Hearth))
	{
		// Bloc inconnu de Godot, qui le garde tel quel
		BSHearth::Settle(Profile, Config.Hearth);
	}
}

void FBSProfileStore::Load(const std::string* Foreign)
{
	using namespace BSProfileStoreDetail;
	bUnsaved = false;
	Unkept.clear();
	Choices.clear();
	DiskCount = 0;
	bReadOnly = !AcquireLock();
	bMayRetake = bReadOnly;
	if (bReadOnly)
	{
		Notify(BS_TR("Le jeu est déjà ouvert : tes parties seront enregistrées quand l'autre sera fermé."));
	}
	else
	{
		KeepBestTemp();
		BSSaveFile::RecoverTemp(Disk, ProfileFile, true);
		BSSaveFile::RecoverTemp(Disk, SuspendFile, true);
		BSSaveFile::RecoverTemp(Disk, MultiFile, false);
		BSSaveFile::RecoverTemp(Disk, MarkerFile, false);
		if (!Disk.Exists(ProfileFile) && Disk.Exists(PreviousFile))
		{
			Disk.Rename(PreviousFile, ProfileFile);   // coupure au milieu du remplacement, sans copie neuve valable
		}
	}
	// Un ancien profil qu'on n'a pas pu remettre en place : tenu, lui aussi
	const bool bHeld = IsHeld() || (!Disk.Exists(ProfileFile) && Disk.Exists(PreviousFile));
	if (bHeld && !bReadOnly)
	{
		// Tenu par un autre programme, pas abîmé : écrire maintenant remplacerait un bon profil par un plus ancien
		bReadOnly = true;
		bMayRetake = true;
		ReleaseLock();
		Notify(BS_TR("Ta sauvegarde est tenue par un autre programme : tes parties seront enregistrées dès qu'elle sera libre."));
	}
	if (Config.Meta.Num() == 0)
	{
		// Sans meta.json, compléter le profil viderait les objectifs du joueur
		bReadOnly = true;
		bMayRetake = false;
		Notify(BS_TR("Il manque des fichiers au jeu : rien ne sera enregistré, pour protéger ta progression. Vérifie l'installation."));
	}
	FBSSaveValue Waiting;
	if (!bReadOnly && !HasSound() && ReadSealed(TempFile, Waiting))
	{
		// Profil et secours tous perdus : la copie d'attente est la seule bonne
		if (Disk.Exists(ProfileFile))
		{
			SetCorruptAside();
			ClearFile(ProfileFile);
		}
		if (Disk.Rename(TempFile, ProfileFile))
		{
			Notify(BS_TR("Ta sauvegarde était abîmée : la copie la plus récente a été restaurée."));
		}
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
		if (!bReadOnly && !bLeft)
		{
			ClearFile(TempFile);   // plus ancien, ou d'un autre profil : il ne doit pas passer pour la prochaine sauvegarde
		}
		const bool bImport = !bLeft && !bReadOnly && Foreign != nullptr && TakeForeign(*Foreign, Data);
		const int64 Before = Data["schema_version"].AsInt(1);
		if (Before > SchemaVersion)
		{
			// Rien n'est complété ni migré : ce jeu ne connaît pas ce format
			bReadOnly = true;
			bMayRetake = false;
			Profile = Data;
			Notify(BS_TR("Ce profil vient d'une version plus récente du jeu : il est ouvert en lecture seule."));
		}
		else
		{
			Profile = Migrate(Data, Config.Meta);
			Complete();
			if (bImport)
			{
				Notify(BS_TR("Ton profil de la version Godot a été repris : statistiques, maîtrise et déblocages sont là."));
			}
			if (Before < SchemaVersion || bLeft || bImport)
			{
				Save(bLeft ? "reprise" : (bImport ? "import_godot" : "migration"));
			}
		}
		if (K > 0 && !bHeld && !bLeft)
		{
			Notify(BS_TR("Ta sauvegarde était abîmée : la copie de secours la plus récente a été restaurée."));
		}
	}
	if (!bFound)
	{
		FBSSaveValue Data;
		if (!bAnyFile && Foreign != nullptr && BSSaveJson::Unseal(*Foreign, Data) && Data["schema_version"].AsInt(1) <= SchemaVersion)
		{
			Profile = Migrate(Data, Config.Meta);
			Complete();
			Notify(BS_TR("Ton profil de la version Godot a été repris : statistiques, maîtrise et déblocages sont là."));
			Save("import_godot");
		}
		else
		{
			if (Disk.Exists(ProfileFile) && !bReadOnly)
			{
				SetCorruptAside();
				Notify(BS_TR("Ta sauvegarde était illisible : un nouveau profil a été créé (l'ancien fichier est conservé)."));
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

bool FBSProfileStore::HasSound() const
{
	FBSSaveValue Sound;
	for (int32 K = 0; K <= Config.BackupCount; ++K)
	{
		if (ReadSealed(K == 0 ? std::string(BSProfileStoreDetail::ProfileFile) : BSProfileStoreDetail::Backup(K), Sound))
		{
			return true;
		}
	}
	return false;
}

void FBSProfileStore::SetCorruptAside()
{
	Disk.Copy(BSProfileStoreDetail::ProfileFile, "profile.corrupt-" + std::to_string(Disk.NowUnix()) + ".json");
}

bool FBSProfileStore::TakeLeftover(FBSSaveValue& InOut) const
{
	// Dernière sauvegarde écrite mais jamais mise en place (fichier tenu jusqu'à la fermeture du jeu) : c'est la bonne
	FBSSaveValue Left;
	if (!ReadSealed(BSProfileStoreDetail::TempFile, Left) || Left["profile_id"].AsText().empty()
		|| Left["profile_id"].AsText() != InOut["profile_id"].AsText() || Left["save_count"].AsInt() <= InOut["save_count"].AsInt())
	{
		return false;
	}
	InOut = Left;
	return true;
}

bool FBSProfileStore::TakeForeign(const std::string& Foreign, FBSSaveValue& InOut) const
{
	// Le profil Godot était tenu ou abîmé au premier lancement : tant que rien n'a été joué ici, il peut encore être repris
	FBSSaveValue Data;
	if (InOut["stats"]["played"].AsInt() > 0 || InOut["schema_version"].AsInt(1) > SchemaVersion || !BSSaveJson::Unseal(Foreign, Data)
		|| Data["schema_version"].AsInt(1) > SchemaVersion || Data["stats"]["played"].AsInt() <= 0)
	{
		return false;
	}
	Data.Set("save_count", std::max(Data["save_count"].AsInt(), InOut["save_count"].AsInt()));
	InOut = Data;
	return true;
}

bool FBSProfileStore::KeepBestTemp()
{
	using namespace BSProfileStoreDetail;
	FBSSaveValue First;
	FBSSaveValue Second;
	if (!Disk.Exists(SpareTempFile))
	{
		return true;
	}
	if (ReadSealed(SpareTempFile, Second) && (!ReadSealed(TempFile, First) || First["save_count"].AsInt() < Second["save_count"].AsInt()))
	{
		ClearFile(TempFile);
		return Disk.Rename(SpareTempFile, TempFile);
	}
	ClearFile(SpareTempFile);
	return true;
}

bool FBSProfileStore::WriteTemp(const std::string& Bytes)
{
	using namespace BSProfileStoreDetail;
	FBSSaveValue Back;
	// Une copie déjà bonne mais pas mise en place est peut-être la seule trace d'une victoire : on n'écrit pas par-dessus
	const char* const Name = ReadSealed(TempFile, Back) ? SpareTempFile : TempFile;
	if (!Disk.Write(Name, Bytes) || !ReadSealed(Name, Back))
	{
		ClearFile(Name);
		return false;
	}
	return KeepBestTemp();
}

bool FBSProfileStore::Replace()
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
	if (!Disk.Rename(TempFile, ProfileFile))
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
	const bool bWritten = WriteTemp(BSSaveJson::Seal(Profile, true));
	if (!bWritten || !Replace())
	{
		if (!bAgain)
		{
			Fail(bWritten ? BS_TR("Impossible de remplacer la sauvegarde") : BS_TR("Impossible d'écrire la sauvegarde"));
		}
		return false;
	}
	bUnsaved = false;
	Choices.clear();
	if (!Unkept.empty())
	{
		Unkept.clear();
		WriteMarker();
	}
	DiskCount = Profile["save_count"].AsInt();
	if (OnSaved)
	{
		OnSaved(Reason);
	}
	if (bAgain)
	{
		Notify(BS_TR("Ta progression est de nouveau enregistrée."));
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
	Out.BestPace = S["best_pace"].AsDouble(1.0);
	Out.BestLevel = Int(S["best_level"]);
	Out.Pm = Int(Profile["meta"]["pm"]);
	Out.Rank = BSMetaModel::RankProgress(Out.Pm, Config.Meta);
	Out.Title = Profile["meta"]["title"].AsText();
	Out.SelectedHero = SelectedHero();
	return Out;
}

// --- Choix du joueur -------------------------------------------------------------------------------------------------------

bool FBSProfileStore::Choose(const std::string& Reason, const FChange& Change)
{
	Change(Profile);
	if (Save(Reason))
	{
		return true;
	}
	Choices.push_back(Change);   // à refaire si le profil du disque reprend la main
	return false;
}

void FBSProfileStore::Unlock(const std::string& Id)
{
	if (!Id.empty() && !IsUnlocked(Id))
	{
		Choose("unlock", [Id](FBSSaveValue& P)
		{
			if (!P["unlocks"].ContainsText(Id))
			{
				P.EditArray("unlocks").Add(FBSSaveValue(Id));
			}
		});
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
		Choose("select_hero", [Id](FBSSaveValue& P) { P.Set("selected_hero", Id); });
	}
}

void FBSProfileStore::EquipTitle(const std::string& Id)
{
	if ((Id.empty() || Profile["titles"].ContainsText(Id)) && Profile["meta"]["title"].AsText() != Id)
	{
		Choose("title", [Id](FBSSaveValue& P)
		{
			if (Id.empty() || P["titles"].ContainsText(Id))
			{
				P.Edit("meta").Set("title", Id);
			}
		});
	}
}

void FBSProfileStore::MarkGuideSeen(const std::string& Flag)
{
	if (!Flag.empty() && !IsGuideSeen(Flag))
	{
		Choose("guide", [Flag](FBSSaveValue& P)
		{
			if (!P["guides_seen"].ContainsText(Flag))
			{
				P.EditArray("guides_seen").Add(FBSSaveValue(Flag));
			}
		});
	}
}

void FBSProfileStore::StokeHearth(const std::string& Genre)
{
	Choose("foyer", [this, Genre](FBSSaveValue& P) { BSHearth::Stoke(P, Genre, Config.Hearth); });
}

void FBSProfileStore::WearHearth(const std::string& Kind, const std::string& Target)
{
	Choose("foyer", [Kind, Target](FBSSaveValue& P) { BSHearth::Wear(P, Kind, Target); });
}

void FBSProfileStore::KeepPromise(const std::string& Card)
{
	if (!Card.empty() && BSHearth::Promised(Profile) == Card)
	{
		Choose("foyer", [](FBSSaveValue& P) { P.Edit("foyer").Set("promis", ""); });
	}
}

void FBSProfileStore::AvengeNemesis(const FBSNemesisPlan& Plan)
{
	const FBSNemesisPlan Held = NemesisPlan();
	if (Held.TypeId != Plan.TypeId || Held.Card != Plan.Card) { return; }
	Choose("bourreau", [](FBSSaveValue& P) { BSNemesis::Clear(P); });
}

void FBSProfileStore::RememberLaunch(const FBSSaveValue& Launch)
{
	if (Profile["last_launch"] != Launch)
	{
		Choose("last_launch", [Launch](FBSSaveValue& P) { P.Set("last_launch", Launch); });
	}
}

// --- Partie solo -------------------------------------------------------------------------------------------------------------

void FBSProfileStore::BeginMatch(int64 Seed, const std::string& Mode, const std::string& Hero)
{
	// Profil redevenu libre, ou victoire encore en attente : tout s'écrit avant que la partie suivante commence
	Retake();
	RetrySave();
	MatchMode = Mode;
	MatchId.clear();
	OpenMarker = FBSSaveValue();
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
	OpenMarker = FBSSaveValue::Object();
	OpenMarker.Set("seed", Seed);
	OpenMarker.Set("mode", Mode);
	OpenMarker.Set("hero", Hero);
	OpenMarker.Set("started", Started);
	OpenMarker.Set("match_id", MatchId);
	WriteMarker();
}

void FBSProfileStore::WriteMarker()
{
	using namespace BSProfileStoreDetail;
	const std::string MarkerTemp = std::string(MarkerFile) + ".tmp";
	ClearFile(MarkerTemp);   // périmé, il ferait recompter des parties
	if (Unkept.empty() && !OpenMarker.IsObject())
	{
		ClearFile(MarkerFile);
		return;
	}
	// Partie en cours, plus les parties finies que le profil n'a pas encore, avec leur vrai résultat
	FBSSaveValue Marker = OpenMarker.IsObject() ? OpenMarker : FBSSaveValue::Object();
	if (!Unkept.empty())
	{
		FBSSaveValue& List = Marker.EditArray("unkept");
		for (const FUnkept& Match : Unkept)
		{
			FBSSaveValue Line = FBSSaveValue::Object();
			Line.Set("match_id", Match.Id);
			Line.Set("mode", Match.Mode);
			Line.Set("result", BSMetaModel::ResultId(Match.Result));
			Line.Set("measures", Pack(Match.Measures));
			List.Add(Line);
		}
	}
	const std::string Text = BSSaveJson::Write(BSSaveJson::EncodeBigInts(Marker));
	const bool bWritten = Unkept.empty() ? Disk.WriteNote(MarkerFile, Text) : BSSaveFile::WriteAtomic(Disk, MarkerFile, Text);
	if (!bWritten && !OpenMarker.IsObject())
	{
		ClearFile(MarkerFile);   // l'ancien ferait passer une partie finie pour un abandon
	}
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
		BSProfileStoreDetail::Best(H, M);
	}
}

bool FBSProfileStore::Count(const FUnkept& Match)
{
	using namespace BSProfileStoreDetail;
	if (!Match.Id.empty() && Profile["last_match_id"].AsText() == Match.Id)
	{
		return false;
	}
	const EBSMatchResult Result = Match.Result;
	const FBSMatchMeasures& M = Match.Measures;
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
		Best(Stats, M);
	}
	AddHeroStats(Result, M);
	if (!Match.Id.empty())
	{
		Profile.Set("last_match_id", Match.Id);
	}
	FBSSaveValue Run = M.ToRun();
	Run.Set("result", BSMetaModel::ResultId(Result));
	Run.Set("seed", M.Seed);
	LastReport = BSMetaModel::ApplyMatch(Profile, Run, Config.Meta);
	LastReport.Hearth = BSHearth::Apply(Profile, Run, Config.Hearth);
	if (Result == EBSMatchResult::Lost && !M.bOffBook
		&& BSNemesis::Fall(Profile, {M.Killer, M.Hero, M.Wave, M.Stake, M.StakeName, M.StakeRarity, M.bByNemesis}, Config.Hearth[BSNemesis::Key]))
	{
		LastReport.Hearth.Stolen = Profile[BSNemesis::Key]["nom"].AsText();
		LastReport.Hearth.Beaten = Int(Profile[BSNemesis::Key]["fois"]);
	}

	FBSSaveValue Entry = FBSSaveValue::Object();
	Entry.Set("seed", M.Seed);
	Entry.Set("hero", M.Hero);
	Entry.Set("result", BSMetaModel::ResultId(Result));
	Entry.Set("duration", Tenth(M.Duration));
	Entry.Set("kills", M.Kills);
	Entry.Set("level", M.Level);
	Entry.Set("mode", Match.Mode);
	Entry.Set("damage_dealt", Damage);
	Entry.Set("data_version", Config.DataVersion);
	// De quoi rejouer cette partie depuis la stèle : carte, mode et difficulté choisis à l'accueil
	if (Profile["last_launch"].IsObject())
	{
		Entry.Set("launch", Profile["last_launch"]);
	}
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
	return true;
}

bool FBSProfileStore::KeepMatches(const std::string& Reason)
{
	if (Save(Reason))
	{
		return true;
	}
	if (!bReadOnly)
	{
		WriteMarker();   // en lecture seule, le marqueur présent appartient à l'instance qui tient le verrou
	}
	return false;
}

void FBSProfileStore::RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& M)
{
	if (!IsSoloMode(MatchMode) || !Profile.IsObject() || (!MatchId.empty() && Profile["last_match_id"].AsText() == MatchId))
	{
		return;
	}
	bMatchCounted = true;
	OpenMarker = FBSSaveValue();
	Retake();   // l'autre jeu vient peut-être de se fermer : la partie se compte alors sur le bon profil
	const FUnkept Match{MatchId, MatchMode, Result, M};
	if (!Count(Match))
	{
		return;
	}
	Unkept.push_back(Match);
	if (!KeepMatches("match_" + BSMetaModel::ResultId(Result)) && bReadOnly)
	{
		// Sans reprise possible, le dire à chaque partie : l'annonce du lancement est loin
		Notify(bMayRetake ? BS_TR("Partie pas encore enregistrée : elle le sera quand ta sauvegarde sera libre. Ne ferme pas le jeu avant.")
			: (Config.Meta.Num() == 0 ? BS_TR("Partie non enregistrée : il manque des fichiers au jeu.")
				: BS_TR("Partie non enregistrée : ton profil vient d'une version plus récente du jeu.")));
	}
}

/** Partie jamais finie (jeu coupé, suspension refusée) : défaite avec la graine et le héros connus. */
FBSProfileStore::FUnkept FBSProfileStore::Unplayed(const FBSSaveValue& Info)
{
	const std::string Mode = Info["mode"].AsText(BSProfileStoreDetail::SoloMode);
	FBSMatchMeasures M;
	M.Hero = Info["hero"].AsText();
	M.Seed = Info["seed"].AsInt();
	return FUnkept{Info["match_id"].AsText(), IsSoloMode(Mode) ? Mode : std::string(BSProfileStoreDetail::SoloMode), EBSMatchResult::Abandoned, M};
}

void FBSProfileStore::CountUnplayed(const FBSSaveValue& Info)
{
	const FUnkept Match = Unplayed(Info);
	if (Count(Match))
	{
		Unkept.push_back(Match);
		KeepMatches("match_" + BSMetaModel::ResultId(Match.Result));
	}
}

void FBSProfileStore::CheckAbandon()
{
	using namespace BSProfileStoreDetail;
	std::string Bytes;
	// Un jeu figé mais vivant finira peut-être sa partie : lui seul dira comment
	if (bFrozenNeighbour || !Disk.Read(MarkerFile, Bytes))
	{
		return;
	}
	FBSSaveValue Info;
	BSSaveJson::Parse(Bytes, Info);
	Info = BSSaveJson::DecodeBigInts(Info);
	if (Info["match_id"].AsText().empty() && Info["unkept"].Num() == 0)
	{
		// Marqueur coupé au milieu : le même nom à chaque lecture, pour ne le compter qu'une fois
		Info = Info.IsObject() ? Info : FBSSaveValue::Object();
		Info.Set("match_id", "illisible@" + BSSaveJson::Checksum(FBSSaveValue(Bytes)));
	}
	const std::string Id = Info["match_id"].AsText();
	const std::string Last = Profile["last_match_id"].AsText();
	const auto IsOwn = [this](const std::string& Which)
	{
		return !Which.empty() && std::find(OwnIds.begin(), OwnIds.end(), Which) != OwnIds.end();
	};
	// Finies mais jamais écrites dans le profil : comptées avec leur vrai résultat. Tout ce qui précède la dernière comptée l'est déjà.
	const FBSSaveValue& List = Info["unkept"];
	int32 First = 0;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		First = !Last.empty() && List.At(I)["match_id"].AsText() == Last ? I + 1 : First;
	}
	for (int32 I = First; I < List.Num(); ++I)
	{
		const FBSSaveValue& Line = List.At(I);
		FUnkept Match{Line["match_id"].AsText(), Line["mode"].AsText(), EBSMatchResult::Abandoned, Unpack(Line["measures"])};
		if (ReadResult(Line["result"].AsText(), Match.Result) && IsSoloMode(Match.Mode) && !IsOwn(Match.Id) && Count(Match))
		{
			Unkept.push_back(Match);
		}
	}
	// Partie coupée : un abandon, sauf si elle est suspendue (arrêt avant l'effacement du marqueur), déjà comptée ou de ce jeu
	FBSSaveValue Suspended;
	const bool bCut = (List.Num() == 0 || !Id.empty()) && (Id.empty() || Id != Last) && !IsOwn(Id) && !ReadSealed(SuspendFile, Suspended);
	if (bCut)
	{
		const FUnkept Match = Unplayed(Info);
		if (Count(Match))
		{
			Unkept.push_back(Match);
		}
	}
	if (!Unkept.empty())
	{
		KeepMatches("match_" + BSMetaModel::ResultId(Unkept.back().Result));
	}
	else if (!IsOwn(Id))
	{
		WriteMarker();
	}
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

bool FBSProfileStore::IsSameGame(const FBSSaveValue& Data) const
{
	return Data["engine"].AsText() == "unreal" && Data["format"].AsInt() == SuspendFormat
		&& Data["data_version"].AsInt(-1) == Config.DataVersion && Data["content_hash"].AsText() == Config.ContentHash;
}

bool FBSProfileStore::IsSuspendOutdated() const
{
	std::string Bytes;
	FBSSaveValue Data;
	return Disk.Read(BSProfileStoreDetail::SuspendFile, Bytes) && BSSaveJson::Unseal(Bytes, Data) && !IsSameGame(Data);
}

bool FBSProfileStore::IsSuspendDamaged() const
{
	std::string Bytes;
	FBSSaveValue Data;
	return HasSuspend() && !(Disk.Read(BSProfileStoreDetail::SuspendFile, Bytes) && BSSaveJson::Unseal(Bytes, Data));
}

bool FBSProfileStore::SaveSuspend(const FBSSaveValue& Data)
{
	if (bReadOnly || !Data.IsObject())
	{
		Notify(BS_TR("Impossible de suspendre : ta sauvegarde n'est pas accessible. La partie continue."));
		return false;
	}
	FBSSaveValue Full = Data;
	Full.Set("engine", "unreal");
	Full.Set("format", SuspendFormat);
	Full.Set("data_version", Config.DataVersion);
	Full.Set("content_hash", Config.ContentHash);
	Full.Set("saved_at", BSSaveFile::IsoTime(Disk.NowUnix()));
	// Une autre attendait, restée cachée quand un autre jeu tenait le profil : remplacée, elle compte
	const FBSSaveValue Older = IsSuspendOutdated() ? FBSSaveValue() : SuspendInfo();
	if (!BSSaveFile::WriteAtomic(Disk, BSProfileStoreDetail::SuspendFile, BSSaveJson::Seal(Full, false)))
	{
		// La partie continue : un « .tmp » complet ne doit pas revenir au prochain lancement
		ClearFile(std::string(BSProfileStoreDetail::SuspendFile) + ".tmp");
		Notify(BS_TR("La partie n'a pas pu être suspendue : le disque refuse l'écriture. Elle continue."));
		return false;
	}
	MatchId.clear();
	OpenMarker = FBSSaveValue();
	WriteMarker();
	if (Older.IsObject()) { CountUnplayed(Older); }
	return true;
}

FBSSaveValue FBSProfileStore::ReadSuspend()
{
	if (!HasSuspend())
	{
		return FBSSaveValue();
	}
	if (bReadOnly)
	{
		Notify(BS_TR("La partie suspendue ne peut pas être reprise : ta sauvegarde n'est pas accessible."));
		return FBSSaveValue();
	}
	FBSSaveValue Data;
	std::string Bytes;
	if (!Disk.Read(BSProfileStoreDetail::SuspendFile, Bytes))
	{
		// Tenue par un autre programme, pas abîmée
		Notify(BS_TR("La partie suspendue ne peut pas être lue pour l'instant : son fichier est bloqué. Réessaie."));
		return FBSSaveValue();
	}
	const bool bSound = BSSaveJson::Unseal(Bytes, Data);
	const FBSSaveValue Raw = SuspendInfo();
	if (bSound && !IsSameGame(Data))
	{
		Notify(BS_TR("Le jeu a été mis à jour : cette partie ne peut plus être reprise. Elle ne compte pas comme un abandon."));
		return FBSSaveValue();
	}
	if (!bSound)
	{
		if (!Disk.Remove(BSProfileStoreDetail::SuspendFile))
		{
			Notify(BS_TR("La partie suspendue ne peut pas être reprise : son fichier est bloqué."));
			return FBSSaveValue();
		}
		CountUnplayed(Raw);
		Notify(BS_TR("La partie suspendue ne peut pas être reprise (fichier modifié ou abîmé) : elle compte comme un abandon."));
		return FBSSaveValue();
	}
	return Data;
}

bool FBSProfileStore::StartSuspend()
{
	const FBSSaveValue Info = SuspendInfo();
	// Le fichier part avant le premier pas ; s'il résiste, la reprise est refusée : elle pourrait être rejouée sans fin
	if (bReadOnly || !Info.IsObject() || !Disk.Remove(BSProfileStoreDetail::SuspendFile))
	{
		return false;
	}
	// De nouveau « en cours » : un plantage la comptera comme un abandon
	BeginMatch(Info["seed"].AsInt(), Info["mode"].AsText(BSProfileStoreDetail::SoloMode), Info["hero"].AsText());
	return true;
}

void FBSProfileStore::AbandonSuspend()
{
	if (bReadOnly || !HasSuspend())
	{
		return;
	}
	const FBSSaveValue Raw = SuspendInfo();
	const bool bCounts = !IsSuspendOutdated();
	if (Disk.Remove(BSProfileStoreDetail::SuspendFile) && bCounts)
	{
		CountUnplayed(Raw);
	}
}

// --- Partie en réseau ------------------------------------------------------------------------------------------------------------

void FBSProfileStore::SettleMulti()
{
	std::string Bytes;
	if (!MultiId.empty() || bReadOnly || bFrozenNeighbour || !Disk.Read(BSProfileStoreDetail::MultiFile, Bytes))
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
	EBSMatchResult Result = EBSMatchResult::Lost;
	BSProfileStoreDetail::ReadResult(Info["result"].AsText(), Result);
	RecordMulti(Result, Run);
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

bool FBSProfileStore::NoteMulti(const FBSSaveValue& Run)
{
	if (MultiId.empty() || bReadOnly)
	{
		return true;
	}
	FBSSaveValue Note = FBSSaveValue::Object();
	Note.Set("match_id", MultiId);
	Note.Set("run", BoundRun(CleanRun(Run), Config.RunLimits));
	return BSSaveFile::WriteAtomic(Disk, BSProfileStoreDetail::MultiFile, BSSaveJson::Write(Note));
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
		if (!bReadOnly && !bUnsaved)
		{
			ClearFile(BSProfileStoreDetail::MultiFile);
		}
		return FBSMetaReport();
	}
	FBSSaveValue Bounded = BoundRun(CleanRun(Run), Config.RunLimits);
	Bounded.Set("result", BSMetaModel::ResultId(Result));
	const bool bKept = Choose("multi_" + BSMetaModel::ResultId(Result), [this, Id, Bounded](FBSSaveValue& P)
	{
		if (P["last_multi_match_id"].AsText() != Id)
		{
			LastReport = BSMetaModel::ApplyMatch(P, Bounded, Config.Meta);
			LastReport.Hearth = BSHearth::Apply(P, Bounded, Config.Hearth);
			P.Set("last_multi_match_id", Id);
		}
	});
	if (bKept)
	{
		ClearFile(BSProfileStoreDetail::MultiFile);
	}
	else if (!bReadOnly)
	{
		// Même après un plantage, la partie garde son vrai résultat
		FBSSaveValue Note = FBSSaveValue::Object();
		Note.Set("match_id", Id);
		Note.Set("run", Bounded);
		Note.Set("result", BSMetaModel::ResultId(Result));
		BSSaveFile::WriteAtomic(Disk, BSProfileStoreDetail::MultiFile, BSSaveJson::Write(Note));
	}
	return LastReport;
}
