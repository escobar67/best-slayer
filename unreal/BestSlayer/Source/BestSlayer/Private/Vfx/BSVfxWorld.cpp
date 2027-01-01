#include "Vfx/BSVfxWorld.h"

#include "Audio/BSAudioSubsystem.h"

#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Enemies/BSEnemyBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Core/BSSettingsSubsystem.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSBuildFormComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetBossStrikes.h"
#include "Presentation/BSModelPresenter.h"
#include "Misc/Paths.h"
#include "Presentation/BSPresentationData.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSAaaZoneDecal.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxRecipes.h"

namespace BSVfxActor
{
	const TCHAR* const GlowPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxGlow.M_VfxGlow");
	const TCHAR* const MarkPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxMark.M_VfxMark");
	const TCHAR* const GlowFallback = TEXT("/Game/BestSlayer/Materials/Play/M_CombatFx.M_CombatFx");
	const TCHAR* const DustPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxDust.M_VfxDust");
	const TCHAR* const SlabPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxSlab.M_VfxSlab");
	const TCHAR* const SolidPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxSolid.M_VfxSolid");
	const TCHAR* const CraterPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxCrater.M_VfxCrater");

	// Plages de clés : traînes et zones ne se marchent jamais dessus
	constexpr int32 SealZone = 5000;
	constexpr int32 FurnaceZone = 5100;
	constexpr int32 AnchorKey = FBSDemainFx::AnchorKey; // puis TrailKey (5300) pour ses traînes
	constexpr int32 CrescentKey = 6000;
	constexpr int32 RempartKey = 7000;
	constexpr int32 FistKey = 7100;
	constexpr int32 BoltKey = 10000;
	/** Premier palier de sommets d'une couche. */
	constexpr int32 TierFloor = 6144;
	constexpr double CmPerMeter = 100.0;

	/** Clé de la zone posée par un acteur, hors des plages ci-dessus. */
	int32 ActorZone(const AActor* Source)
	{
		return 1000000 + static_cast<int32>(Source->GetUniqueID() % 100000000u);
	}

	float BodyRadius(const AActor* Actor)
	{
		const ACharacter* Ch = Cast<ACharacter>(Actor);
		return Ch && Ch->GetCapsuleComponent() ? Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() : 40.f;
	}
}

ABSVfxWorld::ABSVfxWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : les traits lui font face
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	GlowMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Glow"));
	DustMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Dust"));
	SolidMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Solid"));
	MarkMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Marks"));
	SlabMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Slabs"));
	UProceduralMeshComponent* const Surfaces[] = { GlowMesh.Get(), DustMesh.Get(), SolidMesh.Get(), MarkMesh.Get(), SlabMesh.Get() };
	for (UProceduralMeshComponent* Surface : Surfaces)
	{
		Surface->SetupAttachment(RootComponent);
		Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Surface->SetCastShadow(false);
		Surface->SetCanEverAffectNavigation(false);
		Surface->bUseAsyncCooking = true;
	}
	DustMesh->SetTranslucentSortPriority(3);
	GlowMesh->SetTranslucentSortPriority(5);
	MarkMesh->SetTranslucentSortPriority(8);
}

ABSVfxWorld* ABSVfxWorld::Find(const UObject* Context)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ABSVfxWorld> It(World); It; ++It)
	{
		if (It->bCompanion) { continue; }
		return It->bReady ? *It : nullptr;
	}
	return nullptr;
}

ABSVfxWorld* ABSVfxWorld::Ensure(UWorld& InWorld)
{
	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<ABSVfxWorld> It(&InWorld); It; ++It)
	{
		if (It->bCompanion) { continue; }
		return It->bReady ? *It : nullptr; // il existe : jamais deux
	}
	InWorld.SpawnActor<ABSVfxWorld>();
	return Find(&InWorld);
}

ABSVfxWorld* ABSVfxWorld::FindFor(const AActor& Body)
{
	for (TActorIterator<ABSVfxWorld> It(Body.GetWorld()); It; ++It)
	{
		if (It->bCompanion && It->bReady && It->CompanionOf.Get() == &Body) { return *It; }
	}
	return Find(&Body);
}

void ABSVfxWorld::Accompany(UWorld& InWorld, APawn& Body, float Share)
{
	ABSVfxWorld* Main = Find(&InWorld);
	if (!Main || Main->Follows(&Body))
	{
		return;
	}
	ABSVfxWorld* Extra = InWorld.SpawnActorDeferred<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);
	if (Extra)
	{
		Extra->bCompanion = true;
		Extra->CompanionOf = &Body;
		Extra->CompanionShare = FMath::Clamp(Share, 0.f, 1.f);
		Extra->Leader = Main;
		Extra->FinishSpawning(FTransform::Identity);
	}
}

void ABSVfxWorld::Play(const FVector& At, float DurationS, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Emit, int32 Priority)
{
	const FVector Ground = FloorUnder(At);
	if (Begin(At, static_cast<float>(Ground.Z), Priority, DurationS))
	{
		Emit(Sim, Config);
	}
}

void ABSVfxWorld::PlayHit(const FVector& At, bool bHeavy, bool bArea, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Emit)
{
	FBSVfxReadability& Shared = Leader.IsValid() ? Leader->Readability : Readability;
	if (Open(At, static_cast<float>(FloorUnder(At).Z), Shared.RegisterHit(GetWorld()->GetTimeSeconds(), bHeavy, bArea)))
	{
		Emit(Sim, Config);
	}
}

void ABSVfxWorld::Sustain(float GroundZ, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Feed)
{
	Sim.Density = 1.f;
	Sim.OpenFlash(GetWorld()->GetTimeSeconds());
	Sim.FloorZ = GroundZ;
	Feed(Sim, Config);
}

void ABSVfxWorld::SetOverlay(FName Key, FOverlay Draw)
{
	if (Draw)
	{
		Overlays.Add(Key, MoveTemp(Draw));
	}
	else
	{
		Overlays.Remove(Key);
	}
}

UMaterialInstanceDynamic* ABSVfxWorld::Dress(UProceduralMeshComponent* Mesh, const TCHAR* Path, const TCHAR* Fallback)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Material)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets : matériau %s absent (unreal/tools/setup_vfx_materials.py)"), Path);
		Material = Fallback ? LoadObject<UMaterialInterface>(nullptr, Fallback) : nullptr;
	}
	if (!Material)
	{
		Mesh->SetHiddenInGame(true); // pas de damier par défaut à l'écran
		return nullptr;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Material, this);
	Mid->SetScalarParameterValue(TEXT("Gain"), Config.Gain);
	Mesh->SetMaterial(0, Mid);
	return Mid;
}

void ABSVfxWorld::LoadConfig(TArray<FString>& OutErrors)
{
	ShownMode = static_cast<EBSColorblindMode>(FMath::Clamp(UBSSettingsSubsystem::Current().Colorblind, 0, 3));
	BSVfxDanger::Set(Palette, ShownMode);
	FBSVfxConfig Fresh;
	Fresh.Load(Sources, OutErrors, &Palette, ShownMode);
	if (bCompanion)
	{
		Fresh.Budget.Lights = FMath::Min(Fresh.Budget.Lights, CompanionLights);
		Fresh.Budget.Craters = 0;
	}
	Config = MoveTemp(Fresh);
}

void ABSVfxWorld::FollowColorMode()
{
	if (static_cast<int32>(ShownMode) == FMath::Clamp(UBSSettingsSubsystem::Current().Colorblind, 0, 3))
	{
		return;
	}
	const FBSVfxZoneKind Fire = Config.Fire, Lightning = Config.Lightning, Acid = Config.Acid;
	TArray<FString> Known; // déjà dites au journal à l'ouverture
	LoadConfig(Known);
	Sim.Repaint(Fire, Config.Fire);
	Sim.Repaint(Lightning, Config.Lightning);
	Sim.Repaint(Acid, Config.Acid);
}

void ABSVfxWorld::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	SetActorTransform(FTransform::Identity); // les sommets sont en coordonnées du monde

	FBSVfxSources& Src = Sources;
	TArray<FString> LoadErrors;
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Src.Feedback, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("heroes/fantassin.json"), Src.Fantassin, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("heroes/severe.json"), Src.Severe, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("heroes/demain_9.json"), Src.Demain9, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("heroes/breche.json"), Src.Breche, LoadErrors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/vfx.json")), Src.Vfx, LoadErrors);
	BSVfxDanger::ReadPalette(Src.Feedback, Palette, LoadErrors);
	LoadConfig(LoadErrors);
	Readability.Load(Src.Feedback, LoadErrors);
	FlashGate.Load(Src.Feedback, LoadErrors);
	for (const FString& Error : LoadErrors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets : %s"), *Error);
	}
	Sim.Budget = Config.Budget;
	// Les gestes d'un allié sont de l'ambiance pour moi : ils s'effacent près d'un danger. Un adversaire (part entière) garde tout
	if (bCompanion && CompanionShare < 1.f) { Sim.NowTier = EBSVfxTier::Ambient; }
	// Une seule limite de flashs pour l'écran, quel que soit le nombre de héros
	Sim.FlashGate = Leader.IsValid() ? &Leader->FlashGate : &FlashGate;

	bFireShown = Dress(GlowMesh, BSVfxActor::GlowPath, BSVfxActor::GlowFallback) != nullptr;
	Dress(DustMesh, BSVfxActor::DustPath, nullptr);
	if (Dress(SolidMesh, BSVfxActor::SolidPath, nullptr)) { GlowBuffer.Metal = &SolidBuffer; }
	if (UMaterialInstanceDynamic* Slab = Dress(SlabMesh, BSVfxActor::SlabPath, nullptr))
	{
		Slab->SetScalarParameterValue(TEXT("Gain"), Config.SlabGain);
		GlowBuffer.Stone = &SlabBuffer;
	}
	// Matière absente : les dalles passent dans la lumière (Glow.Stone reste nul). Un danger se voit toujours.
	Dress(MarkMesh, BSVfxActor::MarkPath, BSVfxActor::GlowFallback);

	for (int32 I = 0; I < Config.Budget.Lights; ++I)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetUsingAbsoluteLocation(true);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetCastShadows(false);
		Lamp->SetLightingChannels(true, true, false);
		BSSoftLamp::Dress(*Lamp, 400.f);
		Lamp->SetVisibility(false);
		Lamp->RegisterComponent();
		Lamps.Add(Lamp);
	}
	if (UMaterialInterface* CraterMaterial = LoadObject<UMaterialInterface>(nullptr, BSVfxActor::CraterPath))
	{
		for (int32 I = 0; I < Config.Budget.Craters; ++I)
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(CraterMaterial, this);
			UDecalComponent* Decal = NewObject<UDecalComponent>(this);
			Decal->SetUsingAbsoluteLocation(true);
			Decal->SetUsingAbsoluteRotation(true);
			Decal->SetupAttachment(RootComponent);
			Decal->SetFadeScreenSize(0.f);
			Decal->SetDecalMaterial(Mid);
			Decal->SetVisibility(false);
			Decal->RegisterComponent();
			CraterDecals.Add(Decal);
			CraterMaterials.Add(Mid);
			CraterIds.Add(0);
		}
	}

	if (bCompanion)
	{
		bReady = true;
		BindHero();
		return;
	}
	SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ABSVfxWorld::WatchSpawn));
	for (TActorIterator<ABSEnemyProjectile> It(GetWorld()); It; ++It)
	{
		WatchSpawn(*It);
	}
	// Zones au sol des Élites : le délégué couvre tous les mondes, Find() ne répond que pour celui de la zone
	EliteZoneHandle = ABSEliteZone::OnAnyZone().AddWeakLambda(this, [this](ABSEliteZone* Zone, EBSEliteZoneMoment Moment)
	{
		if (!IsValid(Zone) || Zone->GetWorld() != GetWorld())
		{
			return;
		}
		const FBSEliteZoneSpec& Spec = Zone->GetSpec();
		const FName Damage(*Spec.DamageType);
		switch (Moment)
		{
		case EBSEliteZoneMoment::Warned:
			ZoneWarn(Zone, Damage, Zone->GetActorLocation(), Zone->GetRadiusCm(), static_cast<float>(Spec.Warn));
			break;
		case EBSEliteZoneMoment::Struck:
			ZoneStrike(Zone, Damage, Zone->GetActorLocation(), Zone->GetRadiusCm(), !Spec.IsBurst());
			break;
		case EBSEliteZoneMoment::Ended:
			ZoneEnd(Zone);
			break;
		}
	});
	bReady = true;
	BindHero();
	ABSAaaWorld::Attach(*this);
}

void ABSVfxWorld::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bReady = false;
	UnbindHero();
	for (TActorIterator<ABSVfxWorld> It(GetWorld()); It; ++It)
	{
		if (It->Leader.Get() == this) { It->Sim.FlashGate = &It->FlashGate; } // la mienne disparaît avec moi
	}
	ABSEliteZone::OnAnyZone().Remove(EliteZoneHandle);
	if (GetWorld())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Sim.Clear();
	Orbs.Reset();
	Overlays.Reset();
	Super::EndPlay(EndPlayReason);
}

// --- Abonnements ---------------------------------------------------------------------------------------------------

void ABSVfxWorld::BindHero()
{
	APlayerController* PC = bCompanion ? nullptr : GetWorld()->GetFirstPlayerController();
	APawn* Pawn = bCompanion ? CompanionOf.Get() : PC ? ToRawPtr(PC->GetPawn()) : nullptr;
	if (!Pawn || HeroPawn.Get() == Pawn)
	{
		BindStaging();
		return;
	}
	UnbindHero();
	HeroPawn = Pawn;
	BindStaging();
	if (UBSHeroCombatComponent* Combat = Pawn->FindComponentByClass<UBSHeroCombatComponent>())
	{
		Fantassin = Combat;
		FantassinHandle = Combat->OnCombatEvent.AddUObject(this, &ABSVfxWorld::OnFantassin);
		FantassinKitHandle = Combat->OnFantassinEvent.AddUObject(this, &ABSVfxWorld::OnFantassinKit);
	}
	if (UBSSevereKitComponent* SevereKit = Pawn->FindComponentByClass<UBSSevereKitComponent>())
	{
		Severe = SevereKit;
		SevereKit->OnSevereEventBP.AddUniqueDynamic(this, &ABSVfxWorld::OnSevere);
	}
	if (UBSDemain9KitComponent* DemainKit = Pawn->FindComponentByClass<UBSDemain9KitComponent>())
	{
		Demain = DemainKit;
		DemainFx.Reset();
		DemainKit->OnDemain9EventBP.AddUniqueDynamic(this, &ABSVfxWorld::OnDemain);
		DemainKit->OnDemain9HitBP.AddUniqueDynamic(this, &ABSVfxWorld::OnDemainHit);
	}
	if (UBSBrecheComponent* BrecheKit = Pawn->FindComponentByClass<UBSBrecheComponent>())
	{
		Breche = BrecheKit;
		BrecheHandle = BrecheKit->OnBrecheEvent.AddUObject(this, &ABSVfxWorld::OnBreche);
	}
}

void ABSVfxWorld::BindStaging()
{
	// Posé sur le héros après son apparition : cherché tant qu'il manque
	UBSHeroEntranceComponent* Show = !Staging.IsValid() && HeroPawn.IsValid() ? HeroPawn->FindComponentByClass<UBSHeroEntranceComponent>() : nullptr;
	if (Show)
	{
		Staging = Show;
		StagingHandle = Show->OnFx.AddUObject(this, &ABSVfxWorld::OnHeroStage);
	}
}

void ABSVfxWorld::OnHeroStage(const FBSHeroStageFx& Fx)
{
	BSVfxRecipes::HeroStage(Sim, Config, Fx.Kind.ToString(), FloorUnder(Fx.Location + FVector(0, 0, 50)), Fx.Forward, Fx.Color, Fx.bFull);
}

void ABSVfxWorld::UnbindHero()
{
	if (UBSHeroEntranceComponent* Show = Staging.Get()) { Show->OnFx.Remove(StagingHandle); }
	Staging.Reset();
	if (UBSHeroCombatComponent* Combat = Fantassin.Get())
	{
		Combat->OnCombatEvent.Remove(FantassinHandle);
		Combat->OnFantassinEvent.Remove(FantassinKitHandle);
	}
	if (UBSSevereKitComponent* SevereKit = Severe.Get())
	{
		SevereKit->OnSevereEventBP.RemoveDynamic(this, &ABSVfxWorld::OnSevere);
	}
	if (UBSDemain9KitComponent* DemainKit = Demain.Get())
	{
		DemainKit->OnDemain9EventBP.RemoveDynamic(this, &ABSVfxWorld::OnDemain);
		DemainKit->OnDemain9HitBP.RemoveDynamic(this, &ABSVfxWorld::OnDemainHit);
	}
	if (UBSBrecheComponent* BrecheKit = Breche.Get())
	{
		BrecheKit->OnBrecheEvent.Remove(BrecheHandle);
	}
	// Ce qui dure appartenait à l'ancien héros
	StormBlades = 0;
	bChargeFull = false;
	FVector Unused = FVector::ZeroVector;
	Sim.StopZone(BSVfxActor::SealZone);
	Sim.ClearAnchor(BSVfxActor::AnchorKey, Unused);
	Fantassin.Reset();
	Severe.Reset();
	Demain.Reset();
	Breche.Reset();
	HeroPawn.Reset();
}

void ABSVfxWorld::WatchSpawn(AActor* Spawned)
{
	if (ABSEnemyProjectile* Shot = Cast<ABSEnemyProjectile>(Spawned))
	{
		FOrb O;
		O.Actor = Shot;
		O.At = Shot->GetActorLocation();
		O.Dir = Shot->GetDirection();
		O.Key = NextOrbKey++;
		Orbs.Add(O);
	}
}

// --- Outils --------------------------------------------------------------------------------------------------------

void ABSVfxWorld::Eye(FVector& OutAt) const
{
	OutAt = GetActorLocation();
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FRotator Unused;
		PC->GetPlayerViewPoint(OutAt, Unused);
	}
}

FVector ABSVfxWorld::FloorUnder(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSVfxFloor), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0, 0, 60), At - FVector(0, 0, 2500), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return At;
}

bool ABSVfxWorld::Follows(const AActor* Body) const
{
	if (!Body || HeroPawn.Get() == Body)
	{
		return Body != nullptr;
	}
	for (TActorIterator<ABSVfxWorld> It(GetWorld()); It; ++It)
	{
		if (It->bCompanion && It->bReady && It->CompanionOf.Get() == Body) { return true; }
	}
	return false;
}

float ABSVfxWorld::DemainRadius(bool bCharge) const
{
	const UBSDemain9KitComponent* Kit = Demain.Get();
	if (!Kit)
	{
		return 90.f;
	}
	const FBSDemain9Config& D9 = Kit->GetKit().GetConfig();
	return (bCharge ? D9.ChargeHitRadius : D9.DashAttackHitRadius) * BSVfxMath::CmPerM; // le kit compte en mètres
}

float ABSVfxWorld::ClearAhead(const FVector& From, const FVector& Along) const
{
	constexpr float Far = 400.f;
	constexpr float Margin = 12.f; // l'étoile reste devant la pierre
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSVfxAhead), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Along * static_cast<double>(Far), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return FMath::Max(static_cast<float>(FVector::Dist(From, Hit.ImpactPoint)) - Margin, 0.f);
	}
	return Far;
}

FVector ABSVfxWorld::HeroFeet() const
{
	const APawn* Pawn = HeroPawn.Get();
	return Pawn ? Pawn->GetActorLocation() - FVector(0, 0, Pawn->GetSimpleCollisionHalfHeight()) : FVector::ZeroVector;
}

FVector ABSVfxWorld::HeroFacing() const
{
	const APawn* Pawn = HeroPawn.Get();
	return Pawn ? BSVfxMath::Flat(Pawn->GetActorForwardVector()) : FVector(1, 0, 0);
}

bool ABSVfxWorld::BrecheFistPose(int32 Hand, FVector& Out) const
{
	const UBSBrecheComponent* Kit = Breche.Get();
	const ACharacter* Body = Kit ? Cast<ACharacter>(Kit->GetOwner()) : nullptr;
	const USkeletalMeshComponent* Skin = Body ? Body->GetMesh() : nullptr;
	const FName Bone = Hand == 0 ? FName(TEXT("mixamorig_LeftHand")) : FName(TEXT("mixamorig_RightHand"));
	if (!Skin || Skin->GetBoneIndex(Bone) == INDEX_NONE)
	{
		return false;
	}
	Out = Skin->GetBoneLocation(Bone);
	return true;
}

bool ABSVfxWorld::HeroHand(bool bLeft, FVector& Out) const
{
	const ACharacter* Body = Cast<ACharacter>(HeroPawn.Get());
	const USkeletalMeshComponent* Skin = Body ? Body->GetMesh() : nullptr;
	const FName Bone = bLeft ? FName(TEXT("mixamorig_LeftHand")) : FName(TEXT("mixamorig_RightHand"));
	if (!Skin || Skin->GetBoneIndex(Bone) == INDEX_NONE) { return false; }
	Out = Skin->GetBoneLocation(Bone);
	return true;
}

FVector ABSVfxWorld::SevereHand() const
{
	const UBSSevereKitComponent* Kit = Severe.Get();
	const ACharacter* Body = Cast<ACharacter>(HeroPawn.Get());
	const USkeletalMeshComponent* Skin = Body ? Body->GetMesh() : nullptr;
	if (Skin && Skin->GetSkeletalMeshAsset())
	{
		if (SevereHandBone.IsNone())
		{
			const FBSModelEntry* Entry = FBSPresentationData::Get().FindModel(TEXT("severe"));
			SevereHandBone = Entry && !Entry->Roster.ChargeHand.IsEmpty() ? FName(*Entry->Roster.ChargeHand) : FName(TEXT("-"));
		}
		if (Skin->GetBoneIndex(SevereHandBone) != INDEX_NONE)
		{
			return Skin->GetBoneLocation(SevereHandBone); // la main levée, où que la pose la mène
		}
	}
	return BSVfxRecipes::SevereChargeHand(Config, HeroFeet() + FVector(0, 0, Kit ? Kit->GetHoverHeightCm() : 0.f), HeroFacing());
}

float ABSVfxWorld::Count(const UObject* Context, int32 Priority, float DurationS)
{
	ABSVfxWorld* W = Find(Context);
	return W ? W->Readability.Register(Priority, W->GetWorld()->GetTimeSeconds(), DurationS) : 1.f;
}

bool ABSVfxWorld::IsCrowded(const UObject* Context)
{
	const ABSVfxWorld* W = Find(Context);
	return W && W->Readability.GetLevel() >= 2;
}

bool ABSVfxWorld::Begin(const FVector& At, float GroundZ, int32 Priority, float DurationS)
{
	FBSVfxReadability& Shared = Leader.IsValid() ? Leader->Readability : Readability;
	const float Scale = Shared.Register(bCompanion ? FMath::Max(Priority, CompanionPriority) : Priority, GetWorld()->GetTimeSeconds(), DurationS);
	return Open(At, GroundZ, Scale);
}

bool ABSVfxWorld::Open(const FVector& At, float GroundZ, float Scale)
{
	if (Scale <= 0.f)
	{
		return false;
	}
	FVector Camera;
	Eye(Camera);
	const bool bFar = FVector::Dist(Camera, At) > static_cast<double>(Config.FarM) * BSVfxActor::CmPerMeter;
	Sim.Density = Scale * (bFar ? 0.5f : 1.f);
	Sim.OpenFlash(GetWorld()->GetTimeSeconds());
	Sim.FloorZ = GroundZ;
	return true;
}

void ABSVfxWorld::Felt(const FVector& At, float Trauma, float KickM, bool bBossFloor)
{
	if (Trauma > 0.f && HeroPawn.IsValid() && !bCompanion)
	{
		(bBossFloor ? OnBossFeltShake : OnFeltShake).Broadcast(Trauma, BSVfxMath::Flat(HeroPawn->GetActorLocation() - At), KickM);
	}
}

// --- Boss et ennemis -----------------------------------------------------------------------------------------------

void ABSVfxWorld::BossFeel(const ABSBossBase* Boss, FName Feel, const FVector& At)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::Feel, Feel, At}); // coop : l'invité rejoue ce coup
	// Ressenti du choc (`boss_impact_fx.gd > _feel`) : son de l'attaque, sinon celui de la signature ("" = silence voulu),
	// puis secousse et recul du héros selon la distance
	ABSVfxWorld* W = Boss ? Find(Boss) : nullptr;
	if (!W)
	{
		return;
	}
	const FString Id = Boss->BossId.ToString();
	const FBSVfxBossAttack* Attack = W->Config.AttackOf(Id, Feel.ToString());
	UBSAudioSubsystem::BossSound(Boss, Id, W->Config.SoundFor(Id, Feel.ToString()), At);
	if (Attack && W->HeroPawn.IsValid())
	{
		const float DistM = static_cast<float>(FVector::Dist2D(W->HeroPawn->GetActorLocation(), At) / BSVfxActor::CmPerMeter);
		W->Felt(At, FBSVfxConfig::FeltTrauma(Attack->Trauma, Attack->RadiusM, DistM, W->Config.Boss.MinShare),
			FBSVfxConfig::FeltKick(Attack->KickM, Attack->RadiusM, DistM), true);
	}
}

void ABSVfxWorld::BossImpact(const ABSBossBase* Boss, FName Feel, const FVector& Center, float RadiusCm, float InnerCm)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::Impact, Feel, Center, RadiusCm, InnerCm}); // coop : l'invité rejoue ce coup
	ABSVfxWorld* W = Find(Boss);
	if (!W || RadiusCm <= 0.f)
	{
		return;
	}
	const FString Id = Boss->BossId.ToString();
	const FBSVfxBossAttack* Attack = W->Config.AttackOf(Id, Feel.ToString());
	const FVector Ground = W->FloorUnder(Center);
	if (W->Begin(Ground, static_cast<float>(Ground.Z), 1, 1.f))
	{
		const FBSVfxSignature& Look = W->Config.SignatureFor(Id, Feel.ToString());
		if (InnerCm > 0.f && InnerCm < RadiusCm)
		{
			BSVfxRecipes::BossRing(W->Sim, W->Config, Look, Ground, InnerCm, RadiusCm); // le centre est sûr : rien n'y éclate
		}
		else
		{
			BSVfxRecipes::BossDisc(W->Sim, W->Config, Look, Ground, RadiusCm, Attack && Attack->bCrater);
			ABSAaaWorld::Shock(Boss, TEXT("boss"), Ground, RadiusCm);
		}
	}
	BossFeel(Boss, Feel, Ground);
}

void ABSVfxWorld::BossSectors(const ABSBossBase* Boss, FName Feel, const FVector& Center, const TArray<FVector>& Dirs, float RadiusCm, float WidthDeg)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::Sectors, Feel, Center, RadiusCm, WidthDeg, 0.f, 0.f, Dirs}); // coop : l'invité rejoue ce coup
	ABSVfxWorld* W = Find(Boss);
	if (!W || RadiusCm <= 0.f || Dirs.Num() == 0)
	{
		return;
	}
	const FVector Ground = W->FloorUnder(Center);
	if (W->Begin(Ground, static_cast<float>(Ground.Z), 1, 1.f))
	{
		const FBSVfxSignature& Look = W->Config.SignatureFor(Boss->BossId.ToString(), Feel.ToString());
		// Le souffle d'air tient dans le quartier : rayon inscrit entre ses deux bords
		const float Heart = RadiusCm * 0.62f;
		const float Air = FMath::Min(Heart * FMath::Sin(FMath::DegreesToRadians(FMath::Min(WidthDeg, 180.f) * 0.5f)), RadiusCm - Heart);
		for (const FVector& Dir : Dirs)
		{
			BSVfxRecipes::BossSector(W->Sim, W->Config, Look, Ground, Dir, RadiusCm, WidthDeg);
			ABSAaaWorld::Shock(Boss, TEXT("boss"), Ground + Dir * Heart, Air);
		}
	}
	BossFeel(Boss, Feel, Ground);
}

void ABSVfxWorld::Shockwave(const ABSBossBase* Boss, int32 WaveId, const FVector& Center, float R0Cm, float R1Cm, float DurS, float WidthCm, float CrestCm, FName Feel)
{
	if (ABSVfxWorld* W = Find(Boss))
	{
		const FVector Ground = W->FloorUnder(Center);
		W->Begin(Ground, static_cast<float>(Ground.Z), 1, DurS);
		W->Sim.StartWave(BSVfxRecipes::MakeWave(W->Config, W->Config.SignatureFor(Boss->BossId.ToString(), Feel.ToString()), WaveId, Ground, R0Cm, R1Cm, DurS, WidthCm, CrestCm));
	}
}

void ABSVfxWorld::ShockwaveEnd(const ABSBossBase* Boss, int32 WaveId)
{
	if (ABSVfxWorld* W = Find(Boss))
	{
		W->Sim.EndWave(WaveId);
	}
}

void ABSVfxWorld::Furnace(const ABSBossBase* Boss, const TArray<FVector>& LaneDirs, float StartCm, float LengthCm, float WidthCm, float FlowS)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::Furnace, NAME_None, FVector::ZeroVector, StartCm, LengthCm, WidthCm, FlowS, LaneDirs}); // coop : l'invité rejoue ce coup
	ABSVfxWorld* W = Find(Boss);
	if (!W)
	{
		return;
	}
	FurnaceEnd(Boss); // une coulée relancée remplace la précédente
	const FVector Ground = W->FloorUnder(Boss->GetActorLocation());
	W->Begin(Ground, static_cast<float>(Ground.Z), 1, 2.f);
	for (int32 I = 0; I < LaneDirs.Num(); ++I)
	{
		BSVfxRecipes::FurnaceLane(W->Sim, W->Config, W->Config.SignatureOf(Boss->BossId.ToString()), BSVfxActor::FurnaceZone + I, Ground, LaneDirs[I],
			StartCm, LengthCm, WidthCm, FlowS);
	}
	W->FurnaceLanes = LaneDirs.Num();
}

void ABSVfxWorld::FurnaceEnd(const ABSBossBase* Boss)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::FurnaceEnd}); // coop : l'invité rejoue ce coup
	if (ABSVfxWorld* W = Find(Boss))
	{
		for (int32 I = 0; I < W->FurnaceLanes; ++I)
		{
			W->Sim.StopZone(BSVfxActor::FurnaceZone + I);
		}
		W->FurnaceLanes = 0;
	}
}

void ABSVfxWorld::RamStart(const ABSBossBase* Boss, const FVector& Direction)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::RamStart, NAME_None, FVector::ZeroVector, 0.f, 0.f, 0.f, 0.f, {Direction}}); // coop : l'invité rejoue ce coup
	if (ABSVfxWorld* W = Find(Boss))
	{
		const FVector Ground = W->FloorUnder(Boss->GetActorLocation());
		W->Begin(Ground, static_cast<float>(Ground.Z), 1, 0.8f);
		BSVfxRecipes::RamStart(W->Sim, W->Config, W->Config.SignatureOf(Boss->BossId.ToString()), Ground, Direction, BSVfxActor::BodyRadius(Boss));
	}
}

void ABSVfxWorld::RamCrash(const ABSBossBase* Boss, const FVector& WallPoint, const FVector& Normal)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::RamCrash, NAME_None, WallPoint, 0.f, 0.f, 0.f, 0.f, {Normal}}); // coop : l'invité rejoue ce coup
	if (ABSVfxWorld* W = Find(Boss))
	{
		const FVector Ground = W->FloorUnder(Boss->GetActorLocation());
		W->Begin(WallPoint, static_cast<float>(Ground.Z), 1, 1.f);
		BSVfxRecipes::WallCrash(W->Sim, W->Config, W->Config.SignatureOf(Boss->BossId.ToString()), WallPoint, Normal, static_cast<float>(Ground.Z));
		BossFeel(Boss, TEXT("ram_crash"), WallPoint);   // `contremaitre.gd > _ram_crash` : fracas du choc au mur
	}
}

void ABSVfxWorld::PressSlam(const ABSBossBase* Boss, const FVector& From, const FVector& Direction, float LengthCm, float WidthCm, FName Feel)
{
	const BSNetBossStrikes::FTell Tell(BSNetBossStrikes::FStrike{Boss, EBSNetStrike::Press, Feel, From, LengthCm, WidthCm, 0.f, 0.f, {Direction}}); // coop : l'invité rejoue ce coup
	if (ABSVfxWorld* W = Find(Boss))
	{
		const FVector Ground = W->FloorUnder(From);
		W->Begin(Ground, static_cast<float>(Ground.Z), 1, 1.f);
		BSVfxRecipes::BossRect(W->Sim, W->Config, W->Config.SignatureFor(Boss->BossId.ToString(), Feel.ToString()), Ground, Direction, LengthCm, WidthCm);
		BossFeel(Boss, Feel, Ground + Direction.GetSafeNormal2D() * LengthCm * 0.5f);   // `boss_impact_fx.gd > rect`
	}
}

void ABSVfxWorld::PetardExplode(const AActor* Petard, const FVector& At, float RadiusCm)
{
	ABSVfxWorld* W = Find(Petard);
	if (!W)
	{
		return;
	}
	const FVector Ground = W->FloorUnder(At);
	if (W->Begin(At, static_cast<float>(Ground.Z), 2, 0.8f))
	{
		BSVfxRecipes::PetardExplosion(W->Sim, W->Config, At, static_cast<float>(Ground.Z), RadiusCm);
		ABSAaaWorld::Explosion(Petard, At, RadiusCm);
	}
	if (W->HeroPawn.IsValid())
	{
		W->Felt(At, W->Config.PetardShake.At(static_cast<float>(FVector::Dist2D(W->HeroPawn->GetActorLocation(), At) / BSVfxActor::CmPerMeter)), 0.f);
	}
}

void ABSVfxWorld::BossCorpse(const UObject* Context, const FString& Sound, const FVector& At, float Power)
{
	const bool bFall = Sound == TEXT("boss_corpse_fall");
	const bool bLast = Sound == TEXT("boss_corpse_rumble");
	const bool bReward = Sound == TEXT("boss_victory");
	ABSVfxWorld* W = bFall || bLast || bReward ? Find(Context) : nullptr;
	if (!W || (bReward && !W->bCorpse))
	{
		return;
	}
	if (bReward)
	{
		W->bCorpse = false;
		if (W->Begin(W->CorpseFeet, static_cast<float>(W->CorpseFeet.Z), 1, 1.f))
		{
			BSVfxRecipes::CorpseReward(W->Sim, W->Config, W->CorpseFeet, W->CorpseScale);
		}
		return;
	}
	W->CorpseFeet = W->FloorUnder(At);
	W->bCorpse = true;
	double Near = FMath::Square(800.0);
	for (TActorIterator<ABSBossBase> It(W->GetWorld()); It; ++It)
	{
		const double Away = FVector::DistSquared2D(It->GetActorLocation(), At);
		if (It->IsDead() && Away < Near)
		{
			Near = Away;
			W->CorpseScale = It->GetBossData().ModelScale;
		}
	}
	if (W->Begin(W->CorpseFeet, static_cast<float>(W->CorpseFeet.Z), 1, 1.f))
	{
		// Le grondement suit le dernier choc, dont la poussière est déjà levée : seule la vague s'ajoute
		BSVfxRecipes::CorpseFall(W->Sim, W->Config, W->CorpseFeet, bLast ? 0.f : FMath::Max(Power, 0.05f), W->CorpseScale, bLast);
	}
}

void ABSVfxWorld::TankSlam(const AActor* Tank, float ReachCm, float HalfAngleDeg)
{
	ABSVfxWorld* W = Find(Tank);
	if (!W)
	{
		return;
	}
	const FVector Ground = W->FloorUnder(Tank->GetActorLocation());
	if (W->Begin(Ground, static_cast<float>(Ground.Z), 2, 0.6f))
	{
		BSVfxRecipes::TankSlam(W->Sim, W->Config, Ground, Tank->GetActorForwardVector(), ReachCm, HalfAngleDeg);
	}
	if (W->HeroPawn.IsValid())
	{
		W->Felt(Ground, W->Config.TankShake.At(static_cast<float>(FVector::Dist2D(W->HeroPawn->GetActorLocation(), Ground) / BSVfxActor::CmPerMeter)), 0.f);
	}
}

void ABSVfxWorld::ZoneWarn(const AActor* Source, FName DamageType, const FVector& Center, float RadiusCm, float WarnS)
{
	if (ABSVfxWorld* W = Find(Source))
	{
		const FVector Ground = W->FloorUnder(Center);
		const FBSVfxTierScope Threat(W->Sim, EBSVfxTier::Danger);
		W->Begin(Ground, static_cast<float>(Ground.Z), 1, WarnS); // un danger annoncé ne se coupe jamais
		BSVfxRecipes::ZoneOmen(W->Sim, W->Config, BSVfxRecipes::ZoneKindOf(W->Config, DamageType.ToString()), Ground, RadiusCm, WarnS, BSVfxActor::ActorZone(Source));
	}
}

void ABSVfxWorld::ZoneStrike(const AActor* Source, FName DamageType, const FVector& Center, float RadiusCm, bool bLasting)
{
	if (ABSVfxWorld* W = Find(Source))
	{
		const FVector Ground = W->FloorUnder(Center);
		const FBSVfxZoneKind& Kind = BSVfxRecipes::ZoneKindOf(W->Config, DamageType.ToString());
		const FBSVfxTierScope Threat(W->Sim, EBSVfxTier::Danger);
		W->Begin(Ground, static_cast<float>(Ground.Z), 1, 0.6f);
		BSVfxRecipes::ZoneStrike(W->Sim, W->Config, Kind, Ground, RadiusCm);
		if (bLasting)
		{
			W->Sim.StartZone(BSVfxRecipes::MakeZone(Kind, BSVfxActor::ActorZone(Source), Ground, RadiusCm, -1.f));
		}
	}
}

void ABSVfxWorld::SetPhotosensitive(const UObject* Context, bool bOn)
{
	if (ABSVfxWorld* W = Find(Context))
	{
		W->FlashGate.bPhotosensitive = bOn;
		if (ABSAaaWorld* Extra = ABSAaaWorld::Find(Context)) { Extra->SetPhotosensitive(bOn); }
	}
}

int32 ABSVfxWorld::ZoneKey(const AActor* Source)
{
	return BSVfxActor::ActorZone(Source);
}

void ABSVfxWorld::ZoneEnd(const AActor* Source)
{
	if (ABSVfxWorld* W = Find(Source))
	{
		W->Sim.EndOmen(BSVfxActor::ActorZone(Source));
		W->Sim.StopZone(BSVfxActor::ActorZone(Source));
	}
}

// --- Héros ---------------------------------------------------------------------------------------------------------

void ABSVfxWorld::OnFantassin(const FBSCombatEventData& Event)
{
	const UBSHeroCombatComponent* Combat = Fantassin.Get();
	if (!Combat)
	{
		return;
	}
	const FVector Feet = HeroFeet();
	const FBSCombatConfig& C = Combat->GetCombat().GetConfig();
	const float MeterCm = static_cast<float>(BSVfxActor::CmPerMeter);
	const float PerTick = 1.f / 60.f;
	const FVector Ground = FloorUnder(Feet);
	Begin(Feet, static_cast<float>(Ground.Z), 1, 0.4f);
	const APawn* const Pawn = HeroPawn.Get();
	const UBSModelPresenter* const Body = Pawn ? Pawn->FindComponentByClass<UBSModelPresenter>() : nullptr;
	switch (Event.Type)
	{
	case EBSCombatEvent::DashStart:
		BSVfxRecipes::FantassinDash(Sim, Config, Feet, Event.Dir, C.DashSpeed * static_cast<float>(C.DashDurationTicks) * PerTick * MeterCm);
		break;
	case EBSCombatEvent::LungeStart:
	{
		bChargeFull = false;
		float Side = 1.f;
		float Tilt = -8.f;
		const bool bPackCut = Body && Body->PackSlash(Event.bCharge ? TEXT("charge") : TEXT("dash"), Side, Tilt);
		if (Combat->GetCombat().IsReturnCutActive())
		{
			BSVfxRecipes::FantassinReturnSlash(Sim, Config, Feet + FVector(0, 0, 115), Event.Dir, 240.f, 60.f, Side, Tilt);
		}
		if (!Event.bCharge && Combat->GetCombat().GetReflex().IsRushWeak()) { break; } // essoufflée : sa traînée terne (ABSAaaWorld::RushBreath)
		BSVfxRecipes::FantassinThrust(Sim, Config, Feet, Event.Dir,
			Event.bCharge ? Event.Reach * MeterCm : C.DashAttackStrikeSpeed * static_cast<float>(C.DashAttackStrikeTicks) * PerTick * MeterCm,
			Event.bCharge ? Event.Ratio : 0.f, bPackCut ? 0.5f : 1.f);
		break;
	}
	case EBSCombatEvent::SwingActive:
		if (Event.IsFirstActive() && Event.bMoulinet)
		{
			float Side = 1.f;
			float Tilt = 0.f;
			const bool bPackCut = Body && Body->PackSlash(TEXT("spin"), Side, Tilt);
			BSVfxRecipes::FantassinMoulinet(Sim, Config, Feet, Event.Reach * MeterCm, bPackCut);
		}
		else if (Event.IsFirstActive() && Event.bFinisher && !Event.bDisc)
		{
			float Side = 1.f;
			float Tilt = 0.f;
			const bool bSlam = Body && Body->PackSlash(TEXT("combo_3"), Side, Tilt);
			BSVfxRecipes::FantassinFinisher(Sim, Config, Feet, Combat->GetCombat().AttackDir(), Event.Reach * MeterCm, bSlam, UBSBuildFormComponent::Replaces(HeroPawn.Get()));
		}
		if (Event.IsFirstActive() && Event.bMoulinet && Combat->GetCombat().IsReturnCutActive())
		{
			BSVfxRecipes::FantassinReturnSpin(Sim, Config, Feet + FVector(0, 0, 115), HeroFacing(), Event.Reach * MeterCm);
		}
		if (Event.IsFirstActive() && !Event.bMoulinet && !Event.bDisc && Combat->GetCombat().IsReturnCutActive())
		{
			// Même côté que l'entaille d'ABSCombatFx
			const bool bEven = Event.Step % 2 == 0;
			float Side = Event.bFinisher || bEven ? 1.f : -1.f;
			float Tilt = Event.bFinisher ? 30.f : 20.f * Side;
			if (Body) { Body->PackSlash(Event.bFinisher ? TEXT("combo_3") : (bEven ? TEXT("combo_1") : TEXT("combo_2")), Side, Tilt); }
			BSVfxRecipes::FantassinReturnSlash(Sim, Config, Feet + FVector(0, 0, 115), Combat->GetCombat().AttackDir(), Event.Reach * MeterCm,
				FMath::Max(C.HalfAngleDeg, 45.f), Side, Tilt);
		}
		break;
	case EBSCombatEvent::DashCatch:
		BSVfxRecipes::FantassinDashCatch(Sim, Config, Feet + FVector(0, 0, 110), HeroFacing());
		break;
	case EBSCombatEvent::ChargeStart:
	case EBSCombatEvent::ChargeCancel:
		bChargeFull = false;
		ChargePulseAt = 0.f;
		break;
	case EBSCombatEvent::ChargeReady:
	{
		FVector Guard;
		FVector Tip;
		SwordLine(Guard, Tip);
		BSVfxRecipes::FantassinChargeReady(Sim, Config, Guard, Tip);
		break;
	}
	case EBSCombatEvent::RisingSlash:
		BSVfxRecipes::FantassinRising(Sim, Config, Feet, Event.Dir, Event.Reach * MeterCm, Event.bFinisher);
		break;
	case EBSCombatEvent::ChargeFull:
		bChargeFull = true;
		ChargePulseAt = 0.f;
		break;
	case EBSCombatEvent::PlungeDive:
		BSVfxRecipes::FantassinPlungeDive(Sim, Config, Feet, Event.Dir);
		break;
	case EBSCombatEvent::PlungeLand:
		BSVfxRecipes::FantassinPlungeLand(Sim, Config, Ground, Event.To * BSVfxActor::CmPerMeter, Event.Reach * MeterCm);
		break;
	default:
		break;
	}
}

void ABSVfxWorld::OnFantassinKit(const FBSFantassinEventData& Event)
{
	const FVector At = Event.At * BSVfxActor::CmPerMeter;
	const FVector Ground = FloorUnder(At);
	const float MeterCm = static_cast<float>(BSVfxActor::CmPerMeter);
	if (!Begin(At, static_cast<float>(Ground.Z), 1, 0.4f))
	{
		return;
	}
	switch (Event.Type)
	{
	case EBSFantassinEvent::BladeThrow:
		BSVfxRecipes::FantassinBladeThrow(Sim, Config, At, Event.Dir);
		break;
	case EBSFantassinEvent::SpinThrow:
		BSVfxRecipes::FantassinSpinThrow(Sim, Config, At, Event.Dir, Event.Count, Event.Radius * MeterCm);
		break;
	case EBSFantassinEvent::BladeTurn:
		if (!Event.bFromUlt)
		{
			BSVfxRecipes::FantassinBladeTurn(Sim, Config, At, Event.Dir, Event.bSecondary);
		}
		break;
	case EBSFantassinEvent::BladeCatch:
		BSVfxRecipes::FantassinBladeCatch(Sim, Config, At, HeroFacing(), Event.bEmpowered);
		break;
	case EBSFantassinEvent::EmpriseMark:
		BSVfxRecipes::FantassinMarkSet(Sim, Config, At, HeroFeet() + FVector(0, 0, 110), Event.Count);
		break;
	case EBSFantassinEvent::UltCaught:
		BSVfxRecipes::FantassinStormCaught(Sim, Config, At);
		break;
	case EBSFantassinEvent::EmpriseRip:
		BSVfxRecipes::FantassinEmpriseRip(Sim, Config, At, HeroFeet() + FVector(0, 0, 110), Event.Count);
		break;
	case EBSFantassinEvent::EmpriseBurst:
		BSVfxRecipes::FantassinEmpriseBurst(Sim, Config, At, Ground, Event.Radius * MeterCm);
		break;
	case EBSFantassinEvent::UltWindup:
		StormAt = static_cast<float>(GetWorld()->GetTimeSeconds());
		StormS = Event.Radius; // durée de la préparation (s)
		StormBlades = Event.Count;
		break;
	case EBSFantassinEvent::BladeFizzle:
		BSVfxRecipes::FantassinBladeEmbers(Sim, Config, At);
		break;
	case EBSFantassinEvent::UltCancel:
		StormBlades = 0;
		break;
	case EBSFantassinEvent::UltRelease:
		StormBlades = 0;
		{
			// Lignes de vue : au départ d'un ultime seulement, jamais à chaque image
			const TGuardValue<FBSVfxSight> Seen(Sim.Sight, ABSAaaWorld::SightLines(this));
			BSVfxRecipes::FantassinStormRelease(Sim, Config, HeroFeet(), FloorUnder(HeroFeet()), HeroFacing(), Event.Count);
		}
		break;
	default:
		break;
	}
}

void ABSVfxWorld::SwordLine(FVector& OutGuard, FVector& OutTip) const
{
	// Repli sans modèle : la garde armée, côté droit
	OutGuard = HeroFeet() + FVector(0, 0, 100) + BSVfxMath::Yaw(HeroFacing(), 90.f) * 45.0;
	OutTip = OutGuard + HeroFacing() * 80.0 + FVector(0, 0, 45);
	const APawn* Body = HeroPawn.Get();
	if (const UBSModelPresenter* Presenter = Body ? Body->FindComponentByClass<UBSModelPresenter>() : nullptr)
	{
		Presenter->WeaponLine(OutGuard, OutTip);
	}
}

void ABSVfxWorld::FeedFantassin(const UBSHeroCombatComponent& Combat, float NowS)
{
	constexpr float PulseEveryS = 0.13f;
	constexpr float BladeEmberS = 0.075f;
	constexpr float SeepBeatS = 0.2f;
	const FVector Feet = HeroFeet();
	Sim.AimWisps(Feet + FVector(0, 0, 110)); // l'Emprise rejoint le héros où qu'il coure

	const FBSHeroCombat& Logic = Combat.GetCombat();
	const float Charge = Logic.IsCharging() ? Logic.ChargeRatio() : -1.f;
	if (Logic.IsCharging())
	{
		FVector Guard;
		FVector Tip;
		SwordLine(Guard, Tip);
		BSVfxRecipes::FantassinChargeHeld(Sim, Config, Guard, Tip, Charge, NowS);
		if (NowS >= ChargePulseAt)
		{
			ChargePulseAt = NowS + PulseEveryS;
			BSVfxRecipes::FantassinCharge(Sim, Config, Guard, Tip, Charge, bChargeFull);
			bChargeFull = false;
		}
	}
	if (StormBlades > 0)
	{
		const float K = StormS > 0.f ? (NowS - StormAt) / StormS : 1.f;
		if (K > 1.5f || Combat.IsDead())
		{
			StormBlades = 0; // préparation coupée (mort, réapparition)
		}
		else
		{
			BSVfxRecipes::FantassinStormGather(Sim, Config, Feet, StormBlades, FMath::Min(K, 1.f));
		}
	}

	TArray<FBSBladeView> Views;
	Combat.GetBladeViews(Views);
	const APawn* Body = HeroPawn.Get();
	const UBSModelPresenter* Presenter = Body ? Body->FindComponentByClass<UBSModelPresenter>() : nullptr;
	const bool bRealBlade = Presenter && Presenter->ShowsKitProps();
	const bool bEmbers = NowS >= BladeEmberAt;
	const int32 CutTicks = Combat.GetKit().GetConfig().ReturnCutTicks;
	if (Logic.ReturnCutLeft() > 0 && CutTicks > 0 && !Logic.IsCharging())
	{
		// Tranche de retour prête : l'épée porte l'énergie de la lame jusqu'au prochain coup
		constexpr float FadeTicks = 4.f;
		const float Left = static_cast<float>(Logic.ReturnCutLeft());
		FVector Guard;
		FVector Tip;
		SwordLine(Guard, Tip);
		const float Power = (0.5f + 0.5f * Left / static_cast<float>(CutTicks)) * FMath::Min(Left / FadeTicks, 1.f);
		BSVfxRecipes::FantassinSwordLit(Sim, Config, Guard, Tip, Power, NowS);
	}
	int32 Lit = 0;
	for (const FBSBladeView& View : Views)
	{
		// Voile d'énergie léger sur la vraie lame : l'acier seul se perd dans le décor sombre
		const float Power = View.bEnergy ? 0.4f : (bRealBlade ? 0.35f : 1.f);
		BSVfxRecipes::FantassinBladeCross(Sim, Config, View.Location, BSVfxRecipes::FantassinBladeAxis(Config, View.Course),
			BSVfxRecipes::FantassinBladeSpin(View.Id, NowS), 1.f, Power);
		if (!View.bEnergy && Lit++ < 2) // le Moulinet-Lame en lance huit : deux suffisent à éclairer
		{
			BSVfxRecipes::FantassinBladeLight(Sim, Config, View.Location);
		}
		if (!View.bEnergy && bEmbers)
		{
			BSVfxRecipes::FantassinBladeEmbers(Sim, Config, View.Location);
		}
	}
	if (bEmbers)
	{
		BladeEmberAt = NowS + BladeEmberS;
	}

	TArray<AActor*> Marked;
	TArray<int32> Marks;
	Combat.GetMarkedTargets(Marked, Marks);
	if (Marked.Num() == 0)
	{
		return;
	}
	FVector Camera;
	Eye(Camera);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float FovDeg = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 80.f;
	int32 ViewX = 16;
	int32 ViewY = 9;
	if (PC)
	{
		PC->GetViewportSize(ViewX, ViewY);
	}
	// Le champ d'Unreal est horizontal : ramené à la hauteur de l'écran
	const float HalfScreen = FMath::Tan(FMath::DegreesToRadians(0.5f * FovDeg)) * static_cast<float>(ViewY) / static_cast<float>(FMath::Max(ViewX, 1));
	const bool bSeep = NowS >= SeepAt;
	const int32 MaxCracked = Config.Fantassin.I(TEXT("emprise.overlay_max_meshes"));
	int32 Cracked = 0;
	for (int32 I = 0; I < Marked.Num(); ++I)
	{
		// Un boss à genoux n'est plus dans sa capsule : ses fissures flottaient à côté de lui. Le signe d'exécution parle seul
		const ABSBossBase* Chief = Cast<ABSBossBase>(Marked[I]);
		if (Chief && (Chief->IsDead() || Chief->GetBossState() == EBSBossState::Stunned))
		{
			continue;
		}
		// Un ennemi abattu non plus : son corps se défaisait, et ses fissures restaient seules en l'air
		if (const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Marked[I]); Foe && Foe->IsDead())
		{
			continue;
		}
		FVector Middle;
		FVector Extent;
		Marked[I]->GetActorBounds(true, Middle, Extent);
		if (bSeep)
		{
			BSVfxRecipes::FantassinEmpriseSeep(Sim, Config, Middle - FVector(0, 0, Extent.Z), BSVfxActor::BodyRadius(Marked[I]),
				static_cast<float>(2.0 * Extent.Z), Marks[I]);
		}
		// Une capsule de boss est bien plus large que lui : tracées sur elle, les fissures flottaient dans le vide
		if (!Chief && Cracked < MaxCracked && (Middle - Camera).SizeSquared() < 1800.0 * 1800.0)
		{
			++Cracked;
			BSVfxRecipes::FantassinCracks(Sim, Config, Middle, BSVfxActor::BodyRadius(Marked[I]), static_cast<float>(2.0 * Extent.Z), Camera, Marks[I],
				Combat.GetKit().GetConfig().MaxMarks, static_cast<int32>(Marked[I]->GetUniqueID() % 997));
		}
		BSVfxRecipes::FantassinMarks(Sim, Config, Middle + FVector(0, 0, Extent.Z), Camera, Marks[I], Combat.GetKit().MarkLimit(),
			Combat.GetKit().GetConfig().MaxMarks, HalfScreen);
	}
	if (bSeep)
	{
		SeepAt = NowS + SeepBeatS;
	}
}

void ABSVfxWorld::OnSevere(const FBSSevereEventInfo& Event)
{
	const UBSSevereKitComponent* Kit = Severe.Get();
	if (!Kit)
	{
		return;
	}
	const FVector At = Event.Location;
	const FVector Ground = FloorUnder(At);
	const FBSSevereConfig& C = Kit->GetKit().GetConfig();
	Begin(At, static_cast<float>(Ground.Z), 1, 0.5f);
	switch (Event.Kind)
	{
	case EBSSevereEventKind::CrescentThrown:
		// Coup 1 du bras droit, coup 2 du gauche : la flamme naît de la main qui frappe
	{
		FVector Palm;
		const bool bPalm = Event.Step <= 1 && HeroHand(Event.Step == 1, Palm);
		BSVfxRecipes::SevereCast(Sim, Config, HeroFeet() + BSVfxMath::Yaw(Event.Direction.GetSafeNormal2D(), 90.f) * (Event.Step == 0 ? 38.0 : Event.Step == 1 ? -38.0 : 0.0), Event.Direction,
			Event.Step >= 2, UBSBuildFormComponent::Replaces(HeroPawn.Get()), bPalm ? &Palm : nullptr);
		break;
	}
	case EBSSevereEventKind::CrescentSplit:
		BSVfxRecipes::SevereSplit(Sim, Config, At, Event.Direction);
		break;
	case EBSSevereEventKind::Special:
		if (Event.Name == TEXT("dash")) // la percée ; le dash simple passe par DashStart
		{
			if (Kit->GetKit().GetBody().Reflex.IsRushWeak()) { break; } // essoufflée : ABSAaaWorld::RushBreath
			BSVfxRecipes::SevereComet(Sim, Config, HeroFeet(), HeroFacing(),
				C.DashAttackStrikeSpeed * static_cast<float>(C.DashAttackStrikeTicks) / 60.f * static_cast<float>(BSVfxActor::CmPerMeter));
		}
		else if (Event.Name == TEXT("charge_cancel"))
		{
			BSVfxRecipes::SevereChargeCancel(Sim, Config, SevereHand());
		}
		break;
	case EBSSevereEventKind::ComboCue:
		if (Event.Name == TEXT("charge_ready") || Event.Name == TEXT("charge_full"))
		{
			BSVfxRecipes::SevereChargeMark(Sim, Config, SevereHand(), Event.Name == TEXT("charge_full"));
		}
		break;
	case EBSSevereEventKind::AirCastTelegraph:
	case EBSSevereEventKind::PyrePlanted:
		BSVfxRecipes::SevereOmen(Sim, Config, Ground, Event.RadiusCm, Event.Seconds);
		break;
	case EBSSevereEventKind::Eruption:
		BSVfxRecipes::SevereEruption(Sim, Config, Ground, Event.RadiusCm, FMath::Max(Event.Strength, 0.2f));
		break;
	case EBSSevereEventKind::SealPlaced:
		Sim.StartZone(BSVfxRecipes::SevereSeal(Config, BSVfxActor::SealZone, Ground, Event.RadiusCm));
		break;
	case EBSSevereEventKind::SealMoved:
		Sim.MoveZone(BSVfxActor::SealZone, Ground, Event.RadiusCm);
		break;
	case EBSSevereEventKind::SealPulse:
		BSVfxRecipes::SevereSealPulse(Sim, Config, BSVfxActor::SealZone, Ground, Event.RadiusCm);
		break;
	case EBSSevereEventKind::SealCleared:
	case EBSSevereEventKind::Died:
		Sim.StopZone(BSVfxActor::SealZone);
		break;
	case EBSSevereEventKind::BoltHit:
		BSVfxRecipes::SevereBoltHit(Sim, Config, At);
		break;
	case EBSSevereEventKind::FanRelease:
		FanHand = SevereHand();
		FanFrom = Event.Location;
		BSVfxRecipes::SevereChargeLaunch(Sim, Config, FanHand, Event.Direction);
		BSVfxRecipes::SevereFan(Sim, Config, FanHand, FanFrom, Event.Direction, C.FanSpreadDeg(Event.Count, Event.Strength), Event.Strength, Event.Count);
		break;
	case EBSSevereEventKind::DashStart:
		BSVfxRecipes::SevereDash(Sim, Config, HeroFeet(), Event.Direction);
		break;
	case EBSSevereEventKind::Rise:
		BSVfxRecipes::SevereLift(Sim, Config, Ground, false);
		break;
	case EBSSevereEventKind::Landed:
		BSVfxRecipes::SevereLift(Sim, Config, Ground, true);
		break;
	case EBSSevereEventKind::UltimateWindup:
		BSVfxRecipes::SevereCrown(Sim, Config, HeroFeet(), Event.Direction, Event.Seconds);
		break;
	case EBSSevereEventKind::Fizzle:
		BSVfxRecipes::SevereChargeCancel(Sim, Config, At);
		break;
	case EBSSevereEventKind::StandDown:
		Sim.EndOmen(BSVfxRecipes::SevereOmenMark);
		Sim.EndOmen(BSVfxRecipes::SevereWaveMark);
		break;
	case EBSSevereEventKind::UltimateCancel:
		Sim.EndOmen(BSVfxRecipes::SevereCrownMark);
		break;
	case EBSSevereEventKind::UltimateWave:
		{
			const TGuardValue<FBSVfxSight> Seen(Sim.Sight, ABSAaaWorld::SightLines(this));
			BSVfxRecipes::SevereWave(Sim, Config, Ground, Event.Direction, Event.RadiusCm, Event.HalfAngleDeg, C.UltTravelTime, Event.Name == TEXT("echo"));
		}
		break;
	case EBSSevereEventKind::ProjectileReflected:
		if (Event.TargetActor)
		{
			BSVfxRecipes::SevereHit(Sim, Config, Event.TargetActor->GetActorLocation(), Event.Direction, false);
		}
		break;
	default:
		break; // sons, secousses, indices : joués ailleurs
	}
}

void ABSVfxWorld::OnDemainHit(const FBSDemain9HitInfo& Hit)
{
	const bool bLunge = FBSDemainFx::OwnsImpact(Hit.Tag.ToString());
	const bool bEcho = Hit.Tag == TEXT("elan_echo") || Hit.Tag == TEXT("elan_inverse") || Hit.Tag == TEXT("paradoxe");
	if (!Hit.Target || !(bLunge || bEcho))
	{
		return;
	}
	const FVector Feet = HeroFeet();
	Begin(Feet, static_cast<float>(FloorUnder(Feet).Z), 1, 0.4f);
	FBSDemainTarget Body;
	Body.Feet = Hit.TargetFeet;
	Body.RadiusCm = Hit.TargetRadius;
	Body.HeightCm = Hit.TargetHeight;
	FVector View;
	Eye(View);
	if (bEcho)
	{
		FBSDemainFx::EchoHit(Sim, Config, Hit.Direction, Body, View);
		return;
	}
	const bool bHeavy = Hit.Tag == TEXT("elan");
	const FVector Along = Demain.IsValid() ? Demain->GetKit().AttackDir() : Hit.Direction;
	DemainFx.LungeHit(Sim, Config, Feet, Along, Body, View, DemainRadius(bHeavy), bHeavy, Hit.bCrit);
}

void ABSVfxWorld::OnDemain(const FBSDemain9EventInfo& Event)
{
	const FVector Feet = Event.From;
	const FVector Ground = FloorUnder(Feet);
	FVector Freed = FVector::ZeroVector;
	Begin(Feet, static_cast<float>(Ground.Z), 1, 0.4f);
	switch (Event.Kind)
	{
	case EBSDemain9EventKind::SwingActive:
		if (Event.IsFirstActive() && !Event.bDisc)
		{
			// L'axe du coup : Direction n'est que la première tranche balayée
			const FVector Axis = Demain.IsValid() ? Demain->GetKit().AttackDir() : Event.Direction;
			BSVfxRecipes::DemainKick(Sim, Config, Feet, Axis, Event.Step, Event.bFinisher, UBSBuildFormComponent::Replaces(HeroPawn.Get()));
		}
		break;
	case EBSDemain9EventKind::DashStart:
	{
		const FVector Waist = Feet + FVector(0, 0, 100);
		const FVector Right = BSVfxMath::Yaw(BSVfxMath::Flat(Event.Direction), 90.f);
		DemainFx.Dash(Sim, Config, Feet, Event.Direction, ClearAhead(Waist, Event.Direction), ClearAhead(Waist, Right), ClearAhead(Waist, Right * -1.0));
		break;
	}
	case EBSDemain9EventKind::LungeStart: // la lance part avec le coup et suit la ruée (FeedHero)
	{
		if (!Event.bCharge && Demain.IsValid() && Demain->GetKit().GetBody().Reflex.IsRushWeak()) { break; } // essoufflée : ABSAaaWorld::RushBreath
		const FVector Right = BSVfxMath::Yaw(BSVfxMath::Flat(Event.Direction), 90.f);
		const FVector Shoulder = Event.From + FVector(0, 0, 128);
		FVector View;
		Eye(View);
		const float Radius = DemainRadius(Event.bCharge);
		const float RightCm = ClearAhead(Shoulder, Right);
		const float LeftCm = ClearAhead(Shoulder, Right * -1.0);
		DemainFx.LungeStart(Event.From, Event.Direction, Event.bCharge, Radius,
			FBSDemainFx::PassLeft(Event.From, Event.Direction, View, Radius, RightCm, LeftCm), RightCm, LeftCm);
		break;
	}
	case EBSDemain9EventKind::LungeEnd:
		DemainFx.LungeEnd(Sim, Config, Event.To, ClearAhead(DemainFx.Foot(Config, Event.To), DemainFx.Axis(Event.To)));
		break;
	case EBSDemain9EventKind::ChargeReady:
		BSVfxRecipes::DemainCharge(Sim, Config, Feet, false);
		break;
	case EBSDemain9EventKind::ChargeFull:
		BSVfxRecipes::DemainCharge(Sim, Config, Feet, true);
		break;
	case EBSDemain9EventKind::DiveBounce:
		BSVfxRecipes::DemainDive(Sim, Config, Feet, 160.f, false);
		break;
	case EBSDemain9EventKind::DiveLand:
		BSVfxRecipes::DemainDive(Sim, Config, Ground, 160.f, true);
		break;
	case EBSDemain9EventKind::EchoFired:
		if (Event.bCharge)
		{
			// La place est remesurée sur son trajet : l'écho d'un Élan inversé part de l'ancre
			const FVector Along = BSVfxMath::Flat(Event.To - Event.From);
			const FVector Right = BSVfxMath::Yaw(Along, 90.f);
			const FVector Start = Event.From + FVector(0, 0, 100);
			const FVector End = Event.To + FVector(0, 0, 100);
			DemainFx.Echo(Sim, Config, Event.From, Event.To, DemainRadius(true), ClearAhead(End, Along),
				FMath::Min(ClearAhead(Start, Right), ClearAhead(End, Right)), FMath::Min(ClearAhead(Start, Right * -1.0), ClearAhead(End, Right * -1.0)));
		}
		else
		{
			BSVfxRecipes::DemainEcho(Sim, Config, Event.From + BSVfxMath::Flat(Event.Direction) * (Event.ReachCm * 0.5f), Event.Direction, FMath::Max(Event.ReachCm, 120.f));
		}
		break;
	case EBSDemain9EventKind::AnchorPlaced:
		Sim.SetAnchor(BSVfxActor::AnchorKey, Event.From, Config.DemainRamp.Body);
		break;
	case EBSDemain9EventKind::AnchorCleared:
	case EBSDemain9EventKind::EchoesCleared:
		if (Sim.ClearAnchor(BSVfxActor::AnchorKey, Freed))
		{
			Sim.TimeShards(Freed + FVector(0, 0, 90), 6, 3.f, 0.15f, Config.DemainRamp.Body, &Config.DemainSilk);
		}
		break;
	case EBSDemain9EventKind::Step:
		BSVfxRecipes::DemainStep(Sim, Config, Event.From, Event.To);
		DemainFx.Leap(Sim, Config, Event.From, Event.To);
		break;
	case EBSDemain9EventKind::Cue:
		if (Event.Cue == EBSDemain9CueKind::EchoRipe) { BSVfxRecipes::DemainEchoRipe(Sim, Config, HeroFeet()); }
		break;
	case EBSDemain9EventKind::Return: // le déplacement a déjà été montré par Step
		Sim.TimeShards(Event.To + FVector(0, 0, 90), 8, 4.f, 0.18f, Config.DemainRamp.Body, &Config.DemainSilk);
		if (Event.bFinisher) { BSVfxRecipes::DemainEchoRipe(Sim, Config, Event.From); }
		if (Event.RadiusCm > 0.f)
		{
			BSVfxRecipes::DemainDive(Sim, Config, Ground, Event.RadiusCm, true);
		}
		break;
	case EBSDemain9EventKind::MarkPlaced:
		if (Event.TargetActor)
		{
			BSVfxRecipes::DemainMark(Sim, Config, Event.TargetActor->GetActorLocation() + FVector(0, 0, Event.TargetActor->GetSimpleCollisionHalfHeight() + 35.f));
		}
		break;
	case EBSDemain9EventKind::MarkCleared: // marque récoltée : elle éclate en morceaux de temps, à hauteur de poitrine
		if (Event.Count > 0 && Event.RadiusCm > 0.f)
		{
			BSVfxRecipes::DemainEcho(Sim, Config, Event.To, Event.Direction, Event.RadiusCm * 0.6f);
			Sim.TimeShards(Event.To + FVector(0, 0, 110), 10, Event.RadiusCm * 0.02f, 0.22f, Config.DemainRamp.Body, &Config.DemainSilk);
		}
		break;
	case EBSDemain9EventKind::UltimateWindup:
		BSVfxRecipes::DemainWindup(Sim, Config, Feet, static_cast<float>(Event.Ticks) * FBSDemain9Kit::TickSeconds);
		break;
	case EBSDemain9EventKind::UltimateRelease:
		{
			const TGuardValue<FBSVfxSight> Seen(Sim.Sight, ABSAaaWorld::SightLines(this));
			BSVfxRecipes::DemainUltimate(Sim, Config, Feet, 0.f);
		}
		break;
	case EBSDemain9EventKind::UltimateStrike:
		BSVfxRecipes::DemainKick(Sim, Config, Event.To, Event.Direction, Event.Count % 2, false);
		break;
	case EBSDemain9EventKind::UltimateEcho:
		BSVfxRecipes::DemainEcho(Sim, Config, Event.To, Event.Direction, Event.RadiusCm);
		break;
	case EBSDemain9EventKind::ZeroPoint:
		{
			const TGuardValue<FBSVfxSight> Seen(Sim.Sight, ABSAaaWorld::SightLines(this));
			BSVfxRecipes::DemainUltimate(Sim, Config, Event.To, Event.RadiusCm);
		}
		break;
	default:
		break;
	}
}

void ABSVfxWorld::OnBreche(const FBSBrecheEventInfo& Event)
{
	const FVector Feet = Event.From;
	const FVector Ground = FloorUnder(Feet);
	const FVector Dir = BSVfxMath::Flat(Event.Direction);
	Begin(Feet, static_cast<float>(Ground.Z), 1, 0.4f);
	switch (Event.Kind)
	{
	case EBSBrecheEventKind::SwingStart:
		BSVfxRecipes::BrecheSwing(Sim, Config, Feet, Dir, Event.Step, UBSBuildFormComponent::Replaces(HeroPawn.Get()));
		BrecheStep = Event.Step;
		BrecheSwingS = 0.f;
		break;
	case EBSBrecheEventKind::RempartLaunch:
		BSVfxRecipes::BrecheLaunch(Sim, Config, Event.From, Event.To - Event.From, Event.bFlag);
		if (BrecheStep >= 0 && !Event.bFlag)
		{
			// Le dernier coup frappe des deux poings ; les autres, du plus rapide
			const int32 Fast = BrecheFistSpeed[0] > BrecheFistSpeed[1] ? 0 : 1;
			for (int32 Hand = 0; Hand < 2; ++Hand)
			{
				FVector Fist;
				if ((BrecheStep >= 2 || Hand == Fast) && BrecheFistPose(Hand, Fist))
				{
					BSVfxRecipes::BrecheFist(Sim, Config, Fist, Event.To - Event.From, BrecheStep >= 2);
				}
			}
			BrecheStep = -1; // une fois par coup, même quand deux remparts partent
		}
		break;
	case EBSBrecheEventKind::RempartHit:
	case EBSBrecheEventKind::RamHit:
		BSVfxRecipes::BrecheHit(Sim, Config, Feet, Dir, Event.bFlag || Event.Kind == EBSBrecheEventKind::RamHit);
		break;
	case EBSBrecheEventKind::Wave:
		{
			const TGuardValue<FBSVfxSight> Seen(Sim.Sight, ABSAaaWorld::SightLines(this));
			BSVfxRecipes::BrecheDisc(Sim, Config, Ground, FVector::DistSquared2D(Feet, HeroFeet()) > 2500.0 ? Feet - HeroFeet() : HeroFacing(), Event.RadiusCm, Event.DurationS,
				(Event.Name == TEXT("citadelle") ? 1.f : FMath::Clamp(Event.RadiusCm / 500.f, 0.3f, 0.9f))
					// Bélier essoufflé : son onde est terne elle aussi
					* (Event.Name == TEXT("dash_attack") && Breche.IsValid() && Breche->GetKit().GetBody().Reflex.IsRushWeak() ? 0.35f : 1.f));
			if (Event.Name == TEXT("citadelle"))
			{
				BSVfxRecipes::BrecheCitadelWalls(Sim, Config, Ground, HeroFacing(), Event.RadiusCm, Event.DurationS);
			}
		}
		break;
	case EBSBrecheEventKind::GuardHit:
		BSVfxRecipes::BrecheGuardHit(Sim, Config, HeroFeet(), HeroFacing(), Event.bFlag);
		break;
	case EBSBrecheEventKind::FrontBlock:
		BSVfxRecipes::BrecheGuardHit(Sim, Config, HeroFeet(), Dir, false);
		break;
	case EBSBrecheEventKind::GuardBurst:
		BSVfxRecipes::BrecheDisc(Sim, Config, Ground, HeroFacing(), Event.RadiusCm, 0.3f, 0.7f);
		break;
	case EBSBrecheEventKind::RamStart:
		BSVfxRecipes::BrecheRam(Sim, Config, Feet, Dir);
		break;
	case EBSBrecheEventKind::ChargePulse:
		BSVfxRecipes::BrecheCharge(Sim, Config, HeroFeet(), Event.Ratio, false);
		break;
	case EBSBrecheEventKind::ChargeReady:
		BrecheEdgeS = 0.f;
		BrecheEdgeFlash = Sim.RequestFlash();
		if (const UBSBrecheComponent* Kit = Breche.Get())
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				float SpinDeg = 0.f;
				bool bInFlight = false;
				const FVector Wall = Kit->GetRempartPose(Side, SpinDeg, bInFlight);
				if (!bInFlight)
				{
					BSVfxRecipes::BrecheChargeReady(Sim, Config, Wall);
				}
			}
		}
		break;
	case EBSBrecheEventKind::ChargeFull:
		BrecheEdgeS = 0.f;
		BrecheEdgeFlash = Sim.RequestFlash();
		BSVfxRecipes::BrecheCharge(Sim, Config, HeroFeet(), 1.f, true);
		break;
	case EBSBrecheEventKind::Push:
		BSVfxRecipes::BrechePush(Sim, Config, Feet, Dir, Event.RadiusCm, Event.HalfAngleDeg);
		bBrecheSlam = true;
		BrecheSlamDir = Dir;
		break;
	case EBSBrecheEventKind::Leap:
		// Ouverte dans le sens du saut (Godot : à l'opposé de la caméra) : elle montre où part Brèche
		BSVfxRecipes::BrecheLeap(Sim, Config, Ground, Dir);
		break;
	case EBSBrecheEventKind::PlungeLand:
		BSVfxRecipes::BrecheDisc(Sim, Config, Ground, HeroFacing(), Event.RadiusCm, 0.28f, 0.8f);
		bBrecheSlam = true;
		BrecheSlamDir = HeroFacing();
		break;
	case EBSBrecheEventKind::PlungeLine:
		BSVfxRecipes::BrecheLine(Sim, Config, Ground, Dir, Event.RadiusCm, Event.WidthCm);
		break;
	case EBSBrecheEventKind::UltWindup:
		BSVfxRecipes::BrecheCitadelRise(Sim, Config, Feet, Dir, Event.DurationS);
		break;
	case EBSBrecheEventKind::CitadelPull:
		// L'onde de la Citadelle passe par Wave (« citadelle »), au moment où elle frappe : rien sur UltRelease
		BSVfxRecipes::BrechePull(Sim, Config, Ground, Event.RadiusCm, Event.DurationS);
		break;
	case EBSBrecheEventKind::BastionRaise:
		BSVfxRecipes::BrecheLine(Sim, Config, Ground - BSVfxMath::Yaw(Dir, 90.f) * (Event.RadiusCm * 0.5f), BSVfxMath::Yaw(Dir, 90.f), Event.RadiusCm, Event.WidthCm);
		break;
	default:
		break;
	}
}

// --- Chaque image --------------------------------------------------------------------------------------------------

void ABSVfxWorld::FeedOrbs(float Dt)
{
	for (int32 I = Orbs.Num() - 1; I >= 0; --I)
	{
		FOrb& O = Orbs[I];
		const ABSEnemyProjectile* Shot = O.Actor.Get();
		const bool bGone = !Shot || Shot->IsActorBeingDestroyed();
		// Elle éclate : plus rien à toucher, son tick s'arrête (ABSEnemyProjectile::PopLingerSeconds)
		const bool bPop = !bGone && (Shot->IsReflected() ? !Shot->IsActorTickEnabled() : !Shot->CanReceiveHeroHit());
		if (!bGone)
		{
			const FVector Now = Shot->GetActorLocation();
			const float Moved = static_cast<float>(FVector::Dist(Now, O.At));
			O.At = Now;
			O.Dir = Shot->GetDirection();
			if (Shot->IsReflected() && !O.bReflected)
			{
				O.bReflected = true;
				Begin(O.At, static_cast<float>(FloorUnder(O.At).Z), 2, 0.3f);
				BSVfxRecipes::OrbReflect(Sim, Config, O.At, O.Dir);
			}
			if (!bPop)
			{
				BSVfxRecipes::OrbFlight(Sim, Config, O.Key, O.At, O.Dir, O.bReflected, Moved, O.DripCm);
				continue;
			}
		}
		const APawn* Pawn = HeroPawn.Get();
		const bool bHit = O.bReflected || (Pawn && FVector::Dist(Pawn->GetActorLocation(), O.At) < 130.0);
		if (Begin(O.At, static_cast<float>(FloorUnder(O.At).Z), 3, 0.4f))
		{
			BSVfxRecipes::OrbPop(Sim, Config, O.At, O.Dir, O.bReflected, bHit);
		}
		Orbs.RemoveAt(I);
	}
}

void ABSVfxWorld::FeedHero(float Dt)
{
	const float NowS = static_cast<float>(GetWorld()->GetTimeSeconds());
	if (const UBSHeroCombatComponent* Combat = Fantassin.Get(); Combat && Combat->HasKit())
	{
		FeedFantassin(*Combat, NowS);
	}
	if (const UBSSevereKitComponent* Kit = Severe.Get())
	{
		TArray<FBSSevereCrescentView> Views;
		Kit->GetCrescents(Views);
		const UBSModelPresenter* Model = Kit->GetOwner()->FindComponentByClass<UBSModelPresenter>();
		const bool bRealShards = Model && Model->ShowsKitProps();
		for (int32 I = 0; I < Views.Num(); ++I)
		{
			const FBSSevereCrescentView& V = Views[I];
			const bool bFlying = V.Phase != EBSSevereCrescentPhase::Orbit && V.Phase != EBSSevereCrescentPhase::Charging;
			if (V.Phase == EBSSevereCrescentPhase::Orbit && bRealShards && V.Edge <= 0.05f)
			{
				continue; // au repos, l'obsidienne est nue (severe_crescents.gd) : son feu se confondrait avec la charge
			}
			const FVector Heading = V.Heading.IsNearlyZero() ? HeroFacing() : V.Heading;
			BSVfxRecipes::SevereCrescent(Sim, Config, BSVfxActor::CrescentKey + I, V.Location, Heading, V.Size, bFlying, V.bBurning, NowS, bRealShards ? V.Edge : -1.f);
		}
		TArray<FBSSevereBoltView> Bolts;
		Kit->GetBolts(Bolts);
		for (const FBSSevereBoltView& B : Bolts)
		{
			BSVfxRecipes::SevereBolt(Sim, Config, BSVfxActor::BoltKey + B.Id % 80000,
				B.Tag == TEXT("eventail") ? BSVfxRecipes::SevereFanPath(Config, B.Location, FanFrom, FanHand) : B.Location, B.Heading);
		}
		if (Kit->IsCharging())
		{
			const FVector Hand = SevereHand();
			const float Ratio = Kit->GetChargeRatio();
			SevereFullS = Ratio < 1.f ? -1.f : FMath::Max(SevereFullS, 0.f) + Dt;
			SevereBeatS -= Dt;
			if (SevereBeatS <= 0.f)
			{
				SevereBeatS = FMath::Max(SevereBeatS, -Dt) + Config.SevereCharge.N(TEXT("beat_ticks")) / 60.f;
				BSVfxRecipes::SevereChargeBeat(Sim, Config, Hand, Ratio);
			}
			BSVfxRecipes::SevereChargeHold(Sim, Config, Hand, HeroFacing(), Ratio, Kit->GetKit().FanShards(), NowS, SevereFullS);
		}
		else
		{
			SevereBeatS = 0.f;
			SevereFullS = -1.f;
		}
	}
	if (const UBSDemain9KitComponent* Kit = Demain.Get())
	{
		FBSDemainFxFrame Frame;
		Frame.Feet = HeroFeet();
		Frame.bDashing = Kit->IsDashing();
		Frame.bLunging = Kit->IsLunging();
		Eye(Frame.Camera);
		if (Frame.bLunging)
		{
			Frame.SideCm = ClearAhead(Frame.Feet + FVector(0, 0, 128), DemainFx.Beside(Frame.Feet));
			Frame.OtherCm = ClearAhead(Frame.Feet + FVector(0, 0, 84), DemainFx.Beside(Frame.Feet) * -1.0);
			Frame.ClearCm = ClearAhead(DemainFx.Foot(Config, Frame.Feet), DemainFx.Axis(Frame.Feet));
		}
		Frame.bCharging = Kit->IsCharging();
		Frame.ChargeRatio = Kit->GetChargeRatio();
		Frame.bAnchor = Kit->GetAnchor(Frame.AnchorAt, Frame.AnchorLeft);
		DemainFx.Step(Sim, Config, Frame, Dt);
	}
	if (const UBSBrecheComponent* Kit = Breche.Get())
	{
		if (Kit->IsGuarding())
		{
			BSVfxRecipes::BrecheGuard(Sim, Config, HeroFeet(), HeroFacing(), Kit->GetStockRatio());
		}
		BrecheSwingS += Dt;
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			FVector Fist;
			if (!BrecheFistPose(Hand, Fist)) { continue; }
			// Vitesse par rapport au corps : une course ne laisse pas de traînée aux mains
			const FVector Near = Fist - HeroFeet();
			BrecheFistSpeed[Hand] = (Near - BrecheFistAt[Hand]).Size() / FMath::Max(static_cast<double>(Dt), 0.001);
			BrecheFistAt[Hand] = Near;
			if (bBrecheSlam) { BSVfxRecipes::BrecheFist(Sim, Config, Fist, BrecheSlamDir, true); }
			if (BrecheSwingS < 0.45f && BrecheFistSpeed[Hand] > 450.0)
			{
				BSVfxRecipes::BrecheFistTrail(Sim, Config, BSVfxActor::FistKey + Hand, Fist);
			}
		}
		bBrecheSlam = false;
		BrecheEdgeS += Dt;
		const float EdgePop = FMath::Square(1.f - FMath::Clamp(BrecheEdgeS / FMath::Max(Config.BrecheMoves.N(TEXT("edge_pop_s")), 0.01f), 0.f, 1.f));
		for (int32 Side = 0; Side < 2; ++Side)
		{
			float SpinDeg = 0.f;
			bool bInFlight = false;
			const FVector At = Kit->GetRempartPose(Side, SpinDeg, bInFlight);
			if (bInFlight)
			{
				BSVfxRecipes::BrecheRempart(Sim, Config, BSVfxActor::RempartKey + Side, At);
			}
			else if (Kit->IsCharging())
			{
				BSVfxRecipes::BrecheChargeEdge(Sim, Config, At, HeroFacing(), Side == 0 ? -1 : 1, SpinDeg, Kit->GetChargeRatio(), BrecheEdgeFlash * EdgePop);
			}
		}
	}
}

void ABSVfxWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bReady)
	{
		return;
	}
	if (bCompanion && !CompanionOf.IsValid())
	{
		Destroy(); // l'allié est parti pour de bon
		return;
	}
	FollowColorMode();
	BindHero();
	Readability.Update(GetWorld()->GetTimeSeconds());
	Sim.BeginFrame();
	Sim.Density = 1.f;
	Sim.OpenFlash(GetWorld()->GetTimeSeconds());
	FeedOrbs(DeltaSeconds);
	FeedHero(DeltaSeconds);
	if (HeroPawn.IsValid()) { Sim.SetHeroAt(HeroFeet()); }
	else { Sim.ForgetHero(); }
	Sim.SetFrozen(ABSAaaWorld::IsHitstop(this));
	Sim.SetBladeCalm(FMath::FInterpTo(Sim.GetBladeCalm(), ABSAaaWorld::DangerNear(this), DeltaSeconds, 12.f));
	Sim.SetDangers(ABSAaaWorld::DangerGap(this));
	Sim.Step(DeltaSeconds);

	if (const ABSVfxWorld* Main = Leader.Get())
	{
		Sim.FollowFoeBlows(Main->Sim.GetFoeBlows()); // le coup du Tank n'est noté que chez le meneur
	}

	FVector Camera;
	Eye(Camera);
	SlabBuffer.Reset();
	FBSGroundStone Stone = Config.GroundStone(BSAaaZoneDecal::PlaceOf(GetWorld()));
	Stone.Day = BSAaaZoneDecal::IsDay(GetWorld()) ? FMath::Max(Stone.Day, 0.6f) : Stone.Day;
	BSBrokenGround::UseStone(Stone);
	BSBrokenGround::UseCalm(Sim.FlashGate && Sim.FlashGate->bPhotosensitive);
	GroundCrowd.Open(HeroFeet());
	BSBrokenGround::UseCrowd(&GroundCrowd);
	Sim.Build(Camera, GlowBuffer, DustBuffer, SolidBuffer, &MarkBuffer);
	for (const TPair<FName, FOverlay>& Overlay : Overlays)
	{
		Overlay.Value(Camera, GlowBuffer, DustBuffer);
	}
	BSBrokenGround::UseCrowd(nullptr);
	PushMesh(GlowMesh, GlowBuffer, GlowTier, DeltaSeconds, CompanionShare);
	PushMesh(DustMesh, DustBuffer, DustTier, DeltaSeconds, CompanionShare);
	PushMesh(SolidMesh, SolidBuffer, SolidTier, DeltaSeconds);
	PushMesh(SlabMesh, SlabBuffer, SlabTier, DeltaSeconds, 1.f, true);
	PushMesh(MarkMesh, MarkBuffer, MarkTier, DeltaSeconds, CompanionShare);
	PushLights();
	PushCraters();
}

void ABSVfxWorld::PushMesh(UProceduralMeshComponent* Mesh, FBSVfxMesh& Buffer, FBSVfxTier& Tier, float Dt, float Share, bool bRoot) const
{
	const bool bEmpty = Buffer.Vertices.Num() == 0;
	Mesh->SetVisibility(!bEmpty);
	if (Mesh->bHiddenInGame || (bEmpty && Tier.Size == 0))
	{
		return;
	}
	// Une foule passée ne laisse pas un grand tampon à envoyer à chaque image
	const bool bCreate = Tier.Fit(Buffer.Vertices.Num(), BSVfxActor::TierFloor, Dt);
	if (bEmpty && !bCreate)
	{
		return;
	}
	Buffer.Pad(Tier.Size);

	TArray<FColor> Colors;
	TArray<FVector2D> ShapeUV;
	Colors.Reserve(Tier.Size);
	ShapeUV.Reserve(Tier.Size);
	for (int32 I = 0; I < Buffer.Vertices.Num(); ++I)
	{
		FLinearColor Tone = Buffer.Colors[I];
		Tone.A *= Share;
		if (bRoot) { Tone = FLinearColor(FMath::Sqrt(FMath::Clamp(Tone.R, 0.f, 1.f)), FMath::Sqrt(FMath::Clamp(Tone.G, 0.f, 1.f)), FMath::Sqrt(FMath::Clamp(Tone.B, 0.f, 1.f)), Tone.A); } // la pierre sombre garde ses nuances sur 8 bits
		Colors.Add(Tone.ToFColor(false)); // linéaire : le matériau lit la couleur de sommet telle quelle
		// Graine resserrée (10 → 2 par cran) : un UV en demi-précision garde ainsi le détail de V. Le matériau lit V / 2.
		const FVector2D& UV = Buffer.UVs[I];
		const double Cell = UV.Y < 0.0 ? 0.0 : FMath::Max(FMath::FloorToDouble(UV.Y / 10.0), 0.0);
		ShapeUV.Add(FVector2D(UV.X, UV.Y - 10.0 * Cell + 2.0 * FMath::Max(Cell - 1.0, 0.0)));
	}
	const TArray<FVector> NoNormals;
	const TArray<FProcMeshTangent> NoTangents;
	if (bCreate)
	{
		Mesh->CreateMeshSection(0, Buffer.Vertices, Buffer.Triangles, NoNormals, ShapeUV, Colors, NoTangents, false);
	}
	else
	{
		Mesh->UpdateMeshSection(0, Buffer.Vertices, NoNormals, ShapeUV, Colors, NoTangents);
	}
}

/** Mise au point : `-ExecCmds="bs.Lumieres 1"` écrit au journal, deux fois par seconde, les lampes qui éclairent le héros. */
static TAutoConsoleVariable<int32> CVarBSLights(TEXT("bs.Lumieres"), 0, TEXT("1 : lampes allumées à moins de 8 m du héros, avec leur propriétaire, au journal"));

void ABSVfxWorld::TellLights() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (CVarBSLights.GetValueOnGameThread() == 0 || !HeroPawn.IsValid() || FMath::FloorToInt(Now * 2.0) == FMath::FloorToInt((Now - GetWorld()->GetDeltaSeconds()) * 2.0))
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		It->ForEachComponent<ULocalLightComponent>(false, [this, &It, Now](const ULocalLightComponent* Lamp)
		{
			const double Away = FVector::Dist(Lamp->GetComponentLocation(), HeroPawn->GetActorLocation());
			if (Lamp->IsVisible() && Lamp->Intensity > 0.1f && Away < FMath::Min(800.0, static_cast<double>(Lamp->AttenuationRadius)))
			{
				UE_LOG(LogBestSlayer, Display, TEXT("LUMIERE %.2f s : %s > %s, %.0f cm, %.1f cd, portée %.0f, %s"), Now, *It->GetName(), *Lamp->GetName(), Away, Lamp->Intensity, Lamp->AttenuationRadius, *Lamp->LightColor.ToString());
			}
		});
	}
}

void ABSVfxWorld::PushLights()
{
	TellLights();
	TArray<FBSVfxLight> Wanted;
	for (const FBSVfxLight& L : Sim.GetLights())
	{
		if (L.Now() > 0.01f)
		{
			Wanted.Add(L);
			Wanted.Last().Energy *= Sim.Quiet(L.Tier, L.At);
		}
	}
	Sim.ZoneLights(Wanted);
	const FVector Feet = HeroPawn.IsValid() ? HeroFeet() : FVector(0, 0, -1.0e6);
	FBSVfxSim::RankLights(Wanted); // une lampe de danger n'est jamais prise par un coup plus vif
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		UPointLightComponent* Lamp = Lamps[I];
		const bool bOn = I < Wanted.Num();
		Lamp->SetVisibility(bOn);
		if (bOn)
		{
			Lamp->SetWorldLocation(Wanted[I].At);
			Lamp->SetLightColor(Wanted[I].Color);
			BSSoftLamp::Reach(*Lamp, Wanted[I].RangeCm);
			Lamp->SetIntensity(BSSoftLamp::Spare(Wanted[I].Now() * Config.CandelaPerEnergy * CompanionShare, Wanted[I].At, Wanted[I].RangeCm, Feet));
		}
	}
}

void ABSVfxWorld::PushCraters()
{
	const TArray<FBSVfxCrater>& Craters = Sim.GetCraters();
	for (int32 Slot = 0; Slot < CraterDecals.Num(); ++Slot)
	{
		const int32 Id = CraterIds[Slot];
		if (Id != 0 && !Craters.ContainsByPredicate([Id](const FBSVfxCrater& C) { return C.Id == Id; }))
		{
			CraterIds[Slot] = 0;
			CraterDecals[Slot]->SetVisibility(false);
		}
	}
	for (const FBSVfxCrater& C : Craters)
	{
		int32 Slot = CraterIds.IndexOfByKey(C.Id);
		if (Slot == INDEX_NONE)
		{
			Slot = CraterIds.IndexOfByKey(0);
			if (Slot == INDEX_NONE)
			{
				continue;
			}
			CraterIds[Slot] = C.Id;
			UDecalComponent* Decal = CraterDecals[Slot];
			Decal->DecalSize = FVector(60.f, C.RadiusCm, C.RadiusCm);
			Decal->SetWorldLocationAndRotation(C.At, FRotator(-90.f, C.YawDeg, 0.f));
			Decal->SetRelativeScale3D(FVector::OneVector);
			Decal->MarkRenderStateDirty();
			Decal->SetVisibility(true);
			CraterMaterials[Slot]->SetVectorParameterValue(TEXT("Color"), C.Color);
			CraterMaterials[Slot]->SetScalarParameterValue(TEXT("Seed"), static_cast<float>(C.Id % 17));
		}
		if (C.GrowS > 0.f)
		{
			const double Part = static_cast<double>(C.Radius() / FMath::Max(C.RadiusCm, 1.f));
			CraterDecals[Slot]->SetRelativeScale3D(FVector(1.0, Part, Part));
		}
		CraterMaterials[Slot]->SetScalarParameterValue(TEXT("Opacity"), C.Opacity());
		CraterMaterials[Slot]->SetScalarParameterValue(TEXT("Heat"), C.Heat * FMath::Exp(-C.Age * 1.6f));
	}
}
