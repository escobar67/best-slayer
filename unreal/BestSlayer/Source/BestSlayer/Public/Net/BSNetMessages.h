#pragma once

#include "CoreMinimal.h"
#include "Items/BSWeaponForge.h"
#include "Match/BSTeamDeeds.h"
#include "Net/BSNetHandshake.h"

class FBSFlatJson;
class FBSNetReader;
class FBSNetWriter;

/** Premier octet d'un message. Les fiables ont toujours circulé dans l'ordre d'envoi. */
enum class EBSNetMsg : uint8
{
	None = 0,
	// Invité vers hôte, fiable
	Hello = 1, Choice = 2, Loading = 3, Ready = 4, ImageRequest = 5, Request = 6,
	// Hôte vers invité, fiable
	Accept = 20, Refuse = 21, Lobby = 22, Setup = 23, Go = 24, Batch = 25, Image = 26, SlotState = 27, Offer = 28, Shop = 29,
	Answer = 30, Marks = 31, Signal = 32, Ended = 33, Closed = 34, Items = 35,
	// Non fiable : monde (hôte vers invité), entrées (invité vers hôte)
	Snapshot = 40, Ack = 41, Ping = 42, Input = 50, Pong = 51
};

/** Listes que les deux postes connaissent : rien d'autre n'est accepté du réseau. Lues dans les JSON du jeu. */
struct BESTSLAYER_API FBSNetCatalog
{
	TArray<FString> Heroes;
	TArray<FString> Modes;
	TArray<FString> Difficulties;
	/** Arènes proposées en ligne, et celle par défaut. */
	TArray<FString> Maps;
	FString DefaultMap;
	/** Épreuves du Banc d'épreuve (mutators.json > epreuve), dans l'ordre du fichier ; vide : pas de Banc en ligne. */
	TArray<FString> Trials;
	/** Signal d'équipe (hud.json > team_signal) : délai et distance au plus. */
	int32 SignalCooldownMs = 600;
	double SignalBoundM = 300.0;

	/** Le Débordement est un mode et une carte du même nom. */
	static FString Pvp() { return FString(TEXT("debordement")); }
	bool ValidHero(const FString& Id) const { return Heroes.Contains(Id); }
	/** Lit arena_maps.json, arena_waves.json et hud.json aplatis. Les héros et les modes sont ceux du code. */
	bool Load(const FBSFlatJson& MapsJson, const FBSFlatJson& Waves, const FBSFlatJson& Hud, TArray<FString>& Errors);
	void LoadTrials(const FBSFlatJson& Mutators);
};

/** Réglages d'une partie choisis au salon. */
struct BESTSLAYER_API FBSNetOptions
{
	FString Mode = FString(TEXT("tranche"));
	FString Difficulty = FString(TEXT("normal"));
	FString Map;
	/** Épreuves choisies par l'hôte, pour toute l'équipe. */
	TArray<FString> Trials;
	bool IsPvp() const { return Mode == FBSNetCatalog::Pvp(); }
	bool Valid(const FBSNetCatalog& Catalog) const;
	/** Épreuves connues seulement, une fois chacune, dans l'ordre du catalogue ; aucune en duel. */
	void Tidy(const FBSNetCatalog& Catalog);
	/** « t_garde,t_releve », pour l'adresse d'une partie. */
	FString TrialText() const;
	void SetTrialText(const FString& Text);
	void Write(FBSNetWriter& W) const;
	void Read(FBSNetReader& R);
};

/** Nom d'un joueur : saisi par un inconnu, montré chez tous les autres. */
namespace BSNetName
{
	static constexpr int32 MaxLen = 24;
	/** Sans caractère de contrôle, invisible ou qui retourne le sens du texte ; blancs réduits ; coupé à MaxLen sans casser un caractère. */
	BESTSLAYER_API FString Clean(const FString& Typed);
	/** Le nom, ou « J2 ». */
	BESTSLAYER_API FString Shown(const FString& Name, int32 Slot);
}

struct BESTSLAYER_API FBSNetPlayer
{
	int32 Slot = 0;
	FString HeroId;
	/** Nom choisi, déjà nettoyé ; vide : montrer « J2 ». */
	FString Name;
	bool bReady = false;
	/** Tenu par un bot de l'hôte (Débordement). */
	bool bBot = false;
	/** Boss déjà vus entrer dans son profil, un bit chacun (FBSNetCareer::MaskOf) ; connu de l'hôte seul. */
	int32 SeenBosses = 0;
	/** Carte que son Foyer lui a promise (BSHearth::PromiseRank), 0 : aucune ; connue de l'hôte seul. */
	int32 Promise = 0;
};

/** Salon : joueurs triés par emplacement et réglages. */
struct BESTSLAYER_API FBSNetLobby
{
	TArray<FBSNetPlayer> Players;
	FBSNetOptions Options;
	int32 MaxPlayers = 4;

	const FBSNetPlayer* Find(int32 Slot) const;
	FBSNetPlayer* Find(int32 Slot);
	/** Tous les invités sont prêts (l'hôte l'est toujours). */
	bool AllReady() const;
	void Write(FBSNetWriter& W) const;
	/** Un joueur inconnu ou en double est écarté ; des réglages inconnus sont ignorés (les précédents restent). */
	void Read(FBSNetReader& R, const FBSNetCatalog& Catalog, int32 MaxAllowed);
	/** Emplacements libres confiés à des bots, triés (Débordement en 2 contre 2). */
	void FillWithBots(int32 Count, const TArray<FString>& BotHeroes);
};

/** Partie qui commence : tout ce qu'un poste doit savoir pour charger la même arène. */
struct BESTSLAYER_API FBSNetSetup
{
	int32 Seed = 0;
	/** Tiré à chaque lancement : deux parties de même graine restent deux parties dans le profil. */
	int32 RunKey = 0;
	FBSNetOptions Options;
	TArray<FBSNetPlayer> Players;
	/** Emplacement du joueur de ce poste. */
	int32 MySlot = 0;

	/** Nom de cette partie dans le profil de chaque joueur ; le même après une reprise. */
	FString RunId() const { return FString::FromInt(Seed) + TEXT("@") + FString::FromInt(RunKey); }
	void Write(FBSNetWriter& W, int32 ForSlot) const;
	/** Faux si la moindre valeur est inconnue ou si ce poste n'y tient pas exactement sa place. */
	bool Read(FBSNetReader& R, const FBSNetCatalog& Catalog, int32 ExpectedSlot, int32 MaxAllowed);
};

/**
 * Carte d'objet. Un objet du catalogue ne voyage que par son identifiant ; un Unique, généré en partie, ou un objet dont
 * les stats ont changé (malédiction du Marchand Louche) voyage en entier.
 */
struct BESTSLAYER_API FBSNetCard
{
	struct FStat
	{
		FString Key;
		float Value = 0.f;
	};
	FString Id;
	/** Objet du catalogue aux stats changées : les siennes suivent. */
	bool bAltered = false;
	/** Uniques et objets changés seulement. */
	FString Name;
	FString Special;
	FString Family;
	int32 Budget = 0;
	TArray<FStat> Stats;

	bool IsUnique() const { return Id.StartsWith(TEXT("unique:")); }
	/** Décrite en entier dans le message. */
	bool IsWhole() const { return bAltered || IsUnique(); }
	void Write(FBSNetWriter& W) const;
	void Read(FBSNetReader& R);
};

/** Objets d'un joueur, dans l'ordre où il les a pris. */
namespace BSNetCards
{
	BESTSLAYER_API void Write(FBSNetWriter& W, const TArray<FBSNetCard>& Items);
	/** Faux si la liste est trop longue ou illisible. */
	BESTSLAYER_API bool Read(FBSNetReader& R, TArray<FBSNetCard>& Out);
	/** Cartes de Items absentes de HaveIds, exemplaire par exemplaire : ce que l'invité a manqué. */
	BESTSLAYER_API TArray<FBSNetCard> Missing(const TArray<FString>& HaveIds, const TArray<FBSNetCard>& Items);
}

/** Mesures d'un joueur, pour ses gains de méta et l'écran de fin. */
struct BESTSLAYER_API FBSNetRun
{
	int32 Wave = 0;
	int32 Kills = 0;
	int32 Damage = 0;
	int32 Level = 0;
	int32 RespawnsUsed = 0;
	float DurationS = 0.f;
	/** Mesures de l'équipe, pour les objectifs de maîtrise ; BestBossS : boss le plus vite vaincu, 0 si aucun. */
	int32 MaxStreak = 0;
	int32 BossesKilled = 0;
	float BestBossS = 0.f;
	/** Ce qui l'a frappé en dernier (FBSNetCareer::CodeOf) et boss tombés, un bit chacun : braises et trophées du Foyer. */
	int32 Killer = 0;
	int32 Bosses = 0;
	/** Poinçons des épreuves de l'équipe : chacun les touche dans son profil, s'il gagne. */
	int32 Stamps = 0;
	void Write(FBSNetWriter& W) const;
	void Read(FBSNetReader& R);
	bool operator==(const FBSNetRun& O) const;
};

/** Héros repris après un redémarrage du jeu de l'invité. */
struct BESTSLAYER_API FBSNetHeroSave
{
	static constexpr int32 ItemsMax = 512;
	float Health = 0.f;
	float Ult = 0.f;
	float SkillCd = 0.f;
	float GuardArmor = 0.f;
	int32 BreathKills = 0;
	/** Horloge de la partie : celle qu'il lit en revenant est celle de l'équipe. */
	float PlayedS = 0.f;
	TArray<FBSNetCard> Items;
	void Write(FBSNetWriter& W) const;
	void Read(FBSNetReader& R);
};

/** Départ de la partie : l'hôte joue, les invités entrent. */
struct BESTSLAYER_API FBSNetGo
{
	/** Héros vraiment présents. */
	TArray<int32> Slots;
	TArray<FString> Mutators;
	bool bResume = false;
	FBSNetHeroSave Hero;
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R);
};

struct BESTSLAYER_API FBSNetAmount
{
	FString Id;
	int32 Count = 0;
	bool operator==(const FBSNetAmount& O) const { return Id == O.Id && Count == O.Count; }
};

/**
 * État privé d'un joueur, envoyé à lui seul et par groupes changés (portage de slot_delta.gd). L'XP, le palier et le
 * niveau partent toujours ensemble : une barre à moitié à jour montrerait un faux niveau.
 */
struct BESTSLAYER_API FBSNetSlotState
{
	enum : int32 { Level = 1, Wallet = 2, Rerolls = 4, Forge = 8, Pacts = 16, Motion = 32, Lead = 64, Run = 128, All = 255 };
	/** Vitesse, dash, saut, gravité, recharge du dash, vitesse d'attaque, recharge de compétence (facteurs, 0 à 10). */
	static constexpr int32 MotionStats = 7;
	static constexpr int32 NoLead = -2147483647;

	int32 Xp = 0;
	int32 XpNeeded = 0;
	int32 HeroLevel = 0;
	bool bEconomy = false;
	TArray<FBSNetAmount> Purse;
	/** Relances d'une offre de niveau, bonus compris, puis d'une offre de boss, sans eux. */
	int32 RerollsLeft = 0;
	int32 BossRerolls = 0;
	/** La forge est ouverte pour lui, et ce qu'il y a déjà fait : rangs, mutations, renforts, propositions tirées. */
	bool bForgeOpen = false;
	FBSForgeSnapshot Forged;
	int32 PactCount = 0;
	float MotionValues[MotionStats] = { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };
	/** Débordement : avance des ticks de l'invité sur l'hôte. */
	int32 LeadTicks = NoLead;
	FBSNetRun RunStats;

	/** Groupes qui diffèrent de Before. */
	int32 Changed(const FBSNetSlotState& Before) const;
	void Write(FBSNetWriter& W, int32 Groups) const;
	/** Applique les groupes reçus par-dessus l'état connu et les nomme dans OutGroups. */
	void Read(FBSNetReader& R, int32& OutGroups);
};

/** Offre de cartes d'un joueur. */
struct BESTSLAYER_API FBSNetOffer
{
	int32 Id = 0;
	bool bBoss = false;
	int32 Level = 0;
	TArray<FBSNetCard> Cards;
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R);
};

/** Ce qu'un joueur a à portée de main : invite d'interaction, et étal du Marchand s'il est au contact. Propre à chacun. */
struct BESTSLAYER_API FBSNetShop
{
	struct FItem
	{
		FBSNetCard Card;
		int32 Price = 0;
		bool bSold = false;
		/** Malédiction (Marchand Louche) et boniment ; vides sans. */
		FString Curse;
		FString Pitch;
		/** Remise, en %. */
		int32 Discount = 0;
	};
	static constexpr int32 StockMax = 8;
	/** Au contact d'un étal ouvert. */
	bool bOpen = false;
	TArray<FItem> Stock;
	/** « −12 % PV max : objet épique » ; vide : rien à portée. */
	FString Prompt;
	/** La touche d'interaction agit (sinon l'invite n'est qu'une information). */
	bool bPromptActs = false;
	/** Elle sert ici même ; sinon elle appelle le Forgeron. */
	bool bPromptTaken = false;
	bool operator==(const FBSNetShop& O) const;
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R);
};

enum class EBSNetSignal : uint8 { Enemy = 0, Object = 1, Rally = 2 };

/** Signal d'équipe : ce que montre un joueur aux autres. Mètres, repère du protocole. */
struct BESTSLAYER_API FBSNetSignal
{
	int32 Slot = 0;
	EBSNetSignal Kind = EBSNetSignal::Rally;
	FVector Pos = FVector::ZeroVector;
	/** Entité montrée (0 : aucune). */
	int32 Ref = 0;
	void Write(FBSNetWriter& W) const;
	/** Faux si le genre est inconnu ou le point hors de l'arène. */
	bool Read(FBSNetReader& R, double BoundM);
};

/** Demande d'un invité. L'hôte connaît son emplacement par sa liaison : il n'est pas dans le message. */
struct BESTSLAYER_API FBSNetRequest
{
	enum class EKind : uint8
	{
		OfferChoice = 0, Reroll = 1, OfferShown = 2, ForgeShown = 3, ForgeBuy = 4, MerchantBuy = 5, Signal = 6, PvpSend = 7, Interact = 8, Count = 9
	};
	EKind Kind = EKind::OfferChoice;
	/** Offre, et rang de la carte ou de l'article. */
	int32 Id = 0;
	int32 Index = 0;
	bool bOn = false;
	/** Objet vu par l'invité, achat de forge (et son bonus), ou envoi du Débordement et son affixe. */
	FString Text;
	FString Extra;
	FBSNetSignal Sig;
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R, double SignalBoundM);
};

/** Réponse à une demande. Reason : code de refus, vide si acceptée. */
struct BESTSLAYER_API FBSNetAnswer
{
	FBSNetRequest::EKind Kind = FBSNetRequest::EKind::OfferChoice;
	int32 Id = 0;
	int32 Index = 0;
	FString Reason;
	bool IsOk() const { return Reason.IsEmpty(); }
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R);
};

/** Fin de partie. */
struct BESTSLAYER_API FBSNetEnded
{
	enum class EResult : uint8 { Won = 0, Lost = 1, Abandoned = 2 };
	EResult Result = EResult::Lost;
	FString Reason;
	FBSNetRun Run;
	/** Débordement : équipe gagnante (0 aucune, 1 rouge, 2 bleue) et motif ; chaque poste en tire son résultat. */
	int32 PvpWinner = 0;
	FString PvpReason;
	/** Boss debout à la défaite (FBSNetCareer::CodeOf ; 0 : aucun) et la vie qui lui restait, en %. */
	int32 Boss = 0;
	int32 BossLeft = 0;
	/** Ce que chacun a fait, quatre au plus : le bilan d'équipe. */
	static constexpr int32 TeamMax = 4;
	TArray<FBSTeamMate> Team;
	void Write(FBSNetWriter& W) const;
	bool Read(FBSNetReader& R);
};
