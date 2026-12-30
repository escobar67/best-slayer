#pragma once

// Repères d'enchaînement au hub (hub.gd > _show_combo_cue) : écoute le héros porté et nomme l'ouverture au bon moment.

#include "CoreMinimal.h"
#include "Tutorial/BSReboundCoach.h"
#include "UObject/Object.h"
#include "BSHubComboCue.generated.h"

class APawn;
struct FBSDemain9EventInfo;
struct FBSSevereEventInfo;

DECLARE_DELEGATE_OneParam(FBSHubComboCueSaid, const FString& /*Kind*/);

UCLASS()
class BESTSLAYER_API UBSHubComboCue : public UObject
{
	GENERATED_BODY()

public:
	/** Nom du repère (« dash_followup », « return_cut_ready »…), traduit par BSTutorial::ComboTextFor. */
	FBSHubComboCueSaid OnCue;
	/** À chaque image : se branche une fois par corps ; un corps détruit emporte ses abonnements. */
	void Follow(const APawn* Hero);

private:
	TWeakObjectPtr<const APawn> Heard;
	/** Ouverture que la touche au but suivante rendra jouable. */
	FString Opening;
	FBSReboundCoach Coach;
	UFUNCTION() void HandleSevere(const FBSSevereEventInfo& Event);
	UFUNCTION() void HandleDemain9(const FBSDemain9EventInfo& Event);
	void Say(const FString& Kind) const { if (!Kind.IsEmpty()) { OnCue.ExecuteIfBound(Kind); } }
};
