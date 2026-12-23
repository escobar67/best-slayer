#pragma once

#include "CoreMinimal.h"
#include "Items/BSItemEffects.h"
#include "Vfx/BSVfxRecipes.h"

/**
 * Évite qu'une mort de masse noie l'écran : deux zones du même effet presque au même endroit et au même moment n'en font
 * qu'une à l'image, au-delà de quelques zones les suivantes s'allègent, et un même son ne part pas deux fois d'affilée.
 * Les états du héros (soin, bouclier brisé, second souffle) passent toujours. Ne touche jamais aux dégâts.
 */
class BESTSLAYER_API FBSItemCueGate
{
public:
	struct FAnswer
	{
		/** 1 = effet entier, 0 = rien à dessiner. */
		float Density = 1.f;
		bool bSound = true;
	};
	/** NowS : horloge des objets (s), jamais décroissante. */
	FAnswer Ask(const FBSItemCue& Cue, double NowS);

private:
	struct FSeen
	{
		FString Effect;
		FVector At = FVector(0, 0, 0);
		double AtS = 0.0;
		bool bHeard = false;
		bool bVital = false;
		EBSItemCue Shape = EBSItemCue::Burst;
		float AreaM2 = 0.f;
	};
	TArray<FSeen> Recent;
};

/** Traduit une réaction d'objet (FBSItemCue, en mètres) en effet : silhouette, couleur et son dans `vfx.json > items.look`. */
namespace BSItemCueFx
{
	/** Couleur affichée : celle de `items.look`, sinon Fallback (« #rrggbb »), sinon blanc. */
	BESTSLAYER_API FLinearColor ColorOf(const FBSVfxConfig& Config, const FString& Effect, const FString& Fallback);
	/** Son de la réaction quand le jeu n'en a pas prévu ; vide = aucun. */
	BESTSLAYER_API FString SoundOf(const FBSVfxConfig& Config, const FBSItemCue& Cue);
	/** État du héros (soin, bouclier, second souffle, coup prêt) : joué sur lui, il ne cède jamais à la foule. */
	BESTSLAYER_API bool IsVital(const FBSItemCue& Cue);
	/** Joue l'effet. Density de 0 à 1 : quantité de matière. */
	BESTSLAYER_API void Play(FBSVfxSim& Sim, const FBSVfxConfig& Config, const FBSItemCue& Cue, float Density = 1.f);
}
