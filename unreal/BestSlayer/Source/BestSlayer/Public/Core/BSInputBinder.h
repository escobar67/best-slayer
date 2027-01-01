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
	/** Le joueur vient d'enfoncer une de ses touches pour cette action : écrans et stations qui n'ont pas d'action Unreal. */
	static bool WasJustPressed(const APlayerController& From, const TCHAR* Id, bool bKeyboardOnly = false);
	/** Le joueur vient de relâcher une de ses touches pour cette action. */
	static bool WasJustReleased(const APlayerController& From, const TCHAR* Id);
	/** Une touche du joueur pour cette action est tenue. */
	static bool IsDown(const APlayerController& From, const TCHAR* Id);
	/** Cette touche commande cette action, telle que le joueur l'a réglée. */
	static bool IsKeyOf(const FKey& Key, const TCHAR* Id);
	/** Zone morte choisie par le joueur, la même pour tous les sticks. */
	static float StickDeadZone();
	/** Touche qui déclenche encore une action, fixe ou non, prête à afficher (« 1 », ou « Pavé 1 » si 1 est prise) ; « — » sinon. */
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
	/** Zone morte écrite dans les lignes du moment ; négative : aucun stick posé. */
	float PosedZone = -1.f;

	UInputAction* Find(const FString& Id) const;
	void Map(UInputAction* Action, const FKey& Key, EBSMapKind Kind);
	void HandleSettings(EBSSettingsPart Part);
	void Unfollow();
};
