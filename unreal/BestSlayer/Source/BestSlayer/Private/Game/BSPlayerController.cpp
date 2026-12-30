#include "Game/BSPlayerController.h"

#include "HAL/PlatformTime.h"
#include "UI/BSComfort.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Core/BSInputBinder.h"
#include "Core/BSSettingsSubsystem.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/BSGameMode.h"
#include "Game/BSPlayableHero.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Presentation/BSPresentationData.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Waves/BSWaveDirector.h"

ABSPlayerController::ABSPlayerController()
{
	bShowMouseCursor = false;
}

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}

	/** Touche du clavier qui pousse l'axe 2D vers X (droite) ou Y (avant), dans le sens Sign. */
	void MapDirection(UInputMappingContext* Ctx, UInputAction* Action, const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(Action, Key);
		UObject* Outer = Ctx;
		if (bForwardAxis)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Outer);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			M.Modifiers.Add(Swizzle);
		}
		if (bNegative)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(Outer));
		}
	}
}

void ABSPlayerController::BuildInput()
{
	if (Mapping)
	{
		return;
	}
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_BestSlayer"));
	MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookMouseAction = MakeAction(this, TEXT("IA_LookMouse"), EInputActionValueType::Axis2D);
	LookStickAction = MakeAction(this, TEXT("IA_LookStick"), EInputActionValueType::Axis2D);
	AttackAction = MakeAction(this, TEXT("IA_Attack"), EInputActionValueType::Boolean);
	JumpAction = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	DashAction = MakeAction(this, TEXT("IA_Dash"), EInputActionValueType::Boolean);
	SkillAction = MakeAction(this, TEXT("IA_Skill"), EInputActionValueType::Boolean);
	UltimateAction = MakeAction(this, TEXT("IA_Ultimate"), EInputActionValueType::Boolean);
	RestartAction = MakeAction(this, TEXT("IA_Restart"), EInputActionValueType::Boolean);

	// Les EKeys suivent la disposition du clavier : W/A en QWERTY, Z/Q en AZERTY
	MapDirection(Mapping, MoveAction, EKeys::W, true, false);
	MapDirection(Mapping, MoveAction, EKeys::Z, true, false);
	MapDirection(Mapping, MoveAction, EKeys::S, true, true);
	MapDirection(Mapping, MoveAction, EKeys::D, false, false);
	MapDirection(Mapping, MoveAction, EKeys::A, false, true);
	MapDirection(Mapping, MoveAction, EKeys::Q, false, true);
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	Mapping->MapKey(LookMouseAction, EKeys::Mouse2D);
	Mapping->MapKey(LookStickAction, EKeys::Gamepad_Right2D);

	Mapping->MapKey(AttackAction, EKeys::LeftMouseButton);
	Mapping->MapKey(AttackAction, EKeys::Gamepad_FaceButton_Left);
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(DashAction, EKeys::LeftShift);
	Mapping->MapKey(DashAction, EKeys::Gamepad_FaceButton_Right);
	Mapping->MapKey(SkillAction, EKeys::RightMouseButton);
	Mapping->MapKey(SkillAction, EKeys::Gamepad_LeftTrigger);
	Mapping->MapKey(UltimateAction, EKeys::E);
	Mapping->MapKey(UltimateAction, EKeys::Gamepad_FaceButton_Top);
	Mapping->MapKey(RestartAction, EKeys::Enter);
	Mapping->MapKey(RestartAction, EKeys::Gamepad_Special_Right);
}

void ABSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		return;
	}
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABSPlayerController::OnMove);
	Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &ABSPlayerController::OnMoveStop);
	Input->BindAction(LookMouseAction, ETriggerEvent::Triggered, this, &ABSPlayerController::OnLookMouse);
	Input->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &ABSPlayerController::OnLookStick);
	Input->BindAction(LookStickAction, ETriggerEvent::Completed, this, &ABSPlayerController::OnLookStickStop);
	Input->BindAction(AttackAction, ETriggerEvent::Started, this, &ABSPlayerController::OnAttack);
	Input->BindAction(AttackAction, ETriggerEvent::Completed, this, &ABSPlayerController::OnAttackStop);
	Input->BindAction(AttackAction, ETriggerEvent::Canceled, this, &ABSPlayerController::OnAttackStop);
	Input->BindAction(SkillAction, ETriggerEvent::Started, this, &ABSPlayerController::OnSkill);
	Input->BindAction(UltimateAction, ETriggerEvent::Started, this, &ABSPlayerController::OnUltimate);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ABSPlayerController::OnJump);
	Input->BindAction(DashAction, ETriggerEvent::Started, this, &ABSPlayerController::OnDash);
	Input->BindAction(RestartAction, ETriggerEvent::Started, this, &ABSPlayerController::OnRestart);
}

void ABSPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Keys = FBSHeroKeyWatch::Start();
	BuildInput();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Mapping, 0);
	}
	// Touches du joueur, les mêmes que dans la partie complète ; Entrée cède sa place si le joueur la prend
	Binder = NewObject<UBSInputBinder>(this);
	Binder->Setup(this, Mapping, {{TEXT("move"), MoveAction}, {TEXT("look"), LookStickAction}, {TEXT("jump"), JumpAction},
		{TEXT("dash"), DashAction}, {TEXT("attack"), AttackAction}, {TEXT("skill"), SkillAction},
		{TEXT("ultimate"), UltimateAction}}, {RestartAction});
	SetInputMode(FInputModeGameOnly());
}

void ABSPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// Caméra de départ : dans le dos du héros, au tangage de hero_controller.json
	if (const ABSPlayableHero* H = Cast<ABSPlayableHero>(InPawn))
	{
		SetControlRotation(FRotator(H->GetStartPitchDeg(), H->GetActorRotation().Yaw, 0.f));
	}
}

ABSPlayableHero* ABSPlayerController::Hero() const
{
	return Cast<ABSPlayableHero>(GetPawn());
}

void ABSPlayerController::AddLook(float YawDeg, float PitchDeg)
{
	const FBSPresentationData& P = FBSPresentationData::Get();
	FRotator R = GetControlRotation();
	R.Yaw = FRotator::NormalizeAxis(R.Yaw + YawDeg);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + PitchDeg), P.PitchMinDeg, P.PitchMaxDeg);
	R.Roll = 0.f;
	SetControlRotation(R);
}

void ABSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FBSHeroKeyWatch::Stop(Keys);
	Super::EndPlay(EndPlayReason);
}

void ABSPlayerController::ResumeKeys()
{
	if (Keys.IsValid()) { Keys->Gate.Resume(); }
}

bool ABSPlayerController::AllowsKey(uint32 Button) const
{
	return !Keys.IsValid() || Keys->Gate.Allows(Button);
}

void ABSPlayerController::OnMove(const FInputActionValue& Value) { MoveValue = Value.Get<FVector2D>(); }
void ABSPlayerController::OnMoveStop(const FInputActionValue& Value) { MoveValue = FVector2D::ZeroVector; }

void ABSPlayerController::OnLookMouse(const FInputActionValue& Value)
{
	// Souris : rad par pixel (réglage du jeu Godot) ; vers le haut de l'écran = caméra qui monte
	const FVector2D D = Value.Get<FVector2D>();
	const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
	const float DegPerPx = FMath::RadiansToDegrees(FBSPresentationData::Get().MouseRadPerPx) * static_cast<float>(Mine.MouseSensitivity);
	AddLook(D.X * DegPerPx, D.Y * DegPerPx * (Mine.bInvertY ? -1.f : 1.f));
}

void ABSPlayerController::OnLookStick(const FInputActionValue& Value) { StickLook = Value.Get<FVector2D>(); }
void ABSPlayerController::OnLookStickStop(const FInputActionValue& Value) { StickLook = FVector2D::ZeroVector; }

void ABSPlayerController::OnAttack(const FInputActionValue& Value)
{
	if (ABSPlayableHero* H = Hero(); H && H->Combat && AllowsKey(BSHeroButton::Attack))
	{
		Latch.LatchS = BSComfort::Get().HoldLatchS;
		const bool bHit = Latch.Press(FPlatformTime::Seconds());
		if (bHit) { H->Combat->PressAttack(); }
		H->Combat->SetAttackHeld(bHit);
	}
}

void ABSPlayerController::OnAttackStop(const FInputActionValue& Value)
{
	const bool bKept = Latch.Release(FPlatformTime::Seconds(), BSComfort::Get().bHoldToggle);
	if (ABSPlayableHero* H = Hero(); H && H->Combat && !bKept)
	{
		H->Combat->SetAttackHeld(false);
	}
}

void ABSPlayerController::OnSkill(const FInputActionValue& Value)
{
	if (ABSPlayableHero* H = Hero(); H && H->Combat && AllowsKey(BSHeroButton::Skill))
	{
		H->Combat->PressSkill();
	}
}

void ABSPlayerController::OnUltimate(const FInputActionValue& Value)
{
	if (ABSPlayableHero* H = Hero(); H && H->Combat && AllowsKey(BSHeroButton::Ultimate))
	{
		H->Combat->PressUltimate();
	}
}

void ABSPlayerController::OnJump(const FInputActionValue& Value)
{
	if (ABSPlayableHero* H = Hero(); H && H->Combat && AllowsKey(BSHeroButton::Jump))
	{
		H->Combat->PressJump();
	}
}

void ABSPlayerController::OnDash(const FInputActionValue& Value)
{
	if (ABSPlayableHero* H = Hero(); H && H->Combat && AllowsKey(BSHeroButton::Dash))
	{
		H->Combat->PressDash();
	}
}

void ABSPlayerController::OnRestart(const FInputActionValue& Value)
{
	const ABSGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSGameMode>() : nullptr;
	const ABSWaveDirector* Director = Mode ? Mode->GetDirector() : nullptr;
	if (Director && (Director->GetMatchPhase() == EBSMatchPhase::Victory || Director->GetMatchPhase() == EBSMatchPhase::Defeat))
	{
		// Même départ que « Rejouer » dans les menus : derrière le voile de chargement
		if (UBSMenuSubsystem* Menus = GetWorld()->GetSubsystem<UBSMenuSubsystem>())
		{
			Menus->Replay();
			return;
		}
		BSRestart();
	}
}

void ABSPlayerController::BSRestart()
{
	if (ABSGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSGameMode>() : nullptr)
	{
		Mode->BSRestart();
	}
}

void ABSPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!StickLook.IsNearlyZero())
	{
		const FBSGameSettings& Mine = UBSSettingsSubsystem::Current();
		const float DegS = FMath::RadiansToDegrees(FBSPresentationData::Get().GamepadRadS) * static_cast<float>(Mine.PadSensitivity);
		AddLook(StickLook.X * DegS * DeltaTime, StickLook.Y * DegS * DeltaTime * (Mine.bInvertY ? -1.f : 1.f));
	}
	ABSPlayableHero* H = Hero();
	if (!H || !H->Combat || bAutoPiloted)
	{
		return;
	}
	if (Latch.Follow(!H->Combat->IsDead())) { H->Combat->SetAttackHeld(false); } // K.O. et retour : plus rien n'est accroché
	// Déplacement relatif au lacet de la caméra ; la visée suit la caméra (coups dans la direction regardée)
	const FRotator View = GetControlRotation();
	const FRotator YawOnly(0.f, View.Yaw, 0.f);
	const FVector Forward = YawOnly.Vector();
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const FVector2D In = MoveValue.GetClampedToMaxSize(1.0);
	H->Combat->SetMoveInput(Forward * In.Y + Right * In.X);
	H->Combat->SetAimYaw(View.Yaw);
	H->Combat->SetAimPitch(View.Pitch);
}
