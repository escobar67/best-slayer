#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Hub/BSForgeNotice.h"
#include "Hub/BSForgeScreen.h"
#include "Hub/BSForgeSeat.h"
#include "Hub/BSForgeSession.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "Templates/UniquePtr.h"
#include "BSForgeSubsystem.generated.h"

class ABSMatchDirector;
struct FBSRunSave;
class FBSGameRng;
class FBSRunProgression;
class UBackgroundBlur;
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

public:
	/** Le flou monte avec l'écran. */
	void Enter() { bLeaving = false; }
	/** Le flou et l'ombre se retirent, puis le widget s'enlève seul. */
	void Leave() { bLeaving = true; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient) TObjectPtr<UBackgroundBlur> Blur;
	float Share = 0.f;
	bool bLeaving = false;
};

/**
 * Partie rejointe chez un autre : l'hôte juge et encaisse, ce poste affiche. Posé par le réseau (UBSForgeSubsystem::Follow).
 * Tout est obligatoire sauf Say.
 */
struct BESTSLAYER_API FBSForgeRemote
{
	/** Copie locale du joueur : objets, bourse, stats reçues de l'hôte ; nullptr tant qu'elle n'est pas prête. */
	TFunction<const FBSPlayerProgress*()> Player;
	/** Envoie une demande d'achat (BSForgeOrder) ; la réponse revient par HearAnswer. */
	TFunction<void(const FString& Order)> Ask;
	/** L'écran s'ouvre ou se ferme : l'hôte retient la vague pendant ce temps. */
	TFunction<void(bool bOpen)> Shown;
	/** Annonce brève à l'écran (« la forge ouvre entre les vagues »). */
	TFunction<void(const FString& Text)> Say;
};

/**
 * Forge d'une partie complète : ouverte par [Interagir] en préparation et entre deux vagues (ABSMatchDirector::PressInteract),
 * elle fige la partie en solo, paie sur la bourse de la partie et reporte aussitôt les stats sur le héros. Tient aussi le
 * compte des objets pris ; les transformations (Bourreau, Orage, Colosse…) sont posées et annoncées par la partie (TakeItem).
 *
 * Toutes les règles sont dans FBSForgeSession (sans moteur). Console : `bs.Forge` ouvre l'écran, `bs.Forge riche` remplit
 * d'abord la bourse (absente du jeu livré).
 *
 * À plusieurs, chaque siège a sa session chez l'hôte. Le réseau appelle, chez l'hôte : SetSeatOpen quand un invité ouvre ou ferme
 * son écran, SeatView pour l'état à lui envoyer, BuyAs pour sa demande. Chez l'invité : Follow, puis HearView et HearAnswer.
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

	// --- Hôte ---
	/** Quelqu'un forge ou choisit une carte sur ce poste, ou forge à distance : la vague suivante l'attend (en coop seulement). */
	bool IsAnyoneBusy() const;
	/** L'invité de ce siège ouvre ou ferme son écran. */
	void SetSeatOpen(int32 Seat, bool bOpen);
	/** À envoyer à ce siège quand il change ; tire ses propositions si son écran est ouvert. Faux : pas de joueur. */
	bool SeatView(int32 Seat, FBSForgeSeatView& OutView);
	/** Achat demandé par ce siège : jugé, encaissé et posé ici. Renvoie la réponse à transmettre (BSForgeOrder::Reply). */
	FString BuyAs(int32 Seat, const FString& Order);
	/** Reporte les stats de ce siège sur son héros ; le poste local se passe du réseau. */
	TFunction<void(int32 Seat)> SyncSeat;

	// --- Invité ---
	void Follow(FBSForgeRemote InRemote) { Remote = MoveTemp(InRemote); }
	void HearView(const FBSForgeSeatView& View);
	void HearAnswer(const FString& Order, const FString& Reply);
#if !UE_BUILD_SHIPPING
	/** Console : de quoi tout essayer. */
	void FillPurse();
#endif

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool LoadForgeData();
	/** Forge d'un siège. */
	struct FSeat
	{
		TUniquePtr<FBSForgeSession> Forge;
		/** Stats sur lesquelles elle a travaillé. */
		const FBSHeroStats* Stats = nullptr;
	};
	/** Session de ce siège, créée au premier besoin, rebranchée si ses stats ont été recréées. */
	FBSForgeSession* SessionOf(int32 Seat);
	FBSForgeSession* Session() { return SessionOf(Slot()); }
	TUniquePtr<FBSForgeSession> MakeSession(const FString& HeroId);
	/** Partie rejointe : la session se cale sur les objets et l'état dits par l'hôte. */
	FBSForgeSession* RemoteSession();
	bool IsRemote() const { return static_cast<bool>(Remote.Player); }
	/** Tirage des propositions : chez l'hôte seulement. */
	FBSGameRng* CraftOf(int32 Seat) const;
	ABSMatchDirector* Director() const;
	FBSRunProgression* Run() const;
	const FBSPlayerProgress* PlayerOf(int32 Seat) const;
	const FBSPlayerProgress* LocalPlayer() const { return PlayerOf(Slot()); }
	int32 Slot() const;
	FBSForgeAccess AccessOf(int32 Seat) const;
	FBSForgeAccess Access() const { return AccessOf(Slot()); }
	/** Achat jugé et payé chez l'hôte, pour n'importe quel siège. */
	FBSForgeAnswer BuyHere(int32 Seat, const FString& Order);
	void HandleItem(int32 TakenSlot, const FBSItemDef& Item);
	/** « Suspendre et quitter » : la forge part avec la partie, et revient à la reprise. */
	void HandleSuspending(UWorld* World, FBSRunSave& Save);
	void HandleResuming(UWorld* World, const FBSRunSave& Save);
	void HandleEvent(const FBSMenuEvent& Event);
	void PushSheet(FBSForgeSession& Forge);
	void SyncHero(int32 Seat) const;
	/** Réponse à l'écran de ce poste : phrase, marteau, sons. */
	void ShowAnswer(const FString& Order, const FBSForgeAnswer& Answer);
	void TickNotice(float DeltaTime);
	void Close();

	FBSForgeData Data;
	bool bDataTried = false;
	bool bDataOk = false;
	TMap<int32, FSeat> Seats;
	/** Partie sur laquelle les sessions ont travaillé. */
	const FBSRunProgression* SeenRun = nullptr;
	/** Invités dont l'écran est ouvert. */
	FBSForgeBench Bench;
	FBSForgeRemote Remote;
	FBSForgeSeatView Told;
	bool bTold = false;
	/** Objets de l'invité déjà donnés à sa session. */
	int32 RemoteItems = 0;
	/** Demande partie chez l'hôte : une seule à la fois, oubliée si la réponse se perd. */
	double AskedAt = -10.0;
	FDelegateHandle ItemHandle;
	FDelegateHandle SuspendHandle;
	FDelegateHandle ResumeHandle;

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
