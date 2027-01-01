#include "Match/BSBuildFormComponent.h"

#include "BestSlayer.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Items/BSItemEffects.h"
#include "Match/BSMatchHeroRig.h"
#include "Presentation/BSModelPresenter.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSBuildFormComponentDetail
{
	const FBSFormBook& Book()
	{
		static const FBSFormBook Read = []()
		{
			FBSFormBook Out;
			FBSFlatJson Json;
			TArray<FString> Errors;
			BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/formes_armes.json")), Json, Errors);
			Out.Load(Json, Errors);
			for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Formes : %s"), *Error); }
			return Out;
		}();
		return Read;
	}

	UBSBuildFormComponent* On(const AActor* Hero) { return Hero ? Hero->FindComponentByClass<UBSBuildFormComponent>() : nullptr; }
}

UBSBuildFormComponent::UBSBuildFormComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Le corps est posé, les couches d'effets (TG_PostUpdateWork) ne sont pas encore dessinées
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

FName UBSBuildFormComponent::DrawKey() const
{
	return FName(*FString::Printf(TEXT("formes_%u"), GetUniqueID()));
}

void UBSBuildFormComponent::Wear(ACharacter& Hero, FName Kit, const FString& FormId)
{
	if (!BSBuildFormComponentDetail::Book().Find(FormId))
	{
		return;
	}
	UBSBuildFormComponent* Self = BSBuildFormComponentDetail::On(&Hero);
	if (!Self)
	{
		Self = NewObject<UBSBuildFormComponent>(&Hero);
		Self->HeroId = Kit;
		Self->RegisterComponent();
	}
	Self->Follow(Hero);
	Self->Pending.AddUnique(FormId);
	Self->Settle(Hero);
}

void UBSBuildFormComponent::Settle(ACharacter& Hero)
{
	// À la reprise d'une partie ou chez un invité, la forme peut arriver avant le monde des effets, puis l'allié recevoir le sien
	ABSVfxWorld* Vfx = ABSVfxWorld::FindFor(Hero);
	if (!Vfx)
	{
		return;
	}
	if (Air.Get() != Vfx)
	{
		if (ABSVfxWorld* Old = Air.Get()) { Old->SetOverlay(DrawKey(), ABSVfxWorld::FOverlay()); }
		Air = Vfx;
		Vfx->SetOverlay(DrawKey(), [Weak = TWeakObjectPtr<UBSBuildFormComponent>(this), World = Air](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
		{
			const UBSBuildFormComponent* Live = Weak.Get();
			// Sans couche opaque, la forme garde sa lumière
			FBSVfxMesh Lost;
			if (!Live || !World.IsValid()) { return; }
			FBSFormView View;
			View.Eye = Eye;
			View.EnergyRef = World->GetEnergyRef();
			View.Sim = &World->GetSim();
			View.Calm = View.Sim->GetBladeCalm();
			View.Density = View.Sim->Density;
			View.bBody = Live->bBody;
			Live->Show.Draw(View, Glow, Glow.Metal ? *Glow.Metal : Lost, &Dust);
		});
	}
	for (const FString& Id : Pending)
	{
		const FBSFormDef* Def = BSBuildFormComponentDetail::Book().Find(Id);
		if (!Def) { continue; }
		const FBSFormPalette Colors = BSBuildForms::PaletteOf(*Def, Vfx->GetConfig(), HeroId.ToString(), BSVfxMath::HexToLinear(Def->Color, FLinearColor(0.7f, 0.9f, 1.f)));
		if (!Show.Wear(*Def, Colors)) { continue; }
		const TArray<FBSFormHold> At = Holds(Def->Anchor);
		Show.Place(Show.Num() - 1, At);
		if (At.Num() > 0) { Vfx->Play(At[0].At, Def->OpenS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSBuildForms::Forge(Sim, Cfg, At, Colors); }); }
	}
	Pending.Reset();
}

void UBSBuildFormComponent::Follow(ACharacter& Hero)
{
	if (bFollows) { return; }
	bFollows = true;
	if (UBSSevereKitComponent* S = Hero.FindComponentByClass<UBSSevereKitComponent>()) { S->OnSevereEventBP.AddUniqueDynamic(this, &UBSBuildFormComponent::HandleSevere); }
	if (UBSDemain9KitComponent* D = Hero.FindComponentByClass<UBSDemain9KitComponent>()) { D->OnDemain9EventBP.AddUniqueDynamic(this, &UBSBuildFormComponent::HandleDemain); }
	if (UBSBrecheComponent* B = Hero.FindComponentByClass<UBSBrecheComponent>()) { B->OnBrecheEventBP.AddUniqueDynamic(this, &UBSBuildFormComponent::HandleBreche); }
}

bool UBSBuildFormComponent::Swing(const AActor* Hero, const FBSFormSwing& S)
{
	UBSBuildFormComponent* Self = BSBuildFormComponentDetail::On(Hero);
	if (!Self) { return false; }
	const ACharacter* Body = Cast<ACharacter>(Hero);
	FBSFormSwing Cut = S;
	Cut.FloorZ = static_cast<float>(Body ? Body->GetActorLocation().Z - Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : Hero->GetActorLocation().Z);
	return Self->Show.Swing(Cut);
}

bool UBSBuildFormComponent::Replaces(const AActor* Hero)
{
	const UBSBuildFormComponent* Self = BSBuildFormComponentDetail::On(Hero);
	return Self && Self->Show.Replaces();
}

bool UBSBuildFormComponent::Cue(const AActor* Hero, const FBSItemCue& Cue)
{
	UBSBuildFormComponent* Self = BSBuildFormComponentDetail::On(Hero);
	FVector From, To;
	int32 Form = 0;
	if (!Self || !Self->Show.Cue(Cue, From, To, Form)) { return false; }
	ABSVfxWorld* Vfx = Cue.Shape != EBSItemCue::Ready ? ABSVfxWorld::FindFor(*Hero) : nullptr;
	if (Vfx)
	{
		const FBSFormPalette& Colors = Self->Show.Colors(Form);
		Vfx->Play(From, Self->Show.Def(Form).FlightS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSBuildForms::Trail(Sim, Cfg, From, To, Colors); }, 3);
	}
	return true;
}

void UBSBuildFormComponent::KitSwing(const FVector& Dir, float ReachCm, float HalfDeg, int32 Step)
{
	FBSFormSwing S;
	S.Center = GetOwner()->GetActorLocation() + FVector(0, 0, 25);
	S.Dir = BSVfxMath::Flat(Dir);
	S.ReachCm = ReachCm;
	S.bFinisher = Step >= 2;
	S.HalfDeg = S.bFinisher ? FMath::Max(HalfDeg, 80.f) : HalfDeg;
	S.Side = Step == 1 ? -1.f : 1.f;
	S.TiltDeg = S.bFinisher ? -20.f : 14.f * S.Side;
	Swing(GetOwner(), S);
}

void UBSBuildFormComponent::HandleSevere(const FBSSevereEventInfo& Event)
{
	if (Event.Kind == EBSSevereEventKind::CrescentThrown) { KitSwing(Event.Direction, 260.f, 70.f, Event.Step); }
}

void UBSBuildFormComponent::HandleDemain(const FBSDemain9EventInfo& Event)
{
	if (Event.Kind == EBSDemain9EventKind::SwingActive && Event.IsFirstActive() && !Event.bDisc) { KitSwing(Event.Direction, Event.ReachCm, FMath::Clamp(Event.HalfAngleDeg, 50.f, 90.f), Event.bFinisher ? 2 : Event.Step); }
}

void UBSBuildFormComponent::HandleBreche(const FBSBrecheEventInfo& Event)
{
	if (Event.Kind == EBSBrecheEventKind::SwingStart) { KitSwing(Event.Direction, 330.f, 55.f, Event.Step); }
}

bool UBSBuildFormComponent::Bone(const TCHAR* Suffix, FVector& Out) const
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mesh = Hero ? Hero->GetMesh() : nullptr;
	if (!Mesh) { return false; }
	FName& Known = Bones.FindOrAdd(FString(Suffix));
	if (Known.IsNone() || Mesh->GetBoneIndex(Known) == INDEX_NONE)
	{
		Known = NAME_None;
		for (int32 I = 0; I < Mesh->GetNumBones() && Known.IsNone(); ++I)
		{
			if (Mesh->GetBoneName(I).ToString().EndsWith(Suffix)) { Known = Mesh->GetBoneName(I); }
		}
		if (Known.IsNone()) { return false; }
	}
	Out = Mesh->GetSocketLocation(Known);
	return true;
}

/** Mêmes repères que `porteurs` dans unreal/tools/formes-preview/scenes.py. */
TArray<FBSFormHold> UBSBuildFormComponent::Holds(EBSFormAnchor Anchor) const
{
	TArray<FBSFormHold> Out;
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero) { return Out; }
	const FVector F = Hero->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right(-F.Y, F.X, 0.0);
	const FVector Up(0, 0, 1);
	FBSFormHold H;
	if (Anchor == EBSFormAnchor::Weapon)
	{
		FVector Guard, Tip;
		const UBSModelPresenter* Model = Hero->FindComponentByClass<UBSModelPresenter>();
		if (Model && Model->WeaponLine(Guard, Tip))
		{
			H.At = Guard;
			H.Along = (Tip - Guard).GetSafeNormal();
			H.Scale = static_cast<float>((Tip - Guard).Size()) / 105.f;
			H.bFaceEye = true;
			Out.Add(H);
		}
		return Out;
	}
	if (Anchor == EBSFormAnchor::Walls)
	{
		const UBSBrecheComponent* Kit = Hero->FindComponentByClass<UBSBrecheComponent>();
		for (int32 Side = 0; Kit && Side < 2; ++Side)
		{
			float Spin = 0.f;
			bool bFlying = false;
			H.At = Kit->GetRempartPose(Side, Spin, bFlying);
			H.Along = Up;
			H.Side = BSVfxMath::Yaw(Right, Spin);
			H.Scale = ABSAaaWorld::HeroStature(Hero);
			Out.Add(H);
		}
		return Out;
	}
	if (Anchor == EBSFormAnchor::Heels)
	{
		const TCHAR* const Legs[2][3] = {{TEXT("LeftFoot"), TEXT("LeftToeBase"), TEXT("LeftLeg")}, {TEXT("RightFoot"), TEXT("RightToeBase"), TEXT("RightLeg")}};
		for (const auto& Leg : Legs)
		{
			FVector Foot, Toe, Knee;
			if (!Bone(Leg[0], Foot) || !Bone(Leg[1], Toe) || !Bone(Leg[2], Knee)) { continue; }
			// Vers l'extérieur du pied et un peu vers le haut : de derrière le héros, les aiguilles ne couvrent pas ses jambes
			const FVector Shin = (Knee - Foot).GetSafeNormal();
			const FVector Out0 = Right * (&Leg == &Legs[0] ? -1.0 : 1.0);
			H.At = Foot + Out0 * 5.0;
			H.Along = (Out0 * 0.85 + Shin * 0.45 + (Foot - Toe).GetSafeNormal() * 0.3).GetSafeNormal();
			H.Side = Shin;
			H.bFaceEye = true;
			Out.Add(H);
		}
		return Out;
	}
	FVector Chest = Hero->GetActorLocation() + Up * 30.0;
	Bone(TEXT("Spine2"), Chest);
	if (Anchor == EBSFormAnchor::Crown)
	{
		H.At = Chest - F * 34.0 + Up * 10.0;
		H.Along = (Up - F * 0.12).GetSafeNormal();
		H.Side = Right;
	}
	else
	{
		H.At = Chest - F * 22.0 + Right * 20.0 + Up * 16.0;
		H.Along = (Up - F * 0.2).GetSafeNormal();
		H.Side = Right;
	}
	Out.Add(H);
	return Out;
}

void UBSBuildFormComponent::PlaceAll()
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	bBody = Hero && !Hero->IsHidden() && Hero->GetMesh() && Hero->GetMesh()->IsVisible() && !(Rig && Rig->IsDead());
	if (!bBody) { return; }
	for (int32 I = 0; I < Show.Num(); ++I) { Show.Place(I, Holds(Show.Def(I).Anchor)); }
}

void UBSBuildFormComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!ABSAaaWorld::IsHitstop(this)) { Show.Tick(DeltaTime); }
	if (ACharacter* Hero = Cast<ACharacter>(GetOwner())) { Settle(*Hero); }
	PlaceAll();
}

void UBSBuildFormComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ABSVfxWorld* Vfx = Air.Get()) { Vfx->SetOverlay(DrawKey(), ABSVfxWorld::FOverlay()); }
	Super::EndPlay(EndPlayReason);
}
