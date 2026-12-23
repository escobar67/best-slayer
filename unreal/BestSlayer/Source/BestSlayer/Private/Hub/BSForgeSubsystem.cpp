#include "Hub/BSForgeSubsystem.h"

#include "Hero/Control/BSHeroEntranceComponent.h"

#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "Core/BSInputBinder.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSRunSave.h"
#include "Core/BSSettingsSubsystem.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Progression/BSRunProgression.h"
#include "Stats/Stats.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuSubsystem.h"

namespace BSForgeSubsystemDetail
{
	/** Sous les menus (50), au-dessus du HUD (10) ; l'avis passe sous l'écran des cartes (20). */
	constexpr int32 BackdropZ = 49;
	constexpr int32 NoticeZ = 15;
	constexpr float BlurStrength = 9.f;
	constexpr float AffordEveryS = 0.25f;
	/** Réponse de l'hôte attendue au plus ce temps. */
	constexpr double AskS = 2.0;

	/** La bourse de la partie. */
	struct FRunTill : IBSForgeTill
	{
		FBSRunProgression& Run;
		int32 Seat;
		FRunTill(FBSRunProgression& InRun, int32 InSeat) : Run(InRun), Seat(InSeat) {}
		virtual const FBSWallet& Held() const override { return Run.Player(Seat)->Wallet; }
		virtual bool Pay(const TArray<FBSResourceAmount>& Price) override { return Run.Spend(Seat, Price); }
	};

	void Cue(const UObject* Context, const TCHAR* Name)
	{
		UBSAudioSubsystem::Cue(Context, FString(Name), FVector::ZeroVector, FString(), false, false);
	}

#if !UE_BUILD_SHIPPING
	void ForgeCommand(const TArray<FString>& Args, UWorld* World)
	{
		UBSForgeSubsystem* Forge = World != nullptr ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
		if (Forge == nullptr)
		{
			return;
		}
		if (Args.Num() > 0 && Args[0] == TEXT("riche"))
		{
			Forge->FillPurse();
		}
		if (!Forge->TryOpen())
		{
			UE_LOG(LogBestSlayer, Display, TEXT("bs.Forge : aucune partie complète en cours, ou héros à terre."));
		}
	}
	FAutoConsoleCommandWithWorldAndArgs GForgeCommand(TEXT("bs.Forge"),
		TEXT("Ouvre le Forgeron de la partie. « bs.Forge riche » remplit d'abord la bourse."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ForgeCommand));
#endif
}

// --- Widgets -----------------------------------------------------------------------------------------------------------

int32 UBSForgeNoticeWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (Notice == nullptr || Texts == nullptr || !Notice->IsShown())
	{
		return Base;
	}
	FBSMenuSlateCanvas Canvas(OutDrawElements, Base, AllottedGeometry, nullptr);
	Notice->Paint(Canvas, *Texts);
	return Canvas.LastLayer();
}

void UBSForgeBackdrop::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree != nullptr && WidgetTree->RootWidget == nullptr)
	{
		Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
		Blur->SetBlurStrength(0.f);
		WidgetTree->RootWidget = Blur;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSForgeBackdrop::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Net en 0,16 s à l'ouverture comme l'écran ; à la fermeture, l'arène revient en 0,2 s au lieu de claquer
	Share = FMath::Clamp(Share + (bLeaving ? -InDeltaTime / 0.2f : InDeltaTime / 0.16f), 0.f, 1.f);
	if (Blur != nullptr)
	{
		Blur->SetBlurStrength(BSForgeSubsystemDetail::BlurStrength * Share);
	}
	if (bLeaving && Share <= 0.f)
	{
		RemoveFromParent();
	}
}

int32 UBSForgeBackdrop::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Top = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bLeaving)
	{
		return Top;
	}
	// Le voile sombre de l'écran s'éteint avec le flou
	FBSMenuSlateCanvas Canvas(OutDrawElements, Top, AllottedGeometry, nullptr);
	Canvas.Box({0.f, 0.f, Canvas.Width(), IBSMenuCanvas::Height}, FBSMenuColor{0.02f, 0.025f, 0.035f, 0.76f * Share * Share});
	return Canvas.LastLayer();
}

// --- Vie du sous-système -----------------------------------------------------------------------------------------------

bool UBSForgeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSForgeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSForgeSubsystem, STATGROUP_Tickables);
}

void UBSForgeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UBSProgressionSubsystem* Progress = InWorld.GetSubsystem<UBSProgressionSubsystem>())
	{
		ItemHandle = Progress->OnItemTaken.AddUObject(this, &UBSForgeSubsystem::HandleItem);
	}
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
	{
		SuspendHandle = Profile->OnRunSuspending.AddUObject(this, &UBSForgeSubsystem::HandleSuspending);
		ResumeHandle = Profile->OnRunResuming.AddUObject(this, &UBSForgeSubsystem::HandleResuming);
	}
}

void UBSForgeSubsystem::Deinitialize()
{
	if (UBSProgressionSubsystem* Progress = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr)
	{
		Progress->OnItemTaken.Remove(ItemHandle);
	}
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get())
	{
		Profile->OnRunSuspending.Remove(SuspendHandle);
		Profile->OnRunResuming.Remove(ResumeHandle);
	}
	if (NoticeWidget != nullptr)
	{
		NoticeWidget->Notice = nullptr;
		NoticeWidget->Texts = nullptr;
		NoticeWidget->RemoveFromParent();
		NoticeWidget = nullptr;
	}
	if (Backdrop != nullptr)
	{
		Backdrop->RemoveFromParent();
		Backdrop = nullptr;
	}
	Screen.Reset();
	Seats.Reset();
	Remote = FBSForgeRemote();
	SyncSeat = nullptr;
	Super::Deinitialize();
}

bool UBSForgeSubsystem::LoadForgeData()
{
	if (bDataTried)
	{
		return bDataOk;
	}
	bDataTried = true;
	TArray<FString> Errors;
	FBSFlatJson Loot;
	FBSFlatJson ForgeJson;
	FBSFlatJson StatsJson;
	FBSFlatJson Currencies;
	const FString Assets = FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."));
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("forge.json"), ForgeJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("currencies.json"), Currencies, Errors);
	bOk &= BSFlatJsonLoader::LoadFile(FPaths::Combine(Assets, TEXT("ui"), TEXT("cards"), TEXT("card_art.json")), Data.CardArt, Errors);
	FString Po;
	const FString PoPath = FPaths::Combine(Assets, TEXT("i18n"), TEXT("fr.po"));
	if (FFileHelper::LoadFileToString(Po, *PoPath))
	{
		Data.Texts.ParsePo(Po);
	}
	else
	{
		Errors.Add(PoPath + TEXT(" illisible"));
		bOk = false;
	}
	bOk = bOk && Data.Items.Load(Loot, ForgeJson, StatsJson, Errors);
	bOk = bOk && Data.Wallet.Load(Currencies, Errors);
	bDataOk = bOk && Errors.IsEmpty();
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Forge : %s"), *Error);
	}
	return bDataOk;
}

// --- Partie ------------------------------------------------------------------------------------------------------------

ABSMatchDirector* UBSForgeSubsystem::Director() const
{
	const ABSMatchGameMode* Mode = GetWorld() != nullptr ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return Mode != nullptr ? Mode->GetDirector() : nullptr;
}

FBSRunProgression* UBSForgeSubsystem::Run() const
{
	const UBSProgressionSubsystem* Progress = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr;
	return Progress != nullptr && Progress->IsRunning() ? Progress->GetRun() : nullptr;
}

int32 UBSForgeSubsystem::Slot() const
{
	const UBSProgressionSubsystem* Progress = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSProgressionSubsystem>() : nullptr;
	return Progress != nullptr ? Progress->LocalSlot : 1;
}

const FBSPlayerProgress* UBSForgeSubsystem::PlayerOf(int32 Seat) const
{
	if (IsRemote())
	{
		return Remote.Player();
	}
	const FBSRunProgression* R = Run();
	return R != nullptr ? R->Player(Seat) : nullptr;
}

FBSGameRng* UBSForgeSubsystem::CraftOf(int32 Seat) const
{
	FBSRunProgression* R = IsRemote() ? nullptr : Run();
	return R != nullptr ? R->Rng.Stream(TEXT("craft"), Seat) : nullptr;
}

TUniquePtr<FBSForgeSession> UBSForgeSubsystem::MakeSession(const FString& HeroId)
{
	TArray<FString> Errors;
	FBSFlatJson HeroJson;
	FBSFlatJson Progression;
	BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *HeroId), HeroJson, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("progression.json"), Progression, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Forge : %s"), *Error);
	}
	return MakeUnique<FBSForgeSession>(Data, HeroId, HeroJson, Progression.NumberOr(TEXT("pickup_radius"), 3.f));
}

FBSForgeSession* UBSForgeSubsystem::RemoteSession()
{
	const FBSPlayerProgress* Player = Remote.Player();
	if (Player == nullptr || Player->Stats == nullptr || !bTold || !LoadForgeData())
	{
		return nullptr;
	}
	FSeat& Mine = Seats.FindOrAdd(Slot());
	if (!Mine.Forge.IsValid() || Mine.Forge->GetHeroId() != Player->HeroId || RemoteItems > Player->Picked.Num())
	{
		Mine.Forge = MakeSession(Player->HeroId);
		Mine.Forge->Follow(Told.Forge);
		RemoteItems = 0;
	}
	for (; RemoteItems < Player->Picked.Num(); ++RemoteItems)
	{
		Mine.Forge->NoteItem(Player->Picked[RemoteItems]);
		bPreloadListed = false;
	}
	return Mine.Forge.Get();
}

FBSForgeSession* UBSForgeSubsystem::SessionOf(int32 Seat)
{
	if (IsRemote())
	{
		return RemoteSession();
	}
	const FBSRunProgression* R = Run();
	const FBSPlayerProgress* Player = PlayerOf(Seat);
	if (Player == nullptr || Player->Stats == nullptr || Director() == nullptr || !LoadForgeData())
	{
		return nullptr;
	}
	if (SeenRun != R)
	{
		SeenRun = R;
		Seats.Reset();
		Bench.Clear();
	}
	FSeat& Held = Seats.FindOrAdd(Seat);
	if (!Held.Forge.IsValid() || Held.Forge->GetHeroId() != Player->HeroId)
	{
		Held.Forge = MakeSession(Player->HeroId);
		Held.Stats = Player->Stats;
	}
	else if (Held.Stats != Player->Stats)
	{
		// Héros recréé : ses stats sont neuves, ce qu'il avait forgé lui est rendu sans rien repayer
		Held.Stats = Player->Stats;
		Held.Forge->Reattach(*Player->Stats);
		SyncHero(Seat);
	}
	return Held.Forge.Get();
}

FBSForgeAccess UBSForgeSubsystem::AccessOf(int32 Seat) const
{
	FBSForgeAccess A;
	// Seul l'écran des cartes affiché bloque, comme Godot : des cartes en réserve n'empêchent pas de forger
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetWorld()->GetFirstPlayerController());
	const bool bCards = Seat == Slot() && PC != nullptr && PC->IsOfferShown();
	if (IsRemote())
	{
		A = Told.Access;
		A.bForgeInMatch = A.bForgeInMatch && bTold;
		A.bOfferOpen = bCards;
		return A;
	}
	const ABSMatchDirector* D = Director();
	const FBSRunProgression* R = Run();
	A.bForgeInMatch = D != nullptr && D->IsRunning() && R != nullptr;
	if (!A.bForgeInMatch)
	{
		return A;
	}
	const EBSMatchStage Stage = D->GetRun().GetState().GetStage();
	const FBSPlayerProgress* Player = PlayerOf(Seat);
	A.bMatchOver = D->IsOver();
	A.bBetweenWaves = Stage == EBSMatchStage::Prep || Stage == EBSMatchStage::Break;
	A.bHeroAlive = Seat == Slot() ? !D->IsHeroDown() : Player != nullptr && Player->bAlive;
	A.bSolo = D->GetRun().GetState().IsSolo();
	A.bOfferOpen = bCards;
	return A;
}

void UBSForgeSubsystem::SyncHero(int32 Seat) const
{
	if (Seat != Slot())
	{
		if (SyncSeat) { SyncSeat(Seat); }
		return;
	}
	const ABSMatchDirector* D = Director();
	const FBSPlayerProgress* Player = LocalPlayer();
	if (D != nullptr && D->GetRig() != nullptr && Player != nullptr && Player->Stats != nullptr)
	{
		D->GetRig()->SyncStats(*Player->Stats);
	}
}

// --- À plusieurs -------------------------------------------------------------------------------------------------------

bool UBSForgeSubsystem::IsAnyoneBusy() const
{
	const FBSForgeAccess Mine = Access();
	if (Mine.bHeroAlive && (Screen.IsValid() || Mine.bOfferOpen))
	{
		return true;
	}
	for (const int32 Seat : Bench.Seats())
	{
		// À terre ou parti : il ne retient plus personne
		if (AccessOf(Seat).bHeroAlive) { return true; }
	}
	return false;
}

void UBSForgeSubsystem::SetSeatOpen(int32 Seat, bool bOpen)
{
	if (Seat != Slot()) { Bench.Set(Seat, bOpen); }
}

bool UBSForgeSubsystem::SeatView(int32 Seat, FBSForgeSeatView& OutView)
{
	FBSForgeSession* Forge = IsRemote() ? nullptr : SessionOf(Seat);
	const FBSPlayerProgress* Player = Forge != nullptr ? PlayerOf(Seat) : nullptr;
	if (Player == nullptr)
	{
		return false;
	}
	OutView.Access = AccessOf(Seat);
	// Comme sur ce poste : les propositions se tirent quand l'écran s'ouvre, et la partie reste rejouable à l'identique
	if (Bench.Has(Seat)) { Forge->Build(OutView.Access, *Player->Stats, Player->Wallet, CraftOf(Seat)); }
	OutView.Forge = Forge->GetForge().Snapshot();
	return true;
}

FBSForgeAnswer UBSForgeSubsystem::BuyHere(int32 Seat, const FString& Order)
{
	FBSForgeSession* Forge = SessionOf(Seat);
	const FBSPlayerProgress* Player = PlayerOf(Seat);
	FBSRunProgression* R = Run();
	FBSForgeAnswer Answer;
	if (Forge == nullptr || Player == nullptr || R == nullptr)
	{
		Answer.Reason = EBSForgeRefusal::Unavailable;
		return Answer;
	}
	BSForgeSubsystemDetail::FRunTill Till(*R, Seat);
	Answer = Forge->Buy(Order, AccessOf(Seat), *Player->Stats, Till);
	if (Answer.bOk) { SyncHero(Seat); }
	return Answer;
}

FString UBSForgeSubsystem::BuyAs(int32 Seat, const FString& Order)
{
	return BSForgeOrder::Reply(IsRemote() ? EBSForgeRefusal::Unavailable : BuyHere(Seat, Order).Reason);
}

void UBSForgeSubsystem::HearView(const FBSForgeSeatView& View)
{
	Told = View;
	bTold = true;
	if (FBSForgeSession* Forge = Session())
	{
		Forge->Follow(Told.Forge);
		AffordWait = 0.f;
		if (Screen.IsValid()) { PushSheet(*Forge); }
	}
}

void UBSForgeSubsystem::HearAnswer(const FString& Order, const FString& Reply)
{
	AskedAt = -10.0;
	const FBSForgeSession* Forge = Session();
	if (Forge != nullptr && Screen.IsValid()) { ShowAnswer(Order, Forge->Word(Order, BSForgeOrder::ReadReply(Reply))); }
}

void UBSForgeSubsystem::HandleItem(int32 TakenSlot, const FBSItemDef& Item)
{
	// ABSMatchDirector::TakeItem pose les stats et annonce les transformations ; la forge tient seulement la liste à jour
	if (IsRemote())
	{
		return; // l'invité lit la liste de l'hôte
	}
	if (FBSForgeSession* Forge = SessionOf(TakenSlot))
	{
		Forge->NoteItem(Item);
		bPreloadListed = bPreloadListed && TakenSlot != Slot(); // son image part devant, avant qu'il ouvre l'écran
	}
}

void UBSForgeSubsystem::HandleSuspending(UWorld* World, FBSRunSave& Save)
{
	const FBSForgeSession* Forge = World == GetWorld() && !IsRemote() ? Session() : nullptr;
	if (Forge != nullptr)
	{
		Save.Forge = Forge->GetForge().Snapshot();
	}
}

void UBSForgeSubsystem::HandleResuming(UWorld* World, const FBSRunSave& Save)
{
	// Les objets viennent d'être rejoués (HandleItem) et la partie relit les stats juste après : rien d'autre à synchroniser
	FBSForgeSession* Forge = World == GetWorld() && !IsRemote() ? Session() : nullptr;
	if (Forge != nullptr)
	{
		Forge->Restore(Save.Forge, *LocalPlayer()->Stats);
	}
	else if (World == GetWorld())
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Forge : partie reprise sans joueur prêt, l'arme forgée n'est pas rendue."));
	}
}

#if !UE_BUILD_SHIPPING
void UBSForgeSubsystem::FillPurse()
{
	FBSRunProgression* R = Run();
	const FBSPlayerProgress* Player = LocalPlayer();
	if (R == nullptr || Player == nullptr)
	{
		return;
	}
	TArray<FBSResourceAmount> Gains;
	for (const TCHAR* Id : {TEXT("gold"), TEXT("ferrite"), TEXT("bones"), TEXT("sap")})
	{
		FBSResourceAmount Amount;
		Amount.Id = Id;
		Amount.Amount = FString(Id) == TEXT("gold") ? 2000 : 99;
		Gains.Add(Amount);
	}
	R->Grant(Slot(), Gains);
}
#endif

// --- Écran -------------------------------------------------------------------------------------------------------------

bool UBSForgeSubsystem::TryOpen()
{
	ABSMatchDirector* D = Director();
	FBSForgeSession* Forge = Session();
	UBSMenuSubsystem* Menus = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	const FBSForgeAccess Now = Access();
	if ((D == nullptr && !IsRemote()) || Forge == nullptr || Menus == nullptr || Menus->IsMenuOpen() || bWaitRelease || !Now.bForgeInMatch || Now.bMatchOver
		|| !Now.bHeroAlive || Now.bOfferOpen)
	{
		return false;
	}
	const APlayerController* Local = GetWorld()->GetFirstPlayerController();
	const UBSHeroEntranceComponent* Show = Local != nullptr && Local->GetPawn() != nullptr ? Local->GetPawn()->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
	if (Show != nullptr && Show->IsLocked())
	{
		return true; // l'arrivée du héros se joue jusqu'au bout
	}
	const double Clock = GetWorld()->GetRealTimeSeconds();
	if (!Now.IsOpen())
	{
		// Une vague court : le dire une fois, sans noyer le combat sous le même message
		if (Clock - RefusedAt > 3.0)
		{
			RefusedAt = Clock;
			const FString Words = Data.Texts.Get(TEXT("forge.unavailable"));
			if (D != nullptr) { D->Announce(Words, FString(), FLinearColor(FColor(236, 230, 218)), false); }
			else if (Remote.Say) { Remote.Say(Words); }
		}
		return true;
	}
	const FBSPlayerProgress* Player = LocalPlayer();
	const TSharedPtr<FBSForgeScreen> Made = MakeShared<FBSForgeScreen>(Data.Texts,
		Forge->Build(Now, *Player->Stats, Player->Wallet, CraftOf(Slot())));
	const TWeakObjectPtr<UBSForgeSubsystem> Weak(this);
	if (!Menus->OpenGuest(Made, [Weak](const FBSMenuEvent& Event)
		{
			if (UBSForgeSubsystem* Self = Weak.Get()) { Self->HandleEvent(Event); }
		}))
	{
		return false;
	}
	Screen = Made;
	AskedAt = -10.0;
	if (IsRemote()) { Remote.Shown(true); }
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		// Une flèche, Entrée ou un clic choisi pour Interagir garde son rôle de menu : l'écran annonce alors Échap
		bool bBusy = UBSInputBinder::IsKeyOf(EKeys::LeftMouseButton, TEXT("interact")) || UBSInputBinder::IsKeyOf(EKeys::RightMouseButton, TEXT("interact"));
		for (const FKey& Core : {EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Enter})
		{
			bBusy = bBusy || UBSInputBinder::IsKeyOf(Core, TEXT("interact"));
		}
		Made->InteractPad = Mine->KeyLabel(TEXT("interact"), true);
		Made->InteractKey = bBusy ? FString(TEXT("Échap")) : Mine->KeyLabel(TEXT("interact"), false);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC != nullptr && Backdrop == nullptr)
	{
		Backdrop = CreateWidget<UBSForgeBackdrop>(PC, UBSForgeBackdrop::StaticClass());
	}
	if (Backdrop != nullptr)
	{
		if (!Backdrop->IsInViewport()) { Backdrop->AddToViewport(BSForgeSubsystemDetail::BackdropZ); }
		Backdrop->Enter();
	}
	return true;
}

void UBSForgeSubsystem::HandleEvent(const FBSMenuEvent& Event)
{
	FBSForgeSession* Forge = Session();
	if (Forge == nullptr || !Screen.IsValid() || Event.Id != TEXT("forge_buy"))
	{
		return;
	}
	if (IsRemote())
	{
		// Deux appuis rapides ne font qu'une demande
		const double Now = GetWorld()->GetRealTimeSeconds();
		if (Now - AskedAt > BSForgeSubsystemDetail::AskS)
		{
			AskedAt = Now;
			Remote.Ask(Event.Arg);
		}
		return;
	}
	const FBSForgeAnswer Answer = BuyHere(Slot(), Event.Arg);
	PushSheet(*Forge);
	ShowAnswer(Event.Arg, Answer);
}

void UBSForgeSubsystem::ShowAnswer(const FString& Order, const FBSForgeAnswer& Answer)
{
	Screen->Answer(Answer.Text, Answer.bOk, Order);
	if (!Answer.bOk)
	{
		return;
	}
	// Le marteau, puis la voix de la matière : métal forgé, ou sève qui prend
	FString Item;
	FString Bonus;
	BSForgeSubsystemDetail::Cue(this, TEXT("forge.strike"));
	BSForgeSubsystemDetail::Cue(this, BSForgeOrder::ReadEnchant(Order, Item, Bonus) ? TEXT("item_gain_high") : TEXT("item_gain"));
	AffordWait = 0.f;
	if (Screen->JustUnlocked()) { BSForgeSubsystemDetail::Cue(this, TEXT("transformation")); }
}

void UBSForgeSubsystem::PushSheet(FBSForgeSession& Forge)
{
	const FBSPlayerProgress* Player = LocalPlayer();
	Screen->Refresh(Forge.Build(Access(), *Player->Stats, Player->Wallet, CraftOf(Slot())));
}

void UBSForgeSubsystem::Close()
{
	// Fermé par la touche qui ouvre : attendre qu'elle remonte, sinon elle rouvrirait aussitôt
	// (ou qu'elle soit tenue, réglée sur B, qui ferme par « Retour »)
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	bWaitRelease = (Screen.IsValid() && Screen->IsClosedByInteract()) || (PC != nullptr && UBSInputBinder::IsDown(*PC, TEXT("interact")));
	Screen.Reset();
	if (IsRemote()) { Remote.Shown(false); }
	if (Backdrop != nullptr)
	{
		Backdrop->Leave();
	}
	ClosedAt = GetWorld()->GetRealTimeSeconds();
}

void UBSForgeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	APlayerController* PC = World != nullptr ? World->GetFirstPlayerController() : nullptr;
	if (PC == nullptr)
	{
		return;
	}
	UBSMenuSubsystem* Menus = World->GetSubsystem<UBSMenuSubsystem>();
	if (Screen.IsValid() && Menus != nullptr && !Access().IsOpen())
	{
		// En ligne rien ne s'arrête : la vague part, le héros tombe ou la partie finit, et le jeu rend la main aussitôt (forge_shop.gd)
		Menus->CloseGuest();
	}
	if (Screen.IsValid() && (Menus == nullptr || !Menus->HasScreen(Screen.Get())))
	{
		Close();
	}
	// Plus long que le délai avant répétition d'une touche tenue
	const bool bLate = World->GetRealTimeSeconds() - ClosedAt > 0.8 && !UBSInputBinder::IsDown(*PC, TEXT("interact"));
	if (bLate || UBSInputBinder::WasJustReleased(*PC, TEXT("interact")))
	{
		bWaitRelease = false;
	}
	TickNotice(DeltaTime);
}

void UBSForgeSubsystem::TickPreload()
{
	UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
	FBSForgeSession* Forge = Session();
	const FBSPlayerProgress* Player = LocalPlayer();
	if (Menus == nullptr || Forge == nullptr || Player == nullptr)
	{
		return;
	}
	if (!bPreloadListed)
	{
		bPreloadListed = true;
		const FBSForgeSheet Sheet = Forge->Build(Access(), *Player->Stats, Player->Wallet, nullptr);
		for (const FBSForgeSheetRow& Row : Sheet.Rows)
		{
			Preloads.AddUnique(Row.Art);
		}
		for (const FBSForgeSheetItem& Item : Sheet.Items)
		{
			Preloads.AddUnique(Item.Emblem);
		}
		// Les bonus proposés se tirent à l'ouverture : tous partent devant, sans toucher au tirage
		if (Sheet.Items.Num() > 0)
		{
			for (const FString& Art : FBSForgeSession::EnchantArtFiles())
			{
				Preloads.AddUnique(Art);
			}
		}
		for (const FBSForgeCost& Coin : Sheet.Purse)
		{
			Preloads.AddUnique(Coin.Icon);
		}
		Preloads.AddUnique(FBSForgeScreen::WeaponImage(Sheet.HeroId));
	}
	if (Preloads.Num() > 0)
	{
		Menus->Preload(Preloads.Pop());
	}
}

void UBSForgeSubsystem::TickNotice(float DeltaTime)
{
	const ABSMatchDirector* D = Director();
	const UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
	const bool bMenu = Menus != nullptr && Menus->IsMenuOpen();
	const FBSForgeAccess Now = Access();
	const bool bOpen = (D != nullptr || IsRemote()) && !bMenu && Now.IsOpen() && (D == nullptr || D->GetStall() == nullptr);
	AffordWait -= DeltaTime;
	if (bOpen && AffordWait <= 0.f)
	{
		AffordWait = BSForgeSubsystemDetail::AffordEveryS;
		FBSForgeSession* Forge = Session();
		const FBSPlayerProgress* Player = LocalPlayer();
		Notice.bCanPay = Forge != nullptr && Player != nullptr && Forge->CanAffordSomething(Now, *Player->Stats, Player->Wallet);
	}
	Notice.bWanted = bOpen && bDataOk;
	if (Notice.bWanted && !Notice.IsShown())
	{
		// Relu à chaque apparition : le réglage peut changer pendant la partie
		Notice.bReduceMotion = BSMenuDataLoader::LoadSettings().bReduceMotion;
	}
	if (!Notice.bWanted && !Notice.IsShown())
	{
		return;
	}
	TickPreload();
	Notice.bKeyTaken = D != nullptr && D->IsInteractTaken();
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetWorld()->GetFirstPlayerController());
	Notice.bPad = PC != nullptr && PC->IsOnGamepad();
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		Notice.KeyName = Mine->KeyLabel(TEXT("interact"), Notice.bPad);
	}
	Notice.Tick(DeltaTime);
	if (NoticeWidget == nullptr && PC != nullptr)
	{
		NoticeWidget = CreateWidget<UBSForgeNoticeWidget>(GetWorld()->GetFirstPlayerController(), UBSForgeNoticeWidget::StaticClass());
		if (NoticeWidget != nullptr)
		{
			NoticeWidget->Notice = &Notice;
			NoticeWidget->Texts = &Data.Texts;
			NoticeWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			NoticeWidget->AddToViewport(BSForgeSubsystemDetail::NoticeZ);
		}
	}
	if (NoticeWidget != nullptr)
	{
		// Les écrans couvrent tout : l'avis s'efface d'un coup avec le HUD
		NoticeWidget->SetVisibility(bMenu ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}
