#pragma once

#include "Core/BSSettingsStore.h"
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UObject/Object.h"
#include "BSInputBinder.generated.h"

class APlayerController;
class UInputAction;
class UInputMappingContext;

/** Une commande du jeu et son action Unreal. Id : ceux de BSSettingsModel::Actions, ou « move » et « look » pour les deux axes. */
USTRUCT()
struct BESTSLAYER_API FBSBoundAction
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<UInputAction> Action;
	FString Id;

	FBSBoundAction() = default;
	FBSBoundAction(const TCHAR* InId, UInputAction* InAction) : Action(InAction), Id(InId) {}
};

/**
 * Pose les touches choisies par le joueur dans un contexte d'entrées, puis le tient à jour quand il en change. Ne touche
 * qu'aux actions qu'on lui confie : les touches fixes des menus et de l'étal restent.
 *
 *   Binder = NewObject<UBSInputBinder>(this);                       // UPROPERTY du contrôleur
 *   Binder->Setup(this, Mapping, {{TEXT("move"), MoveAction}, {TEXT("attack"), AttackAction}}, {PauseAction});
 */
UCLASS()
class BESTSLAYER_API UBSInputBinder : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Yielding : actions à touche fixe qui cèdent la leur si le joueur la choisit (P pour la pause ; Échap reste toujours).
	 * À appeler une fois le contexte rempli ; sans réglages (éditeur, essai), pose les touches de départ.
	 */
	void Setup(APlayerController* InPlayer, UInputMappingContext* InContext, const TArray<FBSBoundAction>& InBound,
		const TArray<UInputAction*>& InYielding = TArray<UInputAction*>());
	/** Repose tout ; inutile après un changement de réglages, déjà suivi. */
	void Rebuild();
	/** Nom de touche des réglages, depuis celui qu'Unreal annonce (capture dans l'écran des options). */
	static std::string NameOf(const FKey& Key);
	/**
	 * Chiffre du haut du clavier, 1 à 9, ou 0 sinon. Sur un AZERTY, Unreal nomme ces touches par leur signe sans Maj
	 * (« & », « é », « " »…) et non One, Two, Three.
	 */
	static int32 DigitOf(const FKey& Key);
	/** L'autre nom AZERTY du chiffre 1 à 9, à poser à côté de EKeys::One à EKeys::Nine. */
	static FKey AzertyDigit(int32 Digit);
	/** Le joueur vient d'enfoncer une de ses touches pour cette action : écrans et stations qui n'ont pas d'action Unreal. */
	static bool WasJustPressed(const APlayerController& From, const TCHAR* Id, bool bKeyboardOnly = false);
	/** Première touche qui déclenche encore une action, fixe ou non, prête à afficher (« 1 », ou « ← » si 1 est prise) ; « — » sinon. */
	FString LabelOf(const UInputAction* Action, bool bGamepad) const;

	virtual void BeginDestroy() override;

private:
	UPROPERTY(Transient) TWeakObjectPtr<APlayerController> Player;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Context;
	UPROPERTY(Transient) TArray<FBSBoundAction> Bound;
	/** Touches fixes d'origine de chaque action qui peut céder. */
	UPROPERTY(Transient) TArray<FBSBoundAction> Yielding;
	TArray<FKey> YieldingKeys;
	FDelegateHandle ChangedHandle;

	UInputAction* Find(const FString& Id) const;
	void Map(UInputAction* Action, const FKey& Key, EBSMapKind Kind);
	void HandleSettings(EBSSettingsPart Part);
	void Unfollow();
};
