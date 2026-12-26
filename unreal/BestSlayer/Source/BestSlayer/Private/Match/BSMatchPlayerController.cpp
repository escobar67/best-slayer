#include "Match/BSMatchPlayerController.h"

#include "HAL/PlatformTime.h"
#include "UI/BSComfort.h"
#include "Core/BSInputBinder.h"
#include "Arena/BSArenaStage.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "GameFramework/Pawn.h"
#include "Audio/BSAudioSubsystem.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlay.h"
#include "Presentation/BSPresentationData.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuSubsystem.h"

namespace
{
	UInputAction* MatchAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type = EInputActionValueType::Boolean)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}

	/** Zone morte ronde des sticks : un stick usé ne fait dériver ni la caméra ni les icônes. */
	void MatchStick(UInputMappingContext* Ctx, UInputAction* Action, const FKey& Key)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(Action, Key);
		UInputModifierDeadZone* Dead = NewObject<UInputModifierDeadZone>(Ctx);
		Dead->LowerThreshold = 0.2f;
		Dead->UpperThreshold = 1.f;
		Dead->Type = EDeadZoneType::Radial;
		M.Modifiers.Add(Dead);
	}

	/** Touche du clavier qui pousse l'axe 2D vers X (droite) ou Y (avant). */
	void MatchDirection(UInputMappingContext* Ctx, UInputAction* Action, const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(Action, Key);
		if (bForwardAxis)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Ctx);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			M.Modifiers.Add(Swizzle);
		}
		if (bNegative)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(Ctx));
		}
	}
}

void ABSMatchPlayerController::BuildInput()
{
	if (Mapping)
	{
		return;
	}
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_BSMatch"));
	MoveAction = MatchAction(this, TEXT("IA_MatchMove"), EInputActionValueType::Axis2D);
	LookMouseAction = MatchAction(this, TEXT("IA_MatchLookMouse"), EInputActionValueType::Axis2D);
	LookStickAction = MatchAction(this, TEXT("IA_MatchLookStick"), EInputActionValueType::Axis2D);
	AttackAction = MatchAction(this, TEXT("IA_MatchAttack"));
	JumpAction = MatchAction(this, TEXT("IA_MatchJump"));
	DashAction = MatchAction(this, TEXT("IA_MatchDash"));
	SkillAction = MatchAction(this, TEXT("IA_MatchSkill"));
	UltimateAction = MatchAction(this, TEXT("IA_MatchUltimate"));
	InteractAction = MatchAction(this, TEXT("IA_MatchInteract"));
	BuyFirstAction = MatchAction(this, TEXT("IA_MatchBuyFirst"));
	BuySecondAction = MatchAction(this, TEXT("IA_MatchBuySecond"));
	BuyThirdAction = MatchAction(this, TEXT("IA_MatchBuyThird"));
	RestartAction = MatchAction(this, TEXT("IA_MatchRestart"));
	BossBackAction = MatchAction(this, TEXT("IA_MatchBossBack"));
	ArenaAction = MatchAction(this, TEXT("IA_MatchArena"));
	PauseAction = MatchAction(this, TEXT("IA_MatchPause"));
	StartAction = MatchAction(this, TEXT("IA_MatchStart"));
	QuitAction = MatchAction(this, TEXT("IA_MatchQuit"));

	// Touches de départ d'un clavier QWERTY ; UBSInputBinder pose ensuite celles du joueur, dans sa disposition
	MatchDirection(Mapping, MoveAction, EKeys::W, true, false);
	MatchDirection(Mapping, MoveAction, EKeys::S, true, true);
	MatchDirection(Mapping, MoveAction, EKeys::D, false, false);
	MatchDirection(Mapping, MoveAction, EKeys::A, false, true);
	MatchDirection(Mapping, MoveAction, EKeys::Z, true, false);
	MatchDirection(Mapping, MoveAction, EKeys::Q, false, true);
	MatchStick(Mapping, MoveAction, EKeys::Gamepad_Left2D);
	Mapping->MapKey(LookMouseAction, EKeys::Mouse2D);
	MatchStick(Mapping, LookStickAction, EKeys::Gamepad_Right2D);
	Mapping->MapKey(AttackAction, EKeys::LeftMouseButton);
	Mapping->MapKey(AttackAction, EKeys::Gamepad_RightTrigger);
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(DashAction, EKeys::LeftShift);
	Mapping->MapKey(DashAction, EKeys::Gamepad_RightShoulder);
	Mapping->MapKey(DashAction, EKeys::Gamepad_FaceButton_Right);
	Mapping->MapKey(SkillAction, EKeys::RightMouseButton);
	Mapping->MapKey(SkillAction, EKeys::Gamepad_LeftTrigger);
	Mapping->MapKey(UltimateAction, EKeys::E);
	Mapping->MapKey(UltimateAction, EKeys::Gamepad_FaceButton_Top);
	Mapping->MapKey(InteractAction, EKeys::F);
	Mapping->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
	// Étal : chiffres (AZERTY compris), pavé et flèches ; le choix du héros et du boss les reprend, jamais ouverts en même temps
	for (int32 i = 0; i < 3; ++i)
	{
		for (const std::string& Name : BSSettingsModel::ShopKeys(i))
		{
			Mapping->MapKey(BuyAction(i), FKey(FName(*BSSaveJson::FromUtf8(Name))));
		}
	}
	Mapping->MapKey(RestartAction, EKeys::Enter);
	Mapping->MapKey(BossBackAction, EKeys::Down);
	Mapping->MapKey(BossBackAction, EKeys::Gamepad_DPad_Down);
	Mapping->MapKey(ArenaAction, EKeys::Tab);
	Mapping->MapKey(ArenaAction, EKeys::Gamepad_LeftShoulder);
	for (const std::string& Name : BSSettingsModel::PauseKeys())
	{
		if (BSSettingsModel::SlotOf(Name) == EBSBindSlot::Keyboard) { Mapping->MapKey(PauseAction, FKey(FName(*BSSaveJson::FromUtf8(Name)))); }
	}
	Mapping->MapKey(StartAction, EKeys::Gamepad_Special_Right);
	Mapping->MapKey(QuitAction, EKeys::BackSpace);
	Mapping->MapKey(QuitAction, EKeys::Gamepad_Special_Left);
	for (const TObjectPtr<UInputAction>& Action : {BuyFirstAction, BuySecondAction, BuyThirdAction, BossBackAction, ArenaAction, PauseAction, StartAction, QuitAction, RestartAction})
	{
		Action->bTriggerWhenPaused = true;
	}
}

void ABSMatchPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABSMatchPlayerController::OnMove);
	Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &ABSMatchPlayerController::OnMoveStop);
	Input->BindAction(LookMouseAction, ETriggerEvent::Triggered, this, &ABSMatchPlayerController::OnLookMouse);
	Input->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &ABSMatchPlayerController::OnLookStick);
	Input->BindAction(LookStickAction, ETriggerEvent::Completed, this, &ABSMatchPlayerController::OnLookStickStop);
	Input->BindAction(AttackAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnAttack);
	Input->BindAction(AttackAction, ETriggerEvent::Triggered, this, &ABSMatchPlayerController::OnAttackHold);
	Input->BindAction(AttackAction, ETriggerEvent::Completed, this, &ABSMatchPlayerController::OnAttackStop);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnJump);
	Input->BindAction(DashAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnDash);
	Input->BindAction(SkillAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnSkill);
	Input->BindAction(UltimateAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnUltimate);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnInteract);
	Input->BindAction(BuyFirstAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnBuyFirst);
	Input->BindAction(BuySecondAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnBuySecond);
	Input->BindAction(BuyThirdAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnBuyThird);
	Input->BindAction(RestartAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnRestart);
	Input->BindAction(BossBackAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnBossBack);
	Input->BindAction(ArenaAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnArena);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnPause);
	Input->BindAction(StartAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnStart);
	Input->BindAction(QuitAction, ETriggerEvent::Started, this, &ABSMatchPlayerController::OnQuit);
}

void ABSMatchPlayerController::BeginPlay()
{
	Super::BeginPlay();
	BuildInput();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Mapping, 0);
	}
	// Touches du joueur, à la place de celles de départ posées par BuildInput ; suit ensuite ses changements
	Binder = NewObject<UBSInputBinder>(this);
	Binder->Setup(this, Mapping, {{TEXT("move"), MoveAction}, {TEXT("look"), LookStickAction}, {TEXT("jump"), JumpAction},
		{TEXT("dash"), DashAction}, {TEXT("attack"), AttackAction}, {TEXT("skill"), SkillAction},
		{TEXT("ultimate"), UltimateAction}, {TEXT("interact"), InteractAction}},
		{PauseAction, BuyFirstAction, BuySecondAction, BuyThirdAction});
	if (const ABSMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ABSMatchGameMode>())
	{
		ChosenHero = Mode->GetHeroId();
		ChosenBoss = Mode->GetBossId();
		bStartMenu = Mode->WantsMenu();
	}
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
	Keys = FBSHeroKeyWatch::Start();
}

void ABSMatchPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FBSHeroKeyWatch::Stop(Keys);
	Super::EndPlay(EndPlayReason);
}

void ABSMatchPlayerController::ResumeKeys()
{
	if (Keys.IsValid()) { Keys->Gate.Resume(); }
}

bool ABSMatchPlayerController::AllowsKey(uint32 Button) const
{
	return !Keys.IsValid() || Keys->Gate.Allows(Button);
}

void ABSMatchPlayerController::AskSkip() const
{
	// Attaque ou dash pendant l'arrivée : elle s'écourte
	UBSHeroEntranceComponent* Show = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
	if (Show && Show->IsLocked()) { Show->RequestSkip(); }
}

UBSMatchHeroRig* ABSMatchPlayerController::Rig() const { return UBSMatchHeroRig::Of(GetPawn()); }

UInputAction* ABSMatchPlayerController::BuyAction(int32 Index) const
{
	return Index == 0 ? BuyFirstAction : (Index == 1 ? BuySecondAction : BuyThirdAction);
}

FString ABSMatchPlayerController::KeyOfBuy(int32 Index) const
{
	return Binder != nullptr && Index >= 0 && Index < 3 ? Binder->LabelOf(BuyAction(Index), IsOnGamepad()) : FString();
}

bool ABSMatchPlayerController::IsOnGamepad() const { return FBSHeroKeyWatch::IsOnPad(); }

ABSMatchDirector* ABSMatchPlayerController::FindDirector() const
{
	const ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return Mode ? Mode->GetDirector() : nullptr;
}

void ABSMatchPlayerController::SetLookOptions(float Mouse, float Pad, bool bInvertY)
{
	MouseScale = Mouse;
	PadScale = Pad;
	LookUpSign = bInvertY ? -1.f : 1.f;
}

void ABSMatchPlayerController::AddLook(float YawDeg, float PitchDeg)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	FRotator R = GetControlRotation();
	R.Yaw = FRotator::NormalizeAxis(R.Yaw + YawDeg);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + PitchDeg), P.PitchMinDeg, P.PitchMaxDeg);
	R.Roll = 0.f;
	SetControlRotation(R);
}

void ABSMatchPlayerController::NoteLook(float YawDeg, float PitchDeg)
{
	LookAsked += FVector2D(static_cast<double>(FMath::Abs(YawDeg)), static_cast<double>(FMath::Abs(PitchDeg)));
}

FVector2D ABSMatchPlayerController::TakeLookAsked()
{
	const FVector2D Asked = LookAsked;
	LookAsked = FVector2D::ZeroVector;
	return Asked;
}

void ABSMatchPlayerController::OnMove(const FInputActionValue& Value) { MoveValue = Value.Get<FVector2D>(); }
void ABSMatchPlayerController::OnMoveStop(const FInputActionValue& Value) { MoveValue = FVector2D::ZeroVector; }

void ABSMatchPlayerController::OnLookMouse(const FInputActionValue& Value)
{
	const FVector2D D = Value.Get<FVector2D>();
	if (bStartMenu) { return; }
	const float DegPerPx = FMath::RadiansToDegrees(FBSPresentationData::Get().MouseRadPerPx) * MouseScale;
	const float YawDeg = static_cast<float>(D.X) * DegPerPx;
	const float PitchDeg = static_cast<float>(D.Y) * DegPerPx * LookUpSign;
	NoteLook(YawDeg, PitchDeg);
	UBSHeroLockComponent* Lock = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	if (!Lock || !Lock->TakeLook(YawDeg, PitchDeg)) { AddLook(YawDeg, PitchDeg); }
}

void ABSMatchPlayerController::OnLookStick(const FInputActionValue& Value)
{
	StickLook = bStickLookOff ? FVector2D::ZeroVector : Value.Get<FVector2D>();
}

void ABSMatchPlayerController::OnLookStickStop(const FInputActionValue& Value) { StickLook = FVector2D::ZeroVector; }

void ABSMatchPlayerController::OnAttack(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig())
	{
		if (bStartMenu || !AllowsKey(BSHeroButton::Attack)) { return; }
		AskSkip();
		Latch.LatchS = BSComfort::Get().HoldLatchS;
		if (!Latch.Press(FPlatformTime::Seconds()))
		{
			R->SetAttackHeld(false); // second appui : le coup chargé part, sans en ajouter un autre
			return;
		}
		R->PressAttack();
		R->SetAttackHeld(true);
	}
}

void ABSMatchPlayerController::OnAttackHold(const FInputActionValue& Value)
{
	// Bouton gardé pendant une pause : le maintien reprend de lui-même
	if (UBSMatchHeroRig* R = Rig(); R && !bStartMenu && Latch.WhileDown() && AllowsKey(BSHeroButton::Attack)) { R->SetAttackHeld(true); }
}

void ABSMatchPlayerController::OnAttackStop(const FInputActionValue& Value)
{
	const bool bKept = Latch.Release(FPlatformTime::Seconds(), BSComfort::Get().bHoldToggle);
	if (UBSMatchHeroRig* R = Rig(); R && !bKept) { R->SetAttackHeld(false); }
}

void ABSMatchPlayerController::OnJump(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig(); R && !bStartMenu && AllowsKey(BSHeroButton::Jump)) { R->PressJump(); }
}

void ABSMatchPlayerController::OnDash(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig(); R && !bStartMenu && AllowsKey(BSHeroButton::Dash)) { AskSkip(); R->PressDash(); }
}

void ABSMatchPlayerController::OnSkill(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig(); R && !bStartMenu && AllowsKey(BSHeroButton::Skill)) { R->PressSkill(); }
}

void ABSMatchPlayerController::OnUltimate(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig(); R && !bStartMenu && AllowsKey(BSHeroButton::Ultimate)) { R->PressUltimate(); }
}

void ABSMatchPlayerController::OnInteract(const FInputActionValue& Value)
{
	if (ABSMatchDirector* D = FindDirector()) { D->PressInteract(); }
}

void ABSMatchPlayerController::Buy(int32 Index)
{
	if (bHalted)
	{
		if (Index == 1) { NewGameFromPause(); }
		return;
	}
	if (IsChoosing())
	{
		PlayTick();
		if (Index == 1) { ChosenBoss = BSMatchPlay::Cycle(BSMatchPlay::Bosses(), ChosenBoss, 1); }
		else { ChosenHero = BSMatchPlay::Cycle(BSMatchPlay::Heroes(), ChosenHero, Index == 0 ? -1 : 1); }
		return;
	}
	// En solo, on achète dans l'écran de l'étal, sous les yeux du joueur
	if (ABSMatchDirector* D = FindDirector(); D && D->GetHudStall()) { D->PressBuy(Index); }
}

void ABSMatchPlayerController::OnBuyFirst(const FInputActionValue& Value) { Buy(0); }
void ABSMatchPlayerController::OnBuySecond(const FInputActionValue& Value) { Buy(1); }
void ABSMatchPlayerController::OnBuyThird(const FInputActionValue& Value) { Buy(2); }

void ABSMatchPlayerController::OnRestart(const FInputActionValue& Value)
{
	if (bHalted) { NewGameFromPause(); }
	else if (IsChoosing()) { Launch(); }
}

void ABSMatchPlayerController::OnBossBack(const FInputActionValue& Value)
{
	if (!bHalted && IsChoosing())
	{
		PlayTick();
		ChosenBoss = BSMatchPlay::Cycle(BSMatchPlay::Bosses(), ChosenBoss, -1);
	}
}

void ABSMatchPlayerController::OnArena(const FInputActionValue& Value)
{
	if (!bHalted && IsChoosing())
	{
		PlayTick();
		ChosenArena = BSMatchPlay::Cycle(BSArenaStage::Known(), GetChosenArena(), 1);
	}
}

void ABSMatchPlayerController::OnPause(const FInputActionValue& Value)
{
	const ABSMatchDirector* D = FindDirector();
	if (!bStartMenu && !ABSMatchGameMode::MenusInCharge(this) && D && !D->IsOver()) { SetHalted(!bHalted); }
}

void ABSMatchPlayerController::OnStart(const FInputActionValue& Value)
{
	if (!bHalted && IsChoosing()) { Launch(); }
	else { OnPause(Value); }
}

void ABSMatchPlayerController::OnQuit(const FInputActionValue& Value)
{
	if ((bHalted || IsChoosing()) && Confirm(EConfirm::Quit)) { ConsoleCommand(TEXT("quit")); }
}

FString ABSMatchPlayerController::GetChosenArena() const
{
	// Lue à la demande : l'arène n'est posée qu'après le BeginPlay de ce contrôleur
	const ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return ChosenArena.IsEmpty() && Mode ? Mode->GetArenaId() : ChosenArena;
}

bool ABSMatchPlayerController::IsChoosing() const
{
	const ABSMatchDirector* D = FindDirector();
	if (ABSMatchGameMode::MenusInCharge(this))
	{
		return false; // l'accueil et l'écran de fin du jeu s'en chargent
	}
	return bStartMenu || (D && (D->IsOver() || !D->GetFailure().IsEmpty()));
}

ABSMatchPlayerController::EConfirm ABSMatchPlayerController::GetPendingConfirm() const
{
	return GetWorld() && GetWorld()->GetRealTimeSeconds() - ArmedAt < 3.0 ? Armed : EConfirm::None;
}

bool ABSMatchPlayerController::Confirm(EConfirm What)
{
	if (GetPendingConfirm() == What)
	{
		return true;
	}
	Armed = What;
	ArmedAt = GetWorld()->GetRealTimeSeconds();
	PlayTick();
	return false;
}

void ABSMatchPlayerController::NewGameFromPause()
{
	ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	if (Mode && Confirm(EConfirm::NewGame)) { Mode->BackToMenu(); }
}

void ABSMatchPlayerController::PlayTick()
{
	if (UBSAudioSubsystem* Audio = GetWorld() ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		Audio->PlayEvent(TEXT("menu_mode_pick"), FVector::ZeroVector, false);
	}
}

void ABSMatchPlayerController::SetHalted(bool bOn)
{
	bHalted = bOn;
	Armed = EConfirm::None;
	SetPause(bOn);
	// Sans vider le clavier : la répétition d'Échap tenu rouvrirait la pause aussitôt
	ReleaseHero();
}

void ABSMatchPlayerController::HandleOfferOpen(bool bOpen)
{
	bOfferShown = bOpen;
	FlushPressedKeys();
	if (!bOpen) { ResumeKeys(); }
	ReleaseHero();
}

void ABSMatchPlayerController::ReleaseHero()
{
	MoveValue = FVector2D::ZeroVector;
	StickLook = FVector2D::ZeroVector;
	Latch.Drop();
	if (UBSMatchHeroRig* R = Rig())
	{
		R->SetMove(FVector::ZeroVector);
		R->AbandonCharge(); // clic relâché par le jeu, pas par le joueur : le coup chargé ne part pas à la reprise
		R->SetAttackHeld(false);
	}
}

void ABSMatchPlayerController::Launch()
{
	ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	ABSMatchDirector* D = FindDirector();
	if (!Mode || !D)
	{
		return;
	}
	const bool bSameArena = ChosenArena.IsEmpty() || ChosenArena == Mode->GetArenaId();
	if (bStartMenu && bSameArena && ChosenHero == Mode->GetHeroId() && D->GetFailure().IsEmpty())
	{
		// Bon héros déjà en place : la partie démarre sans recharger la carte
		bStartMenu = false;
		Mode->Choose(ChosenHero, ChosenBoss, ChosenArena);
		D->FinalBoss = ChosenBoss;
		D->bHold = false;
		return;
	}
	Mode->Choose(ChosenHero, ChosenBoss, ChosenArena);
	Mode->BSMatchRestart();
}

void ABSMatchPlayerController::BSMatchRestart()
{
	if (ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr)
	{
		Mode->BSMatchRestart();
	}
}

void ABSMatchPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		// Avant que les menus lisent la touche (ils passent après les acteurs) : la partie est déjà gagnée, pas de pause
		if (ABSMatchDirector* D = FindDirector()) { D->SkipBossFall(); }
	}
	if (!bOfferBound)
	{
		const ABSMatchHud* Hud = GetHUD<ABSMatchHud>();
		if (UBSOfferScreenWidget* Cards = Hud ? Hud->GetOfferScreen() : nullptr)
		{
			Cards->OnOpenChanged.AddUniqueDynamic(this, &ABSMatchPlayerController::HandleOfferOpen);
			bOfferBound = true;
		}
	}
	if (bStartMenu)
	{
		return; // le héros attend, on choisit
	}
	const UBSHeroViewComponent* Look = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroViewComponent>() : nullptr;
	UBSHeroLockComponent* Lock = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	const float DegS = FMath::RadiansToDegrees(FBSPresentationData::Get().GamepadRadS) * PadScale;
	NoteLook(static_cast<float>(StickLook.X) * DegS * DeltaTime, static_cast<float>(StickLook.Y) * DegS * DeltaTime);
	if (!StickLook.IsNearlyZero() && !(Lock && Lock->IsLocked()))
	{
		float YawDeg = static_cast<float>(StickLook.X) * DegS * DeltaTime;
		float PitchDeg = static_cast<float>(StickLook.Y) * DegS * DeltaTime * LookUpSign;
		if (Look) { Look->AssistStick(YawDeg, PitchDeg, FMath::Min(static_cast<float>(StickLook.Size()), 1.f), DeltaTime); }
		AddLook(YawDeg, PitchDeg);
	}
	UBSMatchHeroRig* R = Rig();
	// K.O. et retour, seul, chez l'hôte, en JcJ ou à l'Entraînement : l'attaque accrochée (« Appuyer ») ne survit ni à l'un ni à l'autre
	if (R && Latch.Follow(!R->IsDead())) { ReleaseHero(); }
	if (!R || bPiloted)
	{
		return;
	}
	if (Lock)
	{
		const UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>();
		const bool bCanAct = !bHalted && !bOfferShown && !bStickLookOff && !IsChoosing() && !(Menus && Menus->IsMenuOpen());
		Lock->Drive(*this, StickLook, LookUpSign, bCanAct, DeltaTime);
	}
	// Déplacement relatif au lacet de la caméra ; la visée suit la caméra
	const FRotator View = GetControlRotation();
	const FRotator YawOnly(0.f, View.Yaw, 0.f);
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const FVector2D In = MoveValue.GetClampedToMaxSize(1.0);
	R->SetMove(YawOnly.Vector() * In.Y + Right * In.X);
	// Ce que désigne le centre de l'écran, vu depuis la poitrine : la caméra est à l'épaule, pas dans l'axe du héros
	float AimYaw = static_cast<float>(View.Yaw);
	float AimPitch = static_cast<float>(View.Pitch);
	if (Look) { Look->SolveAim(AimYaw, AimPitch); }
	R->SetAim(AimYaw, AimPitch);
	R->SetCameraYaw(static_cast<float>(View.Yaw));
}
