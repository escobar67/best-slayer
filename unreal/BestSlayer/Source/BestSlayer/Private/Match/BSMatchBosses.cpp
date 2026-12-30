#include "Match/BSMatchBosses.h"

#include "BSMatchShapes.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSAssetPaths.h"
#include "Engine/StaticMesh.h"
#include "Match/BSMatchBody.h"
#include "Presentation/BSDangerZoneDecals.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"

namespace
{
	UBSMatchBody* MatchBossStand(ACharacter& Boss, FName Id)
	{
		UBSMatchBody* Stand = Boss.CreateDefaultSubobject<UBSMatchBody>(TEXT("Stand"));
		Stand->BodyId = Id;
		return Stand;
	}

	UBSModelPresenter* MatchBossModel(ACharacter& Boss, FName Id)
	{
		UBSModelPresenter* Model = Boss.CreateDefaultSubobject<UBSModelPresenter>(TEXT("Model"));
		Model->ModelId = Id;
		BSPresentation::ApplyBody(Boss.GetCapsuleComponent(), Id);
		return Model;
	}

	TMap<FName, TSubclassOf<ABSEnemyBase>> MatchAddClasses()
	{
		TMap<FName, TSubclassOf<ABSEnemyBase>> Out;
		Out.Add(TEXT("faucheur"), ABSPlayFaucheur::StaticClass());
		Out.Add(TEXT("tireur"), ABSPlayTireur::StaticClass());
		Out.Add(TEXT("tank"), ABSPlayTank::StaticClass());
		Out.Add(TEXT("petard"), ABSPlayPetard::StaticClass());
		Out.Add(TEXT("fissureur"), ABSPlayFissureur::StaticClass());
		Out.Add(TEXT("soigneur"), ABSPlaySoigneur::StaticClass());
		Out.Add(TEXT("volant"), ABSPlayVolant::StaticClass());
		Out.Add(TEXT("arpenteur"), ABSPlayArpenteur::StaticClass());
		Out.Add(TEXT("bourdon"), ABSPlayBourdon::StaticClass());
		Out.Add(TEXT("glaneur"), ABSPlayGlaneur::StaticClass());
		return Out;
	}

	/** PV du créneau de mi-parcours, sinon Own ; à la part voulue par la partie (Double Boss). */
	float MatchSlotHealth(const UBSMatchBody* Stand, float Own)
	{
		return Stand ? FMath::Max((Stand->WantedHealth > 0.f ? Stand->WantedHealth : Own) * Stand->HealthMult, 1.f) : Own;
	}
}

ABSMatchContremaitre::ABSMatchContremaitre()
{
	Stand = MatchBossStand(*this, TEXT("contremaitre"));
	AddClasses = MatchAddClasses();
}

void ABSMatchContremaitre::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth = MatchSlotHealth(Stand, MaxHealth);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
}

ABSMatchCrapaud::ABSMatchCrapaud()
{
	// Corps du jeu Godot (mere_crachat.gd) : rayon 1,5 m, hauteur 3 m ; presentation.json le remplace s'il le décrit
	GetCapsuleComponent()->InitCapsuleSize(150.f, 150.f);
	Model = MatchBossModel(*this, TEXT("mere_crachat"));
	ZoneDecals = CreateDefaultSubobject<UBSDangerZoneDecals>(TEXT("ZoneDecals"));
	Stand = MatchBossStand(*this, TEXT("mere_crachat"));
	Acid = CreateDefaultSubobject<UBSMatchCrapaudFx>(TEXT("AcidFx"));
	OrbClass = ABSPlayOrb::StaticClass();
	EggClass = ABSMatchEgg::StaticClass();
	AddClasses = MatchAddClasses();
}

void ABSMatchCrapaud::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth = MatchSlotHealth(Stand, MaxHealth);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
}

ABSMatchRecycleur::ABSMatchRecycleur()
{
	Model = MatchBossModel(*this, TEXT("grand_recycleur"));
	ZoneDecals = CreateDefaultSubobject<UBSDangerZoneDecals>(TEXT("ZoneDecals"));
	Stand = MatchBossStand(*this, TEXT("grand_recycleur"));
	AddClasses = MatchAddClasses();
}

void ABSMatchRecycleur::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth = MatchSlotHealth(Stand, MaxHealth);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
}

ABSMatchAstrarique::ABSMatchAstrarique()
{
	Stand = MatchBossStand(*this, TEXT("astrarique"));
}

void ABSMatchAstrarique::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth = MatchSlotHealth(Stand, MaxHealth);
	OnBossHealthChanged.Broadcast(Health, MaxHealth);
}

void ABSMatchAstrarique::OnShattered()
{
	Super::OnShattered();
	Stand->Vanish();
}

void ABSMatchEgg::BeginPlay()
{
	Super::BeginPlay();
	const float Half = Shell->GetScaledCapsuleHalfHeight();
	const float Wide = Shell->GetScaledCapsuleRadius() * 2.f;
	if (UStaticMesh* Egg = LoadObject<UStaticMesh>(nullptr, *BSAssetPaths::PropMesh(TEXT("res://assets/models/bosses/props/bos_prop_egg.glb")), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		// Modèle du jeu, pied au sol, à l'échelle 1 (BossZones.prop) ; le cœur ne sert plus que de lueur, sous la coque
		bModel = true;
		Hull = NewObject<UStaticMeshComponent>(this);
		Hull->SetupAttachment(GetRootComponent());
		Hull->SetStaticMesh(Egg);
		Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hull->SetRelativeLocation(FVector(0.0, 0.0, -Half));
		Hull->RegisterComponent();
		Yolk = BSMatchShapes::Add(*this, nullptr, BSMatchShapes::EForm::Sphere, FVector(0.f, 0.f, -Half * 0.1f), FVector(Wide * 0.4f, Wide * 0.4f, Half * 0.7f), FRotator::ZeroRotator, FLinearColor(0.30f, 0.90f, 0.06f), 2.f);
		return;
	}
	Hull = BSMatchShapes::Add(*this, nullptr, BSMatchShapes::EForm::Sphere, FVector::ZeroVector, FVector(Wide, Wide, Half * 2.f), FRotator::ZeroRotator, FLinearColor(0.10f, 0.16f, 0.05f));
	Yolk = BSMatchShapes::Add(*this, nullptr, BSMatchShapes::EForm::Sphere, FVector(0.f, 0.f, Half * 0.45f), FVector(Wide * 0.72f, Wide * 0.72f, Half * 1.15f), FRotator::ZeroRotator, FLinearColor(0.30f, 0.90f, 0.06f), 4.f);
}

void ABSMatchEgg::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hull || !Yolk)
	{
		return;
	}
	const bool bAlive = CanReceiveHeroHit();
	Hull->SetVisibility(bAlive);
	Yolk->SetVisibility(bAlive);
	const float Wobble = GetWobbleScale();
	const float Half = Shell->GetScaledCapsuleHalfHeight();
	const float Wide = Shell->GetScaledCapsuleRadius() * 2.f;
	if (bModel)
	{
		Hull->SetRelativeScale3D(FVector(1.f / Wobble, 1.f / Wobble, Wobble));
		// Le cœur gonfle jusqu'à luire par les creux de la coque, sans jamais en sortir : le plus urgent à casser se voit
		const float Swell = FMath::Lerp(0.4f, 0.94f, GetHatchProgress());
		BSMatchShapes::Resize(Yolk, FVector(Wide * Swell, Wide * Swell, Half * 1.6f * Swell));
		BSMatchShapes::Paint(Yolk, FLinearColor(0.30f, 0.90f, 0.06f), 2.f + 10.f * GetHatchProgress());
		return;
	}
	BSMatchShapes::Resize(Hull, FVector(Wide / Wobble, Wide / Wobble, Half * 2.f * Wobble));
	// Le cœur s'allume à l'approche de l'éclosion : le plus urgent à casser se voit
	BSMatchShapes::Paint(Yolk, FLinearColor(0.30f, 0.90f, 0.06f), 3.f + 16.f * GetHatchProgress());
}

UClass* BSMatchBosses::ClassFor(const FString& BossId)
{
	if (BossId == TEXT("contremaitre")) { return ABSMatchContremaitre::StaticClass(); }
	if (BossId == TEXT("mere_crachat")) { return ABSMatchCrapaud::StaticClass(); }
	if (BossId == TEXT("grand_recycleur")) { return ABSMatchRecycleur::StaticClass(); }
	if (BossId == TEXT("astrarique")) { return ABSMatchAstrarique::StaticClass(); }
	return nullptr;
}
