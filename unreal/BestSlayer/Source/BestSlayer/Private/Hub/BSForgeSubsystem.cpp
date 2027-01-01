#include "Hub/BSForgeSubsystem.h"
#include "Core/BSLangueLoader.h"

#include "Data/BSGamePaths.h"
#include "Hub/BSForgeRemote.h"

#include "Hero/Control/BSHeroEntranceComponent.h"

#include "../UI/Menus/BSMenuSlateCanvas.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "Core/BSInputBinder.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSRunSave.h"
#include "Core/BSSettingsSubsystem.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "InputCoreTypes.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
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

const FBSWallet& FBSRunForgeTill::Held() const { return Run.Player(Seat)->Wallet; }
void FBSRunForgeTill::GiveBack(const TArray<FBSResourceAmount>& Price) { Run.Grant(Seat, Price); }
void FBSRunForgeTill::GrantReroll() { Run.RerollState().GrantBonus(Seat, 1, 9999); }
bool FBSRunForgeTill::Pay(const TArray<FBSResourceAmount>& Price) { return Run.Spend(Seat, Price); }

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
	BSKeyGlyph::SetPadShown(Notice->bPad);
	const FBSComfort Comfort = BSComfort::Get();
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, TextRoom, [this](IBSMenuCanvas& C) { Notice->Paint(C, *Texts); });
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
	Forged.Reset();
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
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("forge.json"), ForgeJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("currencies.json"), Currencies, Errors);
	bOk &= BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), Data.CardArt, Errors);
	const FString Po = BSLangueLoader::French();
	if (!Po.IsEmpty())
	{
		Data.Texts.ParsePo(Po);
	}
	else
	{
		Errors.Add(TEXT("i18n/fr.po illisible"));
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

const FBSPlayerProgress* UBSForgeSubsystem::LocalPlayer() const
{
	if (Remote != nullptr) { return Remote->ForgePlayer(); }
	const FBSRunProgression* R = Run();
	return R != nullptr ? R->Player(Slot()) : nullptr;
}

TUniquePtr<FBSForgeSession> UBSForgeSubsystem::MakeSession(const FString& HeroId)
{
	if (!LoadForgeData()) { return nullptr; }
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

FBSForgeSession* UBSForgeSubsystem::Session()
{
	const FBSRunProgression* R = Run();
	const FBSPlayerProgress* Player = LocalPlayer();
	if (Player == nullptr || Player->Stats == nullptr || (Remote == nullptr && Director() == nullptr) || !LoadForgeData())
	{
		return nullptr;
	}
	if (!Forged.IsValid() || SeenRun != R || Forged->GetHeroId() != Player->HeroId)
	{
		Forged = MakeSession(Player->HeroId);
		SeenRun = R;
		SeenStats = Player->Stats;
		SeenStamp = -1;
	}
	else if (SeenStats != Player->Stats)
	{
		// Héros recréé : ses stats sont neuves, ce qu'il avait forgé lui est rendu sans rien repayer
		SeenStats = Player->Stats;
		Forged->Reattach(*Player->Stats);
		SyncHero();
	}
	if (Remote != nullptr && SeenStamp != Remote->ForgeStamp())
	{
		SeenStamp = Remote->ForgeStamp();
		Forged->NoteAll(Player->Picked);
		Forged->Restore(Remote->ForgeState(), *Player->Stats);
	}
	return Forged.Get();
}

FBSForgeAccess UBSForgeSubsystem::Access() const
{
	if (Remote != nullptr) { return Remote->ForgeAccess(); }
	FBSForgeAccess A;
	const ABSMatchDirector* D = Director();
	const FBSRunProgression* R = Run();
	A.bForgeInMatch = D != nullptr && D->IsRunning() && R != nullptr;
	if (!A.bForgeInMatch)
	{
		return A;
	}
	const EBSMatchStage Stage = D->GetRun().GetState().GetStage();
	A.bSolo = !D->bTeamPlay;
	A.bMatchOver = D->IsOver();
	A.bBetweenWaves = Stage == EBSMatchStage::Prep || Stage == EBSMatchStage::Break;
	A.bHeroAlive = !D->IsHeroDown();
	// Seul l'écran des cartes affiché bloque, comme Godot : des cartes en réserve n'empêchent pas de forger
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetWorld()->GetFirstPlayerController());
	A.bOfferOpen = PC != nullptr && PC->IsOfferShown();
	return A;
}

void UBSForgeSubsystem::SyncHero() const
{
	const ABSMatchDirector* D = Director();
	const FBSPlayerProgress* Player = LocalPlayer();
	if (D != nullptr && D->GetRig() != nullptr && Player != nullptr && Player->Stats != nullptr)
	{
		D->GetRig()->SyncStats(*Player->Stats);
		if (Forged.IsValid()) { D->GetRig()->FollowForge(Forged->GetForge().Snapshot().Gifts); }
	}
}

TArray<FString> UBSForgeSubsystem::LocalGifts() const
{
	return Forged.IsValid() ? Forged->GetForge().Snapshot().Gifts : TArray<FString>();
}

TArray<FBSForgeNote> UBSForgeSubsystem::LocalNotes() const
{
	return Forged.IsValid() ? Forged->GetForge().Notes(LocalDebtsSpent()) : TArray<FBSForgeNote>();
}

TArray<FBSForgeNote> UBSForgeSubsystem::NotesIn(const UWorld* World)
{
	const UBSForgeSubsystem* Smith = World ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	return Smith ? Smith->LocalNotes() : TArray<FBSForgeNote>();
}

int32 UBSForgeSubsystem::LocalDebtsSpent() const
{
	if (Remote != nullptr) { return Remote->ForgeState().DebtsSpent; }
	const ABSMatchDirector* D = Director();
	return D != nullptr && D->GetRig() != nullptr ? D->GetRig()->GetDebtsUsed() : 0;
}

FBSForgeSnapshot UBSForgeSubsystem::StateIn(const UWorld* World)
{
	const UBSForgeSubsystem* Smith = World ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	FBSForgeSnapshot Out;
	if (Smith && Smith->Forged.IsValid())
	{
		Out = Smith->Forged->GetForge().Snapshot();
		Out.DebtsSpent = Smith->LocalDebtsSpent();
	}
	return Out;
}

void UBSForgeSubsystem::HandleItem(int32 TakenSlot, const FBSItemDef& Item)
{
	// ABSMatchDirector::TakeItem pose les stats et annonce les transformations ; la forge tient seulement la liste à jour
	if (FBSForgeSession* Forge = TakenSlot == Slot() ? Session() : nullptr)
	{
		Forge->NoteItem(Item);
		bPreloadListed = false; // son image part devant, avant qu'il ouvre l'écran
	}
}

void UBSForgeSubsystem::HandleSuspending(UWorld* World, FBSRunSave& Save)
{
	const FBSForgeSession* Forge = World == GetWorld() ? Session() : nullptr;
	if (Forge != nullptr)
	{
		Save.Forge = Forge->GetForge().Snapshot();
	}
}

void UBSForgeSubsystem::HandleResuming(UWorld* World, const FBSRunSave& Save)
{
	// Les objets viennent d'être rejoués (HandleItem) et la partie relit les stats juste après : rien d'autre à synchroniser
	FBSForgeSession* Forge = World == GetWorld() ? Session() : nullptr;
	if (Forge != nullptr)
	{
		Forge->Restore(Save.Forge, *LocalPlayer()->Stats);
		SyncHero(); // les mutations, braises et dettes reviennent sur le héros avec l'arme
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
	for (const TCHAR* Id : {TEXT("gold"), TEXT("ferrite"), TEXT("bones"), TEXT("sap"), TEXT("ash"), TEXT("rift_dust")})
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
	FBSForgeSession* Forge = Session();
	UBSMenuSubsystem* Menus = GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	const FBSForgeAccess Now = Access();
	if (Forge == nullptr || Menus == nullptr || Menus->IsMenuOpen() || bWaitRelease || !Now.bForgeInMatch || Now.bMatchOver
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
	if (!Now.IsOpen())
	{
		const ABSMatchDirector* D = Remote == nullptr ? Director() : nullptr;
		if (D != nullptr && D->GetRun().GetFlow().IsFinalBoss())
		{
			// Boss final : aucune pause ne suit. Le dire une fois, sans noyer le combat sous le même message
			const double Clock = GetWorld()->GetRealTimeSeconds();
			if (Clock - RefusedAt > 3.0)
			{
				RefusedAt = Clock;
				Say(Data.Texts.Get(TEXT("forge.unavailable")));
			}
			return true;
		}
		// Une vague court : la pause sera courte, l'appel est gardé et l'écran s'ouvrira avec elle
		Say(Call.Press());
		return true;
	}
	Call.bAsked = false;
	const FBSPlayerProgress* Player = LocalPlayer();
	const TSharedPtr<FBSForgeScreen> Made = MakeShared<FBSForgeScreen>(Data.Texts,
		Forge->Build(Now, *Player->Stats, Player->Wallet, Craft()));
	const TWeakObjectPtr<UBSForgeSubsystem> Weak(this);
	if (!Menus->OpenGuest(Made, [Weak](const FBSMenuEvent& Event)
		{
			if (UBSForgeSubsystem* Self = Weak.Get()) { Self->HandleEvent(Event); }
		}))
	{
		return false;
	}
	Screen = Made;
	if (Remote != nullptr) { Remote->TellForgeShown(true); }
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
	const FString Request = Event.Arg;
	if (!Screen.IsValid() || Event.Id != TEXT("forge_buy"))
	{
		return;
	}
	if (Remote != nullptr)
	{
		Remote->AskForge(Request);
		return;
	}
	FBSForgeSession* Forge = Session();
	const FBSPlayerProgress* Player = LocalPlayer();
	FBSRunProgression* R = Run();
	if (Forge == nullptr || Player == nullptr || R == nullptr)
	{
		return;
	}
	FBSRunForgeTill Till(*R, Slot());
	const FBSForgeAnswer Answer = Forge->Ask(Request, Access(), *Player->Stats, Till);
	if (Answer.bGivenBack) { UE_LOG(LogBestSlayer, Error, TEXT("Forge : « %s » payé puis refusé, prix rendu"), *Request); }
	if (Answer.bOk) { SyncHero(); }
	ShowAnswer(*Forge, Request, Answer);
}

void UBSForgeSubsystem::TakeAnswer(const FString& Request, EBSForgeRefusal Reason)
{
	if (FBSForgeSession* Forge = Screen.IsValid() ? Session() : nullptr)
	{
		ShowAnswer(*Forge, Request, Forge->Told(Request, Reason));
	}
}

void UBSForgeSubsystem::ShowAnswer(FBSForgeSession& Forge, const FString& Request, const FBSForgeAnswer& Answer)
{
	if (Answer.bOk)
	{
		// Le marteau, puis la voix de la matière : métal forgé, ou sève qui prend
		BSForgeSubsystemDetail::Cue(this, TEXT("forge.strike"));
		FString Burnt;
		const bool bLoud = Request.Contains(TEXT("|")) || FBSForgeSession::ReadBurn(Request, Burnt) || Request == TEXT("debt") || Request == TEXT("pact")
			|| Forge.GetForge().Mutations().Contains(Request);
		BSForgeSubsystemDetail::Cue(this, bLoud ? TEXT("item_gain_high") : TEXT("item_gain"));
		AffordWait = 0.f;
	}
	PushSheet(Forge);
	Screen->Answer(Answer.Text, Answer.bOk, Request);
	if (Answer.bOk && Screen->JustUnlocked()) { BSForgeSubsystemDetail::Cue(this, TEXT("transformation")); }
}

FBSGameRng* UBSForgeSubsystem::Craft() const
{
	// Chez un invité, les propositions arrivent de l'hôte : rien n'est tiré ici
	FBSRunProgression* R = Remote == nullptr ? Run() : nullptr;
	return R != nullptr ? R->Rng.Stream(TEXT("craft"), Slot()) : nullptr;
}

void UBSForgeSubsystem::Say(const FString& Text)
{
	if (Remote != nullptr) { Remote->SayForge(Text); }
	else if (ABSMatchDirector* D = Director()) { D->Announce(Text, FString(), FLinearColor(FColor(236, 230, 218)), false); }
}

void UBSForgeSubsystem::SetRemote(IBSForgeRemote* InRemote)
{
	if (Remote == InRemote)
	{
		return;
	}
	if (UBSMenuSubsystem* Menus = Screen.IsValid() && GetWorld() != nullptr ? GetWorld()->GetSubsystem<UBSMenuSubsystem>() : nullptr)
	{
		Menus->CloseGuest();
		Close();
	}
	Remote = InRemote;
	Forged.Reset();
	SeenStats = nullptr;
	SeenStamp = -1;
}

void UBSForgeSubsystem::FollowRemote()
{
	if (Remote == nullptr || SeenStamp == Remote->ForgeStamp())
	{
		return;
	}
	// La fiche du héros montre aussi ce que la forge lui donne : posé dès l'arrivée, écran ouvert ou non
	FBSForgeSession* Forge = Session();
	if (Forge == nullptr)
	{
		return;
	}
	AffordWait = 0.f;
	bPreloadListed = false;
	Remote->WearForge(Forge->GetForge().Snapshot().Gifts);
	if (Screen.IsValid()) { PushSheet(*Forge); }
}

void UBSForgeSubsystem::PushSheet(FBSForgeSession& Forge)
{
	const FBSPlayerProgress* Player = LocalPlayer();
	Screen->Refresh(Forge.Build(Access(), *Player->Stats, Player->Wallet, Craft()));
}

void UBSForgeSubsystem::Close()
{
	// Fermé par la touche qui ouvre : attendre qu'elle remonte, sinon elle rouvrirait aussitôt
	// (ou qu'elle soit tenue, réglée sur B, qui ferme par « Retour »)
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	bWaitRelease = (Screen.IsValid() && Screen->IsClosedByInteract()) || (PC != nullptr && UBSInputBinder::IsDown(*PC, TEXT("interact")));
	Screen.Reset();
	if (Remote != nullptr) { Remote->TellForgeShown(false); }
	if (Backdrop != nullptr)
	{
		Backdrop->Leave();
	}
	ClosedAt = GetWorld()->GetRealTimeSeconds();
	// Seul, la partie était figée : elle repart avec le temps de se retourner. À plusieurs, l'hôte le donne au dernier joueur occupé
	if (ABSMatchDirector* D = Remote == nullptr ? Director() : nullptr) { D->NoteForgeClosed(); }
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
	FollowRemote();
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
	if (!Screen.IsValid() && Menus != nullptr)
	{
		const FBSForgeAccess Now = Access();
		if (Call.Take(Now.IsOpen(), Menus->IsMenuOpen() || Now.bOfferOpen || bWaitRelease) && !TryOpen()) { Call.bAsked = true; }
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
		for (const FBSForgeSheetRow& Row : Sheet.Mutations)
		{
			Preloads.AddUnique(Row.Art);
		}
		for (const FBSForgeSheetItem& Item : Sheet.Items)
		{
			Preloads.AddUnique(Item.Emblem);
			for (const FBSForgeSheetRow& Row : Item.Rows)
			{
				if (Row.Kind == EBSForgeRowKind::Burn) { Preloads.AddUnique(Row.Art); }
			}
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
	const bool bOpen = !bMenu && Now.IsOpen() && (Remote != nullptr ? !Remote->IsAtStall() : D != nullptr && D->GetStall() == nullptr);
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
	Notice.bKeyTaken = Remote != nullptr ? Remote->IsInteractTaken() : D != nullptr && D->IsInteractTaken();
	const ABSMatchPlayerController* PC = Cast<ABSMatchPlayerController>(GetWorld()->GetFirstPlayerController());
	Notice.bPad = Remote != nullptr ? FBSHeroKeyWatch::IsOnPad() : PC != nullptr && PC->IsOnGamepad();
	if (const UBSSettingsSubsystem* Mine = UBSSettingsSubsystem::Get())
	{
		Notice.KeyName = Mine->KeyLabel(TEXT("interact"), Notice.bPad);
	}
	Notice.Tick(DeltaTime);
	if (NoticeWidget == nullptr && (PC != nullptr || Remote != nullptr))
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
