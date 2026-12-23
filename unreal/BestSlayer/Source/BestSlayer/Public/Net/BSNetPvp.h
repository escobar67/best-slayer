#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetTime.h"

struct FBSNetConfig;

/** État d'une équipe du Débordement envoyé aux invités. */
struct BESTSLAYER_API FBSNetPvpTeam
{
	/** Fanal : PV et PV max ; Alive : pression des ennemis vivants ; Rancune en réserve. */
	double Hp = 0.0;
	double HpMax = 0.0;
	double Alive = 0.0;
	double Rancune = 0.0;
	/** Temps restant de chaque malédiction (−1 : absente), dans l'ordre de BSNetPvpCodec::Curses. */
	double CurseLeft[2] = { -1.0, -1.0 };
	/** Motif de refus de chaque envoi du menu (indice dans BSNetPvpCodec::Reasons, 0 : possible). */
	TArray<int32> Menu;
};

/** État du mode Débordement (équipe 0 rouge, 1 bleue). */
struct BESTSLAYER_API FBSNetPvpState
{
	double Clock = 0.0;
	int32 Wave = 0;
	double Threshold = 0.0;
	bool bSudden = false;
	bool bFinished = false;
	bool bBreachOpen = false;
	bool bBreachWarn = false;
	int32 BreachIndex = -1;
	double BreachLeft = 0.0;
	int32 NextBoss = -1;
	FBSNetPvpTeam Teams[2];
	bool bBossAlive = false;
	double BossHp = 0.0;
	double BossHpMax = 0.0;
	double BossDamage[2] = { 0.0, 0.0 };
	/** Équipe gagnante (0 : aucune, 1 rouge, 2 bleue) et motif de fin (indice dans EndReasons). */
	int32 Winner = 0;
	int32 EndReason = 0;
};

/** Octets de l'état du Débordement (portage de pvp_state_codec.gd). */
namespace BSNetPvpCodec
{
	constexpr int32 Version = 1;
	constexpr int32 HeadBytes = 22;
	constexpr int32 TeamBytes = 15;
	constexpr int32 BossBytes = 16;
	constexpr int32 MenuMax = 16;
	/** Motif « unknown » : une entrée de menu manquante est fermée, jamais « envoi possible ». */
	constexpr int32 ReasonUnknown = 7;

	BESTSLAYER_API const TArray<FString>& Curses();
	BESTSLAYER_API const TArray<FString>& Reasons();
	BESTSLAYER_API const TArray<FString>& EndReasons();
	BESTSLAYER_API TArray<uint8> Encode(const FBSNetPvpState& State);
	BESTSLAYER_API bool Decode(const TArray<uint8>& Bytes, FBSNetPvpState& Out);
	/** Paquet dont les durées sont ramenées à la seconde : même clé, rien à renvoyer. */
	BESTSLAYER_API TArray<uint8> ChangeKey(const TArray<uint8>& Bytes);
}

/**
 * Rembobinage borné des coups directs entre héros (portage de pvp_rewind.gd) : l'hôte juge le coup d'un invité contre
 * la position que cet invité voyait. Le plafond protège la victime (net.json > pvp_rewind_max_ms).
 */
class BESTSLAYER_API FBSNetPvpRewind
{
public:
	explicit FBSNetPvpRewind(const FBSNetConfig& InConfig);

	/** Retard d'affichage du Débordement : jamais moins de deux périodes d'instantané. */
	static double InterpMs(const FBSNetConfig& Config, int32 Hz);
	static double RewindMs(double RttMs, const FBSNetConfig& Config, int32 Hz);
	/** Ticks de rembobinage, arrondis vers le bas. */
	static int32 TicksFor(double RttMs, const FBSNetConfig& Config, int32 Hz);

	/** Aller-retour mesuré d'un invité. */
	void SetRtt(int32 Slot, double RttMs, int32 Hz);
	/** Nouvelle partie : ni positions ni aller-retour. */
	void Reset();
	/** Oublie un emplacement (départ). */
	void Forget(int32 Slot);
	/** Fin du tick : positions des héros (Id = emplacement) et état des Brèches. */
	void Record(int64 Tick, const TArray<FBSNetPositionHistory::FEntry>& Heroes, bool bDuelsOpen);
	/** Position de Victim vue par Attacker ; Current sans rembobinage. */
	FVector PastPosition(int32 Victim, int32 Attacker, const FVector& Current) const;
	/** Les duels étaient-ils ouverts au tick que voyait Attacker ? */
	bool DuelOpenAt(int32 Attacker, bool bFallback) const;
	int32 TicksOf(int32 Slot) const { return Slot >= 0 && Slot < 9 ? Ticks[Slot] : 0; }

private:
	struct FDuel { int64 Tick = 0; bool bOpen = false; };
	const FBSNetConfig& Config;
	FBSNetPositionHistory History;
	TArray<FDuel> Duels;
	int64 Now = 0;
	int32 Ticks[9] = {};
};
