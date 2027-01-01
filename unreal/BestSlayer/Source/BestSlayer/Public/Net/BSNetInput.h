#pragma once

#include "CoreMinimal.h"

/** Trame d'entrée d'un héros pour un tick (portage d'input_frame.gd). Angles en radians, repère du protocole. */
struct BESTSLAYER_API FBSNetInputFrame
{
	/** Boutons (fronts montants dans Buttons, tenus dans Held). Drop : le jeu relâche le clic à la place du joueur, la charge se perd. */
	enum : int32 { Jump = 1, Dash = 2, Attack = 4, Skill = 8, Ultimate = 16, Interact = 32, Drop = 64, AllButtons = 127 };

	uint32 Tick = 0;
	/** Direction voulue, longueur 0 à 1. */
	FVector2D Move = FVector2D(0.0, 0.0);
	double Yaw = 0.0;
	int32 Buttons = 0;
	int32 Held = 0;
	/** Visée (viseur fixe) ; sans visée, le lacet et 0. */
	double AimYaw = 0.0;
	double AimPitch = 0.0;
	bool bHasAim = false;
	/** Place devant pour le pas imposé (m), mesurée chez le joueur ; négative : pas de cible. L'hôte la réduit, jamais l'inverse. */
	double StepRoomM = -1.0;
};

/** Paquet d'entrées (portage d'input_channel.gd) : les N dernières trames, pour survivre à une rafale de pertes. */
namespace BSNetInputCodec
{
	constexpr int32 HeaderBytes = 5;
	constexpr int32 FrameBytes = 10;
	/** Bit libre des boutons tenus : la trame porte une place de pas, d'un octet, rangée après les trames. */
	constexpr int32 StepBit = 128;
	/** Un cran de place (m), et la plus grande envoyée. */
	constexpr double StepUnitM = 0.02;
	constexpr int32 StepMax = 255;
	constexpr int32 MaxFrames = 16;
	/** Un tick plus vieux de plus de ResetGap ticks = compteur de l'invité remis à zéro, pas un doublon. */
	constexpr int64 ResetGap = 600;
	constexpr int32 MaxPending = 2 * MaxFrames;

	/** Seule la suite de ticks consécutifs qui finit par la dernière trame est gardée. */
	BESTSLAYER_API TArray<uint8> Encode(const TArray<FBSNetInputFrame>& Frames);
	/** Faux si le paquet est illisible. Les boutons inconnus sont effacés, la direction bornée à 1. */
	BESTSLAYER_API bool Decode(const TArray<uint8>& Bytes, TArray<FBSNetInputFrame>& Out);
	/** Trame telle que l'hôte la lira : le héros prédit simule celle-ci, sinon l'arrondi l'écarte de l'hôte. */
	BESTSLAYER_API FBSNetInputFrame AsReceived(const FBSNetInputFrame& Frame);
}

/** Côté invité : garde les dernières trames et fabrique le paquet du tick. */
class BESTSLAYER_API FBSNetInputSender
{
public:
	int32 FramesPerPacket = 9;
	TArray<uint8> Push(const FBSNetInputFrame& Frame);
	void Reset() { History.Reset(); }

private:
	TArray<FBSNetInputFrame> History;
};

/** Côté hôte, un par emplacement : trames nouvelles seulement, dans l'ordre, une par tick, retard borné, aucun appui perdu. */
class BESTSLAYER_API FBSNetInputReceiver
{
public:
	/** Trames en attente au plus avant fusion. */
	int32 BufferTicks = 3;
	/** Avance au plus d'une trame sur l'hôte (0 : pas de contrôle). */
	int32 MaxLeadTicks = 0;
	/** Dernier tick accepté (−1 : rien reçu). */
	int64 LastTick = -1;
	/** Pas de rattrapage encore permis au héros (−1 : pas initialisé). */
	int32 StepCredit = -1;
	// Compteurs du journal réseau
	int32 Received = 0;
	int32 Duplicates = 0;
	int32 Malformed = 0;
	int32 Merged = 0;
	int32 Ahead = 0;
	int32 Reanchored = 0;
	int32 BudgetDenied = 0;

	/** Lit un paquet ; renvoie le nombre de trames nouvelles. HostTick −1 : pas de contrôle d'avance. */
	int32 Receive(const TArray<uint8>& Bytes, int64 HostTick = -1);
	/** Trame à appliquer à ce tick ; faux s'il n'y a rien de neuf. */
	bool Pop(FBSNetInputFrame& Out);
	int32 Pending() const { return Buffer.Num(); }

private:
	bool LeadOk(int64 Tick, int64 HostTick);
	void MergeOldest();

	TArray<FBSNetInputFrame> Buffer;
	int64 LeadBase = 0;
	bool bHasLeadBase = false;
	int64 AheadSince = -1;
};

/** Ce que l'hôte fait jouer au héros d'un invité pendant un tick (portage de net_session.gd > host_inputs). */
struct BESTSLAYER_API FBSNetHostInputs
{
	/** Trames à appliquer, dans l'ordre : 0, 1, ou 2 pour rattraper un retard. */
	TArray<FBSNetInputFrame> Frames;
	/** Ticks d'attente de suite après celui-ci, à redonner au tick suivant. */
	int32 Held = 0;
	/** Vrai : le héros attend sur place au lieu de répéter une entrée devinée. */
	bool bHold = false;
};

namespace BSNetHostInputRules
{
	struct FTuning
	{
		int32 JitterTicks = 20;
		int32 CatchupAbove = 4;
		int32 HoldMaxTicks = 10;
		int32 BudgetMargin = 20;
	};

	/**
	 * Trames du tick. Héros prédit chez son invité : sans trame il attend (HoldMaxTicks au plus) ; au-delà de
	 * CatchupAbove trames en attente il en joue deux, dans la limite de son crédit de pas (au plus N + marge pas sur N
	 * ticks : envoyer deux trames par tick ne fait pas courir deux fois plus vite).
	 */
	BESTSLAYER_API FBSNetHostInputs Take(FBSNetInputReceiver& Rx, bool bPredicted, int32 HeldBefore, const FTuning& T);
}
