#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Vfx/BSBuildForms.h"
#include "BSBuildFormComponent.generated.h"

class ABSVfxWorld;
class ACharacter;
struct FBSBrecheEventInfo;
struct FBSDemain9EventInfo;
struct FBSSevereEventInfo;

/**
 * Forme des transformations sur le corps d'un héros (Data/formes_armes.json) : l'arme changée suit le modèle, chaque coup et chaque
 * geste prend sa forme. Le même composant sert au joueur, à l'allié, à l'adversaire du duel et à la reprise d'une partie : il naît
 * dans UBSMatchHeroRig::TakeSpecial, que toutes les machines appellent. Présentation seulement : aucun dégât ne part d'ici.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSBuildFormComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSBuildFormComponent();

	/** Hero porte la forme de cette transformation, si elle en a une. */
	static void Wear(ACharacter& Hero, FName Kit, const FString& FormId);
	/** Un coup du Fantassin part : vrai si sa forme remplace l'arc d'origine. */
	static bool Swing(const AActor* Hero, const FBSFormSwing& S);
	/** Vrai si une forme remplace les coups de ce héros. */
	static bool Replaces(const AActor* Hero);
	/** Un geste d'objet se montre : vrai si la forme le dessine elle-même. */
	static bool Cue(const AActor* Hero, const FBSItemCue& Cue);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Follow(ACharacter& Hero);
	/** Dessine dans le bon monde d'effets et porte ce qui attend. */
	void Settle(ACharacter& Hero);
	void PlaceAll();
	TArray<FBSFormHold> Holds(EBSFormAnchor Anchor) const;
	bool Bone(const TCHAR* Suffix, FVector& Out) const;
	FName DrawKey() const;
	/** Un coup lu dans un kit : du buste, à plat. */
	void KitSwing(const FVector& Dir, float ReachCm, float HalfDeg, int32 Step);

	UFUNCTION() void HandleSevere(const FBSSevereEventInfo& Event);
	UFUNCTION() void HandleDemain(const FBSDemain9EventInfo& Event);
	UFUNCTION() void HandleBreche(const FBSBrecheEventInfo& Event);

	FBSFormShow Show;
	FName HeroId;
	TArray<FString> Pending;
	TWeakObjectPtr<ABSVfxWorld> Air;
	/** Os déjà trouvés, par la fin de leur nom. */
	mutable TMap<FString, FName> Bones;
	bool bBody = true;
	bool bFollows = false;
};
