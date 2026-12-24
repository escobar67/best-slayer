#include "Net/BSNetHeroDriver.h"
#include "Net/BSNetFairPlay.h"

#include "Combat/BSEnemyHit.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetForeseen.h"
#include "Net/BSNetSpace.h"

namespace BSNetDriverImpl
{
	constexpr float TickS = 1.f / 60.f;
	/** Gravité du jeu Godot (m/s²), que les kits reprennent, et freinages d'un héros étourdi (`Steer`). */
	constexpr double GravityMS2 = 9.8;
	constexpr double StaggerDecel = 30.0;
	/** Marche au plus raide (cosinus), jeu sous la capsule et hauteur sondée sous les pieds (cm) : ceux du mouvement d'Unreal. */
	constexpr double WalkableZ = 0.71;
	constexpr double FloorGapCm = 2.15;
	constexpr double FloorProbeCm = 6.0;
	/** Écart de PV (points) sous lequel l'arrondi du réseau suffit à l'expliquer. */
	constexpr float HealthSlack = 0.5f;
	constexpr float GaugeNeverFull = 1000.f;
	const TCHAR* const MotionSource = TEXT("net");
	const TCHAR* const HealthSource = TEXT("net_hp");
}

const TCHAR* FBSNetHeroDriver::MotionStat(int32 Index)
{
	static const TCHAR* const Names[FBSNetSlotState::MotionStats] = {TEXT("move_speed_mult"), TEXT("dash_speed_mult"),
		TEXT("jump_velocity_mult"), TEXT("gravity_mult"), TEXT("dash_cooldown_mult"), TEXT("attack_speed_mult"),
		TEXT("skill_cooldown_mult")};
	return Index >= 0 && Index < FBSNetSlotState::MotionStats ? Names[Index] : TEXT("");
}

ABSNetPuppetController::ABSNetPuppetController()
{
	PrimaryActorTick.bCanEverTick = false;
}

FBSNetHeroDriver::~FBSNetHeroDriver()
{
	Release();
}

bool FBSNetHeroDriver::Resolve(ACharacter& Body)
{
	Release();
	Rig = UBSMatchHeroRig::Of(&Body);
	Move = Body.GetCharacterMovement();
	Severe = Body.FindComponentByClass<UBSSevereKitComponent>();
	Demain9 = Body.FindComponentByClass<UBSDemain9KitComponent>();
	Breche = Body.FindComponentByClass<UBSBrecheComponent>();
	Fantassin = Body.FindComponentByClass<UBSHeroCombatComponent>();
	if (Severe.IsValid()) { Kit = Severe.Get(); }
	else if (Demain9.IsValid()) { Kit = Demain9.Get(); }
	else if (Breche.IsValid()) { Kit = Breche.Get(); }
	else { Kit = Fantassin.Get(); }
	if (!Rig.IsValid() || !Move.IsValid() || !Kit.IsValid())
	{
		return false;
	}
	Hero = &Body;
	bDrives = false;
	Spot.Reset(Body.GetActorLocation());
	return true;
}

bool FBSNetHeroDriver::Watch(ACharacter& Body)
{
	return Resolve(Body);
}

bool FBSNetHeroDriver::Take(ACharacter& Body)
{
	if (!Resolve(Body))
	{
		return false;
	}
	bDrives = true;
	Kit->SetComponentTickEnabled(false);
	Move->SetComponentTickEnabled(false);
	// Un héros sans joueur doit quand même se déplacer
	Move->bRunPhysicsWithNoController = true;
	StaggerLeft = 0;
	bWasStaggered = false;
	bStaggerPending = false;
	Echo.Reset();
	GaugeHold = FBSNetPuppetGauge();
	return true;
}

void FBSNetHeroDriver::Release()
{
	if (Hero.IsValid() && bDrives)
	{
		Settle();
		GiveStepRoom(false, -1.0);
		if (Kit.IsValid()) { Kit->SetComponentTickEnabled(true); }
		if (Move.IsValid()) { Move->SetComponentTickEnabled(true); }
	}
	Hero = nullptr;
	Kit = nullptr;
	bDrives = false;
}

bool FBSNetHeroDriver::IsReady() const
{
	return Hero.IsValid() && Kit.IsValid() && Move.IsValid() && Rig.IsValid() && Rig->IsReady();
}

FBSHeroBody* FBSNetHeroDriver::RosterBody() const
{
	if (UBSSevereKitComponent* S = Severe.Get()) { return &S->MutableKit().GetBody(); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { return &D->MutableKit().GetBody(); }
	if (UBSBrecheComponent* B = Breche.Get()) { return &B->MutableKit().GetBody(); }
	return nullptr;
}

FBSHeroCombat* FBSNetHeroDriver::Combat() const
{
	UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? &F->MutableCombat() : nullptr;
}

FBSUltimateGauge* FBSNetHeroDriver::Gauge() const
{
	if (UBSSevereKitComponent* S = Severe.Get()) { return &S->MutableKit().GetGauge(); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { return &D->MutableKit().GetGauge(); }
	if (UBSBrecheComponent* B = Breche.Get()) { return &B->MutableKit().GetGauge(); }
	UBSHeroCombatComponent* F = Fantassin.Get();
	return F && F->HasKit() ? &F->MutableKit().GetGauge() : nullptr;
}

int32 FBSNetHeroDriver::DashTicksLeft() const
{
	if (const FBSHeroBody* B = RosterBody()) { return FMath::Clamp(B->GetDash().CooldownTicksLeft, 0, 255); }
	const FBSHeroCombat* C = Combat();
	return C ? FMath::Clamp(C->GetDash().CooldownTicksLeft, 0, 255) : 0;
}

int32 FBSNetHeroDriver::SkillTicksLeft() const
{
	if (const FBSHeroBody* B = RosterBody()) { return FMath::Clamp(FMath::RoundToInt(B->SkillCooldownLeft() * 60.f), 0, 65535); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F && F->HasKit() ? FMath::Clamp(FMath::RoundToInt(F->GetKit().CooldownLeft() * 60.f), 0, 65535) : 0;
}

bool FBSNetHeroDriver::IsHurt() const
{
	if (const FBSHeroBody* B = RosterBody()) { return B->HurtIframesLeft() > 0; }
	const FBSHeroCombat* C = Combat();
	return C && C->HurtIframesLeft() > 0;
}

bool FBSNetHeroDriver::IsDashingNow() const
{
	if (const FBSHeroBody* B = RosterBody()) { return B->IsDashing(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F && (F->IsDashing() || F->IsLunging());
}

bool FBSNetHeroDriver::IsAttacking() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->IsAttacking(); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->IsAttacking(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->IsAttacking(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F && F->IsAttacking();
}

FVector FBSNetHeroDriver::FeetCm() const
{
	const ACharacter* Body = Hero.Get();
	if (!Body)
	{
		return FVector::ZeroVector;
	}
	const FVector Center = Spot.Place(Body->GetActorLocation());
	return Center - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

void FBSNetHeroDriver::Settle()
{
	ACharacter* Body = Hero.Get();
	if (!Body || !Spot.bShown)
	{
		Spot.bShown = false;
		return;
	}
	const FVector Push = Spot.Push(Body->GetActorLocation());
	if (Push.Size() > FBSNetShownBody::TeleportCm)
	{
		Spot.Reset(Body->GetActorLocation());
		return;
	}
	Body->SetActorLocation(Spot.Exact, false, nullptr, ETeleportType::TeleportPhysics);
	if (Push.SizeSquared() > 0.0)
	{
		// Un boss l'a tiré ou poussé depuis l'image : rejoué depuis la place exacte, contre le même décor
		Body->AddActorWorldOffset(Push, true);
		Spot.Take(Body->GetActorLocation() - Spot.Exact);
	}
	Spot.bShown = false;
}

void FBSNetHeroDriver::Present(double Alpha, const FVector& Offset)
{
	ACharacter* Body = Hero.Get();
	if (!Body)
	{
		return;
	}
	// L'hôte affiche plus d'images qu'il ne joue de ticks : une poussée reçue entre deux images compte aussi
	Settle();
	Spot.Exact = Body->GetActorLocation();
	Body->SetActorLocation(Spot.Between(Alpha) + BSNetSpace::DirToUnreal(Offset) * BSNetSpace::CmPerM, false, nullptr, ETeleportType::TeleportPhysics);
	Spot.Show(Body->GetActorLocation());
}

void FBSNetHeroDriver::Play(const FBSNetInputFrame& Frame, FBSNetPredictedStep* Out)
{
	if (!IsReady() || !bDrives)
	{
		if (Out)
		{
			Out->Pos = Position();
		}
		return;
	}
	Settle();
	ACharacter* Body = Hero.Get();
	UBSMatchHeroRig* R = Rig.Get();
	UCharacterMovementComponent* Cmc = Move.Get();

	const double Yaw = Frame.bHasAim ? Frame.AimYaw : Frame.Yaw;
	const float YawDeg = static_cast<float>(BSNetSpace::YawToDeg(Yaw));
	const float PitchDeg = static_cast<float>(BSNetSpace::PitchToDeg(Frame.bHasAim ? Frame.AimPitch : 0.0));
	if (AController* C = Body->GetController(); C && !C->IsLocalPlayerController())
	{
		C->SetControlRotation(FRotator(PitchDeg, YawDeg, 0.f));
	}
	R->SetAim(YawDeg, PitchDeg);
	R->SetMove(BSNetSpace::MoveToUnreal(Frame.Move, Frame.Yaw));
	const auto Rising = [&Frame](int32 Button) { return (Frame.Buttons & Button) != 0; };
	if (Rising(FBSNetInputFrame::Drop)) { R->AbandonCharge(); }
	if (Rising(FBSNetInputFrame::Attack)) { R->PressAttack(); }
	R->SetAttackHeld((Frame.Held & FBSNetInputFrame::Attack) != 0);
	if (Rising(FBSNetInputFrame::Dash)) { R->PressDash(); }
	if (Rising(FBSNetInputFrame::Jump)) { R->PressJump(); }
	if (Rising(FBSNetInputFrame::Skill)) { R->PressSkill(); }
	if (Rising(FBSNetInputFrame::Ultimate))
	{
		if (const FBSUltimateGauge* G = Gauge()) { GaugeHold.Press(*G); }
		R->PressUltimate();
	}
	GaugeHold.Step();
	GiveStepRoom(true, Frame.StepRoomM);

	Spot.Before = Body->GetActorLocation();
	const FVector FeetBefore = FeetCm();
	// Même ordre que dans l'image : le kit décide de la vitesse, le mouvement la joue
	FBSUltimateGauge* Ult = FBSNetForeseen::IsGuessing() ? Gauge() : nullptr;
	const float ChargeBefore = Ult ? Ult->Charge : 0.f;
	const float ChargeMax = Ult ? Ult->MaxCharge : 0.f;
	const bool bCharging = Ult && !Ult->IsFull();
	if (bCharging) { Ult->MaxCharge = ChargeMax * BSNetDriverImpl::GaugeNeverFull; } // seul l'hôte la remplit : pas de faux « prêt »
	Kit->TickComponent(BSNetDriverImpl::TickS, LEVELTICK_All, nullptr);
	if (bCharging)
	{
		Ult->MaxCharge = ChargeMax;
		Ult->SetCharge(FMath::Min(Ult->Charge, ChargeBefore));
	}
	const FVector FeetKit = FeetCm();
	FVector Wanted = Cmc->Velocity;
	const bool bFalling = !Cmc->IsMovingOnGround();
	ABSNetPuppetController* Puppet = Cast<ABSNetPuppetController>(Body->GetController());
	if (Puppet) { Puppet->bMoving = true; }
	static_cast<UActorComponent*>(Cmc)->TickComponent(BSNetDriverImpl::TickS, LEVELTICK_All, &Cmc->PrimaryComponentTick);
	if (Puppet) { Puppet->bMoving = false; }
	Spot.Exact = Body->GetActorLocation();

	bool bStaggered = false;
	int32 StaggerTicks = 0;
	if (const FBSHeroBody* B = RosterBody())
	{
		bStaggered = B->IsStaggered();
		StaggerTicks = B->GetConfig().HurtStaggerTicks;
	}
	else if (const FBSHeroCombat* C = Combat())
	{
		bStaggered = C->IsStaggered();
		StaggerTicks = C->GetConfig().HurtStaggerTicks;
	}
	StaggerLeft = !bStaggered ? 0 : (bWasStaggered ? FMath::Max(StaggerLeft - 1, 1) : FMath::Max(StaggerTicks, 1));
	bWasStaggered = bStaggered;

	if (Out)
	{
		if (bFalling)
		{
			// Gravité posée par le mouvement (Fantassin) : la vitesse moyenne du tick redonne le même déplacement
			Wanted.Z += 0.5 * Cmc->GetGravityZ() * BSNetDriverImpl::TickS;
		}
		Out->Pos = BSNetSpace::ToNet(FeetCm());
		Out->VelIn = BSNetSpace::ToNet(Wanted);
		Out->VelOut = BSNetSpace::ToNet(Cmc->Velocity);
		Out->Pre = BSNetSpace::ToNet(FeetKit - FeetBefore);
		Out->Post = FVector::ZeroVector;
		Out->Combo = -1;
		Out->DashCd = DashTicksLeft();
		Out->SkillCd = SkillTicksLeft();
		Out->Lock = 0;
		const FBSHeroReflex* Warm = Reflex();
		Out->Heat = Warm ? Warm->GetHeat() : 0;
		Out->HeatSpills = HeatSpills();
		Out->UltWindup = -1;
	}
}

void FBSNetHeroDriver::Respawn(const FVector& FeetAt, float ProtectionS, float HealthRatio)
{
	const ACharacter* Body = Hero.Get();
	if (!Body || !Rig.IsValid())
	{
		return;
	}
	Settle();
	Rig->Respawn(FeetAt + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + BSNetDriverImpl::FloorGapCm),
		ProtectionS, HealthRatio);
	Spot.Reset(Body->GetActorLocation());
	StaggerLeft = 0;
	bWasStaggered = false;
	bStaggerPending = false;
}

void FBSNetHeroDriver::Rest()
{
	if (!IsReady() || !bDrives) { return; }
	const bool bWasLocked = Rig->IsInputLocked();
	Rig->SetInputLocked(true);
	Kit->TickComponent(BSNetDriverImpl::TickS, LEVELTICK_All, nullptr); // le kit range tout à son tick, et ses effets avec lui
	Rig->SetInputLocked(bWasLocked);
}

void FBSNetHeroDriver::Shelter(float Seconds)
{
	if (FBSHeroBody* B = RosterBody()) { B->GrantIframes(BSNetFairPlay::ShelterTicks(Seconds)); }
	else if (FBSHeroCombat* C = Combat()) { C->SurviveLethalHit(C->GetHealth(), Seconds); }
}

FBSNetInputFrame FBSNetHeroDriver::ReadInput(uint32 Tick)
{
	FBSNetInputFrame Frame = Input;
	Frame.Tick = Tick;
	if (IsReady())
	{
		// Mesuré à la place exacte et avec la visée de ce tick : les deux postes joueront ce pas-là
		Settle();
		const double Aim = Frame.bHasAim ? Frame.AimYaw : Frame.Yaw;
		Rig->SetAim(static_cast<float>(BSNetSpace::YawToDeg(Aim)), static_cast<float>(BSNetSpace::PitchToDeg(Frame.bHasAim ? Frame.AimPitch : 0.0)));
		Frame.StepRoomM = AskStepRoom((Frame.Buttons & FBSNetInputFrame::Attack) != 0);
	}
	// Deux pas dans le même tick : un appui ne part qu'une fois
	Input.Buttons = 0;
	return Frame;
}

FVector FBSNetHeroDriver::Position() const
{
	return BSNetSpace::ToNet(FeetCm());
}

void FBSNetHeroDriver::SetPosition(const FVector& Pos)
{
	ACharacter* Body = Hero.Get();
	if (!Body)
	{
		return;
	}
	Settle();
	const FVector Old = Body->GetActorLocation();
	const FVector Center = BSNetSpace::ToCm(Pos) + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Body->SetActorLocation(Center, false, nullptr, ETeleportType::TeleportPhysics);
	Spot.Exact = Center;
	// Le tick précédent suit le même recalage : l'image ne glisse que de l'écart gommé par le prédicteur
	Spot.Before += Center - Old;
}

void FBSNetHeroDriver::SetVelocity(const FVector& Vel)
{
	const FVector VelCm = BSNetSpace::ToCm(Vel);
	if (bStaggerPending)
	{
		bStaggerPending = false;
		TakeHostHit(1.f, false, VelCm);
	}
	if (UCharacterMovementComponent* Cmc = Move.Get())
	{
		Cmc->Velocity = VelCm;
		if (VelCm.Z > 1.0 && Cmc->IsMovingOnGround())
		{
			Cmc->SetMovementMode(MOVE_Falling);
		}
	}
}

void FBSNetHeroDriver::ReadMotion(double& Gravity, double& DecelFloor, double& DecelAir) const
{
	double Base = 1.0;
	if (const FBSHeroBody* B = RosterBody()) { Base = B->GetConfig().GravityMultiplier; }
	else if (const FBSHeroCombat* C = Combat()) { Base = C->GetConfig().GravityMultiplier; }
	Gravity = BSNetDriverImpl::GravityMS2 * Base * GravityMult;
	DecelFloor = DecelAir = BSNetDriverImpl::StaggerDecel;
}

bool FBSNetHeroDriver::IsDead() const
{
	const UBSMatchHeroRig* R = Rig.Get();
	return !R || R->IsDead();
}

void FBSNetHeroDriver::SetStagger(int32 Ticks)
{
	// Un seul départ par coup : les accusés suivants racontent encore le même
	bStaggerPending = Ticks > 0 && bPlaysStagger && !IsDead();
	bPlaysStagger = false;
}

void FBSNetHeroDriver::HearStagger(const FBSNetAck& Ack, bool bSpent)
{
	const bool bNew = Echo.Hear(Ack.Tick, Ack.HitSerial()) && !IsDead();
	bShielded = (Ack.Flags & FBSNetAck::Shielded) != 0;
	bPlaysStagger = bNew && !bSpent && (!bShielded || !IsHurt());
	if (!bNew || bPlaysStagger || !Rig.IsValid()) { return; }
	const UCharacterMovementComponent* Cmc = Move.Get();
	const FVector Push = Cmc ? FVector(Cmc->Velocity.X, Cmc->Velocity.Y, 0.0) : FVector::ZeroVector;
	Rig->TellHurt(FeetCm() - Push.GetSafeNormal() * BSNetSpace::CmPerM, true);
}

void FBSNetHeroDriver::TakeHostHit(float Damage, bool bSoft, const FVector& Push)
{
	IBSHeroDamageable* Body = Cast<IBSHeroDamageable>(Hero.Get());
	if (!Body)
	{
		return;
	}
	FBSEnemyHitPacket Packet;
	Packet.Damage = Damage;
	// Un type non physique ignore l'armure : l'hôte l'a déjà comptée
	Packet.DamageType = FName(TEXT("faille"));
	Packet.bSoft = bSoft;
	// Un coup entre héros ne protège pas du suivant : ni clignotement, ni second étourdissement refusé
	Packet.bDuel = !bSoft && !bShielded;
	if (const FBSHeroBody* B = RosterBody()) { Packet.DuelStaggerTicks = B->GetConfig().HurtStaggerTicks; }
	else if (const FBSHeroCombat* C = Combat()) { Packet.DuelStaggerTicks = C->GetConfig().HurtStaggerTicks; }
	const FVector Flat(Push.X, Push.Y, 0.0);
	Packet.Knockback = static_cast<float>(Flat.Size());
	Packet.From = FeetCm() - Flat.GetSafeNormal() * BSNetSpace::CmPerM;
	if (!bSoft)
	{
		// L'hôte a compté le coup : un dash prédit s'arrête au lieu de le lire comme une esquive
		if (FBSHeroBody* B = RosterBody()) { B->GetDash().Stop(); }
		else if (FBSHeroCombat* C = Combat()) { C->GetDash().Stop(); }
		if (Rig.IsValid() && Rig->GetHealth() <= Damage)
		{
			return; // le coup de l'hôte suit dans l'instantané : celui-ci ne doit jamais tuer
		}
	}
	const float Before = Rig.IsValid() ? Rig->GetHealth() : 0.f;
	if (Rig.IsValid()) { Rig->bHurtSoundElsewhere = true; }
	Body->ReceiveEnemyHit(Packet);
	if (Rig.IsValid()) { Rig->bHurtSoundElsewhere = false; }
	if (!bSoft && Rig.IsValid() && Rig->GetHealth() < Before)
	{
		const float Lost = Before - Rig->GetHealth();
		if (FBSHeroBody* B = RosterBody()) { B->Heal(Lost); }
		else if (FBSHeroCombat* C = Combat()) { C->Heal(Lost); }
	}
}

void FBSNetHeroDriver::FollowHealth(float Wanted)
{
	const float Now = Rig->GetHealth();
	const float Delta = Wanted - Now;
	if (FMath::Abs(Delta) < BSNetDriverImpl::HealthSlack && Wanted > 0.f)
	{
		return;
	}
	if (Delta > 0.f)
	{
		if (FBSHeroBody* B = RosterBody()) { B->Heal(Delta); }
		else if (FBSHeroCombat* C = Combat()) { C->Heal(Delta); }
	}
	else
	{
		// Refusé pendant une invulnérabilité prédite : le prochain instantané redemande
		TakeHostHit(Wanted <= 0.f ? Now + 1.f : FMath::Max(-Delta, 1.f), true, FVector::ZeroVector);
	}
}

void FBSNetHeroDriver::FollowHost(const FBSNetHeroState& State, bool bLocal)
{
	if (!IsReady())
	{
		return;
	}
	UBSMatchHeroRig* R = Rig.Get();
	const bool bHostDead = (State.Flags & FBSNetHeroState::Dead) != 0;
	if (!bHostDead && R->IsDead())
	{
		Respawn(BSNetSpace::ToCm(State.Pos), 0.f, State.HpMax > 0.f ? State.Hp / State.HpMax : 1.f);
	}
	if (State.HpMax > 0.f && FMath::Abs(State.HpMax - R->GetMaxHealth()) >= BSNetDriverImpl::HealthSlack)
	{
		if (FBSHeroBody* B = RosterBody())
		{
			B->SetMaxHealth(State.HpMax, false);
		}
		else
		{
			// Le Fantassin ne prend que des réglages entiers : son volant recalcule tout à la prochaine image
			R->RemoveModifiers(BSNetDriverImpl::HealthSource);
			const FBSHeroCombat* C = Combat();
			const float Base = C ? C->GetConfig().MaxHealth - HealthAdded : 0.f;
			HealthAdded = State.HpMax - Base;
			R->AddModifier(TEXT("max_health"), EBSStatLayer::Flat, HealthAdded, BSNetDriverImpl::HealthSource);
		}
	}
	FollowHealth(bHostDead ? 0.f : FMath::Max(State.Hp, 0.01f));
	if (FBSUltimateGauge* G = Gauge()) { GaugeHold.Follow(*G, State.Ult); }
	if (!bLocal)
	{
		if (State.DashCd <= 0.f && DashTicksLeft() > 0) { ShiftDash(-DashTicksLeft()); }
		if (State.SkillCd <= 0.f && SkillTicksLeft() > 0) { ShiftSkill(-SkillTicksLeft()); }
	}
}

void FBSNetHeroDriver::ShiftDash(int32 Ticks)
{
	FBSDashModel* D = nullptr;
	if (FBSHeroBody* B = RosterBody()) { D = &B->GetDash(); }
	else if (FBSHeroCombat* C = Combat()) { D = &C->GetDash(); }
	if (D)
	{
		D->CooldownTicksLeft = FMath::Max(D->CooldownTicksLeft + Ticks, 0);
	}
}

FBSHeroReflex* FBSNetHeroDriver::Reflex() const
{
	if (FBSHeroBody* B = RosterBody()) { return &B->Reflex; }
	FBSHeroCombat* C = Combat();
	return C ? &C->GetReflex() : nullptr;
}

void FBSNetHeroDriver::ShiftHeat(int32 Steps)
{
	if (FBSHeroReflex* R = Reflex()) { R->ShiftHeat(Steps); }
}

int32 FBSNetHeroDriver::HeatMax() const
{
	const FBSHeroReflex* R = Reflex();
	return R ? R->Config.HeatMax : 0;
}

int32 FBSNetHeroDriver::HeatSpills() const
{
	const FBSHeroReflex* R = Reflex();
	return R ? R->HeatSpills() : 0;
}

double FBSNetHeroDriver::AskStepRoom(bool bPressed) const
{
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { return D->AskStepRoom(bPressed); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->AskStepRoom(bPressed); }
	const UBSHeroCombatComponent* F = Severe.IsValid() ? nullptr : Fantassin.Get();
	return F ? F->AskStepRoom(bPressed) : -1.0; // la Sévère se bat de loin : pas de pas imposé
}

void FBSNetHeroDriver::GiveStepRoom(bool bHeld, double RoomM)
{
	const auto Give = [bHeld, RoomM](auto* K)
	{
		if (!K) { return; }
		if (bHeld) { K->GiveStepRoom(static_cast<float>(RoomM)); }
		else { K->ForgetStepRoom(); }
	};
	Give(Demain9.Get());
	Give(Breche.Get());
	Give(Fantassin.Get());
}

void FBSNetHeroDriver::ShiftSkill(int32 Ticks)
{
	const float Seconds = static_cast<float>(Ticks) / 60.f;
	if (FBSHeroBody* B = RosterBody())
	{
		if (Ticks < 0) { B->CutSkillCooldown(-Seconds, 0.f); }
		else if (Ticks > 0) { B->StartSkillCooldown(B->SkillCooldownLeft() + Seconds); }
	}
	else if (UBSHeroCombatComponent* F = Fantassin.Get(); F && F->HasKit() && Ticks < 0)
	{
		// La recharge du Fantassin ne sait que raccourcir : trop courte chez l'invité, l'hôte refuse l'appui et l'accusé suit
		F->MutableKit().CutCooldown(-Seconds);
	}
}

void FBSNetHeroDriver::SetMotion(const float (&Values)[FBSNetSlotState::MotionStats])
{
	UBSMatchHeroRig* R = Rig.Get();
	if (!R)
	{
		return;
	}
	R->RemoveModifiers(BSNetDriverImpl::MotionSource);
	for (int32 I = 0; I < FBSNetSlotState::MotionStats; ++I)
	{
		if (!FMath::IsNearlyEqual(Values[I], 1.f, 1.e-4f))
		{
			R->AddModifier(MotionStat(I), EBSStatLayer::Mult, Values[I], BSNetDriverImpl::MotionSource);
		}
	}
	GravityMult = Values[3];
}

void FBSNetHeroDriver::ReadAck(FBSNetAck& Out) const
{
	const UCharacterMovementComponent* Cmc = Move.Get();
	Out.Pos = Position();
	Out.Vel = Cmc ? BSNetSpace::ToNet(Cmc->Velocity) : FVector::ZeroVector;
	Out.Stagger = StaggerLeft;
	Out.Flags = (Cmc && Cmc->IsMovingOnGround() ? FBSNetAck::Floor : 0) | (IsDead() ? FBSNetAck::DeadHero : 0) | (IsHurt() ? FBSNetAck::Shielded : 0);
	Out.Combo = -1;
	Out.DashCd = DashTicksLeft();
	Out.SkillCd = SkillTicksLeft();
	Out.Lock = 0;
	const FBSHeroReflex* Warm = Reflex();
	Out.Heat = Warm ? Warm->GetHeat() : 0;
	Out.UltWindup = -1;
}

FBSNetHeroState FBSNetHeroDriver::ReadState() const
{
	FBSNetHeroState S;
	const UBSMatchHeroRig* R = Rig.Get();
	const ACharacter* Body = Hero.Get();
	if (!R || !Body)
	{
		S.Flags = FBSNetHeroState::Dead;
		return S;
	}
	S.Pos = Position();
	S.Yaw = BSNetSpace::YawToRad(Body->GetActorRotation().Yaw);
	S.Hp = R->GetHealth();
	S.HpMax = R->GetMaxHealth();
	S.Ult = FMath::Clamp(R->GetUltimate(), 0.f, 1.f);
	S.DashCd = FMath::Clamp(R->GetDashCooldown(), 0.f, 1.f);
	S.SkillCd = FMath::Clamp(R->GetSkillCooldown(), 0.f, 1.f);
	S.Flags = (R->IsDead() ? FBSNetHeroState::Dead : 0) | (IsDashingNow() ? FBSNetHeroState::Dashing : 0)
		| (IsAttacking() ? FBSNetHeroState::Attacking : 0) | (IsHurt() ? FBSNetHeroState::Invulnerable | FBSNetHeroState::Blinking : 0);
	return S;
}

FBSNetHeroSave FBSNetHeroDriver::ReadSave() const
{
	FBSNetHeroSave Save;
	if (const UBSMatchHeroRig* R = Rig.Get())
	{
		Save.Health = R->GetHealth();
		Save.Ult = FMath::Clamp(R->GetUltimate(), 0.f, 1.f);
		Save.SkillCd = static_cast<float>(SkillTicksLeft()) / 60.f;
	}
	return Save;
}

void FBSNetHeroDriver::Restore(const FBSNetHeroSave& Save)
{
	if (!IsReady())
	{
		return;
	}
	if (Save.Health > 0.f)
	{
		FollowHealth(Save.Health);
	}
	if (FBSUltimateGauge* G = Gauge())
	{
		G->SetCharge(Save.Ult * G->MaxCharge);
	}
	ShiftSkill(FMath::RoundToInt(Save.SkillCd * 60.f) - SkillTicksLeft());
}

// --- Corps de rejeu : la capsule du héros glisse contre le décor, sans toucher au vrai personnage ---

bool FBSNetHeroDriver::Sweep(const FVector& From, const FVector& To, FHitResult& Out) const
{
	const ACharacter* Body = Hero.Get();
	const UWorld* World = Body ? Body->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Body->GetCapsuleComponent();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Body);
	// Ce que sa capsule traverse en vrai (œufs, cubes qu'il repousse) n'arrête pas non plus son rejeu
	for (const TObjectPtr<AActor>& Passed : Capsule->MoveIgnoreActors)
	{
		if (Passed) { Params.AddIgnoredActor(Passed.Get()); }
	}
	// Le décor arrête le héros comme dans la partie ; les corps vivants non, ils ont bougé depuis
	FCollisionResponseParams Response;
	Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	return World->SweepSingleByChannel(Out, From, To, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()), Params, Response);
}

void FBSNetHeroDriver::Slide(FVector& CenterCm, FVector DeltaCm, bool& bOutFloor) const
{
	const UCharacterMovementComponent* Cmc = Move.Get();
	const double StepUp = Cmc ? Cmc->MaxStepHeight : 0.0;
	for (int32 I = 0; I < 4 && !DeltaCm.IsNearlyZero(0.01); ++I)
	{
		FHitResult Hit;
		if (!Sweep(CenterCm, CenterCm + DeltaCm, Hit))
		{
			CenterCm += DeltaCm;
			return;
		}
		if (Hit.bStartPenetrating)
		{
			CenterCm += Hit.Normal * (Hit.PenetrationDepth + 0.1);
			continue;
		}
		CenterCm = Hit.Location + Hit.Normal * 0.1;
		const FVector Rest = DeltaCm * (1.0 - Hit.Time);
		const bool bWalkable = Hit.ImpactNormal.Z >= BSNetDriverImpl::WalkableZ;
		bOutFloor |= bWalkable;
		if (!bWalkable && StepUp > 0.0 && FMath::Abs(DeltaCm.Z) < 1.0)
		{
			// Petite marche : monter, avancer, redescendre, si la place existe
			FHitResult Block;
			const FVector Up = CenterCm + FVector(0.0, 0.0, StepUp);
			if (!Sweep(CenterCm, Up, Block) && !Sweep(Up, Up + Rest, Block) && Sweep(Up + Rest, Up + Rest - FVector(0.0, 0.0, StepUp), Block)
				&& Block.ImpactNormal.Z >= BSNetDriverImpl::WalkableZ)
			{
				CenterCm = Block.Location + FVector(0.0, 0.0, 0.1);
				bOutFloor = true;
				return;
			}
		}
		DeltaCm = Rest - Hit.Normal * FVector::DotProduct(Rest, Hit.Normal);
	}
}

void FBSNetHeroDriver::Place(const FVector& Pos, bool bOnFloor)
{
	const ACharacter* Body = Hero.Get();
	GhostCm = BSNetSpace::ToCm(Pos) + FVector(0.0, 0.0, Body ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f);
}

void FBSNetHeroDriver::Step(const FVector& Pre, const FVector& VelIn, const FVector& Post, float Dt, FVector& Pos, FVector& Vel, bool& bOnFloor)
{
	const FVector Velocity = BSNetSpace::ToCm(VelIn);
	const bool bRising = Velocity.Z > 1.0;
	bool bFloor = false;
	Slide(GhostCm, BSNetSpace::ToCm(Pre), bFloor);
	FVector Run = Velocity * static_cast<double>(Dt);
	if (bOnFloor && !bRising)
	{
		Run.Z = 0.0; // au sol, c'est la sonde qui suit la pente
	}
	const FVector Start = GhostCm;
	Slide(GhostCm, Run, bFloor);
	const FVector Moved = GhostCm - Start;
	Slide(GhostCm, BSNetSpace::ToCm(Post), bFloor);

	const UCharacterMovementComponent* Cmc = Move.Get();
	bool bStands = false;
	if (!bRising)
	{
		FHitResult Floor;
		const double Reach = bOnFloor && Cmc ? FMath::Max<double>(Cmc->MaxStepHeight, BSNetDriverImpl::FloorProbeCm) : BSNetDriverImpl::FloorGapCm + 0.25;
		if (Sweep(GhostCm, GhostCm - FVector(0.0, 0.0, Reach), Floor) && !Floor.bStartPenetrating && Floor.ImpactNormal.Z >= BSNetDriverImpl::WalkableZ)
		{
			GhostCm = Floor.Location + FVector(0.0, 0.0, BSNetDriverImpl::FloorGapCm);
			bStands = true;
		}
	}
	bOnFloor = bStands;
	FVector After = Velocity;
	if (Dt > 0.f)
	{
		// Un mur mange la part de vitesse qui le poussait
		After.X = Moved.X / Dt;
		After.Y = Moved.Y / Dt;
	}
	if (bStands)
	{
		After.Z = 0.0;
	}
	Vel = BSNetSpace::ToNet(After);
	const ACharacter* Body = Hero.Get();
	Pos = BSNetSpace::ToNet(GhostCm - FVector(0.0, 0.0, Body ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f));
}
