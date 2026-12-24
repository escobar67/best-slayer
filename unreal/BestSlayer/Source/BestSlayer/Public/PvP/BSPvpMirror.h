#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpMatchState.h"

/**
 * Une partie de Débordement vue de loin : tout ce que l'écran d'un invité montre et que lui seul ne peut pas calculer.
 * L'hôte la relève (FBSPvpMatch::ReadMirror), l'invité la suit (FBSPvpMatch::FollowMirror). Les instants sont absolus, sur
 * l'horloge de la partie : rien à renvoyer quand le temps passe.
 */
struct BESTSLAYER_API FBSPvpMirrorState
{
	/** Demande d'envoi qui attend un allié ; Kind : rang dans le menu, −1 : aucune. */
	struct FPending
	{
		int32 Kind = -1;
		FString Affix;
		int32 BySlot = 0;
		float Price = 0.f;
		float AskedAt = 0.f;
		bool operator==(const FPending& O) const { return Kind == O.Kind && Affix == O.Affix && BySlot == O.BySlot && Price == O.Price && AskedAt == O.AskedAt; }
	};
	struct FLine
	{
		EBSPvpRefusal Reason = EBSPvpRefusal::Unknown;
		/** Instant où l'envoi redevient possible ; 0 : pas de recharge. */
		float ReadyAt = 0.f;
		bool operator==(const FLine& O) const { return Reason == O.Reason && ReadyAt == O.ReadyAt; }
	};
	struct FCurse
	{
		int32 Kind = -1;
		float Until = 0.f;
		bool operator==(const FCurse& O) const { return Kind == O.Kind && Until == O.Until; }
	};
	struct FTeam
	{
		float FanalHp = 0.f;
		float Weight = 0.f;
		float Rancune = 0.f;
		int32 Tier = 0;
		int32 Wave = 0;
		/** Une ligne par envoi du menu, dans son ordre. */
		TArray<FLine> Menu;
		FPending Pending;
		TArray<FCurse> Curses;
		FBSPvpTeamSummary Summary;
		bool operator==(const FTeam& O) const;
	};
	struct FGift
	{
		int32 Id = 0;
		EBSPvpTeam Target = EBSPvpTeam::Rouge;
		FVector2D At = FVector2D::ZeroVector;
		float Born = 0.f;
		float Until = 0.f;
		bool operator==(const FGift& O) const;
	};

	/** Tick de l'hôte et horloge de la partie à ce tick. */
	int64 Tick = 0;
	double Clock = 0.0;
	bool bSudden = false;
	bool bFinished = false;
	EBSPvpWinner Winner = EBSPvpWinner::Nul;
	FString Reason;
	FTeam Teams[2];
	bool bBoss = false;
	float BossHp = 0.f;
	float BossMax = 0.f;
	float BossDealt[2] = {0.f, 0.f};
	/** Créneaux de boss déjà sortis, un bit par créneau. */
	int32 BossSlots = 0;
	TArray<FGift> Gifts;
	/** Instant du retour de chaque emplacement (1 à 4) à terre ; négatif : debout. */
	float BackAt[4] = {-1.f, -1.f, -1.f, -1.f};
	/** Bilan des joueurs, une fois la partie finie. */
	TArray<FBSPvpPlayerSummary> Players;
	/** Monstres éliminés par chaque emplacement (1 à 4), une fois la partie finie : le directeur seul les compte. */
	int32 Kills[4] = {0, 0, 0, 0};

	/** Même partie, à l'horloge près. */
	bool SameAs(const FBSPvpMirrorState& O) const;
};

/** Demande d'un joueur invité, à porter à l'hôte. Kind vide : il confirme l'envoi en attente. */
struct BESTSLAYER_API FBSPvpAsk
{
	FString Kind;
	FString Affix;
};
