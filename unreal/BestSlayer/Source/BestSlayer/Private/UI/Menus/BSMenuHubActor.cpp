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
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSAssetPaths.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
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
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuHub.h"
#include "UI/Menus/BSMenuHubParts.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Hub/BSHubNight.h"
#include "Hub/BSHubTour.h"
#include "Hub/BSHubWaveFx.h"
#include "Vfx/BSAaaFlip.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSPortalPane.h"

namespace BSMenuHubActorDetail
{
	/** Loin de l'arène de la carte courante (cm) : ses murs ne s'y voient pas ; ABSHubNight éteint son ciel. */
	const FVector HubOrigin(0.0, 200000.0, 0.0);
	/** Candelas par unité d'énergie de Godot (ordre de grandeur des lampes de la Fonderie). */
	constexpr float CdPerEnergy = 9.f;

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
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Mannequin"));
	Body->SetupAttachment(Capsule);
	Body->SetRelativeLocation(FVector(0.0, 0.0, -95.0));
	Simple = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Volumes"));
	Simple->SetupAttachment(Body);
	Simple->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Coque"));
	Shell->SetupAttachment(Body);
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetCastShadow(false);
	Shell->SetVisibility(false);
	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Eclair"));
	FlashLight->SetupAttachment(Capsule);
	FlashLight->SetRelativeLocation(FVector(-75.0, 0.0, 45.0)); // devant la cible, côté héros
	FlashLight->SetIntensityUnits(ELightUnits::Candelas);
	FlashLight->SetIntensity(0.f);
	FlashLight->SetAttenuationRadius(420.f);
	FlashLight->SetLightColor(FLinearColor(1.f, 0.86f, 0.6f));
	FlashLight->SetCastShadows(false);
}

void ABSMenuHubDummy::BeginPlay()
{
	Super::BeginPlay();
	Model = ABSMenuHubActor::PutProp(*this, Body, BSMenuHubLayout::DummyModel, FVector::ZeroVector, 0.f);
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		FlashGlow = UMaterialInstanceDynamic::Create(Glow, this);
		FlashGlow->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.86f, 0.74f));
	}
	if (Model == nullptr)
	{
		TArray<FBSMenuHubFace> Faces;
		TArray<FBSMenuHubFace> Target;
		BSMenuHubLayout::BuildDummy(Faces, Target);
		Faces.Append(Target);
		ABSMenuHubActor::BuildMesh(Simple, Faces);
		// Coque : chaque face avance d'un centimètre le long de sa normale, toutes dans la matière de l'éclair
		for (FBSMenuHubFace& Face : Faces)
		{
			const FVector Out = FVector::CrossProduct(Face.B - Face.A, Face.C - Face.A).GetSafeNormal() * 0.01;
			Face.A += Out;
			Face.B += Out;
			Face.C += Out;
			Face.D += Out;
			Face.Mat = EBSMenuHubMat::Core;
		}
		ABSMenuHubActor::BuildMesh(Shell, Faces);
		Shell->SetMaterial(static_cast<int32>(EBSMenuHubMat::Core), FlashGlow);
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
	if (!Push.IsNearlyZero())
	{
		// L'éclat et la paille partent du côté frappé
		FlashLight->SetWorldLocation(GetActorLocation() - Push * 75.0 + FVector(0.0, 0.0, 45.0));
		if (ABSVfxWorld* Fx = ABSVfxWorld::Ensure(*GetWorld()))
		{
			const FVector At = GetActorLocation() - Push * 24.0 + FVector(0.0, 0.0, 30.0);
			const FVector Foot = Fx->GroundUnder(GetActorLocation());
			Fx->Play(At, 0.6f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSHubWaveFx::Straw(Sim, Cfg, At, Foot, Push, Swing / 14.f); });
		}
	}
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
	constexpr float FlashCd = 17.f; // la lumière fait le coup, la surcouche ne fait que le lier : trop forte, elle voile
	FlashAge += DeltaSeconds;
	const bool bOn = FlashAge < FlashS;
	if (bOn)
	{
		const float Share = (bCalmFlash ? 0.28f : 1.f) * (1.f - FlashAge / FlashS);
		FlashLight->SetIntensity(FlashCd * Share);
		if (FlashGlow != nullptr)
		{
			FlashGlow->SetScalarParameterValue(TEXT("Intensity"), 0.05f * Share);
		}
	}
	if (bOn != bFlashOn)
	{
		bFlashOn = bOn;
		if (!bOn)
		{
			FlashLight->SetIntensity(0.f);
		}
		if (Model != nullptr)
		{
			Model->SetOverlayMaterial(bOn ? FlashGlow.Get() : nullptr);
		}
		else
		{
			Shell->SetVisibility(bOn && FlashGlow != nullptr);
		}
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

namespace BSMenuHubActorDetail
{
	/** glTF (x, y, z) arrive dans Unreal en (x, z, y) ; le hub range Godot en (−z, x, y) : un quart de tour. */
	constexpr float ImportYaw = 90.f;

	UStaticMeshComponent* PutMesh(AActor& Host, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& AtCm, const FQuat& Turn)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(&Host);
		Piece->SetMobility(EComponentMobility::Movable); // l'acteur naît en jeu
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetStaticMesh(Mesh);
		Piece->SetupAttachment(Parent);
		Piece->SetRelativeLocation(AtCm);
		Piece->SetRelativeRotation(Turn);
		Piece->RegisterComponent();
		return Piece;
	}

	/** Matière du hub portée par un emplacement importé (« HubMat_07 ») ; Count si le nom ne dit rien. */
	EBSMenuHubMat MatOfSlot(const FName& Slot)
	{
		const FString Name = Slot.ToString();
		const int32 At = Name.Find(TEXT("HubMat_"));
		const int32 Rank = At == INDEX_NONE ? -1 : FCString::Atoi(*Name.Mid(At + 7, 2));
		return Rank >= 0 && Rank < static_cast<int32>(EBSMenuHubMat::Count) ? static_cast<EBSMenuHubMat>(Rank) : EBSMenuHubMat::Count;
	}
}

UStaticMeshComponent* ABSMenuHubActor::PutProp(AActor& Host, USceneComponent* Parent, const TCHAR* Model, const FVector& AtCm, float GodotYaw, float LeanDeg)
{
	const FString Path = BSAssetPaths::PropMesh(FString(TEXT("res://assets/models/props/")) + Model + TEXT(".glb"));
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Mesh == nullptr)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Hub : %s absent, volumes simples à sa place (matin.ps1 l'importe)"), *Path);
		return nullptr;
	}
	const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(BSMenuHubActorDetail::ImportYaw - GodotYaw));
	return BSMenuHubActorDetail::PutMesh(Host, Parent, Mesh, AtCm, Yaw * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(LeanDeg)));
}

bool ABSMenuHubActor::RaiseDecor(const TArray<FBSMenuHubFace>& Faces)
{
	using namespace BSMenuHubActorDetail;
	// Le nombre suffit en jeu ; l'empreinte complète est comparée par les tests (un autre compilateur arrondit autrement)
	if (Faces.Num() != BSMenuHubParts::Faces)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Hub : hub_decor.glb date d'un autre plan (%d faces au lieu de %d), décor procédural"), BSMenuHubParts::Faces, Faces.Num());
		return false;
	}
	TArray<UStaticMesh*> Meshes;
	for (const TCHAR* Part : BSMenuHubParts::Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/BestSlayer/Models/props/hub_decor/SM_%s.SM_%s"), Part, Part);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Mesh == nullptr)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Hub : %s absent, décor procédural (matin.ps1 l'importe)"), *Path);
			return false;
		}
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			if (MatOfSlot(Slot.MaterialSlotName) == EBSMenuHubMat::Count)
			{
				UE_LOG(LogBestSlayer, Warning, TEXT("Hub : %s, emplacement « %s » inconnu, décor procédural"), Part, *Slot.MaterialSlotName.ToString());
				return false;
			}
		}
		Meshes.Add(Mesh);
	}
	TArray<UMaterialInterface*> Mats;
	Mats.SetNumZeroed(static_cast<int32>(EBSMenuHubMat::Count));
	for (UStaticMesh* Mesh : Meshes)
	{
		UStaticMeshComponent* Piece = PutMesh(*this, Decor, Mesh, FVector::ZeroVector, FQuat(FVector::UpVector, FMath::DegreesToRadians(ImportYaw)));
		for (int32 I = 0; I < Mesh->GetStaticMaterials().Num(); ++I)
		{
			const EBSMenuHubMat Mat = MatOfSlot(Mesh->GetStaticMaterials()[I].MaterialSlotName);
			UMaterialInterface*& Shared = Mats[static_cast<int32>(Mat)];
			if (Shared == nullptr)
			{
				Shared = Material(this, Mat);
			}
			Piece->SetMaterial(I, Shared);
		}
	}
	return true;
}

bool ABSMenuHubActor::RaiseTongues()
{
	// Le feu couvre ce qu'il cache (devant une dalle claire, un feu additif vire au rose) ; les braises ne font qu'éclairer
	UMaterialInterface* Fire = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaFlipFire.M_AaaFlipFire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* Spark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Vfx/M_AaaFlipAdd.M_AaaFlipAdd"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Fire == nullptr || Spark == nullptr)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Hub : flammes simples, matière %s absente (setup_aaa_materials.py)"), Fire == nullptr ? TEXT("M_AaaFlipFire") : TEXT("M_AaaFlipAdd"));
		return false;
	}
	const TCHAR* const Sheets[] = {TEXT("hub_fire"), TEXT("hub_candle"), TEXT("hub_ember"), TEXT("hub_fire")};
	static_assert(UE_ARRAY_COUNT(Sheets) == static_cast<int32>(FBSMenuHubTongue::ESheet::Count), "Une planche par sorte de flamme");
	TArray<UMaterialInstanceDynamic*> Looks;
	for (const TCHAR* Sheet : Sheets)
	{
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/BestSlayer/Vfx/Flipbooks/T_Flip_%s.T_Flip_%s"), Sheet, Sheet), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInstanceDynamic* Look = Texture != nullptr ? UMaterialInstanceDynamic::Create(Looks.Num() >= static_cast<int32>(FBSMenuHubTongue::ESheet::Embers) ? Spark : Fire, this) : nullptr;
		if (Look == nullptr)
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Hub : flammes simples, planche T_Flip_%s absente (setup_aaa_materials.py)"), Sheet);
			return false;
		}
		Look->SetTextureParameterValue(TEXT("Sheet"), Texture);
		Looks.Add(Look);
	}
	bTongues = true;
	GroupOf = BSMenuHubLayout::GroupFlames(Hearths, Wicks);
	for (const int32 Group : GroupOf)
	{
		while (Groups.Num() <= Group)
		{
			UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
			Mesh->SetupAttachment(Decor);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCastShadow(false);
			Mesh->RegisterComponent();
			Groups.Add(Mesh);
		}
	}
	TickTongues();
	for (UProceduralMeshComponent* Mesh : Groups)
	{
		for (int32 I = 0; I < FMath::Min(Looks.Num(), Mesh->GetNumSections()); ++I)
		{
			Mesh->SetMaterial(I, Looks[I]);
		}
	}
	return true;
}

void ABSMenuHubActor::TickTongues()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector Eye = GetActorLocation();
	FRotator Aim = FRotator::ZeroRotator;
	if (PC != nullptr)
	{
		PC->GetPlayerViewPoint(Eye, Aim);
	}
	TArray<FBSMenuHubTongue> Burning;
	BSMenuHubLayout::BuildTongues(Hearths, Wicks, Clock, Burning);
	const FVector Local = (Eye - GetActorLocation()) * 0.01;
	BSMenuHubLayout::SortTongues(Burning, FVector(Local.Y, Local.Z, -Local.X)); // inverse de BSArenaSpace::ToUnreal
	constexpr int32 NumSheets = static_cast<int32>(FBSMenuHubTongue::ESheet::Count);
	TArray<FBSAaaQuads> Quads;
	Quads.SetNum(Groups.Num() * NumSheets);
	for (const FBSMenuHubTongue& T : Burning)
	{
		// Debout, tournée vers l'œil autour de la verticale : une flamme ne se couche pas quand on la regarde d'en haut
		const FVector Foot = BSArenaSpace::ToUnreal(T.Foot);
		const FVector To = (Eye - GetActorLocation() - Foot).GetSafeNormal2D();
		const FVector Side = FVector(-To.Y, To.X, 0.0) * (T.Wide * 50.0);
		const FVector Low = Foot - FVector(0.0, 0.0, T.High * 2.0); // le pied de la flamme peinte est à 2 % du bord
		const FVector Up(0.0, 0.0, T.High * 100.0);
		FBSAaaQuads::FCorner Data;
		Data.Color = FLinearColor(static_cast<float>(T.Tint.X), static_cast<float>(T.Tint.Y), static_cast<float>(T.Tint.Z), T.Alpha);
		Data.Frame = FVector2D(T.Frame, 0.0);
		Data.Look = T.Sheet == FBSMenuHubTongue::ESheet::Hue ? FVector2D(0.55, 0.3) : T.Sheet == FBSMenuHubTongue::ESheet::Embers ? FVector2D(0.45, 0.0) : FVector2D(0.92, 0.95); // braises : froid, sans blanc ; feu : couverture, cœur
		Data.Fade = FVector2D(0.0, T.Energy);
		Quads[GroupOf[T.Source] * NumSheets + static_cast<int32>(T.Sheet)].Quad(Low + Up - Side, Low + Up + Side, Low + Side, Low - Side, Data);
	}
	const TArray<FVector> NoNormals;
	const TArray<FProcMeshTangent> NoTangents;
	for (int32 N = 0; N < Quads.Num(); ++N)
	{
		const FBSAaaQuads& Q = Quads[N];
		UProceduralMeshComponent* Mesh = Groups[N / NumSheets];
		const int32 I = N % NumSheets;
		if (Q.Vertices.Num() == 0)
		{
			continue;
		}
		// Même nombre à chaque image (vérifié dans les tests)
		if (Mesh->GetNumSections() <= I)
		{
			Mesh->CreateMeshSection_LinearColor(I, Q.Vertices, Q.Triangles, NoNormals, Q.UV0, Q.UV1, Q.UV2, Q.UV3, Q.Colors, NoTangents, false, false);
		}
		else
		{
			Mesh->UpdateMeshSection_LinearColor(I, Q.Vertices, NoNormals, Q.UV0, Q.UV1, Q.UV2, Q.UV3, Q.Colors, NoTangents, false);
		}
	}
}

void ABSMenuHubActor::BeginPlay()
{
	Super::BeginPlay();
	FBSMenuHubDecor Plan = BSMenuHubLayout::Build();
	// Le lieu suit le Foyer du joueur local : en ligne, chacun voit le sien
	const FBSMenuHearth Kept = BSMenuDataLoader::LoadProfile().Hearth;
	BSMenuHubLayout::Dress(Plan, Kept);
	if (!RaiseDecor(Plan.Faces))
	{
		BuildMesh(Decor, Plan.Faces);
	}
	TArray<FBSMenuHubFace> Spare;
	for (const FBSMenuHubProp& Prop : Plan.Props)
	{
		if (PutProp(*this, Decor, Prop.Model, BSArenaSpace::ToUnreal(Prop.At), Prop.Yaw, Prop.Lean) == nullptr)
		{
			Spare.Append(Prop.Spare);
		}
	}
	if (Spare.Num() > 0)
	{
		UProceduralMeshComponent* Rough = NewObject<UProceduralMeshComponent>(this);
		Rough->SetupAttachment(Decor);
		Rough->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rough->RegisterComponent();
		BuildMesh(Rough, Spare);
	}
	if (Plan.Trophies.Num() > 0)
	{
		UProceduralMeshComponent* Shelf = NewObject<UProceduralMeshComponent>(this);
		Shelf->SetupAttachment(Decor);
		Shelf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shelf->RegisterComponent();
		BuildMesh(Shelf, Plan.Trophies);
	}
	// Voile : disque vertical face au parvis. Sans la matière lumineuse du jeu, un disque opaque boucherait la porte
	Vortex.Heart = GetActorLocation() + BSArenaSpace::ToUnreal(Plan.PortalMouth);
	Vortex.Side = BSArenaSpace::ToUnreal(FVector(1, 0, 0)).GetSafeNormal();
	Vortex.Out = BSArenaSpace::ToUnreal(FVector(0, 0, 1)).GetSafeNormal();
	Vortex.HalfWide = Plan.PortalHalfWide * 100.f;
	Vortex.HalfTall = Plan.PortalHalfTall * 100.f;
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
	TintVeil(Kept);
	Hearths = Plan.Fires;
	Wicks = Plan.Wicks;
	if (!RaiseTongues())
	{
		// Planches absentes : les bougies brûlent aussi en volumes simples
		for (const FVector& Wick : Wicks) { Hearths.Add({Wick, 0.05f, 0.12f}); }
		TArray<FBSMenuHubFace> Burning;
		BSMenuHubLayout::BuildFires(Hearths, 0.f, Burning);
		BuildMesh(Fires, Burning);
	}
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
		Lamp->SetCastShadows(Spec.bShadow);
		Lamp->SetSourceRadius(Spec.bShadow ? 5.f : 0.f); // pénombre douce au pied des meubles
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

void ABSMenuHubActor::TintVeil(const FBSMenuHearth& State)
{
	const FBSMenuColor& C = State.Veil;
	const FLinearColor Tone = State.bOn && State.bVeil
		? FLinearColor(FColor(static_cast<uint8>(C.R * 255.f), static_cast<uint8>(C.G * 255.f), static_cast<uint8>(C.B * 255.f)))
		: FLinearColor(BSMenuHubActorDetail::Look(EBSMenuHubMat::Cold).Color);
	Vortex.Color = Tone;
	if (VeilGlow != nullptr) { VeilGlow->SetVectorParameterValue(TEXT("Color"), Tone); }
}

void ABSMenuHubActor::RaiseVortex()
{
	ABSVfxWorld* Fx = bVortex ? nullptr : ABSVfxWorld::Ensure(*GetWorld());
	if (Fx == nullptr)
	{
		return;
	}
	bVortex = true;
	Veil->SetVisibility(false);
	Vortex.EnergyRef = Fx->GetEnergyRef();
	Gate = UBSPortalPane::Hang(*this, TEXT("M_PortailArene"));
	Breath = Gate ? UBSPortalPane::Hang(*this, TEXT("M_PortailSouffle")) : nullptr;
	if (Breath) { Breath->SetTranslucentSortPriority(1); }
	if (Gate) { return; }
	// Retiré dans EndPlay : le dessin ne survit jamais au parvis
	Fx->SetOverlay(GetFName(), [this, Fx](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		Vortex.TimeS = Clock;
		Vortex.bCalm = Fx->GetFlashGate().bPhotosensitive;
		BSHubPortal::Draw(Glow, Dust, Vortex, Eye);
	});
}

void ABSMenuHubActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ABSVfxWorld* Fx = ABSVfxWorld::Find(this)) { Fx->SetOverlay(GetFName(), nullptr); }
	Super::EndPlay(Reason);
}

void ABSMenuHubActor::Flare(const TArray<FString>& Genres)
{
	const FBSMenuHearth Kept = BSMenuDataLoader::LoadProfile().Hearth;
	Flaring.Reset();
	FlareRest.Reset();
	for (int32 I = 0; I < Hearths.Num(); ++I)
	{
		const int32 Work = BSMenuHubLayout::BasinOf(Hearths[I]);
		if (Kept.Works.IsValidIndex(Work) && Genres.Contains(Kept.Works[Work].Genre))
		{
			Flaring.Add(I);
			FlareRest.Add(Hearths[I].H);
		}
	}
	FlareAt = Clock;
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
	RaiseVortex();
	if (Gate)
	{
		ABSVfxWorld* Fx = ABSVfxWorld::Find(this);
		Vortex.TimeS = Clock;
		Vortex.bCalm = Fx && Fx->GetFlashGate().bPhotosensitive;
		Gate->ShowGate(Vortex);
		if (Breath) { Breath->ShowGate(Vortex, GateBreathCm); }
	}
	for (int32 I = 0; I < Flaring.Num(); ++I) { Hearths[Flaring[I]].H = FlareRest[I] * BSMenuHubLayout::FlareScale(Clock - FlareAt); }
	if (Flaring.Num() > 0 && Clock - FlareAt > BSMenuHubLayout::FlareS) { Flaring.Reset(); }
	if (bTongues)
	{
		TickTongues();
	}
	else
	{
		TickFires();
	}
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
	if (ABSHubTour::Requested())
	{
		if (ABSHubTour* Tour = World->SpawnActor<ABSHubTour>(ABSHubTour::StaticClass(), FTransform::Identity)) { Tour->Setup(HubActor); }
	}
	const IConsoleVariable* Vfx = IConsoleManager::Get().FindConsoleVariable(TEXT("bs.Vfx.World"));
	if (Vfx == nullptr || Vfx->GetInt() != 0)
	{
		World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);
	}
}
