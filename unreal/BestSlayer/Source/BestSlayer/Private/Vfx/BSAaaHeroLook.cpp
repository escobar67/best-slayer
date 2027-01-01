#include "Vfx/BSAaaHeroLook.h"

#include "BestSlayer.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSRecycleurProps.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/BSEndStage.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxTypes.h"

namespace BSAaaLookDetail
{
	const TCHAR* const LensPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaHeroOutline.M_AaaHeroOutline");
	const TCHAR* const FadePath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaFade.M_AaaFade");
	const TCHAR* const AuraPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaAura.M_AaaAura");
	constexpr float CandelaPerEnergy = 12.f;
	/** En dessous, un ennemi est rendu à ses matériaux. */
	constexpr float Opaque = 0.02f;
	constexpr int32 MaxVeils = 8;

	FLinearColor V3(const FVector& P)
	{
		return FLinearColor(static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z), 0.f);
	}

	UMaterialInterface* LookMaster(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		if (!Material)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Lisibilité du héros : matériau %s absent (unreal/tools/setup_aaa_materials.py)"), Path);
		}
		return Material;
	}
}

UBSAaaHeroLook::UBSAaaHeroLook()
{
	PrimaryComponentTick.bCanEverTick = false; // ABSAaaWorld donne le pas
}

void UBSAaaHeroLook::Load(const FBSFlatJson& Feedback, const FBSFlatJson& Aaa, TArray<FString>& OutErrors)
{
	Shared = Feedback;
	Fx = Aaa;
	Occlusion.Load(Feedback, OutErrors);
	Stencil = Aaa.IntOr(TEXT("xray.stencil"), 201);
	const bool bReadable = Feedback.BoolOr(TEXT("hero_readability.enabled"), true);
	if (bReadable)
	{
		FadeMaster = BSAaaLookDetail::LookMaster(BSAaaLookDetail::FadePath);
	}
	AuraMaster = BSAaaLookDetail::LookMaster(BSAaaLookDetail::AuraPath);
	UMaterialInterface* LensMaster = bReadable ? BSAaaLookDetail::LookMaster(BSAaaLookDetail::LensPath) : nullptr;
	if (!LensMaster)
	{
		return;
	}
	// La profondeur propre doit porter l'étiquette (3 = activée avec étiquettes)
	if (IConsoleVariable* Depth = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth")); Depth && Depth->GetInt() < 3)
	{
		Depth->Set(3, ECVF_SetByCode);
	}
	LensMaterial = UMaterialInstanceDynamic::Create(LensMaster, this);
	LensMaterial->SetScalarParameterValue(TEXT("Stencil"), static_cast<float>(Stencil));
	LensMaterial->SetScalarParameterValue(TEXT("OutlineAlpha"), Feedback.NumberOr(TEXT("hero_readability.outline_alpha"), 0.35f));
	LensMaterial->SetScalarParameterValue(TEXT("FillAlpha"), Feedback.NumberOr(TEXT("hero_readability.xray.fill_alpha"), 0.04f));
	LensMaterial->SetScalarParameterValue(TEXT("RimAlpha"), Feedback.NumberOr(TEXT("hero_readability.xray.rim_alpha"), 0.45f));
	LensMaterial->SetScalarParameterValue(TEXT("RimPower"), Feedback.NumberOr(TEXT("hero_readability.xray.rim_power"), 3.f));
	LensMaterial->SetScalarParameterValue(TEXT("Bias"), Aaa.NumberOr(TEXT("xray.bias_m"), 0.12f) * BSVfxMath::CmPerM);
	LensMaterial->SetScalarParameterValue(TEXT("Energy"), Aaa.NumberOr(TEXT("xray.energy"), 1.f));
	Lens = NewObject<UPostProcessComponent>(GetOwner());
	Lens->SetupAttachment(GetOwner()->GetRootComponent());
	Lens->bUnbound = true;
	Lens->bEnabled = false;
	Lens->Priority = 10.f;
	Lens->Settings.AddBlendable(LensMaterial.Get(), 1.f);
	Lens->RegisterComponent();
}

void UBSAaaHeroLook::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Undress();
	Super::EndPlay(EndPlayReason);
}

int32 UBSAaaHeroLook::PlayerSlot() const
{
	const UBSProgressionSubsystem* Run = GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	return Run ? FMath::Max(Run->LocalSlot, 1) : 1;
}

FLinearColor UBSAaaHeroLook::PlayerColor() const
{
	// arena_waves.json > revive.marker_colors : la même couleur que son repère de coop
	static const TCHAR* const Colors[] = {TEXT("#eeeae0"), TEXT("#9fd8bf"), TEXT("#8a9fc2"), TEXT("#eda99c")};
	return BSVfxMath::HexToLinear(Colors[(PlayerSlot() - 1) % 4], FLinearColor(0.85f, 0.82f, 0.74f));
}

void UBSAaaHeroLook::Dress(APawn& Pawn, FName HeroId)
{
	Undress();
	Shown = &Pawn;
	ShownId = HeroId;
	TArray<FString> Errors;
	FBSFlatJson Hero;
	BSFlatJsonLoader::LoadDataFile(FString(TEXT("heroes/")) + HeroId.ToString() + TEXT(".json"), Hero, Errors);
	Lights.Load(Shared, Hero, Errors);
	Aura = FBSAaaAura();
	bAura = AuraMaster && Fx.HasObject(FString(TEXT("aura.")) + HeroId.ToString()) && Aura.Load(Fx, Shared, HeroId.ToString(), Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Lisibilité du héros : %s"), *Error);
	}
	if (LensMaterial)
	{
		LensMaterial->SetVectorParameterValue(TEXT("Color"), PlayerColor());
		ShownSlot = PlayerSlot();
	}
	if (bAura)
	{
		AuraMaterial = UMaterialInstanceDynamic::Create(AuraMaster, this);
		AuraMaterial->SetVectorParameterValue(TEXT("Color"), Aura.Color);
		AuraMaterial->SetVectorParameterValue(TEXT("Core"), Aura.Core);
		AuraMaterial->SetScalarParameterValue(TEXT("Width"), Aura.WidthCm);
		AuraMaterial->SetScalarParameterValue(TEXT("Speed"), Aura.Speed);
		AuraMaterial->SetScalarParameterValue(TEXT("Density"), Aura.Density);
		AuraMaterial->SetScalarParameterValue(TEXT("Energy"), Aura.Energy);
		AuraMaterial->SetScalarParameterValue(TEXT("Glint"), Aura.Glint);
		AuraMaterial->SetScalarParameterValue(TEXT("GlintWidth"), Aura.GlintWidthCm);
	}
	const int32 LampCount = Lights.Glows.Num() + (Lights.bKey ? 1 : 0) + (Lights.bAccent ? 1 : 0);
	for (int32 I = 0; I < LampCount; ++I)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(GetOwner());
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetUsingAbsoluteLocation(true);
		Lamp->SetupAttachment(GetOwner()->GetRootComponent());
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetCastShadows(false);
		Lamp->SetLightingChannels(true, true, false);
		BSSoftLamp::Dress(*Lamp, 200.f);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
	}
	RescanIn = 0.f;
}

void UBSAaaHeroLook::Undress()
{
	for (FVeil& Veil : Veils)
	{
		Restore(Veil);
	}
	Veils.Reset();
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : Worn)
	{
		if (UMeshComponent* M = Mesh.Get())
		{
			M->SetRenderCustomDepth(false);
			if (AuraMaterial && M->GetOverlayMaterial() == AuraMaterial)
			{
				M->SetOverlayMaterial(nullptr);
			}
		}
	}
	Worn.Reset();
	WornMeshes = 0;
	for (UPointLightComponent* Lamp : Lamps)
	{
		if (Lamp)
		{
			Lamp->DestroyComponent();
		}
	}
	Lamps.Reset();
	AuraMaterial = nullptr;
	bAura = false;
	if (Lens)
	{
		Lens->bEnabled = false;
	}
	Shown.Reset();
	ShownId = NAME_None;
}

void UBSAaaHeroLook::Tag(APawn& Pawn)
{
	TArray<UMeshComponent*> Meshes;
	Pawn.GetComponents<UMeshComponent>(Meshes);
	if (Meshes.Num() == WornMeshes)
	{
		return;
	}
	WornMeshes = Meshes.Num();
	const ACharacter* Character = Cast<ACharacter>(&Pawn);
	const bool bBlade = ShownId == FName(TEXT("fantassin"));
	for (UMeshComponent* Mesh : Meshes)
	{
		Worn.AddUnique(Mesh);
		if (LensMaterial)
		{
			Mesh->SetRenderCustomDepth(true);
			Mesh->SetCustomDepthStencilValue(Stencil);
		}
		// La lame du Fantassin est dans son corps ; les armes de Brèche et de Sévère sont des maillages à part
		const bool bBody = Character && Mesh == Character->GetMesh();
		if (AuraMaterial && bBody == bBlade && !Mesh->GetOverlayMaterial())
		{
			Mesh->SetOverlayMaterial(AuraMaterial);
		}
	}
}

void UBSAaaHeroLook::Swing(bool bFinisher)
{
	Aura.Pulse(bFinisher ? Aura.FinisherPeak : Aura.SwingPeak);
}

void UBSAaaHeroLook::Step(APawn* Pawn, FName HeroId, const FBSAaaView& View, float TanHalf, float Dt)
{
	if (!Pawn || HeroId.IsNone())
	{
		if (Shown.IsValid() || Worn.Num() > 0 || Lamps.Num() > 0)
		{
			Undress();
		}
		return;
	}
	if (Shown.Get() != Pawn || ShownId != HeroId)
	{
		Dress(*Pawn, HeroId);
	}
	if (LensMaterial && ShownSlot != PlayerSlot())
	{
		LensMaterial->SetVectorParameterValue(TEXT("Color"), PlayerColor());
		ShownSlot = PlayerSlot();
	}
	RescanIn -= Dt;
	if (RescanIn <= 0.f)
	{
		RescanIn = 0.5f;
		Tag(*Pawn);
	}
	if (Lens)
	{
		// Un corps qui sort du sol ne se voit pas à travers lui (arrivée de Demain-9)
		const UBSHeroEntranceComponent* Show = Pawn->FindComponentByClass<UBSHeroEntranceComponent>();
		// Fin mise en scène : pas de silhouette à travers le corps du boss
		const UBSEndStage* End = GetWorld()->GetSubsystem<UBSEndStage>();
		// Mort, la robe couchée masque le corps : son liseré le ferait passer pour un fantôme
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Pawn);
		Lens->bEnabled = !Pawn->IsHidden() && !(Rig && Rig->IsDead()) && !(Show && Show->ShouldHideXRay()) && !(End && End->IsFilming());
	}
	StepAura(*Pawn, Dt);
	StepLamps(*Pawn, View);
	StepVeils(*Pawn, View, TanHalf, Dt);
}

void UBSAaaHeroLook::StepAura(const APawn& Pawn, float Dt)
{
	if (!AuraMaterial)
	{
		return;
	}
	Aura.Step(Dt);
	AuraMaterial->SetScalarParameterValue(TEXT("Intensity"), Aura.Now());
	const ACharacter* Character = Cast<ACharacter>(&Pawn);
	const USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	const FName Hand(*Fx.TextOr(TEXT("aura.blade.bone"), FString()));
	if (ShownId != FName(TEXT("fantassin")) || !Body || Body->GetBoneIndex(Hand) == INDEX_NONE)
	{
		// Arme entière : pas de masque ; l'éclat remonte le maillage de bas en haut
		AuraMaterial->SetScalarParameterValue(TEXT("BladeRadius"), 0.f);
		return;
	}
	constexpr float M = BSVfxMath::CmPerM;
	const auto Vec = [this](const TCHAR* Key)
	{
		const FString Base(Key);
		return FVector(Fx.NumberOr(Base + TEXT(".0"), 0.f), Fx.NumberOr(Base + TEXT(".1"), 0.f), Fx.NumberOr(Base + TEXT(".2"), 1.f));
	};
	const FTransform Bone = Body->GetSocketTransform(Hand);
	const FVector Guard = Bone.TransformPosition(Vec(TEXT("aura.blade.origin")) * M);
	const FVector Along = Bone.TransformVectorNoScale(Vec(TEXT("aura.blade.axis"))).GetSafeNormal();
	const float Reach = Fx.NumberOr(TEXT("aura.blade.length"), 1.2f) * M;
	AuraMaterial->SetVectorParameterValue(TEXT("BladeFrom"), BSAaaLookDetail::V3(Guard));
	AuraMaterial->SetVectorParameterValue(TEXT("BladeAxis"), BSAaaLookDetail::V3(Along));
	AuraMaterial->SetScalarParameterValue(TEXT("BladeRadius"), Fx.NumberOr(TEXT("aura.blade.radius"), 0.16f) * M);
	AuraMaterial->SetScalarParameterValue(TEXT("BladeLength"), Reach);
	AuraMaterial->SetScalarParameterValue(TEXT("MaskFrom"), FMath::Max(Aura.MaskFromCm, 0.f));
	AuraMaterial->SetScalarParameterValue(TEXT("MaskTo"), FMath::Max(Aura.MaskToCm, 1.f));
	const float Sweep = FMath::Fmod(GetWorld()->GetTimeSeconds() * Aura.GlintSpeed, 1.f);
	AuraMaterial->SetScalarParameterValue(TEXT("Sweep"), FMath::Lerp(Aura.GlintFromCm, Aura.GlintToCm, Sweep));
}

FVector UBSAaaHeroLook::GlowAt(const APawn& Pawn, const FBSAaaGlowLight& Glow)
{
	const ACharacter* Character = Cast<ACharacter>(&Pawn);
	const USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	// RempartL à la main gauche, le reste à la main droite
	const FName Hand(Glow.Node.EndsWith(TEXT("L")) ? TEXT("mixamorig_LeftHand") : TEXT("mixamorig_RightHand"));
	return Body && Body->GetBoneIndex(Hand) != INDEX_NONE ? Body->GetSocketTransform(Hand).TransformPosition(Glow.OffsetCm)
		: Pawn.GetActorLocation() + FVector(0, 0, 105.0 - Pawn.GetSimpleCollisionHalfHeight());
}

FVector UBSAaaHeroLook::WeaponAt(const APawn& Pawn) const
{
	return GlowAt(Pawn, Lights.Glows.Num() > 0 ? Lights.Glows[0] : FBSAaaGlowLight());
}

void UBSAaaHeroLook::StepLamps(const APawn& Pawn, const FBSAaaView& View)
{
	const FVector Feet = Pawn.GetActorLocation() - FVector(0, 0, Pawn.GetSimpleCollisionHalfHeight());
	const auto Set = [this, &Pawn](int32 I, const FVector& At, const FLinearColor& Color, float Energy, float RangeCm, float Specular)
	{
		if (Lamps.IsValidIndex(I))
		{
			Lamps[I]->SetWorldLocation(At);
			Lamps[I]->SetLightColor(Color);
			BSSoftLamp::Reach(*Lamps[I], RangeCm);
			Lamps[I]->SetSpecularScale(Specular);
			Lamps[I]->SetIntensity(Pawn.IsHidden() ? 0.f : Energy * BSAaaLookDetail::CandelaPerEnergy);
		}
	};
	const float Warmth = Lights.WarmthOf(WeaponHeat, GetWorld()->GetTimeSeconds());
	int32 Next = 0;
	for (const FBSAaaGlowLight& Glow : Lights.Glows)
	{
		Set(Next++, GlowAt(Pawn, Glow), Glow.Color, Glow.Energy * Warmth, Glow.RangeCm, Glow.Specular);
	}
	if (Lights.bKey)
	{
		Set(Next++, Lights.KeyAt(Feet, View.Fwd), FLinearColor(1.f, 0.9f, 0.78f), Lights.KeyEnergy, Lights.KeyRangeCm, Lights.KeySpecular);
	}
	if (Lights.bAccent)
	{
		Set(Next++, Lights.AccentAt(Feet, View.Fwd), Lights.AccentColor, Lights.AccentEnergy, Lights.AccentRangeCm, Lights.AccentSpecular);
	}
}

// --- Ennemis devant le héros ----------------------------------------------------------------------------------------

void UBSAaaHeroLook::Wear(FVeil& Veil) const
{
	const AActor* Foe = Veil.Foe.Get();
	const ACharacter* Walker = Cast<ACharacter>(Foe);
	UMeshComponent* Body = Walker ? static_cast<UMeshComponent*>(Walker->GetMesh()) : Foe ? Foe->FindComponentByClass<UMeshComponent>() : nullptr;
	if (!Body || !Body->GetMaterial(0))
	{
		return;
	}
	// Ses plaques et ses pièces portées s'effacent avec lui ; ses effets, d'une autre matière, restent
	const UMaterial* Family = Body->GetMaterial(0)->GetMaterial();
	Foe->ForEachComponent<UMeshComponent>(false, [this, &Veil, Body, Family](UMeshComponent* Mesh)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Original = Mesh->GetMaterial(Slot);
			if (Mesh != Body && (!Original || Original->GetMaterial() != Family)) { continue; }
			UMaterialInstanceDynamic* Skin = UMaterialInstanceDynamic::Create(FadeMaster, Mesh);
			if (Original)
			{
				Skin->K2_CopyMaterialInstanceParameters(Original); // mêmes noms de réglages : seul le voile change
			}
			Mesh->SetMaterial(Slot, Skin);
			FVeil::FSlot& One = Veil.Slots.AddDefaulted_GetRef();
			One.Mesh = Mesh;
			One.Index = Slot;
			One.Original.Reset(Original);
			One.Skin = Skin;
		}
	});
}

void UBSAaaHeroLook::Restore(FVeil& Veil)
{
	for (FVeil::FSlot& One : Veil.Slots)
	{
		UMeshComponent* Mesh = One.Mesh.Get();
		// Un autre effet (dissolution) a pu poser le sien entre-temps : on ne le reprend pas
		if (Mesh && One.Skin.IsValid() && Mesh->GetMaterial(One.Index) == One.Skin.Get())
		{
			Mesh->SetMaterial(One.Index, One.Original.Get());
		}
	}
	Veil.Slots.Reset();
}

void UBSAaaHeroLook::StepVeil(AActor& Foe, float Want, bool bDead, float Dt, const FBSAaaHole& Hole)
{
	FVeil* Mine = Veils.FindByPredicate([&Foe](const FVeil& V) { return V.Foe.Get() == &Foe; });
	if (!Mine)
	{
		if (Want <= BSAaaLookDetail::Opaque || Veils.Num() >= BSAaaLookDetail::MaxVeils)
		{
			return;
		}
		Mine = &Veils.AddDefaulted_GetRef();
		Mine->Foe = &Foe;
		Wear(*Mine);
	}
	if (bDead)
	{
		Mine->Now = 0.f; // sa dissolution doit repartir de ses vrais matériaux
		return;
	}
	Mine->Now = Occlusion.Approach(Mine->Now, Want, Dt);
	for (const FVeil::FSlot& One : Mine->Slots)
	{
		if (One.Skin.IsValid())
		{
			One.Skin->SetScalarParameterValue(TEXT("Veil"), Mine->Now);
			One.Skin->SetScalarParameterValue(TEXT("HoleX"), Hole.X);
			One.Skin->SetScalarParameterValue(TEXT("HoleY"), Hole.Y);
			One.Skin->SetScalarParameterValue(TEXT("HoleW"), Hole.W);
			One.Skin->SetScalarParameterValue(TEXT("HoleH"), Hole.H);
			One.Skin->SetScalarParameterValue(TEXT("HoleZ"), Hole.Depth);
		}
	}
	if (Want > 0.f)
	{
		Mine->Now = FMath::Max(Mine->Now, BSAaaLookDetail::Opaque);
	}
}

void UBSAaaHeroLook::StepVeils(const APawn& Pawn, const FBSAaaView& View, float TanHalf, float Dt)
{
	if (!FadeMaster || !Occlusion.bEnabled || !Occlusion.bEnemies)
	{
		return;
	}
	const FVector Feet = Pawn.GetActorLocation() - FVector(0, 0, Pawn.GetSimpleCollisionHalfHeight());
	const float HeroDepth = View.Depth(Pawn.GetActorLocation());
	FBSAaaScreenBox Hero;
	const bool bHero = FBSAaaScreenBox::Of(View, Feet, Occlusion.HeroHeightCm, Occlusion.HeroWidthCm, TanHalf, Hero);
	// Un plan de cinéma cadre les corps lui-même
	const UBSEndStage* End = GetWorld()->GetSubsystem<UBSEndStage>();
	const bool bPlay = !(End && End->IsFilming());
	// Le modèle déborde de la capsule : pattes, épaules, plaques
	constexpr float Wider = 1.25f;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Enemy = *It;
		float Want = 0.f;
		if (bHero && !Enemy->IsDead() && Enemy->GetPhase() != EBSEnemyPhase::Spawn)
		{
			const FVector At = Enemy->GetActorLocation();
			const float Half = Enemy->GetSimpleCollisionHalfHeight(), Radius = Enemy->GetSimpleCollisionRadius();
			FBSAaaScreenBox Box;
			const bool bSeen = FBSAaaScreenBox::Of(View, At - FVector(0, 0, Half), Half * 2.f, Radius * 2.f, TanHalf, Box);
			Want = bSeen ? Occlusion.EnemyTarget(View.Depth(At), HeroDepth, Hero.CoveredBy(Box), Enemy->IsWindingUp()) : 0.f;
			if (bPlay && Occlusion.Blocks(View.At, Feet, At - FVector(0, 0, Half), Half * 2.f, Radius * Wider)) { Want = FMath::Max(Want, FBSAaaOcclusion::BlockTarget(Enemy->IsWindingUp())); }
		}
		StepVeil(*Enemy, Want, Enemy->IsDead(), Dt);
	}
	// Un boss ne s'ouvre que là où il couvre le héros : effacé en entier, le géant disparaissait au corps à corps, et son exécution avec lui
	constexpr float HoleWider = 1.5f;
	// La coupe passe juste derrière le héros : casque penché et cape compris, rien ne reste posé sur lui ; ce qu'il frappe est bien plus loin
	constexpr float HoleBehindCm = 20.f;
	float ShownDepth = HeroDepth;
	FBSAaaHole Hole = bHero ? FBSAaaHole::Around(Hero, TanHalf, HoleWider) : FBSAaaHole();
	// Le bond de l'exécution déplace son image, pas sa capsule : le trou suit le corps que l'on voit
	const ACharacter* Leaper = Cast<ACharacter>(&Pawn);
	if (const USkeletalMeshComponent* Body = Leaper ? Leaper->GetMesh() : nullptr)
	{
		ShownDepth = FMath::Max(ShownDepth, View.Depth(FVector(Body->GetComponentLocation().X, Body->GetComponentLocation().Y, Body->GetComponentLocation().Z + Occlusion.HeroHeightCm * 0.5)));
		FBSAaaScreenBox Seen;
		const FVector Low = Body->Bounds.Origin - FVector(0, 0, Occlusion.HeroHeightCm * 0.5);
		if (FBSAaaScreenBox::Of(View, Low, Occlusion.HeroHeightCm, Occlusion.HeroWidthCm, TanHalf, Seen)) { Hole = FBSAaaHole::Around(Seen, TanHalf, HoleWider); }
	}
	Hole.Depth = ShownDepth + HoleBehindCm;
	for (TActorIterator<ABSBossBase> It(GetWorld()); It; ++It)
	{
		ABSBossBase* Boss = *It;
		const float Half = Boss->GetSimpleCollisionHalfHeight();
		const bool bBlocks = bHero && bPlay && !Boss->IsDead() && Occlusion.Blocks(View.At, Feet, Boss->GetActorLocation() - FVector(0, 0, Half), Half * 2.f, Boss->GetSimpleCollisionRadius() * Wider);
		// À genoux, ses bras débordent largement de sa capsule : le trou se tient prêt tant qu'une part de lui peut passer devant
		const bool bKneels = bHero && bPlay && !Boss->IsDead() && Boss->GetBossState() == EBSBossState::Stunned && View.Depth(Boss->GetActorLocation()) - 2.5f * Boss->GetSimpleCollisionRadius() < HeroDepth;
		// Le trou est franc : à moitié ouvert, sa trame se posait sur le héros comme un grillage
		StepVeil(*Boss, bBlocks || bKneels ? 1.f : 0.f, Boss->IsDead(), Dt, Hole);
	}
	// Blocs du Recycleur : hauts comme le héros, ils restent solides mais laissent voir le combat
	for (TActorIterator<ABSRecycleurCube> It(GetWorld()); It; ++It)
	{
		ABSRecycleurCube* Cube = *It;
		const FVector At = Cube->GetActorLocation();
		const float Half = Cube->GetHalfSizeCm();
		float Want = 0.f;
		if (bPlay && !Cube->IsBroken())
		{
			Want = FBSAaaOcclusion::BlockNear(View.At, At, Half);
			if (bHero && Occlusion.Blocks(View.At, Feet, At - FVector(0, 0, Half), Half * 2.f, Half * Wider)) { Want = FMath::Max(Want, FBSAaaOcclusion::BlockTarget(true)); }
		}
		StepVeil(*Cube, Want, Cube->IsBroken(), Dt);
	}
	for (int32 I = Veils.Num() - 1; I >= 0; --I)
	{
		if (!Veils[I].Foe.IsValid() || Veils[I].Now < BSAaaLookDetail::Opaque)
		{
			Restore(Veils[I]);
			Veils.RemoveAt(I);
		}
	}
}
