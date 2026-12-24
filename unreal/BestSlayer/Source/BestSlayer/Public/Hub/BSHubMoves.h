#pragma once

#include "CoreMinimal.h"

/**
 * Enchaînements du Fantassin reconnus par l'atelier du hub, SANS moteur (hub.gd > _record_training_hit) : reprise après
 * une percée, finisher après une plongée, tranche ou percée portée par la lame rappelée.
 */
class BESTSLAYER_API FBSHubMoves
{
public:
	/** Entre la touche qui ouvre l'enchaînement et celle qui le suit (s) : récupération, fenêtre de combo et armement. */
	static constexpr float LinkS = 0.95f;

	/** Un coup porté au mannequin : objectifs atteints en plus de son étiquette. bReturnCut : le coup porte la Tranche de retour. */
	TArray<FString> Read(const FString& Tag, bool bReturnCut, float Now);

private:
	enum class EOpener : uint8 { None, Dash, Plunge };
	EOpener Opener = EOpener::None;
	float OpenedAt = 0.f;
};
