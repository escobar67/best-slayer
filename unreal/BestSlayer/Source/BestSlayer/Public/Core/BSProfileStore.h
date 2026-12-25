#pragma once

#include "CoreMinimal.h"
#include "Core/BSMetaModel.h"
#include "Core/BSNemesis.h"
#include "Core/BSSaveDisk.h"
#include "Core/BSSaveJson.h"
#include <functional>

/** Données du jeu dont le profil a besoin ; les défauts sont ceux de Godot. */
struct BESTSLAYER_API FBSProfileConfig
{
	/** meta.json. */
	FBSSaveValue Meta = FBSSaveValue::Object();
	/** Data/foyer.json ; vide : pas de Foyer. À poser par SetHearth. */
	FBSSaveValue Hearth;
	int32 BackupCount = 3;
	int32 HistorySize = 20;
	int64 DataVersion = 0;
	/** Empreinte des données : une partie suspendue ne se reprend qu'avec les mêmes. */
	std::string ContentHash;
	/** Maximum de chaque mesure d'une partie en réseau (elles viennent de l'hôte). */
	FBSSaveValue RunLimits = FBSSaveValue::Object();

	/** Depuis progression.json, meta.json et arena_waves.json. */
	static FBSProfileConfig FromData(const FBSSaveValue& Progression, const FBSSaveValue& InMeta, const FBSSaveValue& ArenaWaves);
	/** Branche le Foyer ; ses titres rejoignent ceux de la maîtrise (même bouton, même affichage). */
	void SetHearth(const FBSSaveValue& InHearth);
};

/** Mesures d'une partie finie. */
struct BESTSLAYER_API FBSMatchMeasures
{
	std::string Hero;
	int64 Seed = 0;
	/** Secondes. */
	double Duration = 0.0;
	/** Vitesse de jeu la plus lente employée (0,8 à 1). */
	double Pace = 1.0;
	int32 Kills = 0;
	int32 Level = 0;
	int64 DamageDealt = 0;
	int64 GoldEarned = 0;
	int32 Wave = 0;
	int32 MaxStreak = 0;
	int32 BossesKilled = 0;
	/** Boss le plus vite vaincu (s) ; 0 : aucun. */
	double BestBossTime = 0.0;
	int32 RespawnsUsed = 0;
	std::vector<std::string> Mutators;
	/** Type de l'ennemi du dernier coup reçu ; vide : décor ou inconnu ; « duel » : partie PvP. */
	std::string Killer;
	/** Boss vaincus, séparés par des virgules. */
	std::string Bosses;
	/** Poinçons mis en jeu. */
	int32 Stamps = 0;
	/** Cartes prises, mutateurs et arène joués (« carte:x,mutateur:y,arene:z ») : ils cessent d'être « Nouveau » au Foyer. */
	std::string Tried;
	/** « Ton bourreau » : carte à prendre au joueur s'il tombe, et si le coup venait du bourreau (Killer, Hero et Wave viennent d'ici). */
	std::string Stake;
	std::string StakeName;
	std::string StakeRarity;
	bool bByNemesis = false;
	/** Graine saisie, ou fin sans être tombé : la place du bourreau ne bouge pas. */
	bool bOffBook = false;

	/** Mesures lues par les objectifs de maîtrise, sans le résultat. */
	FBSSaveValue ToRun() const;
};

/** Ce que les écrans montrent du joueur. */
struct FBSProfileSummary
{
	int32 Played = 0;
	int32 Won = 0;
	/** Défaites, abandons compris. */
	int32 Lost = 0;
	int32 Abandoned = 0;
	int64 Kills = 0;
	int64 DamageDealt = 0;
	int64 GoldEarned = 0;
	double TimePlayed = 0.0;
	/** Meilleure victoire (s) ; 0 : aucune. */
	double BestTime = 0.0;
	/** Vitesse de jeu de ce record : moins de 1, il s'affiche avec sa marque. */
	double BestPace = 1.0;
	int32 BestLevel = 0;
	int32 Pm = 0;
	FBSRankProgress Rank;
	std::string Title;
	std::string SelectedHero;
};

/**
 * Profil du joueur (profile_service.gd, GDD Profil et sauvegarde), en logique pure : statistiques, historique, maîtrise,
 * partie suspendue, abandon. Même format et même somme de contrôle que le jeu Godot (schéma 3).
 *
 * Fichiers : profile.json et ses secours .bak1 à .bakN, suspend.json, match_in_progress.json (partie en cours : quitter ou
 * planter compte comme une défaite), multi_run.json (partie en réseau), profile.lock (une seule instance écrit).
 *
 *   FBSProfileStore Store(Disk, Config);
 *   Store.Load();                                             // verrou, lecture, abandon éventuel
 *   Store.BeginMatch(Graine, "arena_solo_complete", "severe");
 *   Store.RecordMatch(EBSMatchResult::Won, Mesures);          // une seule écriture, à la fin
 *   Store.GetLastReport();                                    // écran de fin
 */
class BESTSLAYER_API FBSProfileStore
{
public:
	static constexpr int32 SchemaVersion = 3;
	/** Version du contenu de suspend.json côté Unreal. */
	static constexpr int32 SuspendFormat = 1;
	/** Le jeu ouvert réécrit son verrou à ce rythme ; plus vieux que LockStaleS, il est abandonné (plantage). */
	static constexpr double LockHeartbeatS = 60.0;
	static constexpr int64 LockStaleS = 180;

	/** Le disque doit vivre plus longtemps que le profil. */
	FBSProfileStore(IBSSaveDisk& InDisk, const FBSProfileConfig& InConfig) : Disk(InDisk), Config(InConfig) {}

	/** Écriture réussie : icône de sauvegarde. */
	std::function<void(const std::string& /*Raison*/)> OnSaved;
	/** Échec d'écriture ; une fois par panne. TouchLock et Close réessaient d'eux-mêmes. */
	std::function<void(const FString&)> OnSaveFailed;
	/** Message pour le joueur. */
	std::function<void(const FString&)> OnNotice;

	/**
	 * Lancement : prend le verrou, lit le profil (ou son secours le plus récent, ou un neuf), puis compte une partie coupée.
	 * Foreign : texte d'un profile.json du jeu Godot, repris si ce dossier n'a encore aucun profil.
	 */
	void Load(const std::string* Foreign = nullptr);
	/** Fermeture normale : réessaie une sauvegarde échouée, rend le verrou. Une partie en cours reste marquée. */
	void Close();
	/** À appeler toutes les LockHeartbeatS secondes : tient le verrou et réessaie une sauvegarde échouée. */
	void TouchLock();
	bool Save(const std::string& Reason);

	/** Rien ne s'écrit pour l'instant ; prend fin de soi-même quand l'autre jeu ou programme rend le profil. */
	bool IsReadOnly() const { return bReadOnly; }
	/** Des parties finies attendent encore d'être écrites : l'écran de fin peut le dire. */
	bool HasUnkeptMatches() const { return !Unkept.empty(); }
	const FBSSaveValue& Get() const { return Profile; }
	const FBSProfileConfig& GetConfig() const { return Config; }
	FBSProfileSummary Summary() const;

	// --- Choix du joueur ------------------------------------------------------------------------------------------------
	bool IsUnlocked(const std::string& Id) const { return Profile["unlocks"].ContainsText(Id); }
	void Unlock(const std::string& Id);
	/** Héros choisi, ramené au premier jouable s'il est verrouillé. */
	std::string SelectedHero(const std::string& Fallback = "fantassin") const;
	void SelectHero(const std::string& Id);
	/** Titre affiché, possédé seulement ; vide : aucun. */
	void EquipTitle(const std::string& Id);
	/** Titre suivant parmi ceux gagnés, « aucun » compris (bouton des Records). */
	void EquipNextTitle() { EquipTitle(BSMetaModel::NextTitle(Profile["meta"]["title"].AsText(), Profile["titles"], Config.Meta)); }
	/** meta.json : objectifs et déblocages. */
	const FBSSaveValue& MetaData() const { return Config.Meta; }
	/** Consignes montrées une seule fois (« pvp.debordement.defend »). */
	bool IsGuideSeen(const std::string& Flag) const { return Profile["guides_seen"].ContainsText(Flag); }
	void MarkGuideSeen(const std::string& Flag);
	// --- Foyer (BSHearth) -----------------------------------------------------------------------------------------------
	const FBSSaveValue& HearthData() const { return Config.Hearth; }
	/** Ce qui a fini la dernière partie perdue (« tireur ») ; vide après une victoire ou sans Foyer. */
	std::string LastFoe() const { return Profile["foyer"]["tueur"].AsText(); }
	/** Une offre se montre : la carte promise y est, la Veilleuse a tenu parole. */
	void KeepPromise(const std::string& Card);
	/** Qui attend le joueur dans la partie qui commence (BSNemesis). */
	FBSNemesisPlan NemesisPlan() const { return BSNemesis::Plan(Profile, Config.Hearth[BSNemesis::Key]); }
	/** Il est tué : sa place se vide tout de suite, même si la partie est quittée ensuite. Un autre l'a prise entre-temps : il la garde. */
	void AvengeNemesis(const FBSNemesisPlan& Plan);
	void StokeHearth(const std::string& Genre);
	void WearHearth(const std::string& Kind, const std::string& Target);
	/** Dernière partie choisie à l'accueil (carte, mode, difficulté) : objet « last_launch », inconnu de Godot qui le garde. */
	void RememberLaunch(const FBSSaveValue& Launch);

	// --- Partie solo ----------------------------------------------------------------------------------------------------
	/** Une partie commence. Seuls les modes « arena_solo… » comptent ; les autres ne laissent aucune trace. */
	void BeginMatch(int64 Seed, const std::string& Mode, const std::string& Hero);
	/** Fin de partie : une seule fois par partie ; statistiques, historique, maîtrise, puis une écriture. */
	void RecordMatch(EBSMatchResult Result, const FBSMatchMeasures& M);
	/** Une partie solo commencée n'est pas encore comptée. */
	bool IsMatchOpen() const { return !MatchId.empty() && !bMatchCounted; }
	/** Bilan de maîtrise de la dernière partie comptée (bValid faux : aucune depuis le début de la suivante). */
	const FBSMetaReport& GetLastReport() const { return LastReport; }
	static bool IsSoloMode(const std::string& Mode) { return Mode.compare(0, 10, "arena_solo") == 0; }

	// --- Partie suspendue -----------------------------------------------------------------------------------------------
	bool HasSuspend() const { return Disk.Exists("suspend.json"); }
	/** Contenu affichable (« Reprendre : vague 7 ») sans rien consommer, même abîmé ; nul sans fichier lisible. */
	FBSSaveValue SuspendInfo() const;
	/** Partie saine mais d'une autre version du jeu : plus jouable, et jamais comptée comme un abandon. */
	bool IsSuspendOutdated() const;
	/** Fichier là, mais modifié, abîmé ou illisible : perdu, et compté comme un abandon. */
	bool IsSuspendDamaged() const;
	/**
	 * Garde la partie en cours. Data porte au moins seed, mode, hero ; versions et date sont ajoutées ici. Vrai : la partie
	 * n'est plus « en cours », il faut la quitter.
	 */
	bool SaveSuspend(const FBSSaveValue& Data);
	/**
	 * Lit la partie suspendue ; le fichier reste jusqu'à StartSuspend, un plantage au chargement ne la perd pas. Nul si elle
	 * est abîmée (comptée comme un abandon) ou d'une autre version (laissée là, pas comptée) ; le joueur en est prévenu.
	 */
	FBSSaveValue ReadSuspend();
	/** La partie lue se joue : le fichier part (jamais rejouée deux fois). Faux s'il résiste, elle ne doit pas commencer. */
	bool StartSuspend();
	/** Le joueur y renonce : abandon. */
	void AbandonSuspend();

	// --- Partie en réseau : chaque poste garde les gains de maîtrise de son joueur -----------------------------------------
	void BeginMulti(const std::string& Id);
	/** Retour après un redémarrage : la progression notée reprend au lieu d'être comptée perdue. */
	void ResumeMulti(const std::string& Id);
	/** Fin de vague : note la progression, au cas où le jeu serait coupé. Faux si le fichier résiste : à refaire un peu plus tard. */
	bool NoteMulti(const FBSSaveValue& Run);
	/** Fin de la partie : gains appliqués une seule fois. */
	FBSMetaReport RecordMulti(EBSMatchResult Result, const FBSSaveValue& Run);
	/** Lancement ou retour refusé : une progression restée d'une partie coupée compte comme une défaite. */
	void SettleMulti();
	const std::string& GetMultiId() const { return MultiId; }
	/** Billet de retour encore frais : sa partie attend le joueur, ne pas appeler SettleMulti. */
	static bool IsRejoinPending(int64 TicketAliveUnix, int64 NowUnix, double WindowS);

	// --- Fonctions pures ------------------------------------------------------------------------------------------------
	/** Migre jusqu'au schéma courant (1 → 2 → 3) ; un schéma plus récent est rendu tel quel. */
	static FBSSaveValue Migrate(const FBSSaveValue& In, const FBSSaveValue& Meta);
	/** Nombres et textes courts seulement. */
	static FBSSaveValue CleanRun(const FBSSaveValue& Run);
	/** Mesures négatives ou non entières écartées, trop grandes ramenées au maximum. */
	static FBSSaveValue BoundRun(const FBSSaveValue& Run, const FBSSaveValue& Limits);
	static std::string MakeUuid(IBSSaveDisk& From);

private:
	IBSSaveDisk& Disk;
	FBSProfileConfig Config;
	FBSSaveValue Profile;
	FBSMetaReport LastReport;
	std::string MatchId;
	std::string MatchMode = "arena_solo";
	bool bMatchCounted = false;
	std::string MultiId;
	bool bReadOnly = false;
	bool bOwnsLock = false;
	/** La mémoire est en avance sur le disque : dernière sauvegarde échouée. */
	bool bUnsaved = false;
	/** save_count du dernier profile.json lu ou écrit par ce jeu ; plus grand sur le disque : un autre jeu a écrit. */
	int64 DiskCount = 0;
	/** La lecture seule vient d'un verrou ou d'un fichier tenu : elle peut prendre fin. */
	bool bMayRetake = false;
	bool bQuiet = false;
	/** Parties finies que le disque n'a pas encore. */
	struct FUnkept
	{
		std::string Id;
		std::string Mode;
		EBSMatchResult Result = EBSMatchResult::Lost;
		FBSMatchMeasures Measures;
	};
	std::vector<FUnkept> Unkept;
	/** Choix que le disque n'a pas encore, à refaire sur le profil relu. */
	using FChange = std::function<void(FBSSaveValue&)>;
	std::vector<FChange> Choices;
	/** Parties de cette session, le temps d'une reprise : leur marqueur n'est pas un abandon. */
	std::vector<std::string> OwnIds;
	/** Partie en cours, telle qu'écrite dans le marqueur ; nul sans partie. */
	FBSSaveValue OpenMarker;
	/** Le verrou repris est celui d'un jeu figé, pas planté. */
	bool bFrozenNeighbour = false;

	FBSSaveValue Blank() const;
	void Complete();
	bool AcquireLock();
	void WriteLock();
	/** Faux, et lecture seule, si un autre jeu a pris le profil pendant que celui-ci était figé. */
	bool StillOwner();
	void RetrySave();
	/** Met à la place de InOut la sauvegarde plus récente restée dans « .tmp ». */
	bool TakeLeftover(FBSSaveValue& InOut) const;
	/** Reprend un profil Godot meilleur que celui, jamais joué, du dossier. */
	bool TakeForeign(const std::string& Foreign, FBSSaveValue& InOut) const;
	/** Ne laisse que la copie d'attente la plus récente ; faux si elle ne se laisse pas ranger. */
	bool KeepBestTemp();
	bool WriteTemp(const std::string& Bytes);
	bool Replace();
	bool IsLockFree() const;
	/** Un fichier du profil existe mais ne se laisse pas lire, avant tout fichier sain. */
	bool IsHeld() const;
	void ReleaseLock();
	/** Lecture seule passagère : si le profil est libre, le relit et y ajoute les parties de cette session. */
	void Retake();
	bool IsSameGame(const FBSSaveValue& Data) const;
	/** Numéro et heure du verrou présent ; 0 sans verrou. */
	void ReadLock(int32& OutPid, int64& OutStamp) const;
	bool ReadSealed(const std::string& Name, FBSSaveValue& Out) const;
	void CheckAbandon();
	/** Statistiques, historique et maîtrise, en mémoire ; faux si cette partie est déjà la dernière comptée. */
	bool Count(const FUnkept& Match);
	/** Écrit le profil ; en cas d'échec, note dans le marqueur les parties qui attendent. */
	bool KeepMatches(const std::string& Reason);
	void WriteMarker();
	bool Choose(const std::string& Reason, const FChange& Change);
	bool HasSound() const;
	void SetCorruptAside();
	static FUnkept Unplayed(const FBSSaveValue& Info);
	void CountUnplayed(const FBSSaveValue& Info);
	void ClearFile(const std::string& Name);
	void AddHeroStats(EBSMatchResult Result, const FBSMatchMeasures& M);
	void Notify(const FString& Text) const;
	void Fail(const FString& Text) const;
};
