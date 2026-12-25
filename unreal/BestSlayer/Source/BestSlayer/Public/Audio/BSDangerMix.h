#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioTypes.h"

/**
 * Le danger se détache de la mêlée (audit du 2026-12-25, B1, I3, I10) : règles pures, testées dans le cloud. Tout se lit dans
 * la place des sons et du héros local : l'hôte et l'invité entendent chacun leur propre hiérarchie, sans message réseau.
 * Contrôle à l'échelle d'un combat : unreal/tools/check_melee_mix.py, qui rejoue ces règles.
 */

enum class EBSDangerCall : uint8 { None, Enemy, Boss };

/** Annonces en cours : combien comptent plus que la nouvelle. */
class BESTSLAYER_API FBSDangerRank
{
public:
	/** Une annonce part de At : sa gravité (Score, petit = grave) entre au tableau. Rend son rang, 0 = la plus grave. */
	int32 Take(const FBSDangerRules& Rules, const FVector& At, float Score, int64 NowMs);

private:
	struct FCall
	{
		FVector At = FVector::ZeroVector;
		float Score = 0.f;
		int64 Ms = 0;
	};
	TArray<FCall> Calls;
};

/** Retrait des autres sons devant une annonce : attaque, tenue, relâche. */
class BESTSLAYER_API FBSFxPush
{
public:
	void Feed(const FBSFxPushRules& Rules);
	/** Part du retrait (0 à 1), Dt s plus tard. */
	float Tick(const FBSFxPushRules& Rules, float Dt);
	float Now() const { return Share; }

private:
	float Share = 0.f;
	float HoldS = 0.f;
};

struct BESTSLAYER_API FBSDangerMix
{
	/** Ce que l'événement annonce : jamais retiré, lui. Une annonce non prioritaire (soin du Soigneur) n'est pas un danger. */
	static EBSDangerCall Of(const FBSAudioConfig& Cfg, const FString& EventId, int32 Priority);
	/** Gravité d'une annonce : distance au héros rapportée à la portée de l'attaque ; MateDistM < 0 : pas d'allié. */
	static float Score(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM, float MateDistM, bool bBehind);
	/** Au premier plan : toute sa force. Sinon Rules.OtherDb et Rules.OtherHz. Sans règle, tout y est. */
	static bool Front(const FBSDangerRules& Rules, EBSDangerCall Kind, int32 Rank);
	/** Creux propre à un son (dB ≤ 0) : 0 pour une annonce et pour l'interface. */
	static float PushDb(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, int32 Priority);
	/** Creux du moment d'un son né il y a AgeS s : son claquement passe entier, puis sa queue s'efface. */
	static float DipDb(const FBSFxPushRules& Rules, float PushDb, float Share, float AgeS);
	/** Passe-bas (Hz) d'un son du monde ; 0 : aucun. */
	static float FilterHz(const FBSDangerRules& Rules, EBSDangerCall Kind, bool bFront, bool bBehind);
	/** Compresseur général : celui de la mêlée, ou celui de la nuit (−18 dB, 4:1, +4 dB) quand le joueur le demande. */
	static FBSMasterDynamics Dynamics(const FBSAudioConfig& Cfg, bool bNight);
};
