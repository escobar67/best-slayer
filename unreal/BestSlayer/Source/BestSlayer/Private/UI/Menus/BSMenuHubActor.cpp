#include "UI/Menus/BSMenuHubActor.h"

#include "Arena/BSArenaLayout.h"
#include "Arena/BSArenaMeshBuilder.h"
#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSEnemyHit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchPlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Presentation/BSCombatFx.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuHub.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Hub/BSHubNight.h"
#include "Hub/BSHubWaveFx.h"
#include "Vfx/BSAaaWorld.h"

namespace BSMenuHubActorDetail
{
	/** Loin de l'arène de la carte courante (cm) : ses murs ne s'y voient pas ; ABSHubNight éteint son ciel. */
	const FVector HubOrigin(0.0, 200000.0, 0.0);
	/** Candelas par unité d'énergie de Godot (ordre de grandeur des lampes de la Fonderie). */
	constexpr float CdPerEnergy = 14.f;

	struct FLook
	{
		/** Matière du jeu, si elle est importée. */
		const TCHAR* Asset;
		/** Teinte de repli (sRGB). */
		FColor Color;
		/** Matière lumineuse : force de M_Orb ; 0 sinon. */
		float Glow;
	};

	const FLook& Look(EBSMenuHubMat Mat)
	{
		static const FLook Looks[] = {
			{TEXT("Fonderie/MI_Fonderie_Sol"), FColor(70, 76, 86), 0.f},          // Floor
			{TEXT("Fonderie/MI_Fonderie_Pierre"), FColor(150, 152, 156), 0.f},    // Pale
			{TEXT("Fonderie/MI_Fonderie_Pierre"), FColor(104, 108, 116), 0.f},    // Mid
			{TEXT("Fonderie/MI_Fonderie_PierreSombre"), FColor(58, 62, 70), 0.f}, // Dark
			{TEXT("Hub/MI_Hub_Drap"), FColor(50, 58, 72), 0.f},                   // Cloth
			{TEXT("Fonderie/MI_Fonderie_Acier"), FColor(48, 50, 54), 0.f},        // Iron
			{TEXT("Hub/MI_Hub_Bronze"), FColor(128, 98, 62), 0.f},                // Bronze
			{TEXT("Hub/MI_Hub_Bois"), FColor(66, 56, 48), 0.f},                   // Wood
			{TEXT("Hub/MI_Hub_Paille"), FColor(148, 134, 104), 0.f},               // Straw
			{TEXT("Hub/MI_Hub_Ardoise"), FColor(38, 46, 60), 0.f},                // Slate
			{nullptr, FColor(255, 118, 18), 0.24f},                                 // Flame
			{nullptr, FColor(126, 206, 220), 1.4f},                               // Cold
			{nullptr, FColor(44, 54, 70), 0.f},                                   // Far
			{nullptr, FColor(255, 188, 70), 0.4f},                                // Core
			{nullptr, FColor(3, 4, 8), 0.f}};                                     // Void
		static_assert(UE_ARRAY_COUNT(Looks) == static_cast<int32>(EBSMenuHubMat::Count), "Une apparence par matière du hub");
		return Looks[static_cast<int32>(Mat)];
	}

	UMaterialInterface* Material(UObject* Outer, EBSMenuHubMat Mat)
	{
		const FLook& L = Look(Mat);
		if (L.Asset != nullptr)
		{
			const FString Path = FString(TEXT("/Game/BestSlayer/Arena/")) + L.Asset;
			if (UMaterialInterface* Found = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				return Found;
			}
		}
		const TCHAR* ParentPath = L.Glow > 0.f ? TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb") : TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, ParentPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Parent == nullptr)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Parent, Outer);
		if (Instance != nullptr)
		{
			Instance->SetVectorParameterValue(TEXT("Color"), FLinearColor(L.Color));
			if (L.Glow > 0.f)
			{
				Instance->SetScalarParameterValue(TEXT("Intensity"), L.Glow);
			}
		}
		return Instance;
	}
}

// --- Mannequin -----------------------------------------------------------------------------------------------------

ABSMenuHubDummy::ABSMenuHubDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(45.f, 95.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Capsule->SetCanEverAffectNavigation(false);
	SetRootComponent(Capsule);
	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mannequin"));
	Body->SetupAttachment(Capsule);
	Body->SetRelativeLocation(FVector(0.0, 0.0, -95.0));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ABSMenuHubDummy::BeginPlay()
{
	Super::BeginPlay();
	TArray<FBSMenuHubFace> Faces;
	TArray<FBSMenuHubFace> Target;
	BSMenuHubLayout::BuildDummy(Faces, Target);
	Faces.Append(Target);
	ABSMenuHubActor::BuildMesh(Body, Faces);
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		FlashGlow = UMaterialInstanceDynamic::Create(Glow, this);
		FlashGlow->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.91f, 0.62f));
	}
}

int32 ABSMenuHubDummy::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	const int32 Damage = FMath::RoundToInt(Packet.BaseDamage * Packet.DamageStat * (Packet.bCrit ? Packet.CritDamage : 1.f));
	SwingAge = 0.f;
	Lean = 0.f;
	Swing = FMath::Clamp(4.f + static_cast<float>(Damage) * 0.12f, 4.f, 14.f);
	// Penche dans la direction du coup : axe de rotation perpendiculaire, à plat
	const FVector Push = FVector(Packet.Direction.X, Packet.Direction.Y, 0.0).GetSafeNormal();
	SwingAxis = Push.IsNearlyZero() ? FVector::RightVector : FVector::CrossProduct(FVector::UpVector, Push);
	FString Label = Packet.TagName.IsNone() ? FString() : Packet.TagName.ToString();
	if (Label.IsEmpty())
	{
		Label = BSHeroTags::Name(Packet.Tag);
	}
	// Photosensible : trois éclats par seconde au plus, et bien plus doux
	bCalmFlash = ABSAaaWorld::IsPhotosensitive(this);
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bCalmFlash || Now - FlashedAt > 0.4f)
	{
		FlashAge = 0.f;
		FlashedAt = Now;
	}
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		// Paille et bois : la claque d'un petit ennemi, avec la masse que donnent les dégâts
		TArray<FString> ImpactSounds;
		FBSAudioRules::ImpactLayers(Audio->GetConfig(), EBSImpactTarget::Enemy, FString(TEXT("faucheur")), false, true, Damage, ImpactSounds);
		for (const FString& Layer : ImpactSounds)
		{
			Audio->PlayEvent(Layer, GetActorLocation());
		}
	}
	OnDummyHit.Broadcast(Damage, Label);
	return Damage;
}

void ABSMenuHubDummy::TickFlash(float DeltaSeconds)
{
	constexpr float FlashS = 0.12f;
	FlashAge += DeltaSeconds;
	const bool bOn = FlashAge < FlashS && FlashGlow != nullptr;
	if (bOn)
	{
		FlashGlow->SetScalarParameterValue(TEXT("Intensity"), (bCalmFlash ? 0.25f : 0.9f) * (1.f - FlashAge / FlashS));
	}
	if (bOn != bFlashOn)
	{
		bFlashOn = bOn;
		Body->SetOverlayMaterial(bOn ? FlashGlow.Get() : nullptr);
	}
}

void ABSMenuHubDummy::TickPractice(float DeltaSeconds)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Hero = PC != nullptr ? PC->GetPawn() : nullptr;
	UBSBrecheComponent* Guard = Hero != nullptr ? Hero->FindComponentByClass<UBSBrecheComponent>() : nullptr;
	const bool bNear = bPracticeOn && Guard != nullptr && FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) <= FBSHubPractice::RangeM * 100.f;
	const bool bWasWinding = Practice.Windup() > 0.f;
	const FBSHubPractice::EBeat Beat = Practice.Tick(DeltaSeconds, bNear, bNear && Guard->IsGuarding());
	if (bWasWinding && Practice.Windup() <= 0.f && Beat == FBSHubPractice::EBeat::None)
	{
		ABSVfxWorld::ZoneEnd(this); // le héros s'est éloigné : l'annonce s'éteint avec l'élan
		OnPractice.Broadcast(FBSHubPractice::EBeat::None); // et la consigne aussi
	}
	if (Beat == FBSHubPractice::EBeat::None)
	{
		return;
	}
	if (Beat == FBSHubPractice::EBeat::Windup)
	{
		if (ABSVfxWorld* Fx = ABSVfxWorld::Ensure(*GetWorld()))
		{
			// Même clé que ZoneEnd : l'annonce s'éteint si le héros sort de portée
			const int32 Id = ABSVfxWorld::ZoneKey(this);
			Fx->Play(Fx->GroundUnder(GetActorLocation()), FBSHubPractice::WindupS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
				{ BSHubWaveFx::Omen(Sim, Cfg, Fx->GroundUnder(GetActorLocation()), FBSHubPractice::RangeM * 100.f, FBSHubPractice::WindupS, Id); });
		}
	}
	else
	{
		if (ABSVfxWorld* Fx = ABSVfxWorld::Ensure(*GetWorld()))
		{
			const FVector Foot = Fx->GroundUnder(GetActorLocation());
			Fx->Play(Foot, 0.6f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
				{ BSHubWaveFx::Strike(Sim, Cfg, Foot, FBSHubPractice::RangeM * 100.f, Beat == FBSHubPractice::EBeat::Blocked); });
		}
	}
	const FVector ToHero = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (Beat != FBSHubPractice::EBeat::Windup)
	{
		// Bascule vers le héros, d'un coup sec
		SwingAxis = FVector::CrossProduct(FVector::UpVector, ToHero);
		Swing = 13.f;
		SwingAge = 0.f;
		Lean = 0.f;
	}
	if (Beat == FBSHubPractice::EBeat::Blocked)
	{
		if (IBSHeroDamageable* Target = Cast<IBSHeroDamageable>(Hero))
		{
			FBSEnemyHitPacket Packet;
			Packet.Damage = FBSHubPractice::Damage;
			Packet.From = GetActorLocation();
			Packet.Source = this;
			Target->ReceiveEnemyHit(Packet);
		}
		// L'entraînement ne coûte rien : la garde laisse passer une part du coup, elle est rendue
		Guard->MutableKit().GetBody().Heal(Guard->GetMaxHealth());
	}
	OnPractice.Broadcast(Beat);
}

void ABSMenuHubDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickFlash(DeltaSeconds);
	TickPractice(DeltaSeconds);
	if (Practice.Windup() > 0.f && SwingAge > 0.35f)
	{
		// Élan : il se cabre loin du héros, et tremble en fin de course
		const APawn* Hero = GetWorld()->GetFirstPlayerController() != nullptr ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
		const FVector Away = Hero != nullptr ? (GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
		const float W = Practice.Windup();
		Lean = 15.f * W * W * (3.f - 2.f * W) + 0.7f * W * FMath::Sin(W * 60.f);
		LeanAxis = FVector::CrossProduct(FVector::UpVector, Away);
		Body->SetWorldRotation(FQuat(LeanAxis, FMath::DegreesToRadians(Lean)) * GetActorQuat());
		return;
	}
	if (Lean > 0.f && SwingAge > 1.2f)
	{
		// Élan abandonné ou héros parti : il se redresse, sans rester penché
		Lean = Lean > 0.1f ? Lean * FMath::Exp(-8.f * DeltaSeconds) : 0.f;
		Body->SetWorldRotation(FQuat(LeanAxis, FMath::DegreesToRadians(Lean)) * GetActorQuat());
		return;
	}
	if (SwingAge > 1.2f)
	{
		return;
	}
	SwingAge += DeltaSeconds;
	// Ressort amorti sur son pied : penche sous le coup, revient, dépasse un peu
	const float Angle = SwingAge > 1.2f ? 0.f : Swing * FMath::Exp(-4.5f * SwingAge) * FMath::Sin(SwingAge * 16.f);
	Body->SetWorldRotation(FQuat(SwingAxis, FMath::DegreesToRadians(Angle)) * GetActorQuat());
}

// --- Parvis --------------------------------------------------------------------------------------------------------

ABSMenuHubActor::ABSMenuHubActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Decor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Decor"));
	Decor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Decor);
	Veil = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Voile"));
	Veil->SetupAttachment(Decor);
	Veil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Veil->SetCastShadow(false);
	Fires = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Feux"));
	Fires->SetupAttachment(Decor);
	Fires->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fires->SetCastShadow(false);
}

namespace BSMenuHubActorDetail
{
	/**
	 * Sens des matières tissées et veinées, pour les sommets ajoutés depuis First (même calcul dans hub_preview.py) :
	 * le fil du bois suit la longueur de la pièce, et le damas du drap reprend ses proportions (25 × 38 cm).
	 */
	static void OrientUV(FBSArenaMeshBuilder& B, int32 First, EBSMenuHubMat Mat)
	{
		if (Mat == EBSMenuHubMat::Cloth)
		{
			for (int32 I = First; I < B.UV0.Num(); ++I)
			{
				B.UV0[I].Y /= 1.5;
			}
			return;
		}
		if (Mat != EBSMenuHubMat::Wood || B.UV0.Num() < First + 3)
		{
			return;
		}
		const FVector2D E1 = B.UV0[First + 1] - B.UV0[First];
		const FVector2D E2 = B.UV0[First + 2] - B.UV0[First + 1];
		const FVector2D Long = E1.SizeSquared() >= E2.SizeSquared() ? E1 : E2;
		if (FMath::Abs(Long.Y) <= FMath::Abs(Long.X))
		{
			return;
		}
		for (int32 I = First; I < B.UV0.Num(); ++I)
		{
			const FVector2D Old = B.UV0[I];
			B.UV0[I] = FVector2D(Old.Y, -Old.X);
			// PlanarUV : V descend le long de -Z sur un mur, de -X sur un sol
			const bool bFloor = FMath::Abs(B.Normals[I].Z) >= FMath::Max(FMath::Abs(B.Normals[I].X), FMath::Abs(B.Normals[I].Y));
			B.Tangents[I] = FProcMeshTangent(bFloor ? FVector(-1, 0, 0) : FVector(0, 0, -1), false);
		}
	}
}

namespace BSMenuHubActorDetail
{
static void Gather(const TArray<FBSMenuHubFace>& Faces, TArray<FBSArenaMeshBuilder>& Builders)
{
	Builders.SetNum(static_cast<int32>(EBSMenuHubMat::Count));
	for (const FBSMenuHubFace& F : Faces)
	{
		FBSArenaMeshBuilder& B = Builders[static_cast<int32>(F.Mat)];
		const int32 First = B.UV0.Num();
		const FVector PA = BSArenaSpace::ToUnreal(F.A);
		const FVector PB = BSArenaSpace::ToUnreal(F.B);
		const FVector PC = BSArenaSpace::ToUnreal(F.C);
		// Le passage de Godot à Unreal est un miroir : l'ordre des sommets s'inverse pour garder les faces dehors
		if (F.C.Equals(F.D))
		{
			B.AddTri(PA, PC, PB);
		}
		else
		{
			B.AddQuad(PA, BSArenaSpace::ToUnreal(F.D), PC, PB);
		}
		OrientUV(B, First, F.Mat);
	}
}
}

void ABSMenuHubActor::BuildMesh(UProceduralMeshComponent* Mesh, const TArray<FBSMenuHubFace>& Faces)
{
	TArray<FBSArenaMeshBuilder> Builders;
	BSMenuHubActorDetail::Gather(Faces, Builders);
	for (int32 I = 0; I < Builders.Num(); ++I)
	{
		if (!Builders[I].IsEmpty())
		{
			Builders[I].Commit(Mesh, I, BSMenuHubActorDetail::Material(Mesh, static_cast<EBSMenuHubMat>(I)));
		}
	}
}

void ABSMenuHubActor::BeginPlay()
{
	Super::BeginPlay();
	const FBSMenuHubDecor Plan = BSMenuHubLayout::Build();
	BuildMesh(Decor, Plan.Faces);
	// Voile : disque vertical face au parvis. Sans la matière lumineuse du jeu, un disque opaque boucherait la porte
	VeilGlow = Cast<UMaterialInstanceDynamic>(BSMenuHubActorDetail::Material(Veil, EBSMenuHubMat::Cold));
	if (VeilGlow != nullptr && Plan.PortalRadius > 0.f)
	{
		constexpr int32 Sides = 48;
		FBSArenaMeshBuilder Disc;
		auto Rim = [&Plan](int32 I)
		{
			const double A = UE_DOUBLE_TWO_PI * static_cast<double>(I) / static_cast<double>(Sides);
			return BSArenaSpace::ToUnreal(Plan.PortalCenter + FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * Plan.PortalRadius);
		};
		for (int32 I = 0; I < Sides; ++I)
		{
			Disc.AddTri(BSArenaSpace::ToUnreal(Plan.PortalCenter), Rim(I + 1), Rim(I));
		}
		Disc.Commit(Veil, 0, VeilGlow);
	}
	Hearths = Plan.Fires;
	TArray<FBSMenuHubFace> Burning;
	BSMenuHubLayout::BuildFires(Hearths, 0.f, Burning);
	BuildMesh(Fires, Burning);
	auto AddBlock = [this](const FVector& Center, const FVector& Size, bool bWall)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(Decor);
		Box->SetRelativeLocation(BSArenaSpace::ToUnreal(Center));
		// Axes : x de Godot → Y d'Unreal, z → X, y → Z
		Box->SetBoxExtent(FVector(Size.Z, Size.X, Size.Y) * 50.0);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		if (!bWall)
		{
			// Un meuble n'avance pas la caméra
			Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
		Box->RegisterComponent();
	};
	AddBlock(FVector(0.0, -0.5, 0.0), FVector(BSMenuHubLayout::HalfX * 2.0 + 4.0, 1.0, BSMenuHubLayout::HalfZ * 2.0 + 4.0), true);
	for (const FBSMenuHubBlock& Block : Plan.Blocks)
	{
		AddBlock(Block.Center, Block.Size, Block.bWall);
	}
	for (int32 I = 0; I < Plan.Lights.Num(); ++I)
	{
		const FBSMenuHubLight& Spec = Plan.Lights[I];
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(Decor);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetRelativeLocation(BSArenaSpace::ToUnreal(Spec.At));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(Spec.Energy * BSMenuHubActorDetail::CdPerEnergy);
		Lamp->SetLightColor(FLinearColor(FColor(static_cast<uint8>(Spec.R * 255.f), static_cast<uint8>(Spec.G * 255.f), static_cast<uint8>(Spec.B * 255.f))), true);
		Lamp->SetAttenuationRadius(Spec.Range * 100.f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		if (Spec.bFlicker)
		{
			FFlame Flame;
			Flame.Light = Lamp;
			Flame.Base = Spec.Energy * BSMenuHubActorDetail::CdPerEnergy;
			Flame.Phase = static_cast<float>(I) * 1.7f;
			Flames.Add(Flame);
		}
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Le mannequin est modelé face au sud (+z de Godot), soit −X d'Unreal : c'est déjà le repère du décor
	Dummy = GetWorld()->SpawnActor<ABSMenuHubDummy>(ABSMenuHubDummy::StaticClass(),
		FTransform(PointToWorld(BSMenuHub::DummyX, 0.95f, BSMenuHub::DummyZ)), Params);
}

void ABSMenuHubActor::TickFires()
{
	TArray<FBSMenuHubFace> Burning;
	BSMenuHubLayout::BuildFires(Hearths, Clock, Burning);
	TArray<FBSArenaMeshBuilder> Builders;
	BSMenuHubActorDetail::Gather(Burning, Builders);
	for (int32 I = 0; I < Builders.Num(); ++I)
	{
		// Même nombre de sommets à chaque image (vérifié dans les tests) : seules les positions changent
		if (!Builders[I].IsEmpty())
		{
			Fires->UpdateMeshSection(I, Builders[I].Vertices, Builders[I].Normals, Builders[I].UV0, TArray<FColor>(), Builders[I].Tangents);
		}
	}
}

void ABSMenuHubActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	TickFires();
	if (VeilGlow != nullptr)
	{
		VeilGlow->SetScalarParameterValue(TEXT("Intensity"), 0.5f + 0.1f * FMath::Sin(Clock * 0.9f));
	}
	for (const FFlame& Flame : Flames)
	{
		if (UPointLightComponent* Lamp = Flame.Light.Get())
		{
			// Deux sinus sans rapport simple : une flamme qui respire, jamais un clignotement
			const float K = 1.f + 0.07f * FMath::Sin(Clock * 7.3f + Flame.Phase) + 0.05f * FMath::Sin(Clock * 12.9f + Flame.Phase * 2.1f);
			Lamp->SetIntensity(Flame.Base * K);
		}
	}
}

FVector ABSMenuHubActor::PointToWorld(float X, float Y, float Z) const
{
	return GetActorLocation() + BSArenaSpace::ToUnreal(FVector(X, Y, Z));
}

FVector2D ABSMenuHubActor::WorldToPlan(const FVector& World) const
{
	const FVector Local = (World - GetActorLocation()) * 0.01;
	return FVector2D(Local.Y, -Local.X);
}

FTransform ABSMenuHubActor::GetHeroStart() const
{
	// Vers le nord (−z de Godot) = +X d'Unreal : lacet 0
	return FTransform(PointToWorld(BSMenuHub::SpawnX, 1.05f, BSMenuHub::SpawnZ));
}

// --- Mode de jeu ---------------------------------------------------------------------------------------------------

ABSMenuHubGameMode::ABSMenuHubGameMode()
{
	// Mêmes commandes que la partie : ce qu'on apprend au mannequin sert dans l'arène
	DefaultPawnClass = ABSMatchFantassin::StaticClass();
	PlayerControllerClass = ABSMatchPlayerController::StaticClass();
	HUDClass = AHUD::StaticClass();
}

ABSMenuHubActor* ABSMenuHubGameMode::EnsureHub()
{
	if (HubActor == nullptr && GetWorld() != nullptr)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HubActor = GetWorld()->SpawnActor<ABSMenuHubActor>(ABSMenuHubActor::StaticClass(), FTransform(BSMenuHubActorDetail::HubOrigin), Params);
	}
	return HubActor;
}

void ABSMenuHubGameMode::RestartPlayer(AController* NewPlayer)
{
	if (const ABSMenuHubActor* Place = EnsureHub())
	{
		RestartPlayerAtTransform(NewPlayer, Place->GetHeroStart());
		const UBSMatchHeroRig* Rig = NewPlayer != nullptr ? UBSMatchHeroRig::Of(NewPlayer->GetPawn()) : nullptr;
		if (Rig != nullptr)
		{
			NewPlayer->SetControlRotation(FRotator(Rig->GetStartPitchDeg(), Place->GetHeroStart().Rotator().Yaw, 0.f));
		}
		return;
	}
	Super::RestartPlayer(NewPlayer);
}

void ABSMenuHubGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	for (const FString& Wanted : {UGameplayStatics::ParseOption(Options, TEXT("BSHero")), UBSMenuSubsystem::GetLaunch().Hero, BSMenuDataLoader::LoadProfile().Last.Hero})
	{
		if (BSMatchHeroes::ClassFor(Wanted) != nullptr)
		{
			HeroId = Wanted;
			break;
		}
	}
}

UClass* ABSMenuHubGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Hero = BSMatchHeroes::ClassFor(HeroId);
	return Hero != nullptr ? Hero : Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool ABSMenuHubGameMode::WearHero(const FString& Id)
{
	APlayerController* PC = GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr;
	APawn* Old = PC != nullptr ? PC->GetPawn() : nullptr;
	if (Old == nullptr || Id == HeroId || BSMatchHeroes::ClassFor(Id) == nullptr)
	{
		return false;
	}
	HeroId = Id;
	const FRotator View = PC->GetControlRotation();
	const double Feet = Old->GetActorLocation().Z - Old->GetSimpleCollisionHalfHeight();
	const FTransform Place(FRotator(0.f, Old->GetActorRotation().Yaw, 0.f), Old->GetActorLocation());
	// L'ancien corps part d'abord : le nouveau naît exactement à sa place
	PC->UnPossess();
	Old->Destroy();
	RestartPlayerAtTransform(PC, Place);
	PC->SetControlRotation(View);
	if (APawn* New = PC->GetPawn())
	{
		// Un héros plus grand ou plus petit garde les pieds au sol
		FVector At = New->GetActorLocation();
		At.Z = Feet + New->GetSimpleCollisionHalfHeight() + 1.0;
		New->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	}
	return false;
}

void ABSMenuHubGameMode::StartPlay()
{
	EnsureHub();
	Super::StartPlay();
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	// Après Super : l'arène de la carte a posé sa lumière, celle du hub la remplace
	ABSHubNight::Raise(*World, BSMenuHubActorDetail::HubOrigin);
	// Impacts, chiffres de dégâts et effets des kits : les mêmes que dans une partie
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (Vfx == nullptr || Vfx->GetInt() != 0)
	{
		World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);
	}
}
