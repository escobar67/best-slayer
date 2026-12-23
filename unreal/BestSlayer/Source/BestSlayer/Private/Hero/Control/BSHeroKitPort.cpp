#include "Hero/Control/BSHeroKitPort.h"

#include "Combat/BSHeroCombatComponent.h"
#include "GameFramework/Actor.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"

void FBSHeroKitPort::Bind(AActor* Hero)
{
	Rig = UBSMatchHeroRig::Of(Hero);
	Severe = Hero ? Hero->FindComponentByClass<UBSSevereKitComponent>() : nullptr;
	Demain9 = Hero ? Hero->FindComponentByClass<UBSDemain9KitComponent>() : nullptr;
	Breche = Hero ? Hero->FindComponentByClass<UBSBrecheComponent>() : nullptr;
	Fantassin = Hero ? Hero->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
}

bool FBSHeroKitPort::IsBound() const
{
	return Severe.IsValid() || Demain9.IsValid() || Breche.IsValid() || Fantassin.IsValid();
}

bool FBSHeroKitPort::IsKit(const UActorComponent* Component) const
{
	return Component && (Component == Severe.Get() || Component == Demain9.Get() || Component == Breche.Get() || Component == Fantassin.Get());
}

template <typename TFn>
void FBSHeroKitPort::WithKit(TFn&& Fn) const
{
	if (UBSSevereKitComponent* S = Severe.Get()) { Fn(*S); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { Fn(*D); }
	else if (UBSBrecheComponent* B = Breche.Get()) { Fn(*B); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { Fn(*F); }
}

bool FBSHeroKitPort::IsReady() const
{
	bool bOut = false;
	WithKit([&bOut](const auto& K) { bOut = K.IsConfigured(); });
	return bOut;
}

bool FBSHeroKitPort::IsDead() const
{
	bool bOut = false;
	WithKit([&bOut](const auto& K) { bOut = K.IsConfigured() && K.IsDead(); });
	return bOut;
}

bool FBSHeroKitPort::IsAttacking() const
{
	bool bOut = false;
	WithKit([&bOut](const auto& K) { bOut = K.IsConfigured() && K.IsAttacking(); });
	return bOut;
}

bool FBSHeroKitPort::IsDashing() const
{
	if (const UBSBrecheComponent* B = Breche.Get())
	{
		return B->IsConfigured() && B->GetKit().GetBody().IsDashing();
	}
	bool bOut = false;
	if (const UBSSevereKitComponent* S = Severe.Get()) { bOut = S->IsConfigured() && S->IsDashing(); }
	if (const UBSDemain9KitComponent* D = Demain9.Get()) { bOut = D->IsConfigured() && D->IsDashing(); }
	if (const UBSHeroCombatComponent* F = Fantassin.Get()) { bOut = F->IsConfigured() && F->IsDashing(); }
	return bOut;
}

float FBSHeroKitPort::MotionScale() const
{
	float Out = 1.f;
	WithKit([&Out](const auto& K) { Out = K.ScreenShakeSetting; });
	return FMath::Clamp(Out, 0.f, 1.f);
}

float FBSHeroKitPort::SinceAttackS() const
{
	const UBSMatchHeroRig* R = Rig.Get();
	return R ? R->SinceAttack() : 1000.f;
}

void FBSHeroKitPort::Apply(const FBSHeroInputFrame& Frame) const
{
	const FVector Wish = Frame.WorldMove();
	const float Yaw = Frame.FacingYawDeg();
	const float Pitch = Frame.FacingPitchDeg();
	const auto Drive = [&Frame, &Wish, Yaw, Pitch](auto& Target)
	{
		Target.SetAttackHeld(Frame.IsHeld(BSHeroButton::Attack));
		if (Frame.Has(BSHeroButton::Jump)) { Target.PressJump(); }
		if (Frame.Has(BSHeroButton::Dash)) { Target.PressDash(); }
		if (Frame.Has(BSHeroButton::Attack)) { Target.PressAttack(); }
		if (Frame.Has(BSHeroButton::Skill)) { Target.PressSkill(); }
		if (Frame.Has(BSHeroButton::Ultimate)) { Target.PressUltimate(); }
	};
	if (UBSMatchHeroRig* R = Rig.Get())
	{
		R->SetMove(Wish);
		R->SetAim(Yaw, Pitch);
		Drive(*R);
		return;
	}
	WithKit([&Wish, Yaw, Pitch](auto& K) { K.SetMoveInput(Wish); K.SetAimYaw(Yaw); K.SetAimPitch(Pitch); });
	if (UBSSevereKitComponent* S = Severe.Get()) { Drive(*S); }
	else if (UBSDemain9KitComponent* D = Demain9.Get()) { Drive(*D); }
	else if (UBSBrecheComponent* B = Breche.Get()) { Drive(*B); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get())
	{
		// Ni compétence ni ultime dans son combat : l'Emprise arrive par le volant
		if (Frame.Has(BSHeroButton::Jump)) { F->PressJump(); }
		if (Frame.Has(BSHeroButton::Dash)) { F->PressDash(); }
		if (Frame.Has(BSHeroButton::Attack)) { F->PressAttack(); }
	}
}

void FBSHeroKitPort::Release() const
{
	if (UBSMatchHeroRig* R = Rig.Get())
	{
		R->SetMove(FVector::ZeroVector);
		R->SetAttackHeld(false);
		return;
	}
	WithKit([](auto& K) { K.SetMoveInput(FVector::ZeroVector); });
	if (UBSSevereKitComponent* S = Severe.Get()) { S->SetAttackHeld(false); }
	if (UBSDemain9KitComponent* D = Demain9.Get()) { D->SetAttackHeld(false); }
	if (UBSBrecheComponent* B = Breche.Get()) { B->SetAttackHeld(false); }
}

void FBSHeroKitPort::SetLocked(bool bLocked) const
{
	if (UBSMatchHeroRig* R = Rig.Get()) { R->SetInputLocked(bLocked); }
}
