// Œuf-cuve de la Mère-Crachat : reprise de src/gameplay/bosses/boss_egg.gd (œuf, pas le cube du Grand Recycleur).

#include "Bosses/BSCrapaudEgg.h"

#include "Combat/BSCombatMath.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyBase.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

ABSCrapaudEgg::ABSCrapaudEgg()
{
	PrimaryActorTick.bCanEverTick = true;
	Shell = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Shell"));
	Shell->InitCapsuleSize(60.f, 66.f);
	Shell->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Shell->SetCollisionObjectType(ECC_WorldDynamic);
	Shell->SetCollisionResponseToAllChannels(ECR_Ignore);
	// Les ennemis butent dessus ; le héros le trouve dans ses coups, mais le traverse (BeginPlay).
	Shell->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Shell->SetGenerateOverlapEvents(false);
	Shell->SetCanEverAffectNavigation(false);
	RootComponent = Shell;
}

void ABSCrapaudEgg::Setup(float InHealth, float InHatchSeconds, float InRadiusM, const FString& InPropModelPath)
{
	EggHealth = EggMaxHealth = FMath::Max(InHealth, 1.f);
	HatchSeconds = FMath::Max(InHatchSeconds, 0.01f);
	EggRadiusCm = BSUnits::Meters(FMath::Max(InRadiusM, 0.05f));
	PropModelPath = InPropModelPath;
}

void ABSCrapaudEgg::BeginPlay()
{
	Super::BeginPlay();
	// Capsule de boss_egg.gd : rayon egg_radius, hauteur max(2,2 × rayon, 2 × rayon) ; posée au sol (pivot aux pieds).
	const float HalfHeight = FMath::Max(EggRadiusCm * 1.1f, EggRadiusCm + 0.5f);
	Shell->SetCapsuleSize(EggRadiusCm, HalfHeight);
	AddActorWorldOffset(FVector(0.f, 0.f, HalfHeight));
	// Un combattant n'arrête pas les héros, l'œuf non plus (Godot : le héros ne bute que sur le décor)
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (ABSEnemyBase::IsHero(*It) && It->GetCapsuleComponent())
		{
			It->GetCapsuleComponent()->IgnoreActorWhenMoving(this, true);
		}
	}
	BP_OnLaid(EggRadiusCm, HatchSeconds);
}

void ABSCrapaudEgg::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bEnded)
	{
		return;
	}
	Age += DeltaSeconds;
	if (Age >= HatchSeconds)
	{
		End(false);
	}
}

int32 ABSCrapaudEgg::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit())
	{
		return 0;
	}
	// F1 sans armure ni résistance (combat_profile de boss_egg.gd), aucun recul.
	const int32 Final = BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
	if (Final <= 0)
	{
		return 0;
	}
	LastHitter = Packet.Source;
	EggHealth -= static_cast<float>(Final);
	BP_OnHurt(static_cast<float>(Final), GetHealthFraction());
	if (EggHealth <= 0.f)
	{
		End(true);
	}
	return Final;
}

void ABSCrapaudEgg::End(bool bBroken)
{
	if (bEnded)
	{
		return;
	}
	bEnded = true;
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bBroken)
	{
		BP_OnBroken();
	}
	else
	{
		BP_OnHatched();
	}
	OnEggEnded.Broadcast(this, bBroken);
	SetLifeSpan(FMath::Max(EndLingerSeconds, 0.01f));
}

void ABSCrapaudEgg::Vanish()
{
	if (bEnded)
	{
		return;
	}
	bEnded = true;
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BP_OnVanish();
	SetLifeSpan(FMath::Max(EndLingerSeconds, 0.01f));
}

float ABSCrapaudEgg::GetHatchProgress() const
{
	return FMath::Clamp(Age / HatchSeconds, 0.f, 1.f);
}

float ABSCrapaudEgg::GetWobbleScale() const
{
	const float K = GetHatchProgress();
	return bEnded ? 1.f : 1.f + 0.10f * K * FMath::Sin(Age * (8.f + 14.f * K));
}

float ABSCrapaudEgg::GetHealthFraction() const
{
	return FMath::Clamp(EggHealth / EggMaxHealth, 0.f, 1.f);
}
