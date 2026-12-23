// Cubes de ferraille et scies du Grand Recycleur : reprise de boss_egg.gd (cube) et du disque de grand_recycleur.gd
// > _launch_saw (GDD design/gdd/boss-scriptes.md > Le Grand Recycleur). Le boss porte le gameplay ; ici, la tenue au sol,
// les PV du cube et l'affichage.

#include "Bosses/BSRecycleurProps.h"

#include "Combat/BSCombatMath.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Vfx/BSAaaWorld.h"

namespace
{
	/** Côté des formes de base du moteur (/Engine/BasicShapes : 100 cm), pour les mettre à l'échelle du repli. */
	constexpr float EngineShapeCm = 100.f;
	/** Épaisseur du disque de repli d'une scie (grand_recycleur.gd > _launch_saw : 0,16 m). */
	constexpr float SawThicknessM = 0.16f;
	/** Contrôle du cube encore traversable (un héros dedans) : toutes les 0,1 s. */
	constexpr float SolidifyCheckS = 0.1f;
}

// --- Cube -----------------------------------------------------------------------------------------------------------

ABSRecycleurCube::ABSRecycleurCube()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	SetRootComponent(Box);
	// Obstacle solide pour les héros, les ennemis et les scies ; le coup du héros le trouve par recouvrement (canal Pawn).
	Box->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Box->SetCanEverAffectNavigation(true);
	Box->SetBoxExtent(FVector(HalfSizeCm));

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Box);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (EngineCube.Succeeded())
	{
		Visual->SetStaticMesh(EngineCube.Object);
		bUsesEngineCube = true;
	}
}

void ABSRecycleurCube::Setup(float SizeMeters, float MaxHealthPoints, UStaticMesh* Mesh)
{
	HalfSizeCm = BSUnits::Meters(FMath::Max(SizeMeters, 0.1f)) * 0.5f;
	HealthMax = HealthLeft = FMath::Max(MaxHealthPoints, 1.f);
	Box->SetBoxExtent(FVector(HalfSizeCm));
	if (Mesh)
	{
		// Modèle importé : pivot au sol (comme dans Godot, où le cube est posé à y = 0), à son échelle.
		Visual->SetStaticMesh(Mesh);
		Visual->SetRelativeLocation(FVector(0.f, 0.f, -HalfSizeCm));
		Visual->SetRelativeScale3D(FVector::OneVector);
		bUsesEngineCube = false;
	}
	else if (bUsesEngineCube)
	{
		// Repli : cube du moteur (centré) mis au côté du cube, couleur rouille de grand_recycleur.gd laissée au Blueprint.
		Visual->SetRelativeLocation(FVector::ZeroVector);
		Visual->SetRelativeScale3D(FVector(HalfSizeCm * 2.f / EngineShapeCm));
	}
}

void ABSRecycleurCube::BeginPlay()
{
	Super::BeginPlay();
	// L'acteur est posé au sol : la boîte (centrée sur la racine) remonte d'un demi-côté.
	AddActorWorldOffset(FVector(0.f, 0.f, HalfSizeCm));
	// Le premier cube tombe sur le héros : il naît traversable pour les pions et ne devient solide qu'une fois vide,
	// sinon la sortie de collision du héros le hisserait dessus ou le coincerait.
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	GetWorldTimerManager().SetTimer(SolidifyTimer, this, &ABSRecycleurCube::TrySolidify, SolidifyCheckS, true, 0.f);
	BP_OnLanded(HalfSizeCm * 2.f);
}

void ABSRecycleurCube::TrySolidify()
{
	if (bBroken)
	{
		GetWorldTimerManager().ClearTimer(SolidifyTimer);
		return;
	}
	TArray<AActor*> Inside;
	Box->GetOverlappingActors(Inside, APawn::StaticClass());
	// Le boss traverse ses cubes : il ne les empêche pas de durcir.
	Inside.RemoveAll([this](const AActor* A) { return A == GetOwner(); });
	if (Inside.Num() == 0)
	{
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		GetWorldTimerManager().ClearTimer(SolidifyTimer);
	}
}

int32 ABSRecycleurCube::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (bBroken)
	{
		return 0;
	}
	// F1 (combat_math.gd) : le cube n'a ni armure ni résistance (boss_egg.gd > combat_profile). From est en m.
	const int32 Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f,
		Packet.bPhysical);
	return FMath::RoundToInt(ApplyDamage(static_cast<float>(Final), Packet.From * BSUnits::CmPerMeter));
}

float ABSRecycleurCube::ApplyDamage(float Damage, const FVector& From)
{
	if (bBroken || Damage <= 0.f)
	{
		return 0.f;
	}
	const float Applied = FMath::Min(Damage, HealthLeft);
	HealthLeft -= Applied;
	BP_OnCubeDamaged(Applied, From, GetHealthFraction());
	if (HealthLeft <= 0.f)
	{
		Break(true);
	}
	return Applied;
}

float ABSRecycleurCube::GetHealthFraction() const
{
	return HealthMax > 0.f ? FMath::Clamp(HealthLeft / HealthMax, 0.f, 1.f) : 0.f;
}

void ABSRecycleurCube::SetPulled(bool bInPulled)
{
	if (bPulled == bInPulled || bBroken)
	{
		return;
	}
	bPulled = bInPulled;
	BP_OnPulled(bPulled);
}

void ABSRecycleurCube::Break(bool bShattered)
{
	if (bBroken)
	{
		return;
	}
	if (bPulled)
	{
		bPulled = false;
		BP_OnPulled(false);
	}
	bBroken = true;
	SetActorEnableCollision(false);
	BP_OnBroken(bShattered);
	ABSAaaWorld::ScrapBreak(this, Visual, 170.f);
	// Le Blueprint joue les éclats ou l'enfoncement ; l'acteur disparaît ensuite (jamais de ferraille fantôme).
	SetLifeSpan(2.f);
}

// --- Scie -----------------------------------------------------------------------------------------------------------

ABSRecycleurSaw::ABSRecycleurSaw()
{
	PrimaryActorTick.bCanEverTick = false;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	SetRootComponent(Pivot);
	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	Disc->SetupAttachment(Pivot);
	// La scie ne bloque rien : ses coups sont jugés par le boss (disque au sol, sautable).
	Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disc->SetCastShadow(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineCylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (EngineCylinder.Succeeded())
	{
		Disc->SetStaticMesh(EngineCylinder.Object);
	}
}

void ABSRecycleurSaw::Setup(float RadiusMeters, UStaticMesh* Mesh)
{
	const float RadiusCm = BSUnits::Meters(FMath::Max(RadiusMeters, 0.1f));
	if (Mesh)
	{
		Disc->SetStaticMesh(Mesh);
		Disc->SetRelativeRotation(FRotator::ZeroRotator);
		Disc->SetRelativeScale3D(FVector::OneVector);
		return;
	}
	// Repli : cylindre du moteur (axe Z) couché sur le côté, axe de rotation le long de la droite de la scie (Y local).
	Disc->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	Disc->SetRelativeScale3D(FVector(RadiusCm * 2.f / EngineShapeCm, RadiusCm * 2.f / EngineShapeCm,
		BSUnits::Meters(SawThicknessM) / EngineShapeCm));
}

void ABSRecycleurSaw::Place(const FVector& Location, const FVector& Dir, float RollRad)
{
	const FVector FlatDir(Dir.X, Dir.Y, 0.f);
	const float Yaw = FlatDir.IsNearlyZero() ? GetActorRotation().Yaw : FMath::RadiansToDegrees(FMath::Atan2(FlatDir.Y, FlatDir.X));
	// Elle roule vers l'avant : rotation autour de sa droite (tangage négatif = le haut du disque part en avant).
	// Composée en quaternions : le tangage dépasse ±90° en roulant, un FRotator direct basculerait le lacet.
	const FQuat Heading = FRotator(0.f, Yaw, 0.f).Quaternion();
	const FQuat Roll = FRotator(-FMath::RadiansToDegrees(FMath::Fmod(RollRad, UE_TWO_PI)), 0.f, 0.f).Quaternion();
	SetActorLocationAndRotation(Location, Heading * Roll);
}

void ABSRecycleurSaw::Retire()
{
	if (bRetired)
	{
		return;
	}
	bRetired = true;
	BP_OnSawEnd();
	ABSAaaWorld::ScrapBreak(this, Disc, 90.f);
	SetLifeSpan(1.5f);
}
