#pragma once

#include "CoreMinimal.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpConfig.h"

/** Motif de refus d'un envoi, ou None s'il part (pvp_match_state.gd, debordement_director.gd). */
enum class EBSPvpRefusal : uint8
{
	None,
	/** Envoi inconnu, absent du menu, ou partie finie. */
	Unknown,
	/** Pas encore ouvert. */
	Locked,
	/** Plafond d'envois par minute ou d'envoyés vivants. */
	Cap,
	/** Moitié visée pleine (CA-P17). */
	Full,
	/** Rancune insuffisante. */
	Funds,
	Cooldown,
	/** Malédiction déjà en cours chez l'adversaire. */
	Active,
	/** Un autre envoi attend déjà la confirmation. */
	Pending,
	/** Demande posée : elle attend l'accord d'un allié. */
	Confirm,
	/** Personne n'a confirmé à temps. */
	Unconfirmed,
	/** Le demandeur ne se confirme pas lui-même. */
	Self,
	/** Rien à confirmer. */
	Nothing,
};

/** Résultat d'une tentative d'envoi. */
struct BESTSLAYER_API FBSPvpSendResult
{
	bool bOk = false;
	EBSPvpRefusal Reason = EBSPvpRefusal::None;
	int32 Price = 0;
	int32 Units = 0;
	/** Palier de rattrapage de l'envoyeur au départ (0, 1, 2). */
	int32 Tier = 0;
	/** Affixe parti (Champion) ; vide sinon. */
	FString Affix;
};

namespace BSPvpTeams
{
	inline int32 Index(EBSPvpTeam Team) { return Team == EBSPvpTeam::Rouge ? 0 : 1; }
	inline EBSPvpTeam At(int32 I) { return I == 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu; }
	/** Emplacements impairs = Rouge, pairs = Bleu (pvp_hero_combat.gd > team_for_slot). */
	inline EBSPvpTeam ForSlot(int32 Slot) { return Slot % 2 != 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu; }
}

/**
 * État économique d'une partie (portage de `pvp_match_state.gd`) : Rancune, envois récents, envoyés vivants, paliers de
 * rattrapage et prime. Les chiffres viennent de BSPvpEconomy ; un refus ne débite jamais la Rancune.
 * Exemple : State.AddKill(Rouge, 2, false, 1.5f); State.TrySend(Rouge, « pack », 120, 3) → bOk, Price 8, Units 4.
 */
class BESTSLAYER_API FBSPvpMatchState
{
public:
	FBSPvpMatchState() = default;
	FBSPvpMatchState(const FBSDebordementConfig& InDeb, const FBSPvpEconomyConfig& InEco) : Deb(InDeb), Eco(InEco) {}

	void AdvanceClock(float NowS) { Clock = NowS; }
	/** Monstre natif tué par Team : Rancune de base avec fraîcheur. */
	void AddKill(EBSPvpTeam Team, float Xp, bool bElite, float AgeS);
	/** Vague vidée par Team : bonus de vague propre sur la somme de ses kills. */
	void AddCleanWave(EBSPvpTeam Team, float KillSum, float ClearedAfterS);
	/** Rancune versée hors kills (boss commun) : ne compte pas dans le revenu propre, comme dans Godot. */
	void AddRancune(EBSPvpTeam Team, float Amount) { Rancune[BSPvpTeams::Index(Team)] += Amount; }
	/** Monstres que pose l'envoi (0 pour une malédiction ou le cadeau). */
	int32 SendMonsters(const FString& Kind, int32 Wave) const;
	/** Motif de refus s'il était demandé maintenant (Locked, Cap, Full, Funds) ; Room < 0 = non vérifié. */
	EBSPvpRefusal SendRefusal(EBSPvpTeam Team, const FString& Kind, float NowS, int32 Wave, int32 Room = -1) const;
	/** Débite et compte l'envoi, ou le refuse. */
	FBSPvpSendResult TrySend(EBSPvpTeam Team, const FString& Kind, float NowS, int32 Wave, int32 Room = -1);
	/** Un envoyé de Sender est mort : la place est rendue, l'équipe visée touche la prime. Rend la prime versée. */
	float OnSentKilled(EBSPvpTeam Sender, float PriceShare, int32 SenderTier);
	/** Un envoyé de Sender est sorti sans être tué : place rendue, sans prime. */
	void ReleaseSent(EBSPvpTeam Sender);
	/** Pétards du cadeau posés chez Target : ils comptent dans le plafond d'envoyés vivants. */
	void ReserveSent(EBSPvpTeam Target, int32 Count) { SentAlive[BSPvpTeams::Index(Target)] += Count; }
	/** Paliers de rattrapage depuis les PV des Fanaux (en %) et les niveaux moyens. */
	void UpdateTiers(float CoreRouge, float CoreBleu, float LevelRouge, float LevelBleu);

	float GetRancune(EBSPvpTeam Team) const { return static_cast<float>(Rancune[BSPvpTeams::Index(Team)]); }
	int32 GetSentAlive(EBSPvpTeam Target) const { return SentAlive[BSPvpTeams::Index(Target)]; }
	int32 GetTier(EBSPvpTeam Team) const { return Tier[BSPvpTeams::Index(Team)]; }
	/** Invité : valeurs reçues de l'hôte. */
	void Show(EBSPvpTeam Team, float InRancune, int32 InTier) { Rancune[BSPvpTeams::Index(Team)] = InRancune; Tier[BSPvpTeams::Index(Team)] = InTier; }

private:
	struct FTimed
	{
		float At = 0.f;
		float Amount = 0.f;
	};
	/** Somme des 60 dernières secondes ; oublie les entrées plus vieilles. */
	float WindowSum(TArray<FTimed>& List) const;

	FBSDebordementConfig Deb;
	FBSPvpEconomyConfig Eco;
	/** En double comme les flottants de Godot : des milliers de petits gains ne dérivent pas. */
	double Rancune[2] = {0.0, 0.0};
	TArray<FTimed> Income[2];
	TArray<FTimed> BountyPaid[2];
	TArray<float> SendTimes[2];
	int32 SentAlive[2] = {0, 0};
	int32 Tier[2] = {0, 0};
	float Clock = 0.f;
};

/** Bilan d'un joueur pour l'écran de fin. */
struct BESTSLAYER_API FBSPvpPlayerSummary
{
	int32 Slot = 0;
	int32 HeroDamage = 0;
	/** Héros adverses mis à terre. */
	int32 Kos = 0;
	int32 Deaths = 0;
	float FanalDamage = 0.f;
};

/** Bilan d'une équipe. */
struct BESTSLAYER_API FBSPvpTeamSummary
{
	int32 Spent = 0;
	int32 Sends = 0;
	int32 Bosses = 0;
};

/** Bilan d'une partie (portage de `pvp_match_stats.gd`). Un emplacement ≤ 0 (inconnu) n'est jamais compté. */
class BESTSLAYER_API FBSPvpMatchStats
{
public:
	void AddHeroDamage(int32 Slot, int32 Amount);
	void AddFanalDamage(int32 Slot, float Amount);
	/** KillerSlot 0 : monstre, boss ou piège. */
	void AddKo(int32 KillerSlot, int32 VictimSlot);
	void AddSend(EBSPvpTeam Team, int32 Price);
	void AddBoss(EBSPvpWinner Team);
	FBSPvpPlayerSummary Player(int32 Slot) const;
	const FBSPvpTeamSummary& Team(EBSPvpTeam InTeam) const { return Teams[BSPvpTeams::Index(InTeam)]; }
	bool IsBlank() const;
	/** Invité : bilan reçu de l'hôte. */
	void ShowTeam(EBSPvpTeam InTeam, const FBSPvpTeamSummary& Told) { Teams[BSPvpTeams::Index(InTeam)] = Told; }
	void ShowPlayer(const FBSPvpPlayerSummary& Told) { Entry(Told.Slot) = Told; }

private:
	FBSPvpPlayerSummary& Entry(int32 Slot);
	TArray<FBSPvpPlayerSummary> Players;
	FBSPvpTeamSummary Teams[2];
};
