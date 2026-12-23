#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Menus/BSMenuLoading.h"
#include "BSMenuTransit.generated.h"

class SWidget;
class UBSMenuTextures;
class UGameViewportClient;

/** Ce que le voile dessine ; partagé avec le fil qui l'anime pendant que l'ouverture d'une carte bloque le jeu. */
struct FBSMenuVeilState
{
	FBSMenuPassage Pass;
	FBSMenuTexts Texts;
	/** Gardées en vie par UBSMenuTransit. */
	UBSMenuTextures* Textures = nullptr;
};

/**
 * Passages d'une carte à l'autre (Lancer, Rejouer, Retour au hub, Accueil) : fondu au noir, ouverture, écran de chargement
 * si l'attente dépasse une seconde, fondu d'arrivée. Vit avec la partie lancée : le voile couvre l'ancienne carte, le
 * chargement et les premières images de la nouvelle, sans coupe entre les trois.
 */
UCLASS()
class BESTSLAYER_API UBSMenuTransit : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Couvre l'écran puis appelle OpenMap, une seule fois. Sans écran (serveur, tests), l'appelle tout de suite. Ignoré si un départ est déjà en cours. */
	static void Go(const UWorld* World, const FBSMenuLoadCard& Card, const FBSMenuTexts& Texts, TFunction<void()> OpenMap);
	/** Un départ est en cours : les menus de la carte que l'on quitte ne répondent plus. */
	static bool IsLeaving(const UWorld* World);
	/** Le voile cache tout l'écran : la partie attend, rien ne se joue sans être vu. */
	static bool IsHiding(const UWorld* World);
	/** Opacité du voile (0 à 1) : le son s'éteint et revient avec l'image. */
	static float Cover(const UWorld* World);

private:
	static UBSMenuTransit* Of(const UWorld* World);
	void Begin(const FBSMenuLoadCard& Card, const FBSMenuTexts& Texts, TFunction<void()> OpenMap);
	bool Step(float DeltaTime);
	void HandleMapLoaded(UWorld* LoadedWorld);
	void ShowVeil();
	void HideVeil();

	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	TSharedPtr<FBSMenuVeilState> State;
	TSharedPtr<SWidget> Veil;
	TWeakObjectPtr<UGameViewportClient> Viewport;
	TFunction<void()> Open;
	FTSTicker::FDelegateHandle StepHandle;
	FDelegateHandle LoadedHandle;
	bool bTuned = false;
	/** La carte s'est ouverte ; pris en compte à l'image suivante, quand plus aucun autre fil ne lit le passage. */
	bool bLoaded = false;
};
