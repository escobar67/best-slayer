#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Hub/BSForgeNotice.h"
#include "Hub/BSForgeScreen.h"
#include "Hub/BSForgeSession.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/UniquePtr.h"
#include "BSForgeSubsystem.generated.h"

class ABSMatchDirector;
class FBSRunProgression;
class UBSMenuTextures;
struct FBSPlayerProgress;

/** Affiche l'avis « Forge ouverte » par-dessus le HUD ; ne prend ni souris ni clavier. */
UCLASS()
class BESTSLAYER_API UBSForgeNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Tenus par UBSForgeSubsystem, qui retire le widget avant de les libérer. */
	const FBSForgeNotice* Notice = nullptr;
	const FBSMenuTexts* Texts = nullptr;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** L'arène, floutée derrière l'écran du Forgeron. */
UCLASS()
class BESTSLAYER_API UBSForgeBackdrop : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
};

/**
 * Forge d'une partie complète : ouverte par [Interagir] en préparation et entre deux vagues (ABSMatchDirector::PressInteract),
 * elle fige la partie en solo, paie sur la bourse de la partie et reporte aussitôt les stats sur le héros. Tient aussi le
 * compte des objets pris : c'est lui qui annonce et pose les transformations (Bourreau, Orage, Colosse…).
 *
 * Toutes les règles sont dans FBSForgeSession (sans moteur). Console : `bs.Forge` ouvre l'écran, `bs.Forge riche` remplit
 * d'abord la bourse.
 */
UCLASS()
class BESTSLAYER_API UBSForgeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	/** Ouvre le Forgeron ; faux si rien ne s'est passé (hors partie, partie finie, héros à terre). */
	bool TryOpen();
	bool IsForgeOpen() const { return Screen.IsValid(); }
	/** Console : de quoi tout essayer. */
	void FillPurse();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool LoadForgeData();
	/** Session du joueur de ce poste, créée au premier besoin, rebranchée si ses stats ont été recréées. */
	FBSForgeSession* Session();
	ABSMatchDirector* Director() const;
	FBSRunProgression* Run() const;
	const FBSPlayerProgress* LocalPlayer() const;
	int32 Slot() const;
	FBSForgeAccess Access() const;
	void HandleItem(int32 TakenSlot, const FBSItemDef& Item);
	void Announce(const FBSTransformationDef& Gained);
	void HandleEvent(const FBSMenuEvent& Event);
	void PushSheet(FBSForgeSession& Forge);
	void SyncHero() const;
	void TickNotice(float DeltaTime);
	void Close();

	FBSForgeData Data;
	bool bDataTried = false;
	bool bDataOk = false;
	TUniquePtr<FBSForgeSession> Forged;
	/** Partie et stats sur lesquelles la session a travaillé. */
	const FBSRunProgression* SeenRun = nullptr;
	const FBSHeroStats* SeenStats = nullptr;
	FDelegateHandle ItemHandle;

	TSharedPtr<FBSForgeScreen> Screen;
	UPROPERTY(Transient) TObjectPtr<UBSForgeBackdrop> Backdrop;
	UPROPERTY(Transient) TObjectPtr<UBSForgeNoticeWidget> NoticeWidget;
	FBSForgeNotice Notice;
	/** Images de l'écran lues d'avance, une par image du jeu, au premier appel du Forgeron. */
	TArray<FString> Preloads;
	bool bPreloadListed = false;
	void TickPreload();
	/** Prix et bourse ne changent pas à chaque image : relus quatre fois par seconde. */
	float AffordWait = 0.f;
	/** Fermée d'un appui tenu : la répétition de la touche ne la rouvre pas. */
	bool bWaitRelease = false;
	double ClosedAt = -10.0;
	double RefusedAt = -10.0;
};
