#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Hub/BSForgeNotice.h"
#include "Hub/BSForgeScreen.h"
#include "Hub/BSForgeSession.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/UniquePtr.h"
#include "BSForgeSubsystem.generated.h"

class IBSForgeRemote;
class ABSMatchDirector;
struct FBSRunSave;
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
	mutable FBSTextFit::FMemory TextRoom;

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

/** La bourse d'un joueur de la partie. */
struct BESTSLAYER_API FBSRunForgeTill : IBSForgeTill
{
	FBSRunProgression& Run;
	int32 Seat;
	FBSRunForgeTill(FBSRunProgression& InRun, int32 InSeat) : Run(InRun), Seat(InSeat) {}
	virtual const FBSWallet& Held() const override;
	virtual bool Pay(const TArray<FBSResourceAmount>& Price) override;
	virtual void GiveBack(const TArray<FBSResourceAmount>& Price) override;
	virtual void GrantReroll() override;
};

/**
 * Forge d'une partie complète : ouverte par [Interagir] en préparation et entre deux vagues (ABSMatchDirector::PressInteract),
 * elle fige la partie en solo, paie sur la bourse de la partie et reporte aussitôt les stats sur le héros. Tient aussi le
 * compte des objets pris ; les transformations (Bourreau, Orage, Colosse…) sont posées et annoncées par la partie (TakeItem).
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
#if !UE_BUILD_SHIPPING
	/** Console : de quoi tout essayer. */
	void FillPurse();
#endif

	/** Partie tenue par un autre poste : l'écran lit et demande par lui. Nul : la partie est ici. L'appelant le retire avant de mourir. */
	void SetRemote(IBSForgeRemote* InRemote);
	/** Réponse de l'hôte à la demande partie par IBSForgeRemote::AskForge. */
	void TakeAnswer(const FString& Request, EBSForgeRefusal Reason);
	/** Forge d'un autre joueur de cette partie (l'hôte en tient une par invité) ; nulle si les données manquent. */
	TUniquePtr<FBSForgeSession> MakeSession(const FString& HeroId);
	/** Effets que la forge a donnés au héros de ce poste (FBSForgeSnapshot::Gifts) : l'hôte les montre aux autres. */
	TArray<FString> LocalGifts() const;
	/** Mutations, braises et dettes de ce poste, pour la fiche du héros et la pause. */
	TArray<FBSForgeNote> LocalNotes() const;
	/** Les mêmes, ici ou chez l'hôte ; vide sans forge. */
	static TArray<FBSForgeNote> NotesIn(const UWorld* World);
	/** Objets brûlés et dettes du poste, pour la rangée d'objets et le repère du HUD ; vide sans forge. DebtsSpent est à jour. */
	static FBSForgeSnapshot StateIn(const UWorld* World);
	/** Dettes déjà consommées : par son héros ici, d'après l'hôte pour un invité. */
	int32 LocalDebtsSpent() const;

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
	/** « Suspendre et quitter » : la forge part avec la partie, et revient à la reprise. */
	void HandleSuspending(UWorld* World, FBSRunSave& Save);
	void HandleResuming(UWorld* World, const FBSRunSave& Save);
	void HandleEvent(const FBSMenuEvent& Event);
	void ShowAnswer(FBSForgeSession& Forge, const FString& Request, const FBSForgeAnswer& Answer);
	void FollowRemote();
	void Say(const FString& Text);
	FBSGameRng* Craft() const;
	void PushSheet(FBSForgeSession& Forge);
	void SyncHero() const;
	void TickNotice(float DeltaTime);
	void Close();

	FBSForgeData Data;
	bool bDataTried = false;
	bool bDataOk = false;
	TUniquePtr<FBSForgeSession> Forged;
	IBSForgeRemote* Remote = nullptr;
	/** Dernier état de l'hôte posé ici. */
	int32 SeenStamp = -1;
	/** Partie et stats sur lesquelles la session a travaillé. */
	const FBSRunProgression* SeenRun = nullptr;
	const FBSHeroStats* SeenStats = nullptr;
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
	/** Forge demandée pendant la vague : elle s'ouvre à la pause. */
	FBSForgeCall Call;
};
