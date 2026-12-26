#include "Net/BSNetGuestGameMode.h"

#include "HAL/PlatformTime.h"
#include "UI/BSComfort.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSInputBinder.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Control/BSHeroControlSeat.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/BSRunPreload.h"
#include "Hub/BSForgeSubsystem.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetGuestHud.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetSubsystem.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetGuestModeImpl
{
	UInputAction* Action(UObject* Outer, const TCHAR* Name, EInputActionValueType Type = EInputActionValueType::Boolean)
	{
		UInputAction* Made = NewObject<UInputAction>(Outer, Name);
		Made->ValueType = Type;
		return Made;
	}

	/** Mêmes zones mortes que la partie seule. */
	void Stick(UInputMappingContext* Ctx, UInputAction* What, const FKey& Key)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(What, Key);
		UInputModifierDeadZone* Dead = NewObject<UInputModifierDeadZone>(Ctx);
		Dead->LowerThreshold = 0.2f;
		Dead->UpperThreshold = 1.f;
		Dead->Type = EDeadZoneType::Radial;
		M.Modifiers.Add(Dead);
	}

	void Direction(UInputMappingContext* Ctx, UInputAction* What, const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(What, Key);
		if (bForwardAxis)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Ctx);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			M.Modifiers.Add(Swizzle);
		}
		if (bNegative) { M.Modifiers.Add(NewObject<UInputModifierNegate>(Ctx)); }
	}
}

// --- Mode de jeu ---------------------------------------------------------------------------------------------------------

ABSNetGuestGameMode::ABSNetGuestGameMode()
{
	PlayerControllerClass = ABSNetGuestController::StaticClass();
	HUDClass = ABSNetGuestHud::StaticClass();
}

void ABSNetGuestGameMode::StartPlay()
{
	// Pas celui de la partie seule : il poserait un directeur, donc des vagues à lui
	AGameModeBase::StartPlay();
	UWorld* World = GetWorld();
	if (!World) { return; }
	// Mêmes chargements que chez l'hôte, héros des coéquipiers compris
	FBSPreloadRun Load;
	Load.Arena = UGameplayStatics::ParseOption(OptionsString, TEXT("BSMap"));
	UBSRunPreload::Prepare(this, Load, true);
	Arena = BSArenaStage::FindOrSpawn(*World, UGameplayStatics::ParseOption(OptionsString, TEXT("BSMap")), GetMatchSeed()); // même relief que l'hôte
	APlayerController* Player = World->GetFirstPlayerController();
	ACharacter* Hero = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	if (Hero && Arena.IsValid())
	{
		const FRotator Facing(0.f, Arena.HeroStart.Rotator().Yaw, 0.f);
		const float Half = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Hero->SetActorLocationAndRotation(Arena.HeroStart.GetLocation() + FVector(0.f, 0.f, Half + 2.f), Facing, false, nullptr, ETeleportType::TeleportPhysics);
		const UBSMatchHeroRig* Held = UBSMatchHeroRig::Of(Hero);
		Player->SetControlRotation(FRotator(Held ? Held->GetStartPitchDeg() : 0.f, Facing.Yaw, 0.f));
		BSHeroControl::Seat(*Hero);
	}
	else
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Réseau : arène ou héros de l'invité introuvable"));
	}
	BSArenaStage::SpawnCharacterFill(*World, Arena);
	BSArenaStage::FindOrSpawnBossDoor(*World, Arena);
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (!Vfx || Vfx->GetInt() != 0) { World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity); }
}

// --- Commandes -----------------------------------------------------------------------------------------------------------

void ABSNetGuestController::BuildGuestInput()
{
	if (GuestMapping) { return; }
	using namespace BSNetGuestModeImpl;
	GuestMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_BSNetGuest"));
	GuestMove = Action(this, TEXT("IA_GuestMove"), EInputActionValueType::Axis2D);
	GuestMouse = Action(this, TEXT("IA_GuestMouse"), EInputActionValueType::Axis2D);
	GuestStick = Action(this, TEXT("IA_GuestStick"), EInputActionValueType::Axis2D);
	GuestAttack = Action(this, TEXT("IA_GuestAttack"));
	GuestJump = Action(this, TEXT("IA_GuestJump"));
	GuestDash = Action(this, TEXT("IA_GuestDash"));
	GuestSkill = Action(this, TEXT("IA_GuestSkill"));
	GuestUltimate = Action(this, TEXT("IA_GuestUltimate"));
	GuestInteract = Action(this, TEXT("IA_GuestInteract"));
	GuestBuyFirst = Action(this, TEXT("IA_GuestBuyFirst"));
	GuestBuySecond = Action(this, TEXT("IA_GuestBuySecond"));
	GuestBuyThird = Action(this, TEXT("IA_GuestBuyThird"));
	Direction(GuestMapping, GuestMove, EKeys::W, true, false);
	Direction(GuestMapping, GuestMove, EKeys::S, true, true);
	Direction(GuestMapping, GuestMove, EKeys::D, false, false);
	Direction(GuestMapping, GuestMove, EKeys::A, false, true);
	Direction(GuestMapping, GuestMove, EKeys::Z, true, false);
	Direction(GuestMapping, GuestMove, EKeys::Q, false, true);
	Stick(GuestMapping, GuestMove, EKeys::Gamepad_Left2D);
	GuestMapping->MapKey(GuestMouse, EKeys::Mouse2D);
	Stick(GuestMapping, GuestStick, EKeys::Gamepad_Right2D);
	GuestMapping->MapKey(GuestAttack, EKeys::LeftMouseButton);
	GuestMapping->MapKey(GuestAttack, EKeys::Gamepad_RightTrigger);
	GuestMapping->MapKey(GuestJump, EKeys::SpaceBar);
	GuestMapping->MapKey(GuestJump, EKeys::Gamepad_FaceButton_Bottom);
	GuestMapping->MapKey(GuestDash, EKeys::LeftShift);
	GuestMapping->MapKey(GuestDash, EKeys::Gamepad_RightShoulder);
	GuestMapping->MapKey(GuestDash, EKeys::Gamepad_FaceButton_Right);
	GuestMapping->MapKey(GuestSkill, EKeys::RightMouseButton);
	GuestMapping->MapKey(GuestSkill, EKeys::Gamepad_LeftTrigger);
	GuestMapping->MapKey(GuestUltimate, EKeys::E);
	GuestMapping->MapKey(GuestUltimate, EKeys::Gamepad_FaceButton_Top);
	GuestMapping->MapKey(GuestInteract, EKeys::F);
	GuestMapping->MapKey(GuestInteract, EKeys::Gamepad_FaceButton_Left);
	// Étal : mêmes touches que la partie seule. En AZERTY, la rangée des chiffres écrit & é " et porte ces noms-là
	GuestMapping->MapKey(GuestBuyFirst, EKeys::Ampersand);
	GuestMapping->MapKey(GuestBuyFirst, EKeys::NumPadOne);
	GuestMapping->MapKey(GuestBuyFirst, EKeys::One);
	GuestMapping->MapKey(GuestBuyFirst, EKeys::Gamepad_DPad_Left);
	GuestMapping->MapKey(GuestBuySecond, EKeys::E_AccentAigu);
	GuestMapping->MapKey(GuestBuySecond, EKeys::NumPadTwo);
	GuestMapping->MapKey(GuestBuySecond, EKeys::Two);
	GuestMapping->MapKey(GuestBuySecond, EKeys::Gamepad_DPad_Up);
	GuestMapping->MapKey(GuestBuyThird, EKeys::Quote);
	GuestMapping->MapKey(GuestBuyThird, EKeys::NumPadThree);
	GuestMapping->MapKey(GuestBuyThird, EKeys::Three);
	GuestMapping->MapKey(GuestBuyThird, EKeys::Gamepad_DPad_Right);
}

void ABSNetGuestController::SetupInputComponent()
{
	// Sans les liaisons de la partie seule : elles appuieraient sur le héros sans passer par la trame
	APlayerController::SetupInputComponent();
	BuildGuestInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input) { return; }
	Input->BindAction(GuestMove, ETriggerEvent::Triggered, this, &ABSNetGuestController::OnGuestMove);
	Input->BindAction(GuestMove, ETriggerEvent::Completed, this, &ABSNetGuestController::OnGuestMoveStop);
	Input->BindAction(GuestMouse, ETriggerEvent::Triggered, this, &ABSNetGuestController::OnGuestMouse);
	Input->BindAction(GuestStick, ETriggerEvent::Triggered, this, &ABSNetGuestController::OnGuestStick);
	Input->BindAction(GuestStick, ETriggerEvent::Completed, this, &ABSNetGuestController::OnGuestStickStop);
	Input->BindAction(GuestAttack, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestAttack);
	Input->BindAction(GuestAttack, ETriggerEvent::Triggered, this, &ABSNetGuestController::OnGuestAttackHold);
	Input->BindAction(GuestAttack, ETriggerEvent::Completed, this, &ABSNetGuestController::OnGuestAttackStop);
	Input->BindAction(GuestJump, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestJump);
	Input->BindAction(GuestDash, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestDash);
	Input->BindAction(GuestSkill, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestSkill);
	Input->BindAction(GuestUltimate, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestUltimate);
	Input->BindAction(GuestInteract, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestInteract);
	Input->BindAction(GuestBuyFirst, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestBuyFirst);
	Input->BindAction(GuestBuySecond, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestBuySecond);
	Input->BindAction(GuestBuyThird, ETriggerEvent::Started, this, &ABSNetGuestController::OnGuestBuyThird);
}

void ABSNetGuestController::BeginPlay()
{
	Super::BeginPlay();
	SetPiloted(true); // la partie seule ne pose plus ni déplacement ni visée : la prédiction s'en charge
	BuildGuestInput();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(GuestMapping, 1);
	}
	GuestBinder = NewObject<UBSInputBinder>(this);
	GuestBinder->Setup(this, GuestMapping, {{TEXT("move"), GuestMove}, {TEXT("look"), GuestStick}, {TEXT("jump"), GuestJump},
		{TEXT("dash"), GuestDash}, {TEXT("attack"), GuestAttack}, {TEXT("skill"), GuestSkill},
		{TEXT("ultimate"), GuestUltimate}, {TEXT("interact"), GuestInteract}}, {GuestBuyFirst, GuestBuySecond, GuestBuyThird});
	GuestKeys = FBSHeroKeyWatch::Start();
	ReadLookOptions();
}

void ABSNetGuestController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FBSHeroKeyWatch::Stop(GuestKeys);
	Super::EndPlay(EndPlayReason);
}

void ABSNetGuestController::ReadLookOptions()
{
	const FBSMenuSettings Options = BSMenuDataLoader::LoadSettings();
	MouseSpeed = Options.MouseSensitivity;
	StickSpeed = Options.PadSensitivity;
	UpSign = Options.bInvertY ? -1.f : 1.f;
}

void ABSNetGuestController::ResumeGuestKeys()
{
	if (GuestKeys.IsValid()) { GuestKeys->Gate.Resume(); }
}

bool ABSNetGuestController::MayPlay() const
{
	const UWorld* World = GetWorld();
	const UBSMenuSubsystem* Menus = World ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (!World || (Menus && Menus->IsMenuOpen()) || UBSMenuTransit::IsHiding(World) || UBSMenuTransit::IsLeaving(World)) { return false; }
	const ABSNetGuestHud* Screen = GetHUD<ABSNetGuestHud>();
	const UBSOfferScreenWidget* Cards = Screen ? Screen->GetOfferScreen() : nullptr;
	return !(Cards && Cards->IsOfferOpen());
}

void ABSNetGuestController::TurnLook(float YawDeg, float PitchDeg)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	FRotator R = GetControlRotation();
	R.Yaw = FRotator::NormalizeAxis(R.Yaw + YawDeg);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + PitchDeg), P.PitchMinDeg, P.PitchMaxDeg);
	R.Roll = 0.f;
	SetControlRotation(R);
}

void ABSNetGuestController::StartArrival()
{
	APawn* Hero = GetPawn();
	if (!bArrivalDue || !Hero || UBSMenuTransit::IsHiding(GetWorld())) { return; }
	const UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	const FBSNetGuestWorld* Guest = Net ? Net->GetGuestWorld() : nullptr;
	if (!Guest || !Guest->IsAttached() || !Guest->GetBoard().bRunning) { return; } // les autres chargent encore
	bArrivalDue = false;
	if (Guest->GetBoard().bResumed) { return; } // retour en cours de partie : le combat n'attend pas
	if (UBSHeroEntranceComponent* Show = Hero->FindComponentByClass<UBSHeroEntranceComponent>()) { Show->BeginEntrance(); }
	const UBSMatchHeroRig* Held = UBSMatchHeroRig::Of(Hero);
	UBSAudioSubsystem::Cue(this, FString(TEXT("hero.arrival")), Hero->GetActorLocation(), Held ? Held->HeroId.ToString() : FString(), true, false);
}

void ABSNetGuestController::FillFrame(float DeltaTime)
{
	UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	FBSNetGuestWorld* Guest = Net ? Net->GetGuestWorld() : nullptr;
	const bool bMay = MayPlay();
	if (bMay && !bCouldPlay)
	{
		ReadLookOptions(); // un menu vient de se fermer : ses réglages ont pu changer
		ResumeGuestKeys();
	}
	bCouldPlay = bMay;
	const APawn* Hero = GetPawn();
	const UBSHeroViewComponent* Eye = Hero ? Hero->FindComponentByClass<UBSHeroViewComponent>() : nullptr;
	UBSHeroLockComponent* Lock = Hero ? Hero->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	if (bMay && !bStickLookOff && !GuestTurn.IsNearlyZero() && !(Lock && Lock->IsLocked()))
	{
		const float DegS = FMath::RadiansToDegrees(FBSPresentationData::Get().GamepadRadS) * StickSpeed;
		float YawDeg = static_cast<float>(GuestTurn.X) * DegS * DeltaTime;
		float PitchDeg = static_cast<float>(GuestTurn.Y) * DegS * DeltaTime * UpSign;
		if (Eye) { Eye->AssistStick(YawDeg, PitchDeg, FMath::Min(static_cast<float>(GuestTurn.Size()), 1.f), DeltaTime); }
		TurnLook(YawDeg, PitchDeg);
	}
	// Seul le regard de cet invité tourne : l'hôte ne reçoit que la visée habituelle
	if (Lock) { Lock->Drive(*this, GuestTurn, UpSign, bMay && !bStickLookOff, DeltaTime); }
	if (!Guest || !Guest->IsAttached())
	{
		Pressed = 0;
		return;
	}
	const UBSHeroEntranceComponent* Show = Hero ? Hero->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
	const bool bFree = bMay && !(Show && Show->IsLocked());
	const UBSMatchHeroRig* Body = Guest->GetRig();
	if (Body && Latch.Follow(!Body->IsDead())) { bAttackHeld = false; } // K.O. et retour : plus rien n'est accroché
	FBSNetInputFrame& Frame = Guest->Input();
	const FRotator View = GetControlRotation();
	const FVector2D Walk = bFree ? GuestWalk.GetClampedToMaxSize(1.0) : FVector2D(0.0, 0.0);
	Frame.Move = FVector2D(Walk.X, -Walk.Y); // repère du protocole : y vers l'arrière
	Frame.Yaw = BSNetSpace::YawToRad(View.Yaw);
	if (bFree) { Frame.Buttons |= Pressed; }
	else if (bWasFree) { Frame.Buttons |= FBSNetInputFrame::Drop; } // un écran s'ouvre : la charge se perd, comme chez l'hôte
	if (!bFree)
	{
		Latch.Drop();
		bAttackHeld = false; // un bouton gardé enfoncé reprend de lui-même (OnGuestAttackHold)
	}
	bWasFree = bFree;
	Frame.Held = bFree && bAttackHeld ? static_cast<int32>(FBSNetInputFrame::Attack) : 0;
	Pressed = 0;
	float AimYaw = static_cast<float>(View.Yaw);
	float AimPitch = static_cast<float>(View.Pitch);
	if (Eye) { Eye->SolveAim(AimYaw, AimPitch); }
	Frame.AimYaw = BSNetSpace::YawToRad(static_cast<double>(AimYaw));
	Frame.AimPitch = BSNetSpace::PitchToRad(static_cast<double>(AimPitch));
	Frame.bHasAim = true;
	if (UBSMatchHeroRig* Held = Guest->GetRig()) { Held->SetCameraYaw(static_cast<float>(View.Yaw)); }
}

void ABSNetGuestController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	StartArrival();
	FillFrame(DeltaTime);
	UWorld* World = GetWorld();
	if (UBSNetSubsystem* Net = UBSNetSubsystem::Of(this); Net && World)
	{
		Net->GuestFrame(*World, DeltaTime); // juste après les touches : aucune image de retard sur son propre héros
	}
}

void ABSNetGuestController::Press(int32 Button, uint32 Gate, bool bSkips)
{
	if (!MayPlay() || (GuestKeys.IsValid() && !GuestKeys->Gate.Allows(Gate))) { return; }
	if (bSkips)
	{
		UBSHeroEntranceComponent* Show = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
		if (Show && Show->IsLocked()) { Show->RequestSkip(); }
	}
	Pressed |= Button;
}

void ABSNetGuestController::OnGuestMove(const FInputActionValue& Value) { GuestWalk = Value.Get<FVector2D>(); }
void ABSNetGuestController::OnGuestMoveStop(const FInputActionValue& Value) { GuestWalk = FVector2D(0.0, 0.0); }

void ABSNetGuestController::OnGuestMouse(const FInputActionValue& Value)
{
	if (!MayPlay()) { return; }
	const FVector2D D = Value.Get<FVector2D>();
	const float DegPerPx = FMath::RadiansToDegrees(FBSPresentationData::Get().MouseRadPerPx) * MouseSpeed;
	const float YawDeg = static_cast<float>(D.X) * DegPerPx;
	const float PitchDeg = static_cast<float>(D.Y) * DegPerPx * UpSign;
	UBSHeroLockComponent* Lock = GetPawn() ? GetPawn()->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	if (!Lock || !Lock->TakeLook(YawDeg, PitchDeg)) { TurnLook(YawDeg, PitchDeg); }
}

void ABSNetGuestController::OnGuestStick(const FInputActionValue& Value) { GuestTurn = Value.Get<FVector2D>(); }
void ABSNetGuestController::OnGuestStickStop(const FInputActionValue& Value) { GuestTurn = FVector2D(0.0, 0.0); }

void ABSNetGuestController::OnGuestAttack(const FInputActionValue& Value) 
{
	Latch.LatchS = BSComfort::Get().HoldLatchS;
	if (Latch.Press(FPlatformTime::Seconds())) { Press(FBSNetInputFrame::Attack, BSHeroButton::Attack, true); }
	else { bAttackHeld = false; } // second appui : le coup chargé part, sans en ajouter un autre
}

void ABSNetGuestController::OnGuestAttackHold(const FInputActionValue& Value)
{
	bAttackHeld = Latch.WhileDown() && (!GuestKeys.IsValid() || GuestKeys->Gate.Allows(BSHeroButton::Attack));
}

void ABSNetGuestController::OnGuestAttackStop(const FInputActionValue& Value)
{
	bAttackHeld = Latch.Release(FPlatformTime::Seconds(), BSComfort::Get().bHoldToggle) && bAttackHeld;
}
void ABSNetGuestController::OnGuestJump(const FInputActionValue& Value) { Press(FBSNetInputFrame::Jump, BSHeroButton::Jump, false); }
void ABSNetGuestController::OnGuestDash(const FInputActionValue& Value) { Press(FBSNetInputFrame::Dash, BSHeroButton::Dash, true); }
void ABSNetGuestController::OnGuestSkill(const FInputActionValue& Value) { Press(FBSNetInputFrame::Skill, BSHeroButton::Skill, false); }
void ABSNetGuestController::OnGuestUltimate(const FInputActionValue& Value) { Press(FBSNetInputFrame::Ultimate, BSHeroButton::Ultimate, false); }

void ABSNetGuestController::OnGuestInteract(const FInputActionValue& Value)
{
	if (!MayPlay()) { return; }
	UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	FBSNetGuestWorld* Guest = Net ? Net->GetGuestWorld() : nullptr;
	// Rien à faire ici même : la touche appelle le Forgeron
	UBSForgeSubsystem* Smith = OpensForge() ? GetWorld()->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	if (Guest && Smith && !Guest->IsInteractTaken() && Smith->TryOpen()) { return; }
	Pressed |= FBSNetInputFrame::Interact;
	if (Guest) { Guest->AskInteract(); } // autel, coffres et portail : l'hôte décide
}

void ABSNetGuestController::Buy(int32 Index)
{
	UBSNetSubsystem* Net = UBSNetSubsystem::Of(this);
	FBSNetGuestWorld* Guest = Net ? Net->GetGuestWorld() : nullptr;
	if (Guest && MayPlay()) { Guest->AskBuy(Index); }
}

FString ABSNetGuestController::KeyOfGuestBuy(int32 Index) const
{
	const UInputAction* const Buys[] = {GuestBuyFirst, GuestBuySecond, GuestBuyThird};
	return GuestBinder && Index >= 0 && Index < 3 ? GuestBinder->LabelOf(Buys[Index], IsOnGamepad()) : FString();
}

FString ABSNetGuestController::KeyOfGuestInteract() const
{
	return GuestBinder ? GuestBinder->LabelOf(GuestInteract, IsOnGamepad()) : FString();
}
