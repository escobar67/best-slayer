#pragma once

#include "CoreMinimal.h"

/** Héros dans un instantané (positions en mètres, repère du protocole). */
struct BESTSLAYER_API FBSNetHeroState
{
	/** Drapeaux d'un héros (valeurs du protocole). */
	enum : int32 { Dead = 1, Dashing = 2, Attacking = 4, Absent = 8, Invulnerable = 16, Blinking = 32 };

	int32 Slot = 0;
	FVector Pos = FVector::ZeroVector;
	double Yaw = 0.0;
	float Hp = 0.f;
	float HpMax = 0.f;
	int32 Flags = 0;
	/** Parts de 0 à 1 : jauge d'ultime, recharge du dash, recharge de la compétence. */
	float Ult = 0.f;
	float DashCd = 0.f;
	float SkillCd = 0.f;
};

/** Ennemi ou boss dans un instantané. */
struct BESTSLAYER_API FBSNetEntityState
{
	int32 Id = 0;
	FVector Pos = FVector::ZeroVector;
	double Yaw = 0.0;
	/** Part des PV max (0 à 1) et sa forme sur 16 bits, celle que compare l'empreinte. */
	float HpRatio = 0.f;
	int32 HpQ = 0;
	/** Phase d'IA d'un ennemi ou état d'un boss. */
	int32 State = 0;
};

/** Instantané du monde : ce que l'hôte envoie 20 fois par seconde. */
struct BESTSLAYER_API FBSNetSnapshot
{
	uint32 Tick = 0;
	bool bHasHash = false;
	uint32 Hash = 0;
	TArray<FBSNetHeroState> Heroes;
	TArray<FBSNetEntityState> Entities;
};

/**
 * Codec d'instantanés (portage de snapshot_codec.gd) : un seul datagramme de moins de MaxBytes (MTU d'un tunnel).
 * En-tête 12 o, héros 20 o, entité 12 o, petit-boutiste. Fonctions pures.
 */
namespace BSNetSnapshotCodec
{
	constexpr int32 HeaderBytes = 12;
	constexpr int32 HeroBytes = 20;
	constexpr int32 EntityBytes = 12;
	constexpr int32 MaxBytes = 1200;
	constexpr int32 MaxHeroes = 4;

	/** Entités au plus après Heroes héros. */
	constexpr int32 MaxEntities(int32 Heroes) { return (MaxBytes - HeaderBytes - Heroes * HeroBytes) / EntityBytes; }
	/** Part des PV max sur 16 bits. */
	BESTSLAYER_API int32 HpQ(double Ratio);
	/** Écrit l'instantané ; les entités au-delà de MaxEntities (les moins prioritaires) sont coupées. */
	BESTSLAYER_API TArray<uint8> Encode(const FBSNetSnapshot& Snap, const FVector& Lo, const FVector& Hi);
	/** Lit un instantané ; faux si la taille ou les nombres annoncés ne tombent pas juste. */
	BESTSLAYER_API bool Decode(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, FBSNetSnapshot& Out);
	/** Empreinte FNV-1a des couples (identifiant, PV quantifiés) triés par identifiant : la même chez deux postes d'accord. */
	BESTSLAYER_API uint32 HashOf(const TArray<FBSNetEntityState>& Entities);
}
