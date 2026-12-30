#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetBossFx.h"

class ABSBossBase;

/**
 * Coups des boss vus par ABSVfxWorld, au moment où il les montre : l'hôte les transmet, l'invité rappelle la même fonction. Une
 * ligne FTell ouvre chaque fonction de boss d'ABSVfxWorld ; ce qu'elle appelle à son tour n'est pas redit. Personne n'écoute en
 * solo. Le délégué est commun à tous les mondes : filtrer par Boss->GetWorld().
 */
namespace BSNetBossStrikes
{
	/** Longueurs et positions en cm, repère d'Unreal. */
	struct BESTSLAYER_API FStrike
	{
		const ABSBossBase* Boss = nullptr;
		EBSNetStrike Kind = EBSNetStrike::Impact;
		FName Feel;
		FVector At = FVector::ZeroVector;
		/** Selon le genre : rayon, rayon intérieur (couronne) ; ou départ, longueur, largeur. Seconds : durée de la coulée. */
		float SizeA = 0.f;
		float SizeB = 0.f;
		float SizeC = 0.f;
		float Seconds = 0.f;
		TArray<FVector> Dirs;
	};

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnStrike, const FStrike&);
	BESTSLAYER_API FOnStrike& OnStrike();

	class BESTSLAYER_API FTell
	{
	public:
		explicit FTell(const FStrike& Strike);
		~FTell();
		FTell(const FTell&) = delete;
		FTell& operator=(const FTell&) = delete;
	};

	/** Forme du réseau (mètres). */
	FBSNetStrike ToNet(const FStrike& Strike, int32 BossId);
	/** Rejoue le coup sur la copie du boss. */
	void Replay(const ABSBossBase& Boss, const FBSNetStrike& Strike);
}
