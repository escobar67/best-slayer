#pragma once

#include "CoreMinimal.h"

/** Arrêts et mesures du tour du hub : logique sans moteur. */
namespace BSHubTour
{
	struct FStop
	{
		const TCHAR* Name;
		/** Repère du hub (m, axes de Godot), mêmes vues que unreal/tools/hub_preview.py : les images se comparent deux à deux. */
		FVector Eye = FVector(0.0, 0.0, 0.0);
		FVector Target = FVector(0.0, 0.0, 0.0);
		/** Vue de jeu : caméra et interface du héros, Eye et Target ignorés. */
		bool bGameView = false;
		/** Un coup part juste avant la capture (éclair du mannequin). */
		bool bStrike = false;
		/** Même image que la vue de jeu, lampes sans ombres : la différence donne leur coût. */
		bool bNoShadow = false;
	};
	BESTSLAYER_API const TArray<FStop>& Stops();

	struct FFrames
	{
		int32 Count = 0;
		float MeanMs = 0.f;
		float P99Ms = 0.f;
		float WorstMs = 0.f;
	};
	BESTSLAYER_API FFrames Measure(TArray<float> FrameMs);
}
