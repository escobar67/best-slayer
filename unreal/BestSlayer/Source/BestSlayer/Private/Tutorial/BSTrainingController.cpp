#include "Tutorial/BSTrainingController.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Blueprint/UserWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerInput.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/BSMatchHeroRig.h"
#include "Tutorial/BSTrainingDraw.h"
#include "Tutorial/BSTrainingStage.h"
#include "Tutorial/BSTrainingWidget.h"
#include "Tutorial/BSTutorialModel.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTravel.h"
#include "UI/Menus/BSMenuWidget.h"
#include "Vfx/BSVfxWorld.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace BSTrainingControllerDetail
{
	/** Même étage que le HUD ; écrans au-dessus des cartes (20), sous les menus du jeu (50). */
	constexpr int32 ViewZ = 10;
	constexpr int32 ScreenZ = 30;

	/** Touche de rang Index (0 à 3) : rangée du haut en QWERTY ou en AZERTY, ou pavé numérique. */
	static bool DigitPressed(const APlayerController& PC, int32 Index)
	{
		static const FKey Digits[4][3] = {
			{EKeys::One, FKey(TEXT("Ampersand")), EKeys::NumPadOne},
			{EKeys::Two, FKey(TEXT("E_AccentAigu")), EKeys::NumPadTwo},
			{EKeys::Three, FKey(TEXT("Quote")), EKeys::NumPadThree},
			{EKeys::Four, FKey(TEXT("Apostrophe")), EKeys::NumPadFour}};
		for (const FKey& Key : Digits[Index])
		{
			if (PC.WasInputKeyJustPressed(Key)) { return true; }
		}
		return false;
	}
}

ABSTrainingController::ABSTrainingController()
{
	// Les demandes de la pause se lisent ici : ce contrôleur vit aussi quand la partie est figée
	bShouldPerformFullTickWhenPaused = true;
}

bool ABSTrainingController::Attach(ABSTrainingStage* InStage)
{
	FBSMenuFiles Files;
	TArray<FString> Errors;
	const bool bFiles = BSMenuDataLoader::LoadFiles(Files, Errors);
	const bool bOk = bFiles && BSMenuCatalog::Build(Files, BSMenuCatalog::FullGame(BSArenaStage::Known()), Catalog, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Entraînement : %s"), *Error);
	}
	if (!bOk)
	{
		return false;
	}
	Textures = NewObject<UBSMenuTextures>(this);
	ViewWidget = CreateWidget<UBSTrainingWidget>(this, UBSTrainingWidget::StaticClass());
	ScreenWidget = CreateWidget<UBSMenuWidget>(this, UBSMenuWidget::StaticClass());
	if (ViewWidget == nullptr || ScreenWidget == nullptr)
	{
		return false;
	}
	ViewWidget->Setup(Textures);
	ViewWidget->AddToViewport(BSTrainingControllerDetail::ViewZ);
	ScreenWidget->Setup(Textures);
	ScreenWidget->SetScreen(nullptr);
	ScreenWidget->AddToViewport(BSTrainingControllerDetail::ScreenZ);
	Stage = InStage;
	if (PlayerInput != nullptr)
	{
		// Le moteur lie F1 à la vue en fil de fer hors version publiée : ici, F1 ouvre le panneau
		PlayerInput->DebugExecBindings.RemoveAll([](const FKeyBind& Bind) { return Bind.Key == EKeys::F1; });
	}
	MapFrenchKeys();
	ApplySettings();
	return true;
}

void ABSTrainingController::MapFrenchKeys()
{
#if PLATFORM_WINDOWS
	// Lettre gravée à la place du W américain (code matériel 0x11) : Z sur un clavier français
	const bool bAzerty = ::MapVirtualKeyW(0x11, 1 /* MAPVK_VSC_TO_VK */) == 'Z';
	BSTutorial::SetAzerty(bAzerty);
	if (!bAzerty)
	{
		return; // ailleurs, Q est voisine de l'ultime : elle ne doit pas faire marcher
	}
#endif
	const UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	UEnhancedInputLocalPlayerSubsystem* Inputs = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (Input == nullptr || Inputs == nullptr || FrenchKeys != nullptr)
	{
		return;
	}
	const UInputAction* Move = nullptr;
	for (const TUniquePtr<FEnhancedInputActionEventBinding>& Bind : Input->GetActionEventBindings())
	{
		if (Bind.IsValid() && Bind->GetAction() != nullptr && Bind->GetAction()->GetFName() == FName(TEXT("IA_MatchMove")))
		{
			Move = Bind->GetAction();
			break;
		}
	}
	if (Move == nullptr)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Entraînement : action de marche introuvable, Z et Q non ajoutées"));
		return;
	}
	FrenchKeys = NewObject<UInputMappingContext>(this, TEXT("IMC_BSTrainingFrench"));
	UInputModifierSwizzleAxis* Forward = NewObject<UInputModifierSwizzleAxis>(FrenchKeys);
	Forward->Order = EInputAxisSwizzle::YXZ;
	FrenchKeys->MapKey(Move, EKeys::Z).Modifiers.Add(Forward);
	FrenchKeys->MapKey(Move, EKeys::Q).Modifiers.Add(NewObject<UInputModifierNegate>(FrenchKeys));
	Inputs->AddMappingContext(FrenchKeys, 0);
}

void ABSTrainingController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Les écrans gardent une référence vers Catalog : ils partent avant lui
	Screen.Reset();
	if (ScreenWidget != nullptr)
	{
		ScreenWidget->SetScreen(nullptr);
		ScreenWidget->RemoveFromParent();
	}
	if (ViewWidget != nullptr)
	{
		ViewWidget->SetView(nullptr);
		ViewWidget->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void ABSTrainingController::SetOverlay(const TSharedPtr<IBSTrainingOverlay>& InOverlay)
{
	if (ViewWidget != nullptr)
	{
		ViewWidget->SetView(InOverlay);
	}
}

bool ABSTrainingController::IsBusy() const
{
	const UWorld* World = GetWorld();
	const UBSMenuSubsystem* Menus = World != nullptr ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	return Screen.IsValid() || UGameplayStatics::IsGamePaused(this) || (Menus != nullptr && Menus->IsMenuOpen());
}

// --- Écrans --------------------------------------------------------------------------------------------------------

void ABSTrainingController::ShowScreen(const TSharedPtr<FBSMenuScreen>& InScreen, EBSTrainingHold InHold)
{
	if (ScreenWidget == nullptr || !InScreen.IsValid())
	{
		return;
	}
	if (Screen.IsValid())
	{
		CloseScreen();
	}
	Screen = InScreen;
	Hold = InHold;
	Screen->Env.bPad = bScreenPad = bOpenedByPad;
	Screen->Env.bReduceMotion = Settings.bReduceMotion;
	Screen->Env.bPhotosensitive = Settings.bPhotosensitive;
	bShowMouseCursor = true;
	// Une direction tenue à l'ouverture ne doit pas rester enfoncée pour le héros
	FlushPressedKeys();
	LockHero(true);
	if (Hold == EBSTrainingHold::World)
	{
		UGameplayStatics::SetGamePaused(this, true);
	}
	ScreenWidget->SetScreen(Screen);
	FocusScreen();
	PlaySound(EBSMenuSound::Open);
}

void ABSTrainingController::FocusScreen()
{
	if (Hold != EBSTrainingHold::World)
	{
		// Ce que l'écran n'utilise pas remonte au jeu : la touche du panneau et les raccourcis des boss
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(ScreenWidget->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		return;
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(ScreenWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	SetInputMode(Mode);
}

void ABSTrainingController::CloseScreen()
{
	if (!Screen.IsValid())
	{
		return;
	}
	Screen.Reset();
	ScreenWidget->SetScreen(nullptr);
	if (Hold == EBSTrainingHold::World)
	{
		UGameplayStatics::SetGamePaused(this, false);
	}
	LockHero(false);
	bPauseScreen = false;
	bOptions = false;
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void ABSTrainingController::WatchOffers()
{
	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	if (Screen.IsValid() && Hold == EBSTrainingHold::Hero && bPaused)
	{
		// Seules les cartes de niveau figent la partie sous un panneau : elles ont déjà la souris et le clavier
		Screen.Reset();
		ScreenWidget->SetScreen(nullptr);
		LockHero(false);
		bYielded = true;
		if (ABSTrainingStage* S = Stage.Get())
		{
			FBSMenuEvent Closed;
			Closed.Id = TEXT("close");
			S->OnScreenEvent(Closed);
		}
	}
	else if (bYielded && !bPaused)
	{
		// Les cartes rendent l'état d'avant, celui du panneau : le jeu reprend la main pour de bon
		bYielded = false;
		if (!Screen.IsValid())
		{
			bShowMouseCursor = false;
			SetInputMode(FInputModeGameOnly());
		}
	}
}

void ABSTrainingController::GoHome()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, BSMenuTravel::WaitingOptions());
}

void ABSTrainingController::LockHero(bool bLocked) const
{
	if (UBSMatchHeroRig* R = UBSMatchHeroRig::Of(GetPawn()))
	{
		R->SetInputLocked(bLocked);
	}
}

void ABSTrainingController::OpenPause()
{
	FBSMenuRun Run;
	Run.bTraining = true;
	Run.bHub = false;
	if (const UBSMatchHeroRig* R = UBSMatchHeroRig::Of(GetPawn()))
	{
		Run.Hero = R->HeroId.ToString();
		Run.Health = R->GetHealth();
		Run.MaxHealth = R->GetMaxHealth();
	}
	if (ABSTrainingStage* S = Stage.Get())
	{
		Run.Level = S->GetHeroLevel();
		S->FillPause(Run);
	}
	ShowScreen(MakeShared<FBSMenuPause>(Catalog, Run), EBSTrainingHold::World);
	bPauseScreen = Screen.IsValid();
}

void ABSTrainingController::OnPauseEvent(const FString& Id)
{
	if (Id == TEXT("resume") || Id == TEXT("close"))
	{
		CloseScreen();
	}
	else if (Id == TEXT("options"))
	{
		if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
		{
			bOptions = true;
			ScreenWidget->SetVisibility(ESlateVisibility::Hidden);
			Menus->Open(EBSMenuScreenKind::Options);
		}
	}
	else if (Id == TEXT("home") || Id == TEXT("abandon"))
	{
		GoHome();
	}
	else if (Id == TEXT("quit"))
	{
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

void ABSTrainingController::WatchOptions()
{
	const UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
	if (Menus != nullptr && Menus->IsMenuOpen())
	{
		return;
	}
	// Options refermées : elles ont rendu la souris au jeu, la pause la reprend avec les nouveaux réglages
	bOptions = false;
	ApplySettings();
	Screen->Env.bReduceMotion = Settings.bReduceMotion;
	Screen->Env.bPhotosensitive = Settings.bPhotosensitive;
	ScreenWidget->SetScreen(Screen);
	bShowMouseCursor = true;
	FocusScreen();
}

void ABSTrainingController::Dispatch()
{
	if (!Screen.IsValid())
	{
		return;
	}
	if (Screen->Env.bPad != bScreenPad)
	{
		// Le joueur a changé de périphérique : les touches écrites se refont, le focus reste
		bScreenPad = Screen->Env.bPad;
		const float Wide = Screen->GetWidth();
		Screen->Resize(Wide + 1.f);
		Screen->Resize(Wide);
	}
	// Copie : une demande peut fermer ou remplacer l'écran qui l'a émise
	const TSharedPtr<FBSMenuScreen> Shown = Screen;
	const TArray<EBSMenuSound> Sounds = Shown->Sounds;
	const TArray<FBSMenuEvent> Events = Shown->Events;
	Shown->Sounds.Reset();
	Shown->Events.Reset();
	for (const EBSMenuSound Sound : Sounds)
	{
		PlaySound(Sound);
	}
	for (const FBSMenuEvent& Event : Events)
	{
		if (Screen != Shown)
		{
			return;
		}
		if (bPauseScreen) { OnPauseEvent(Event.Id); }
		else if (ABSTrainingStage* S = Stage.Get()) { S->OnScreenEvent(Event); }
	}
}

// --- Boucle --------------------------------------------------------------------------------------------------------

void ABSTrainingController::ReadKeys()
{
	ABSTrainingStage* S = Stage.Get();
	// Panneau ouvert : sa propre touche le referme et les raccourcis des boss marchent encore ; le reste attend
	if (S == nullptr || (Screen.IsValid() && Hold == EBSTrainingHold::World))
	{
		return;
	}
	bOpenedByPad = WasInputKeyJustPressed(EKeys::Gamepad_Special_Left) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right);
	if (WasInputKeyJustPressed(EKeys::F1) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))
	{
		S->OnPanelKey();
		return;
	}
	if (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl))
	{
		for (int32 I = 0; I < 4; ++I)
		{
			if (BSTrainingControllerDetail::DigitPressed(*this, I))
			{
				S->OnHotkey(I);
				return;
			}
		}
	}
	if (Screen.IsValid())
	{
		return;
	}
	if (WasInputKeyJustPressed(EKeys::F) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))
	{
		S->OnInteract();
	}
	else if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		// Avant que les menus du jeu lisent la touche (ils passent après les acteurs) : la pause est déjà prise
		OpenPause();
	}
}

void ABSTrainingController::PlayerTick(float DeltaTime)
{
	if (UGameplayStatics::IsGamePaused(this))
	{
		// Temps nul : Unreal ne traite que les actions permises en pause, et la touche qui l'a ouverte s'oublie
		APlayerController::PlayerTick(0.f);
	}
	else
	{
		const FRotator Held = GetControlRotation();
		const bool bHeld = Screen.IsValid();
		Super::PlayerTick(DeltaTime);
		if (bHeld) { SetControlRotation(Held); } // le stick droit ne tourne pas la caméra derrière un panneau
		ReadKeys();
	}
	if (bOptions && Screen.IsValid())
	{
		WatchOptions();
		return;
	}
	WatchOffers();
	Dispatch();
}

void ABSTrainingController::PlaySound(EBSMenuSound Sound) const
{
	const TCHAR* Name = TEXT("ui.card_hover");
	switch (Sound)
	{
	case EBSMenuSound::Focus: break;
	case EBSMenuSound::Accept: Name = TEXT("ui.card_pick"); break;
	case EBSMenuSound::Back: Name = TEXT("skill_hover"); break;
	case EBSMenuSound::Refuse: Name = TEXT("hero_lock"); break;
	case EBSMenuSound::Open: Name = TEXT("ui.offer_open"); break;
	case EBSMenuSound::HeroFocus: Name = TEXT("hero_hover"); break;
	case EBSMenuSound::HeroLock: Name = TEXT("hero_lock"); break;
	case EBSMenuSound::Mode: Name = TEXT("menu_mode_pick"); break;
	case EBSMenuSound::Victory: Name = TEXT("victory"); break;
	}
	UBSAudioSubsystem::Cue(this, FString(Name), FVector::ZeroVector, FString(), false, false);
}

void ABSTrainingController::ApplySettings()
{
	Settings = BSMenuDataLoader::LoadSettings();
	SetLookOptions(Settings.MouseSensitivity, Settings.PadSensitivity, Settings.bInvertY);
	if (UBSMatchHeroRig* R = UBSMatchHeroRig::Of(GetPawn()))
	{
		R->SetReduceMotion(Settings.bReduceMotion);
	}
	ABSVfxWorld::SetPhotosensitive(this, Settings.bPhotosensitive);
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		// Les menus du jeu ne règlent le son qu'avec le HUD de combat, absent du tutoriel
		Audio->SetBusVolume(TEXT("Musique"), BSMenuOptions::BusVolume(Settings, Settings.Music));
		Audio->SetBusVolume(TEXT("Effets"), BSMenuOptions::BusVolume(Settings, Settings.Effects));
		Audio->SetBusVolume(TEXT("Ambiance"), BSMenuOptions::BusVolume(Settings, Settings.Ambience));
		Audio->SetBusVolume(TEXT("Voix"), BSMenuOptions::BusVolume(Settings, Settings.Voices));
		Audio->SetBusVolume(TEXT("Interface"), BSMenuOptions::BusVolume(Settings, Settings.Interface));
	}
	if (ABSTrainingStage* S = Stage.Get()) { S->OnSettings(); }
}
