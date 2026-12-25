#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/** Façon dont les survivants d'une vague cèdent l'arène au boss qui arrive : chaque boss a la sienne. */
enum class EBSExitStyle : uint8
{
	None,
	/** Contremaître : la porte cogne, ils détalent dans l'autre sens. */
	Flee,
	/** Mère-Crachat : figés sous son ombre, soufflés par sa chute. */
	Blast,
	/** Grand Recycleur : arrachés au sol par l'aimant, avalés avec la ferraille. */
	Magnet,
	/** Astrarique : ils perdent leur poids, puis la Faille les aspire. */
	Rift
};

/** `bosses.json > <boss> > retreat` (réglage Unreal) ; absent : les survivants restent et se battent. */
struct BESTSLAYER_API FBSExitTuning
{
	EBSExitStyle Style = EBSExitStyle::None;
	/** Départ du premier et retard du plus éloigné du boss (s), en arrivée entière et courte. */
	float StartS = 0.f, SpreadS = 0.f;
	/** Durée du départ de chacun (s). */
	float MoveS = 1.f;
	/** Course ou souffle (m/s), hauteur prise (m). */
	float SpeedMS = 8.f, LiftM = 0.f;

	static FBSExitTuning Load(const FBSFlatJson& Bosses, const FString& BossId, bool bShort);
	bool IsOn() const { return Style != EBSExitStyle::None; }
	/** Instant où le dernier est parti (s). */
	float LastS() const { return StartS + SpreadS + MoveS; }
};

/**
 * Départ d'un survivant, à l'arrivée du boss. Dès le premier pas il ne prépare et ne porte plus aucun coup ; il se laisse
 * encore frapper. Au bout, il meurt sans auteur : seule son expérience reste. Logique pure, cm et s.
 */
struct BESTSLAYER_API FBSSurvivorExit
{
	EBSExitStyle Style = EBSExitStyle::None;
	FVector From = FVector::ZeroVector;
	/** Point du boss : porte, point de chute, aimant, bouche de la Faille. */
	FVector Heart = FVector::ZeroVector;
	/** Loin du boss, à plat. */
	FVector Away = FVector(1, 0, 0);
	float StartS = 0.f, MoveS = 1.f, SpeedCm = 0.f, LiftCm = 0.f;

	/** Rank : 0 pour le plus proche du boss, 1 pour le plus éloigné. */
	static FBSSurvivorExit Plan(const FBSExitTuning& Tuning, const FVector& Feet, const FVector& Centre, float Rank);
	bool IsOn() const { return Style != EBSExitStyle::None; }
	bool IsOver(float T) const { return T + 1e-4f >= StartS + MoveS; }
	/** Course à plat (cm/s) : il court lui-même et contourne le décor. */
	FVector Run(float T) const;
	/** Pieds à T, pour un corps emporté ; égal à From avant StartS. */
	FVector FeetAt(float T) const;
};
