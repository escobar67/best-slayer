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

/** Retrait des autres sons devant une annonce : attaque, tenue, relâche. La mêlée a un budget : au-delà, le creux se réduit. */
class BESTSLAYER_API FBSFxPush
{
public:
	/** Une annonce part ; celle d'un boss a son creux entier, budget épuisé ou non. */
	void Feed(const FBSFxPushRules& Rules, bool bBoss);
	/** Part du retrait (0 à 1), Dt s plus tard. */
	float Tick(const FBSFxPushRules& Rules, float Dt);
	float Now() const { return Share; }

private:
	float Share = 0.f;
	float HoldS = 0.f;
	float BossHoldS = 0.f;
	/** Secondes de creux dépensées, oubliées en Rules.BudgetOverS. */
	float SpentS = 0.f;
};

/**
 * De qui vient le son en cours de lancement : son recul, et s'il est du joueur de ce poste. Se lit à la source (le corps qui le lance),
 * pas au nom : le même coup est à moi ou à mon allié. Chez l'hôte comme chez l'invité, le corps d'un allié a un recul, le mien n'en a pas.
 */
struct BESTSLAYER_API FBSVoiceScope
{
	float Db = 0.f;
	bool bMine = false;
	/** Hauteur de plus, multipliée : la lame qui monte au fil du combo. */
	float Pitch = 1.f;

	/** Un corps lance ses sons avec InDb de recul ; bHero faux : ce n'est pas un héros (pas d'un ennemi, matière touchée). */
	FBSVoiceScope Open(float InDb, bool bHero) const;
};

struct BESTSLAYER_API FBSDangerMix
{
	/** Ce que l'événement annonce : jamais retiré, lui. Une annonce non prioritaire (soin du Soigneur) n'est pas un danger. */
	static EBSDangerCall Of(const FBSAudioConfig& Cfg, const FString& EventId, int32 Priority);
	/** L'attaque annoncée peut toucher le héros là où il est : jamais baissée. */
	static bool Covers(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM);
	/** Gravité d'une annonce, petit = grave : boss, puis ce qui couvre le héros (le plus près d'abord), puis le reste. MateDistM < 0 : pas d'allié. */
	static float Score(const FBSDangerRules& Rules, const FString& EventId, EBSDangerCall Kind, float DistM, float MateDistM, bool bBehind);
	/** Au premier plan : toute sa force. Sinon Rules.OtherDb et Rules.OtherHz. Sans règle, tout y est ; ce qui couvre le héros, toujours. */
	static bool Front(const FBSDangerRules& Rules, bool bCovers, int32 Rank);
	/** La foule peut baisser ce son : ni une annonce, ni l'interface, ni un événement d'Events, ni un son du joueur. */
	static bool InCrowd(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, bool bMine);
	/** Baisse (dB ≤ 0) d'un son de la foule né parmi Voices sons en cours, dont Closer autres de la foule sont plus près du héros. */
	static float CrowdDb(const FBSFxPushRules& Rules, int32 Priority, int32 Voices, int32 Closer);
	/** Creux propre à un son (dB ≤ 0) : 0 pour une annonce et pour l'interface, Rules.MineDb au plus pour un son du joueur. */
	static float PushDb(const FBSFxPushRules& Rules, const FBSSoundEventDef& Ev, EBSDangerCall Kind, int32 Priority, bool bMine);
	/** Creux du moment d'un son né il y a AgeS s : son claquement passe entier, puis sa queue s'efface. */
	static float DipDb(const FBSFxPushRules& Rules, float PushDb, float Share, float AgeS);
	/** Passe-bas (Hz) d'un son du monde ; 0 : aucun. */
	static float FilterHz(const FBSDangerRules& Rules, EBSDangerCall Kind, bool bFront, bool bBehind);
	/** Compresseur général : celui de la mêlée, ou celui de la nuit (−18 dB, 4:1, +4 dB) quand le joueur le demande. */
	static FBSMasterDynamics Dynamics(const FBSAudioConfig& Cfg, bool bNight);
};
