#include "PvP/BSPvpLobbyStage.h"

#include "Arena/BSArenaLayout.h"
#include "BestSlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroLensComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "PvP/BSPvpArenaActor.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "PvP/BSPvpLobby.h"
#include "PvP/BSPvpMatchConfig.h"

namespace BSPvpLobbyStageImpl
{
	/** Les modèles arrivent après la naissance du corps : les silhouettes sont revues à ce rythme (s). */
	constexpr float ShadeEveryS = 0.1f;
	/** Part de blanc dans la lumière d'appoint d'un héros. */
	constexpr float FocusWhite = 0.45f;
	constexpr float RimPower = 3.f;
}

ABSPvpLobbyStage::ABSPvpLobbyStage()
{
	PrimaryActorTick.bCanEverTick = true;
	Center = CreateDefaultSubobject<USceneComponent>(TEXT("Center"));
	Center->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Center);
}

ABSPvpLobbyStage::~ABSPvpLobbyStage() = default;

USpotLightComponent* ABSPvpLobbyStage::AddSpot(AActor& Holder, const FVector& Origin, const FBSPvpLobbySpot& Spot, const FLinearColor& Color, bool bShadows)
{
	USpotLightComponent* Lamp = NewObject<USpotLightComponent>(&Holder);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Holder.GetRootComponent());
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(0.f);
	Lamp->SetLightColor(Color, true);
	Lamp->SetAttenuationRadius(Spot.RangeM * 100.f);
	Lamp->SetOuterConeAngle(Spot.HalfAngleDeg);
	Lamp->SetInnerConeAngle(Spot.HalfAngleDeg * 0.5f);
	Lamp->SetCastShadows(bShadows);
	Lamp->SetSourceRadius(10.f);
	Lamp->RegisterComponent();
	Lamp->SetWorldLocationAndRotation(Origin + Spot.From, (Spot.To - Spot.From).Rotation());
	return Lamp;
}

void ABSPvpLobbyStage::Build(ABSPvpArena* InArena, bool bMotion)
{
	UWorld* World = GetWorld();
	if (!World || !InArena || !InArena->HasPlan())
	{
		return;
	}
	Arena = InArena;
	TArray<FString> Errors;
	const FString Dir = UBSGameDataSubsystem::ResolveDataDirectory();
	const auto From = [&Dir, &Errors](const TCHAR* File) { return FBSPvpJsonNumbers::FromFile(FPaths::Combine(Dir, File), Errors); };
	const FBSPvpMatchConfig Match = BSPvpMatchConfig::Load(From(TEXT("pvp.json")), From(TEXT("arena_waves.json")), From(TEXT("enemies.json")));
	Show = MakeUnique<FBSPvpLobbyShow>(FBSPvpLobbyShowConfig::Load(From(TEXT("hud.json"))));
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Décor du salon : %s"), *Error); }
	Show->SetMotion(bMotion);
	// Bleu et rouge comme les panneaux de cet écran (V-18) ; acier et ambre ne valent qu'en partie
	const FBSPvpLobbyConfig Panels = FBSPvpLobbyConfig::Load(From(TEXT("hud.json")));
	const auto Lit = [](const FBSMenuColor& C) { return FLinearColor::FromSRGBColor(FColor(static_cast<uint8>(C.R * 255.f), static_cast<uint8>(C.G * 255.f), static_cast<uint8>(C.B * 255.f))); };
	Ally = Lit(Panels.Mine);
	Enemy = Lit(Panels.Theirs);
	Shadow = ABSPvpEffects::Tint(Show->Cfg.Silhouette);
	CdPerEnergy = ABSPvpEffects::CandelasPerEnergy();

	const FVector Middle = GetActorLocation();
	ABSPvpEffects* Brush = ABSPvpEffects::Ensure(*World);
	Effects = Brush;
	InArena->SetViewer(EBSPvpTeam::Rouge);
	InArena->SetBreaches(false, false);
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 I = 0; I < 2; ++I)
	{
		ABSPvpFanal* Tower = World->SpawnActor<ABSPvpFanal>(ABSPvpFanal::StaticClass(), FTransform(Middle), Params);
		if (!Tower)
		{
			continue;
		}
		Tower->Raise(BSPvpTeams::At(I), InArena->GetPlan(), Match.FanalLook);
		Tower->SetState(1.f, 0.f);
		Fanals[I] = Tower;
		const FVector Lantern = Tower->GetActorLocation();
		UPointLightComponent* Lamp = ABSPvpEffects::AddLamp(*this, I == 0 ? Ally : Enemy, Show->Cfg.FanalRangeM, true);
		Lamp->SetWorldLocation(Lantern + FVector(0.f, 0.f, Show->Cfg.FanalLightH * 100.f));
		FanalLamps[I] = Lamp;
		if (I == 1 && Brush)
		{
			// De si loin, la flamme seule du Fanal adverse ne se lirait pas : halo suspendu, jamais au sol
			const FVector Halo = Lantern + FVector(0.f, 0.f, Show->Cfg.HaloH * 100.f);
			Brush->SetLayer(this, [Halo, Radius = Show->Cfg.HaloM * 50.f, Alpha = Show->Cfg.HaloAlpha, Color = Enemy](const FVector& Eye, float,
				FBSVfxMesh&, FBSVfxMesh& Glow, FBSVfxMesh&) { BSPvpShapes::Soft(Glow, Eye, Halo, Radius, Color, Alpha); });
		}
	}
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		const bool bMine = FBSPvpLobbyShow::IsMine(Slot);
		FocusLamps[Slot - 1] = AddSpot(*this, Middle, Show->FocusSpot(Slot), FMath::Lerp(bMine ? Ally : Enemy, FLinearColor::White, BSPvpLobbyStageImpl::FocusWhite), true);
		if (bMine) { AddSpot(*this, Middle, Show->RimSpot(Slot), Enemy, false)->SetIntensity(Show->Cfg.RimLight * CdPerEnergy); }
	}
	ACameraActor* Lens = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Middle), Params);
	Camera = Lens;
	if (Lens)
	{
		Lens->GetCameraComponent()->SetConstraintAspectRatio(false);
		PlaceCamera();
		if (APlayerController* Player = World->GetFirstPlayerController()) { Player->SetViewTarget(Lens); }
	}
}

void ABSPvpLobbyStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (FPose& Pose : Poses)
	{
		if (ACharacter* Body = Pose.Body.Get()) { Body->Destroy(); }
	}
	for (const TWeakObjectPtr<ABSPvpFanal>& Weak : Fanals)
	{
		if (ABSPvpFanal* Tower = Weak.Get()) { Tower->Destroy(); }
	}
	if (ACameraActor* Lens = Camera.Get()) { Lens->Destroy(); }
	if (ABSPvpArena* Court = Arena.Get()) { Court->SetBreaches(false, false); }
	Super::EndPlay(EndPlayReason);
}

ACharacter* ABSPvpLobbyStage::PoseHero(AActor& Holder, const FString& HeroId, const FVector& Feet, const FVector& Facing)
{
	UClass* Class = BSPvpHeroes::ClassFor(HeroId);
	if (!Class)
	{
		return nullptr;
	}
	const float Half = CastChecked<ACharacter>(Class->GetDefaultObject())->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	FActorSpawnParameters Params;
	Params.Owner = &Holder;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* Body = Holder.GetWorld()->SpawnActor<ACharacter>(Class, Feet + FVector(0.f, 0.f, Half), Facing.Rotation(), Params);
	if (Body)
	{
		Body->GetCharacterMovement()->DisableMovement();
		if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Body)) { Rig->SetInputLocked(true); }
	}
	return Body;
}

void ABSPvpLobbyStage::ShowHero(int32 Slot, const FString& HeroId)
{
	FPose& Pose = Poses[Slot - 1];
	if (Pose.HeroId == HeroId)
	{
		return;
	}
	const bool bFirst = Pose.HeroId.IsEmpty();
	if (ACharacter* Old = Pose.Body.Get()) { Old->Destroy(); }
	Pose = FPose();
	Pose.HeroId = HeroId;
	ACharacter* Body = PoseHero(*this, HeroId, GetActorLocation() + Show->Feet(Slot), Show->Facing(Slot));
	if (!Body)
	{
		return;
	}
	Pose.Body = Body;
	if (!bFirst) { Show->NoteSwap(Slot); }
}

void ABSPvpLobbyStage::Darken(FPose& Pose, int32 Slot)
{
	const ACharacter* Body = Pose.Body.Get();
	if (!Body)
	{
		return;
	}
	TArray<UMeshComponent*> Meshes;
	Body->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		for (int32 I = 0; I < Mesh->GetNumMaterials(); ++I)
		{
			UMaterialInterface* Now = Mesh->GetMaterial(I);
			if (!Now || Pose.Shades.ContainsByPredicate([Mesh, I, Now](const FShade& S) { return S.Mesh.Get() == Mesh && S.Index == I && S.Dark.Get() == Now; }))
			{
				continue;
			}
			// Une matière dynamique ne peut pas être parente : on repart de la sienne
			UMaterialInstanceDynamic* Live = Cast<UMaterialInstanceDynamic>(Now);
			UMaterialInstanceDynamic* Dark = UMaterialInstanceDynamic::Create(Live ? Live->Parent.Get() : Now, this);
			if (!Dark)
			{
				continue;
			}
			if (Live) { Dark->K2_CopyMaterialInstanceParameters(Live); }
			Dark->SetVectorParameterValue(TEXT("Tint"), Shadow);
			Dark->SetScalarParameterValue(TEXT("Glow"), 0.f);
			Dark->SetScalarParameterValue(TEXT("RoughnessMin"), 1.f);
			Dark->SetScalarParameterValue(TEXT("MetallicScale"), 0.f);
			Dark->SetScalarParameterValue(TEXT("Rim"), Show->Cfg.SilhouetteRim);
			Dark->SetScalarParameterValue(TEXT("RimAlbedo"), 0.f);
			Dark->SetScalarParameterValue(TEXT("RimPower"), BSPvpLobbyStageImpl::RimPower);
			Dark->SetVectorParameterValue(TEXT("RimColor"), FBSPvpLobbyShow::IsMine(Slot) ? Ally : Enemy);
			Mesh->SetMaterial(I, Dark);
			Held.Add(Now);
			Held.Add(Dark);
			Pose.Shades.Add(FShade{Mesh, I, Now, Dark});
		}
	}
}

void ABSPvpLobbyStage::Reveal(FPose& Pose)
{
	// À rebours : une case assombrie deux fois retrouve sa toute première matière
	for (int32 I = Pose.Shades.Num() - 1; I >= 0; --I)
	{
		const FShade& S = Pose.Shades[I];
		UMeshComponent* Mesh = S.Mesh.Get();
		if (Mesh && S.Before.IsValid() && Mesh->GetMaterial(S.Index) == S.Dark.Get()) { Mesh->SetMaterial(S.Index, S.Before.Get()); }
	}
	Pose.Shades.Reset();
}

void ABSPvpLobbyStage::Follow(const FBSPvpLobby& Lobby)
{
	if (!Show)
	{
		return;
	}
	Charge = Lobby.GetHold();
	Focused = Lobby.FocusedSlot();
	for (const FBSPvpSeat& Seat : Lobby.Seats())
	{
		if (Seat.Slot < 1 || Seat.Slot > 4)
		{
			continue;
		}
		ShowHero(Seat.Slot, Seat.HeroId);
		FPose& Pose = Poses[Seat.Slot - 1];
		const bool bHide = Lobby.IsHidden(Seat.Slot);
		if (Pose.bHidden == bHide) { continue; }
		Pose.bHidden = bHide;
		if (bHide) { Darken(Pose, Seat.Slot); }
		else { Reveal(Pose); }
	}
	if (Lobby.IsIgniting() && !Show->IsIgnited())
	{
		Show->Ignite();
		if (ABSPvpArena* Court = Arena.Get()) { Court->SetBreaches(true, false); }
	}
}

void ABSPvpLobbyStage::PlaceCamera()
{
	ACameraActor* Lens = Camera.Get();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Lens)
	{
		return;
	}
	const FBSPvpLobbyShow::FView View = Show->View();
	Lens->SetActorLocationAndRotation(GetActorLocation() + View.Eye, View.Forward.Rotation());
	Lens->GetCameraComponent()->SetFieldOfView(UBSHeroLensComponent::HorizontalFov(View.VerticalFovDeg, UBSHeroLensComponent::ScreenAspect(Player)));
}

void ABSPvpLobbyStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Show)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	Show->Update(Dt, Charge, Focused);
	PlaceCamera();
	if (const ABSPvpEffects* Brush = Effects.Get())
	{
		for (int32 I = 0; I < 2; ++I)
		{
			if (FanalLamps[I]) { Brush->Glow(FanalLamps[I], Show->FanalEnergy(I == 0)); }
		}
	}
	ShadeWait -= Dt;
	const bool bShade = ShadeWait <= 0.f;
	if (bShade) { ShadeWait = BSPvpLobbyStageImpl::ShadeEveryS; }
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		FocusLamps[Slot - 1]->SetIntensity(Show->FocusEnergy(Slot) * CdPerEnergy);
		FPose& Pose = Poses[Slot - 1];
		if (ACharacter* Body = Pose.Body.Get()) { Body->SetActorScale3D(FVector(Show->Scale(Slot))); }
		if (bShade && Pose.bHidden) { Darken(Pose, Slot); }
	}
}
