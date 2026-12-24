#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/BSHudModels.h"

/**
 * Couleurs de danger telles que ce joueur les voit (`src/core/danger_palette.gd > adapt`). Le jeu et le réseau gardent
 * toujours la couleur d'origine ; chaque affichage la traduit au moment de dessiner, donc l'option agit en pleine partie.
 * ABSVfxWorld tient le mode à jour d'après les options.
 *
 *   Material->SetVectorParameterValue(TEXT("Color"), BSVfxDanger::Seen(TelegraphColor));
 *
 * Ne jamais traduire deux fois : le jaune de la protanopie est assez proche de l'orange du feu pour changer encore.
 */
namespace BSVfxDanger
{
	/** Lit feedback.json > colorblind ; erreurs nommées, la palette garde alors ses valeurs de départ. */
	BESTSLAYER_API bool ReadPalette(const FBSFlatJson& Feedback, FBSDangerPalette& Out, TArray<FString>& OutErrors);
	BESTSLAYER_API void Set(const FBSDangerPalette& Palette, EBSColorblindMode Mode);
	BESTSLAYER_API EBSColorblindMode Mode();
	/** Couleur linéaire à montrer (opacité gardée) ; inchangée si ce n'est pas une couleur de danger. */
	BESTSLAYER_API FLinearColor Seen(const FLinearColor& Raw);
	/** Teinte de la marque d'arrivée d'un ennemi, par genre d'attaque (`wave_manager.gd > _marker_color`) : tirs vert acide,
	 *  explosions orange, soin nacre, corps à corps rouge. Couleur d'origine, à passer par Seen. */
	BESTSLAYER_API FLinearColor Arrival(const FString& TypeId);
	/** Comme Seen, pour une zone au sol : une teinte de danger assombrie (flaque d'acide) est reconnue et garde sa force. */
	BESTSLAYER_API FLinearColor SeenZone(const FLinearColor& Raw);
}
