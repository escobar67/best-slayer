#include "Match/BSMatchPlayerController.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "GameFramework/Pawn.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	UInputAction* MatchAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type = EInputActionValueType::Boolean)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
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

	// Positions physiques des touches : W/A/S/D d'Unreal = Z/Q/S/D sur un clavier AZERTY
	MatchDirection(Mapping, MoveAction, EKeys::W, true, false);
	MatchDirection(Mapping, MoveAction, EKeys::S, true, true);
	MatchDirection(Mapping, MoveAction, EKeys::D, false, false);
	MatchDirection(Mapping, MoveAction, EKeys::A, false, true);
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D);
	Mapping->MapKey(LookMouseAction, EKeys::Mouse2D);
	Mapping->MapKey(LookStickAction, EKeys::Gamepad_Right2D);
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
	Mapping->MapKey(BuyFirstAction, EKeys::One);
	Mapping->MapKey(BuyFirstAction, EKeys::Gamepad_DPad_Left);
	Mapping->MapKey(BuySecondAction, EKeys::Two);
	Mapping->MapKey(BuySecondAction, EKeys::Gamepad_DPad_Up);
	Mapping->MapKey(BuyThirdAction, EKeys::Three);
	Mapping->MapKey(BuyThirdAction, EKeys::Gamepad_DPad_Right);
	Mapping->MapKey(RestartAction, EKeys::Enter);
	Mapping->MapKey(RestartAction, EKeys::Gamepad_Special_Right);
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
}

void ABSMatchPlayerController::BeginPlay()
{
	Super::BeginPlay();
	BuildInput();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Mapping, 0);
	}
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

UBSMatchHeroRig* ABSMatchPlayerController::Rig() const { return UBSMatchHeroRig::Of(GetPawn()); }

ABSMatchDirector* ABSMatchPlayerController::FindDirector() const
{
	const ABSMatchGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ABSMatchGameMode>() : nullptr;
	return Mode ? Mode->GetDirector() : nullptr;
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

void ABSMatchPlayerController::OnMove(const FInputActionValue& Value) { MoveValue = Value.Get<FVector2D>(); }
void ABSMatchPlayerController::OnMoveStop(const FInputActionValue& Value) { MoveValue = FVector2D::ZeroVector; }

void ABSMatchPlayerController::OnLookMouse(const FInputActionValue& Value)
{
	const FVector2D D = Value.Get<FVector2D>();
	const float DegPerPx = FMath::RadiansToDegrees(FBSPresentationData::Get().MouseRadPerPx);
	bGamepad = false;
	AddLook(D.X * DegPerPx, D.Y * DegPerPx);
}

void ABSMatchPlayerController::OnLookStick(const FInputActionValue& Value)
{
	StickLook = Value.Get<FVector2D>();
	bGamepad = true;
}

void ABSMatchPlayerController::OnLookStickStop(const FInputActionValue& Value) { StickLook = FVector2D::ZeroVector; }

void ABSMatchPlayerController::OnAttack(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig())
	{
		R->PressAttack();
		R->SetAttackHeld(true);
	}
}

void ABSMatchPlayerController::OnAttackStop(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig()) { R->SetAttackHeld(false); }
}

void ABSMatchPlayerController::OnJump(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig()) { R->PressJump(); }
}

void ABSMatchPlayerController::OnDash(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig()) { R->PressDash(); }
}

void ABSMatchPlayerController::OnSkill(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig()) { R->PressSkill(); }
}

void ABSMatchPlayerController::OnUltimate(const FInputActionValue& Value)
{
	if (UBSMatchHeroRig* R = Rig()) { R->PressUltimate(); }
}

void ABSMatchPlayerController::OnInteract(const FInputActionValue& Value)
{
	if (ABSMatchDirector* D = FindDirector()) { D->PressInteract(); }
}

void ABSMatchPlayerController::Buy(int32 Index)
{
	if (ABSMatchDirector* D = FindDirector()) { D->PressBuy(Index); }
}

void ABSMatchPlayerController::OnBuyFirst(const FInputActionValue& Value) { Buy(0); }
void ABSMatchPlayerController::OnBuySecond(const FInputActionValue& Value) { Buy(1); }
void ABSMatchPlayerController::OnBuyThird(const FInputActionValue& Value) { Buy(2); }

void ABSMatchPlayerController::OnRestart(const FInputActionValue& Value)
{
	const ABSMatchDirector* D = FindDirector();
	if (D && D->IsOver())
	{
		BSMatchRestart();
	}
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
	if (!StickLook.IsNearlyZero())
	{
		const float DegS = FMath::RadiansToDegrees(FBSPresentationData::Get().GamepadRadS);
		AddLook(StickLook.X * DegS * DeltaTime, StickLook.Y * DegS * DeltaTime);
	}
	UBSMatchHeroRig* R = Rig();
	if (!R)
	{
		return;
	}
	// Déplacement relatif au lacet de la caméra ; la visée suit la caméra
	const FRotator View = GetControlRotation();
	const FRotator YawOnly(0.f, View.Yaw, 0.f);
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const FVector2D In = MoveValue.GetClampedToMaxSize(1.0);
	R->SetMove(YawOnly.Vector() * In.Y + Right * In.X);
	R->SetAim(View.Yaw, View.Pitch);
}
