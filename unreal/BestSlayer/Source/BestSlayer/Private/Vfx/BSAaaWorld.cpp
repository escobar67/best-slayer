#include "Vfx/BSAaaWorld.h"

#include "BestSlayer.h"
#include "Bosses/BSContremaitre.h"
#include "Bosses/BSCrapaud.h"
#include "Bosses/BSRecycleur.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Presentation/BSPresentationData.h"
#include "ProceduralMeshComponent.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaHeroLook.h"
#include "Vfx/BSAaaZoneDecal.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace BSAaaActor
{
	const TCHAR* const FlipAddPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaFlipAdd.M_AaaFlipAdd");
	const TCHAR* const FlipMixPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaFlipMix.M_AaaFlipMix");
	const TCHAR* const AirPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaAir.M_AaaAir");
	const TCHAR* const BeamPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaBeam.M_AaaBeam");
	const TCHAR* const PunchPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaPunch.M_AaaPunch");
	const TCHAR* const RimPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaHitRim.M_AaaHitRim");
	const TCHAR* const SolidPath = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxSolid.M_VfxSolid");
	const TCHAR* const SheetRoot = TEXT("/Game/BestSlayer/Vfx/Flipbooks/");

	constexpr int32 LampCount = 9;
	constexpr int32 QuadTierFloor = 64;
	constexpr int32 SolidTierFloor = 1536;
	const FName OverlayKey(TEXT("aaa"));

	/** Tube unitaire du laser : axe X de 0 à 1, rayon 1 ; anneaux serrés vers la gueule, là où il se pince. */
	void BuildTube(UProceduralMeshComponent& Mesh)
	{
		constexpr int32 Sides = 40;
		constexpr int32 Rings = 56;
		TArray<FVector> Vertices, Normals;
		TArray<FVector2D> UV;
		TArray<int32> Triangles;
		for (int32 R = 0; R <= Rings; ++R)
		{
			const float T = static_cast<float>(R) / static_cast<float>(Rings);
			for (int32 S = 0; S <= Sides; ++S)
			{
				const float U = static_cast<float>(S) / static_cast<float>(Sides);
				const FVector N(0.0, FMath::Cos(2.f * PI * U), FMath::Sin(2.f * PI * U));
				Vertices.Add(FVector(T * T, N.Y, N.Z));
				Normals.Add(N);
				UV.Add(FVector2D(U, T * T));
			}
		}
		for (int32 R = 0; R < Rings; ++R)
		{
			for (int32 S = 0; S < Sides; ++S)
			{
				const int32 A = R * (Sides + 1) + S;
				const int32 B = A + Sides + 1;
				for (const int32 I : {A, B, A + 1, A + 1, B, B + 1})
				{
					Triangles.Add(I);
				}
			}
		}
		const TArray<FColor> NoColors;
		const TArray<FProcMeshTangent> NoTangents;
		Mesh.CreateMeshSection(0, Vertices, Triangles, Normals, UV, NoColors, NoTangents, false);
	}

	UProceduralMeshComponent* AddSurface(AActor& Host, bool bShadow, int32 SortPriority)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(&Host);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->SetupAttachment(Host.GetRootComponent());
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(bShadow);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetTranslucentSortPriority(SortPriority);
		Mesh->SetVisibility(false);
		Mesh->RegisterComponent();
		return Mesh;
	}

	/** Envoie des quadrilatères dans une section, par paliers de taille pour ne presque jamais la recréer. */
	void PushQuads(UProceduralMeshComponent& Mesh, int32 Section, FBSAaaQuads& Quads, int32& Tier, UMaterialInterface* Material)
	{
		if (Quads.Vertices.Num() == 0)
		{
			if (Tier > 0)
			{
				Mesh.SetMeshSectionVisible(Section, false);
			}
			return;
		}
		int32 Needed = QuadTierFloor;
		while (Needed < Quads.Vertices.Num())
		{
			Needed *= 2;
		}
		const bool bCreate = Needed > Tier;
		Tier = FMath::Max(Tier, Needed);
		Quads.Pad(Tier);
		const TArray<FVector> NoNormals;
		const TArray<FProcMeshTangent> NoTangents;
		if (bCreate)
		{
			Mesh.CreateMeshSection_LinearColor(Section, Quads.Vertices, Quads.Triangles, NoNormals, Quads.UV0, Quads.UV1, Quads.UV2, Quads.UV3, Quads.Colors, NoTangents, false, false);
			Mesh.SetMaterial(Section, Material);
		}
		else
		{
			Mesh.UpdateMeshSection_LinearColor(Section, Quads.Vertices, NoNormals, Quads.UV0, Quads.UV1, Quads.UV2, Quads.UV3, Quads.Colors, NoTangents, false);
		}
		Mesh.SetMeshSectionVisible(Section, true);
	}

	/** Matière éclairée (chaîne, rouleaux) dans la section 0. */
	void PushFacets(UProceduralMeshComponent& Mesh, FBSVfxMesh& Buffer, int32& Tier, UMaterialInterface* Material)
	{
		const bool bEmpty = Buffer.Vertices.Num() == 0;
		Mesh.SetVisibility(!bEmpty && Material != nullptr);
		if (bEmpty || !Material)
		{
			return;
		}
		const int32 Needed = FBSVfxMesh::Tier(Buffer.Vertices.Num(), SolidTierFloor);
		const bool bCreate = Needed > Tier;
		Tier = FMath::Max(Tier, Needed);
		Buffer.Pad(Tier);
		TArray<FColor> Colors;
		Colors.Reserve(Buffer.Colors.Num());
		for (const FLinearColor& C : Buffer.Colors)
		{
			Colors.Add(C.ToFColor(false)); // linéaire : le matériau lit la couleur de sommet telle quelle
		}
		const TArray<FVector> NoNormals;
		const TArray<FProcMeshTangent> NoTangents;
		if (bCreate)
		{
			Mesh.CreateMeshSection(0, Buffer.Vertices, Buffer.Triangles, NoNormals, Buffer.UVs, Colors, NoTangents, false);
			Mesh.SetMaterial(0, Material);
		}
		else
		{
			Mesh.UpdateMeshSection(0, Buffer.Vertices, NoNormals, Buffer.UVs, Colors, NoTangents);
		}
	}

	UMaterialInterface* LoadMaster(const TCHAR* Path)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path);
		if (!Material)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Effets AAA : matériau %s absent (unreal/tools/setup_aaa_materials.py)"), Path);
		}
		return Material;
	}
}

ABSAaaWorld::ABSAaaWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : les images lui font face
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	HeroLook = CreateDefaultSubobject<UBSAaaHeroLook>(TEXT("HeroLook"));
	UltStage = CreateDefaultSubobject<UBSAaaUltStage>(TEXT("UltStage"));
	PunchView = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PunchView"));
	PunchView->SetupAttachment(RootComponent);
	PunchView->bUnbound = true;
	PunchView->bEnabled = false;
	PunchView->Priority = 20.f;
}

ABSAaaWorld* ABSAaaWorld::Find(const UObject* Context)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ABSAaaWorld> It(World); It; ++It)
	{
		return It->bReady ? *It : nullptr;
	}
	return nullptr;
}

void ABSAaaWorld::Attach(ABSVfxWorld& Host)
{
	UWorld* World = Host.GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (TActorIterator<ABSAaaWorld> It(World); It; ++It)
	{
		return; // jamais deux
	}
	FActorSpawnParameters Params;
	Params.Owner = &Host;
	World->SpawnActor<ABSAaaWorld>(ABSAaaWorld::StaticClass(), FTransform::Identity, Params);
}

void ABSAaaWorld::BeginPlay()
{
	Super::BeginPlay();
	ABSVfxWorld* Host = Cast<ABSVfxWorld>(GetOwner());
	if (!Host)
	{
		SetActorTickEnabled(false);
		return;
	}
	Vfx = Host;
	SetActorTransform(FTransform::Identity); // les sommets sont en coordonnées du monde
	Host->AddTickPrerequisiteActor(this); // il affiche ce que cette image a nourri

	TArray<FString> LoadErrors;
	FBSFlatJson Bosses, EnemyData, SevereData, Loot;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/vfx_aaa.json")), Aaa, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), Bosses, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), EnemyData, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("heroes/severe.json"), SevereData, LoadErrors);
	BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, LoadErrors);
	Pickup.Take(Loot, TEXT("pickup_fx"), TEXT("pickup_fx"));
	Flip.Config.Load(Feedback, Aaa, LoadErrors);
	Air.Load(Aaa, LoadErrors);
	Punch.Load(SevereData, LoadErrors);
	UltStage->Load(Aaa);
	Laser.Config.Load(Bosses, LoadErrors);
	HitConfig.Load(Feedback, EnemyData, LoadErrors);
	LevelLook.Load(Aaa, LoadErrors);
	EliteDeath = Feedback.NumberOr(TEXT("death_burst.elite_mult"), EliteDeath);
	Gate.Load(Feedback, LoadErrors);
	SlamSheet.Take(Feedback, TEXT("wall_slam"), TEXT("wall_slam"));
	HeroLook->Load(Feedback, Aaa, LoadErrors);
	for (const FString& Error : LoadErrors)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets AAA : %s"), *Error);
	}
	const FBSVfxConfig& Look = Host->GetConfig();
	OrbColor = Look.Orb.Enemy.Body;
	OrbReflected = Look.Orb.Reflected.Body;

	// Une planche = une section, additive ou mêlée
	using namespace BSAaaActor;
	FlipAdd = AddSurface(*this, false, 6);
	FlipMix = AddSurface(*this, false, 4);
	AirMesh = AddSurface(*this, false, 2);
	SolidMesh = AddSurface(*this, true, 0);
	UMaterialInterface* const AddMaster = LoadMaster(FlipAddPath);
	UMaterialInterface* const MixMaster = LoadMaster(FlipMixPath);
	for (const FBSAaaSheet& Sheet : Flip.Config.Sheets)
	{
		UMaterialInterface* Master = Sheet.bAdd ? AddMaster : MixMaster;
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *(FString(SheetRoot) + TEXT("T_Flip_") + Sheet.Name + TEXT(".T_Flip_") + Sheet.Name));
		UMaterialInstanceDynamic* Mid = Master && Texture ? UMaterialInstanceDynamic::Create(Master, this) : nullptr;
		if (Mid)
		{
			Mid->SetTextureParameterValue(TEXT("Sheet"), Texture);
			Mid->SetScalarParameterValue(TEXT("Gain"), Sheet.bAdd ? Flip.Config.Gain : Flip.Config.MixGlow);
			Mid->SetVectorParameterValue(TEXT("UnderColor"), Flip.Config.Underglow);
		}
		FlipMaterials.Add(Mid);
		FlipTiers.Add(0);
	}
	FlipAdd->SetVisibility(AddMaster != nullptr);
	FlipMix->SetVisibility(MixMaster != nullptr);
	if (UMaterialInterface* AirMaster = LoadMaster(AirPath))
	{
		AirMaterial = AirMaster;
		AirMesh->SetVisibility(true);
	}
	if (UMaterialInterface* BeamMaster = LoadMaster(BeamPath))
	{
		for (int32 I = 0; I < Laser.Config.Layers.Num(); ++I)
		{
			UProceduralMeshComponent* Beam = AddSurface(*this, false, 7 + I);
			BuildTube(*Beam);
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BeamMaster, this);
			const FBSAaaBeamLayer& L = Laser.Config.Layers[I];
			Mid->SetVectorParameterValue(TEXT("Tint"), L.Tint);
			Mid->SetScalarParameterValue(TEXT("EdgePower"), L.EdgePower);
			Mid->SetScalarParameterValue(TEXT("Streaks"), L.Streaks);
			Mid->SetScalarParameterValue(TEXT("Rings"), L.Rings);
			Mid->SetScalarParameterValue(TEXT("Erosion"), L.Erosion);
			Mid->SetScalarParameterValue(TEXT("Stretch"), L.WispStretch);
			Mid->SetScalarParameterValue(TEXT("Speed"), L.WispSpeed);
			Mid->SetScalarParameterValue(TEXT("Wobble"), L.Wobble);
			Beam->SetMaterial(0, Mid);
			Beams.Add(Beam);
			BeamMaterials.Add(Mid);
		}
	}
	RimMaster = LoadMaster(RimPath);
	UltStage->SetGhost(RimMaster);
	SolidMaster = LoadObject<UMaterialInterface>(nullptr, SolidPath); // déjà signalé par ABSVfxWorld
	if (UMaterialInterface* PunchMaster = LoadMaster(PunchPath))
	{
		PunchMaterial = UMaterialInstanceDynamic::Create(PunchMaster, this);
		PunchView->Settings.AddBlendable(PunchMaterial.Get(), 1.f);
	}
	for (int32 I = 0; I < LampCount; ++I)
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

	bReady = true;
	CueHandle = BSEnemyCues::OnCue().AddUObject(this, &ABSAaaWorld::OnEnemyCue);
	SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ABSAaaWorld::WatchSpawn));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		WatchSpawn(*It);
	}
	TWeakObjectPtr<ABSAaaWorld> Self(this);
	Host->SetOverlay(OverlayKey, [Self](const FVector&, FBSVfxMesh& Glow, FBSVfxMesh&)
	{
		if (ABSAaaWorld* W = Self.Get())
		{
			W->DrawGlow(Glow);
		}
	});
}

void ABSAaaWorld::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bReady = false;
	BSEnemyCues::OnCue().Remove(CueHandle);
	UnbindHero();
	for (FBody& Body : Bodies)
	{
		Release(Body);
	}
	Bodies.Reset();
	if (ABSVfxWorld* Host = Vfx.Get())
	{
		Host->SetOverlay(BSAaaActor::OverlayKey, ABSVfxWorld::FOverlay());
	}
	if (GetWorld())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ABSAaaWorld::WatchSpawn(AActor* Spawned)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Spawned))
	{
		Enemy->OnDied.AddUniqueDynamic(this, &ABSAaaWorld::HandleEnemyDied);
		Enemies.AddUnique(Enemy);
	}
	else if (ABSCrapaud* Mother = Cast<ABSCrapaud>(Spawned))
	{
		ToadBoss = Mother;
	}
	else if (ABSContremaitre* Boss = Cast<ABSContremaitre>(Spawned))
	{
		Foreman = Boss;
	}
	else if (ABSGrandRecycleur* Machine = Cast<ABSGrandRecycleur>(Spawned))
	{
		Recycler = Machine;
	}
	else if (ABSEnemyProjectile* Shot = Cast<ABSEnemyProjectile>(Spawned))
	{
		FOrb O;
		O.Actor = Shot;
		O.Key = NextOrb++;
		Orbs.Add(O);
	}
}

void ABSAaaWorld::ReadView()
{
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FRotator Turn;
		PC->GetPlayerViewPoint(View.At, Turn);
		View.Fwd = Turn.RotateVector(FVector(1, 0, 0));
		View.Right = Turn.RotateVector(FVector(0, 1, 0));
		View.Up = Turn.RotateVector(FVector(0, 0, 1));
		int32 Wide = 0, High = 0;
		PC->GetViewportSize(Wide, High);
		if (PC->PlayerCameraManager && Wide > 0 && High > 0)
		{
			// Le champ d'Unreal est horizontal
			TanHalf = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f)) * static_cast<float>(High) / static_cast<float>(Wide);
		}
	}
}

void ABSAaaWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bReady || !Vfx.IsValid())
	{
		return;
	}
	Clock += DeltaSeconds;
	ReadView();
	BindHero();
	ZoneDecalsUsed = 0;
	for (int32 I = LateSounds.Num() - 1; I >= 0; --I)
	{
		LateSounds[I].Left -= DeltaSeconds;
		if (LateSounds[I].Left <= 0.f)
		{
			Sound(*LateSounds[I].Event, LateSounds[I].At);
			LateSounds.RemoveAt(I);
		}
	}
	StepLevels();
	StepToad(DeltaSeconds);
	StepForeman(DeltaSeconds);
	StepRecycler(DeltaSeconds);
	StepRecyclerHeart(DeltaSeconds);
	StepBodies(DeltaSeconds);
	StepHeroBody(DeltaSeconds);
	StepOrbs(DeltaSeconds);
	StepZones(DeltaSeconds);
	for (int32 I = ZoneDecalsUsed; I < ZoneDecals.Num(); ++I)
	{
		ZoneDecals[I]->SetVisibility(false);
	}
	Flip.SetFrozen(IsFrozen());
	Flip.Step(DeltaSeconds);
	Air.Step(IsFrozen() ? 0.f : DeltaSeconds);
	PushFlips();
	PushAir();
	PushSolid();
	ShowBeams();
	TArray<FBSVfxLight> Held;
	Laser.Lights(Held);
	PushLamps(Held);
	PushPunch(DeltaSeconds);
	UltStage->Step(DeltaSeconds, Gate.bPhotosensitive);
	if (bImageDue)
	{
		bImageDue = false;
		if (const ACharacter* Hero = Cast<ACharacter>(HeroPawn.Get())) { UltStage->LeaveImage(*Hero, Vfx->GetConfig().DemainAt(ImageCount++).Body); }
	}
	StepWeapon(DeltaSeconds);
	HeroLook->Step(HeroPawn.Get(), HeroId, View, TanHalf, DeltaSeconds);
}

// --- Affichage -----------------------------------------------------------------------------------------------------

void ABSAaaWorld::PushFlips()
{
	const FVector Feet = HeroFeet();
	if (const ABSVfxWorld* Host = Vfx.Get()) { Flip.FoeBlows = Host->GetSim().GetFoeBlows(); }
	Flip.Build(View, HeroPawn.IsValid() ? &Feet : nullptr, FlipBuffers);
	for (int32 I = 0; I < FlipBuffers.Num() && I < FlipTiers.Num(); ++I)
	{
		if (UMaterialInstanceDynamic* Mid = FlipMaterials[I])
		{
			UProceduralMeshComponent* Mesh = Flip.Config.Sheets[I].bAdd ? FlipAdd : FlipMix;
			BSAaaActor::PushQuads(*Mesh, I, FlipBuffers[I], FlipTiers[I], Mid);
		}
	}
}

void ABSAaaWorld::PushAir()
{
	if (AirMaterial)
	{
		AirBuffer.Reset();
		Air.Build(View, AirBuffer);
		BSAaaActor::PushQuads(*AirMesh, 0, AirBuffer, AirTier, AirMaterial);
	}
}

void ABSAaaWorld::PushSolid()
{
	if (Recycler.IsValid() && PulledScrap.Num() > 0)
	{
		const FVector Core = RecyclerCore();
		FBSVfxMesh Unused; // leur tranche rougie est dessinée par DrawGlow, avec le reste de la lumière
		for (const TWeakObjectPtr<AActor>& Scrap : PulledScrap)
		{
			if (const AActor* Cube = Scrap.Get()) { BSAaaRecipes::MagnetLines(Unused, SolidBuffer, View, Core, Cube->GetActorLocation(), Clock, 4.f); }
		}
	}
	BSAaaActor::PushFacets(*SolidMesh, SolidBuffer, SolidTier, SolidMaster);
}

void ABSAaaWorld::ShowBeams()
{
	const FBSAaaLaserPose& Pose = Laser.GetPose();
	const bool bShow = Pose.bShown && Pose.bFiring && Pose.LengthCm > 1.f;
	for (int32 I = 0; I < Beams.Num(); ++I)
	{
		const FBSAaaBeamLayer& L = Laser.Config.Layers[I];
		const float Radius = Laser.LayerRadius(L);
		Beams[I]->SetVisibility(bShow && Radius > 0.5f);
		if (!bShow)
		{
			continue;
		}
		Beams[I]->SetWorldLocationAndRotation(Pose.Mouth, Pose.Dir.Rotation());
		Beams[I]->SetWorldScale3D(FVector(Pose.LengthCm, Radius, Radius));
		BeamMaterials[I]->SetScalarParameterValue(TEXT("Radius"), Radius);
		BeamMaterials[I]->SetScalarParameterValue(TEXT("Length"), Pose.LengthCm * 0.01f);
		BeamMaterials[I]->SetScalarParameterValue(TEXT("Intensity"), Laser.LayerIntensity(L));
	}
}

void ABSAaaWorld::PushLamps(const TArray<FBSVfxLight>& Wanted)
{
	const float Candela = Vfx->GetConfig().CandelaPerEnergy;
	const FVector Feet = HeroPawn.IsValid() ? HeroFeet() : FVector(0, 0, -1.0e6);
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		const bool bOn = I < Wanted.Num() && Wanted[I].Energy > 0.02f;
		Lamps[I]->SetVisibility(bOn);
		if (bOn)
		{
			Lamps[I]->SetWorldLocation(Wanted[I].At);
			Lamps[I]->SetLightColor(Wanted[I].Color);
			BSSoftLamp::Reach(*Lamps[I], Wanted[I].RangeCm);
			Lamps[I]->SetIntensity(BSSoftLamp::Spare(Wanted[I].Energy * Candela * (Gate.bPhotosensitive ? Gate.SoftMix : 1.f), Wanted[I].At, Wanted[I].RangeCm, Feet));
		}
	}
}

void ABSAaaWorld::UltBegins(float WindupS)
{
	Punch.Charge(WindupS);
	UltStage->Hush.Begin(WindupS);
	ImageCount = 0;
}

void ABSAaaWorld::UltStrikes()
{
	Punch.Release();
	UltStage->Hush.Strike();
}

void ABSAaaWorld::UltFails()
{
	Punch.Cancel();
	UltStage->Hush.Cancel();
}

void ABSAaaWorld::PushPunch(float Dt)
{
	Punch.Step(Dt);
	const bool bOn = Punch.IsActive() && PunchMaterial != nullptr;
	PunchView->bEnabled = bOn;
	if (bOn)
	{
		PunchMaterial->SetScalarParameterValue(TEXT("Barrel"), Punch.Barrel);
		PunchMaterial->SetScalarParameterValue(TEXT("Vignette"), Punch.Vignette);
		PunchMaterial->SetScalarParameterValue(TEXT("WaveRadius"), Punch.WaveRadius);
		PunchMaterial->SetScalarParameterValue(TEXT("WaveStrength"), Punch.WaveStrength);
		PunchMaterial->SetScalarParameterValue(TEXT("Aberration"), Punch.Aberration);
	}
}

void ABSAaaWorld::PlayFlip(const TCHAR* Effect, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Scale, float SizeMult)
{
	TArray<FBSAaaRing> Rings;
	Flip.Play(Effect, At, Dir, Color, Scale, SizeMult, &Rings);
	for (const FBSAaaRing& Ring : Rings)
	{
		Air.Play(TEXT("flip_ring"), Ring.At, Ring.DiameterCm * 0.5f, DustUnder());
	}
}

void ABSAaaWorld::SetPhotosensitive(bool bOn)
{
	Gate.bPhotosensitive = bOn;
	Flip.bPhotosensitive = bOn;
	Laser.bCalm = bOn;
	Punch.Scale = bOn ? 0.3f : 1.f;
}

bool ABSAaaWorld::IsPhotosensitive(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	return W && W->Gate.bPhotosensitive;
}

FLinearColor ABSAaaWorld::HeroTint(const UObject* Context, const FLinearColor& Fallback)
{
	const ABSAaaWorld* W = Find(Context);
	return W && !W->HeroId.IsNone() ? W->HeroColor : Fallback;
}

const FLinearColor* ABSAaaWorld::OwnTint(const UObject* Context, FName Type)
{
	const ABSAaaWorld* W = Find(Context);
	return W && !W->HeroId.IsNone() && !Type.IsNone() && W->HeroOwnType == Type ? &W->HeroColor : nullptr;
}

bool ABSAaaWorld::DrawsBeam(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	return W && W->Beams.Num() > 0;
}

bool ABSAaaWorld::ReplacesFlares(const UObject* Context)
{
	const ABSAaaWorld* W = Find(Context);
	if (!W || !W->Flip.Config.bEnabled)
	{
		return false;
	}
	const int32 Star = W->Flip.Config.SheetOf(TEXT("impact_star"));
	return W->FlipMaterials.IsValidIndex(Star) && W->FlipMaterials[Star] != nullptr;
}

// --- Zones de danger -----------------------------------------------------------------------------------------------

void ABSAaaWorld::FeedZone(const UObject* Host, int32 ZoneId, const FBSAaaZoneMark& Mark)
{
	ABSAaaWorld* W = Find(Host);
	if (!W)
	{
		return;
	}
	const uint64 Key = (static_cast<uint64>(Host->GetUniqueID()) << 32) | static_cast<uint32>(ZoneId);
	for (FZone& Zone : W->Zones)
	{
		if (Zone.Key == Key)
		{
			if (Mark.bPersistent && !Zone.Mark.bPersistent)
			{
				// L'annonce devient un danger qui dure : l'éclat du coup part maintenant, pas à la fin
				FBurn& Burn = W->Burns.AddDefaulted_GetRef();
				Burn.Mark = Zone.Mark;
				Burn.Mark.Progress = 1.f;
				Burn.bUnder = true;
			}
			Zone.LastStep = FMath::Max(Mark.Progress - Zone.Mark.Progress, 0.f);
			const FBSAaaZoneMark Before = Zone.Mark;
			Zone.Mark = Mark;
			BSAaaZone::KeepSlabs(Zone.Mark, &Before);
			Zone.bFed = true;
			return;
		}
	}
	FZone& Zone = W->Zones.AddDefaulted_GetRef();
	Zone.Key = Key;
	Zone.Mark = Mark;
	BSAaaZone::KeepSlabs(Zone.Mark, nullptr);
	Zone.bFed = true;
}

void ABSAaaWorld::StepZones(float Dt)
{
	for (int32 I = Zones.Num() - 1; I >= 0; --I)
	{
		FZone& Zone = Zones[I];
		if (!Zone.bFed)
		{
			if (Zone.Mark.Release > 0.5f)
			{
				Zones.RemoveAt(I); // son porteur l'a déjà éteinte jusqu'au bout
				continue;
			}
			FBurn& Burn = Burns.AddDefaulted_GetRef();
			Burn.Mark = Zone.Mark;
			Burn.Floor = Zone.Floor;
			if (Zone.Mark.bPersistent || !BSAaaZone::Struck(Zone.Mark.Progress, Zone.LastStep))
			{
				// Interrompue ou simplement finie : elle se retire vite, sans l'éclat d'un coup
				Burn.Mark.Flash = 0.f;
				Burn.Age = BSAaaZone::CancelledFromS;
			}
			else
			{
				Burn.Mark.Progress = 1.f;
			}
			Zones.RemoveAt(I);
			continue;
		}
		Zone.bFed = false;
	}
	for (int32 I = Burns.Num() - 1; I >= 0; --I)
	{
		FBurn& Burn = Burns[I];
		Burn.Age += Dt;
		if (Burn.Age >= BSAaaZone::ReleaseS)
		{
			Burns.RemoveAt(I);
			continue;
		}
		Burn.Mark.Release = FMath::Max(Burn.Age / BSAaaZone::ReleaseS, 0.001f);
		if (Gate.bPhotosensitive)
		{
			Burn.Mark.Flash = FMath::Min(Burn.Mark.Flash, 0.4f);
		}
		if (!Burn.Mark.bDormant && Burn.Mark.Shape != 4) { ShowDecal(Burn.Mark); } // rien n'a brûlé : pas de suie
	}
}

void ABSAaaWorld::ShowDecal(const FBSAaaZoneMark& Mark)
{
	constexpr int32 MaxDecals = 24;
	const FBSPresentationData& P = FBSPresentationData::Get();
	if (ZoneDecalsUsed >= ZoneDecals.Num())
	{
		if (!bZoneAsked)
		{
			// Un seul essai : une matière absente se dit une fois au journal, pas à chaque image
			bZoneAsked = true;
			ZoneMaster = P.ZoneMaterial.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *P.ZoneMaterial);
			if (!ZoneMaster) { UE_LOG(LogBestSlayer, Warning, TEXT("Effets : matière de zone absente (%s), zones sans sol."), *P.ZoneMaterial); }
		}
		if (!ZoneMaster || ZoneDecals.Num() >= MaxDecals)
		{
			return;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ZoneMaster, this);
		UDecalComponent* Decal = NewObject<UDecalComponent>(this);
		Decal->SetUsingAbsoluteLocation(true);
		Decal->SetUsingAbsoluteRotation(true);
		Decal->SetUsingAbsoluteScale(true);
		Decal->SetupAttachment(RootComponent);
		Decal->SetFadeScreenSize(0.f);
		Decal->SetDecalMaterial(Mid);
		Decal->RegisterComponent();
		ZoneDecals.Add(Decal);
		ZoneMaterials.Add(Mid);
	}
	UDecalComponent* Decal = ZoneDecals[ZoneDecalsUsed];
	Decal->SetVisibility(true);
	BSAaaZoneDecal::Apply(*Decal, ZoneMaterials[ZoneDecalsUsed], Mark, P.DecalDepthM * 50.f, Clock);
	++ZoneDecalsUsed;
}

FBSFloorPatch::FProbe ABSAaaWorld::ZoneProbe() const
{
	return [Self = TWeakObjectPtr<const ABSAaaWorld>(this)](const FVector& At, float& OutZ)
	{
		const ABSAaaWorld* W = Self.Get();
		FHitResult Hit;
		if (!W || !W->GetWorld() || !W->GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, BSEnemyFx::FloorProbeUpCm), At - FVector(0.0, 0.0, BSEnemyFx::FloorProbeDownCm),
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(BSZoneFloor), false, W)) || Hit.bStartPenetrating)
		{
			return false;
		}
		OutZ = static_cast<float>(Hit.ImpactPoint.Z);
		return true;
	};
}

// --- Lumière partagée ----------------------------------------------------------------------------------------------

void ABSAaaWorld::DrawGlow(FBSVfxMesh& Glow)
{
	const float EnergyRef = Vfx.IsValid() ? Vfx->GetEnergyRef() : 4.f;
	// Aucune limite de nombre : toutes les zones ont leurs dalles, seul le décalque de suie est compté (ShowDecal)
	const auto Ground = [&](FBSAaaZoneMark Mark, FBSFloorPatch& Floor)
	{
		if (!Floor.IsAround(Mark.Center))
		{
			Floor.Open(Mark.Center, FMath::Max(Mark.HalfAlong, Mark.Shape % 2 == 1 ? Mark.HalfAcross : 0.f) * (Mark.Shape % 2 == 1 ? 1.45f : 1.f) + 60.f, ZoneProbe());
		}
		BSAaaZone::Break(Mark, Clock, [&Floor](const FVector& P) { return Floor.Z(P); }, View.At, EnergyRef, Glow, Gate.bPhotosensitive);
	};
	for (FZone& Zone : Zones) { Ground(Zone.Mark, Zone.Floor); }
	for (FBurn& Burn : Burns)
	{
		if (!Burn.bUnder) { Ground(Burn.Mark, Burn.Floor); }
	}
	Laser.Build(View, EnergyRef, Glow);
	if (ChainK > 0.01f)
	{
		if (bOwnChain)
		{
			BSAaaRecipes::PathHeat(Glow, View, OwnPath, Clock, ChainK, EnergyRef, Gate.bPhotosensitive);
			BSAaaRecipes::EdgeHeat(Glow, View, OwnEdge, 17.f, FMath::Max(ChainK, 0.6f), EnergyRef);
		}
		else
		{
			BSAaaRecipes::ChainHeat(Glow, View, ChainFrom, ChainTo, ChainSag, Clock, ChainK, EnergyRef, Gate.bPhotosensitive);
			BSAaaRecipes::HeadHeat(Glow, View, ChainTo, HeadDir, HeadCm, HeadSpin, FMath::Max(ChainK, 0.6f), EnergyRef);
		}
	}
	if (const ABSCrapaud* Boss = ToadBoss.Get(); Boss && GulpK > 0.01f)
	{
		const FVector Mouth = ToadMouth(*Boss);
		const FVector Feet = Boss->GetActorLocation() - FVector(0, 0, Boss->GetSimpleCollisionHalfHeight());
		BSAaaRecipes::GulpFlow(Glow, Vfx->GetConfig(), View, Mouth, Feet, Boss->GetGulpRadiusCm(), Clock, GulpK);
		BSAaaRecipes::GulpMaw(Glow, Vfx->GetConfig(), View, Mouth, Clock, GulpK, Gate.bPhotosensitive);
	}
	if (Recycler.IsValid() && Vfx.IsValid())
	{
		const FVector Core = RecyclerCore();
		FBSVfxMesh Unused; // les copeaux opaques sont posés par PushSolid
		for (const TWeakObjectPtr<AActor>& Scrap : PulledScrap)
		{
			if (const AActor* Cube = Scrap.Get()) { BSAaaRecipes::MagnetLines(Glow, Unused, View, Core, Cube->GetActorLocation(), Clock, EnergyRef); }
		}
		BSAaaRecipes::OpenCore(Glow, Vfx->GetConfig(), View, Core, Clock, OpenK, Gate.bPhotosensitive);
	}
	const float Above = Aaa.NumberOr(TEXT("heat_stars.above_m"), 0.25f) * BSVfxMath::CmPerM;
	const float StarEnergy = Aaa.NumberOr(TEXT("heat_stars.energy"), 1.3f);
	for (const FBody& Body : Bodies)
	{
		const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Body.Actor.Get());
		if (Enemy && !Enemy->IsHidden() && Enemy->GetPhase() == EBSEnemyPhase::Stunned)
		{
			BSAaaRecipes::StunStars(Glow, SlamSheet, View, Enemy->GetActorLocation() + FVector(0, 0, Enemy->GetSimpleCollisionHalfHeight() + Above), Clock, EnergyRef, StarEnergy);
		}
	}
}
