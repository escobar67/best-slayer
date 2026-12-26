#include "Enemies/BSEnemySpecials.h"

#include "Audio/BSAudioSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetFixedZone.h"
#include "Presentation/BSPresentationData.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	/** Lecteur des nombres d'une fiche d'ennemi pour les FromData. */
	auto SpecialsGetter(const FBSEnemyData& D)
	{
		return [&D](const TCHAR* Key, float Default) { return D.GetNumber(FName(Key), Default); };
	}

	FLinearColor SpecialsColor(const FBSEnemyData& D, const TCHAR* Key, const FLinearColor& Default)
	{
		const FLinearColor* Found = D.Colors.Find(FName(Key));
		return Found ? *Found : Default;
	}

	/** Pieds d'un héros : le bas de son corps de collision. */
	FVector SpecialsFeet(const AActor& Actor)
	{
		return Actor.GetActorLocation() - FVector(0.f, 0.f, Actor.GetSimpleCollisionHalfHeight());
	}

	// Présentation seulement (fissureur.gd > _process, soigneur.gd, volant.gd) : aucune règle n'en dépend.
	constexpr float SpecialsTrailEvery = 0.12f;
	constexpr float SpecialsCrustEvery = 0.15f;
	constexpr float SpecialsHealFade = 0.35f;
	/** Rayon de sondage du sol sous le Volant (cm). */
	constexpr float SpecialsGroundProbe = 4000.f;
	/** Lanterne du Soigneur (soigneur.gd : OmniLight, portée 4 m, énergie 0,25 puis jusqu'à 2,65 au soin). */
	constexpr float SpecialsLampReach = 400.f;
	constexpr float SpecialsLampIdle = 0.25f;
	constexpr float SpecialsLampHeal = 2.4f;
	/** Chute de la dépouille du Volant (cm/s²) : au sol quand son clip s'écrase, 0,5 s depuis la hauteur de vol. */
	constexpr float SpecialsCorpseGravity = 1200.f;
	/** En dessous, il meurt déjà au sol : pas de choc. */
	constexpr float SpecialsCorpseMinFall = 20.f;
	/** Matières du sol des deux arènes : motif lu dans la position, une dalle soulevée garde le dessin du sol d'où elle sort. */
	const TCHAR* const SpecialsFloorSkins[] = {TEXT("MI_Fonderie_Sol"), TEXT("MI_Radome_Piste")};
	/** Sol modélisé de La Fonderie : ses UV sont propres à chaque dalle, les éclats portent sa pierre projetée. */
	const TCHAR* const SpecialsKitFloors[] = {TEXT("MI_FonderieKit_Dalle"), TEXT("MI_FonderieKit_DalleCour")};
	const TCHAR* const SpecialsKitSlabs[] = {TEXT("/Game/BestSlayer/Arena/Fonderie/Kit/MI_FonderieKit_DalleLevee.MI_FonderieKit_DalleLevee"),
		TEXT("/Game/BestSlayer/Arena/Fonderie/Kit/MI_FonderieKit_DalleLeveeCour.MI_FonderieKit_DalleLeveeCour")};
	/** Pierre unie des effets, si l'arène n'a pas de matière connue. */
	const TCHAR* const SpecialsSlabFallback = TEXT("/Game/BestSlayer/Materials/Vfx/M_VfxSolid.M_VfxSolid");
	/** Pieds à moins de ça du sol : le Volant y est (cm). */
	constexpr float SpecialsTouchdown = 25.f;
}

// ---------------------------------------------------------------- Fissureur

ABSFissureur::ABSFissureur()
{
	EnemyId = TEXT("fissureur");
	LateKind = EBSLateKind::Vise;
	CreateDefaultSubobject<UBSEnemyBody>(TEXT("Body"));
	Slabs = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Slabs"));
	Slabs->SetupAttachment(GetRootComponent());
	Slabs->SetUsingAbsoluteLocation(true); // les dalles restent où le sol a cassé
	Slabs->SetUsingAbsoluteRotation(true);
	Slabs->SetUsingAbsoluteScale(true);
	Slabs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Slabs->SetCanEverAffectNavigation(false);
}

float ABSFissureur::StepBodyLift(float Dt)
{
	if (IsDead())
	{
		Ground.StepCorpse(Dt);
	}
	return -Brain.T.DigDepth * Ground.Depth;
}

void ABSFissureur::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSFissureurTuning::FromData(SpecialsGetter(D));
	FBSStreamDice Dice(Rng);
	Brain.Begin(Dice);
	Look.Omen = TelegraphColor;
	Look.Molten = SpecialsColor(D, TEXT("molten_color"), Look.Molten);
	Look.Hot = SpecialsColor(D, TEXT("lava_hot_color"), Look.Hot);
	Look.Read(SpecialsGetter(D));
	Look.Rock = SpecialsColor(D, TEXT("fissure_look.rock_tint"), Look.Rock);
}

void ABSFissureur::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::OpenFissure)
	{
		return;
	}
	OpenFissure(FBSFissure::Make(Brain.T, GetFeet(), Intent.ActionDir), static_cast<int32>(GetUniqueID() % 97u) + 7 * FissuresMade++, false);
}

void ABSFissureur::PerformLate(const FBSEnemyIntent& Intent)
{
	TArray<FBSLateAlly> Allies;
	TArray<ABSEnemyBase*> Actors;
	GatherLateAllies(Allies, Actors);
	for (const FBSFissure& Jaw : BSLateRules::ViseJaws(Late.T, Brain.T, GetFeet(), GetFeet() + TargetOffset(), Allies))
	{
		OpenFissure(Jaw, static_cast<int32>(GetUniqueID() % 97u) + 7 * FissuresMade++, false);
	}
	ShowLateRelease();
}

void ABSFissureur::ShowLateRelease()
{
	Super::ShowLateRelease(); // son et secousse : l'annonce au sol est celle des deux fissures
	const FVector Feet = GetFeet();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		const FLinearColor Hot = Look.Hot;
		Vfx->Play(Feet, 1.2f, [&Feet, &Hot](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DigBurst(Sim, Cfg, Feet, 0.8f, Hot); });
	}
}

void ABSFissureur::OpenFissure(const FBSFissure& Zone, int32 Seed, bool bShowOnly)
{
	FOpenFissure Open;
	Open.Zone = Zone;
	Open.Seed = Seed;
	Open.bShowOnly = bShowOnly;
	Open.Floor.Open(Open.Zone.Origin + Open.Zone.Dir * (Open.Zone.LengthCm * 0.5f), Open.Zone.LengthCm * 0.5f + Open.Zone.HalfWidthCm, FloorProbe());
	DressSlabs();
	Fissures.Add(Open);
	ShowOmen();
	const FVector Middle = Open.Zone.Origin + Open.Zone.Dir * (Open.Zone.LengthCm * 0.5f);
	UBSAudioSubsystem::Cue(this, TEXT("fissureur.warn"), Middle, EnemyId.ToString());
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::FissureWarn;
	Cue.At = Open.Zone.Origin;
	Cue.Dir = Open.Zone.Dir;
	Cue.LengthCm = Open.Zone.LengthCm;
	Cue.WidthCm = Open.Zone.HalfWidthCm * 2.f;
	Cue.Seconds = Open.Zone.Telegraph;
	Cue.Zone = Open.Seed;
	SendCue(Cue);
}

void ABSFissureur::Dig(EBSEnemyCue Kind, float Strength)
{
	const FVector Feet = GetFeet();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		const FLinearColor Hot = Look.Hot;
		Vfx->Play(Feet, 1.2f, [&Feet, Strength, &Hot](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DigBurst(Sim, Cfg, Feet, Strength, Hot); });
	}
	FBSEnemyCue Cue;
	Cue.Kind = Kind;
	Cue.At = Feet;
	Cue.Seconds = Kind == EBSEnemyCue::Dig ? WindupDuration : Brain.T.EmergeRise;
	SendCue(Cue);
}

void ABSFissureur::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	if (IsLateAttacking() && NewPhase != EBSEnemyPhase::Dead)
	{
		return; // la mâchoire se frappe debout : il ne plonge pas, on peut l'interrompre
	}
	const bool bWasBuried = bBuriedNow;
	Ground.Enter();
	switch (NewPhase)
	{
	case EBSEnemyPhase::Windup:
		Dig(EBSEnemyCue::Dig, 0.6f);
		break;
	case EBSEnemyPhase::Active:
		SetBuried(true);
		TrailLeft = 0.f;
		Dig(EBSEnemyCue::Dig, 1.f);
		break;
	case EBSEnemyPhase::Dead:
		SetBuried(false);
		CloseFissures(); // elles s'éteignent avec lui ; Die retire l'annonce
		break;
	default:
		SetBuried(false);
		if (bWasBuried && NewPhase == EBSEnemyPhase::Recover)
		{
			const FVector Feet = GetFeet();
			Dig(EBSEnemyCue::Emerge, 1.4f);
			UBSAudioSubsystem::Cue(this, TEXT("fissureur.erupt"), Feet, EnemyId.ToString());
			BSEnemyCues::ShakeNear(this, TEXT("fissureur_eruption"), Feet);
			OnEmerged();
		}
		break;
	}
}

void ABSFissureur::CloseFissures()
{
	BSFissureRules::Quit(Fissures, [this](const FOpenFissure& Open)
	{
		FBSEnemyCue Cue;
		Cue.Kind = EBSEnemyCue::FissureEnd;
		Cue.At = Open.Zone.Origin;
		Cue.Zone = Open.Seed;
		SendCue(Cue);
	});
	DrawSlabs();
}

void ABSFissureur::SetBuried(bool bBuried)
{
	if (bBuried == bBuriedNow)
	{
		return;
	}
	bBuriedNow = bBuried;
	if (GetMesh())
	{
		GetMesh()->SetVisibility(!bBuried, true);
	}
	// Il traverse les personnages ; le décor l'arrête toujours. Ressorti, il ne les bloque qu'une fois séparé d'eux
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	bSlippingOut = !bBuried;
	OnBuried(bBuried);
}

void ABSFissureur::SlipOut()
{
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSFissureurOut), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		GetCapsuleComponent()->GetCollisionShape(), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const ABSEnemyBase* Other = Cast<ABSEnemyBase>(Overlap.GetActor());
		if (Overlap.GetActor() && !(Other && Other->IsFlying()))
		{
			return;
		}
	}
	bSlippingOut = false;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ABSFissureur::OnStep(float Dt)
{
	const EBSEnemyPhase Dug = IsLateAttacking() ? EBSEnemyPhase::Move : Phase;
	Ground.Step(Dug, PhaseTime, WindupDuration, Brain.T.EmergeRise);
	switch (Dug)
	{
	case EBSEnemyPhase::Windup:
		break;
	case EBSEnemyPhase::Active:
		TrailLeft -= Dt;
		if (TrailLeft <= 0.f)
		{
			TrailLeft = SpecialsTrailEvery;
			if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
			{
				const FVector Feet = GetFeet();
				const FLinearColor Hot = Look.Hot;
				Vfx->Play(Feet, 0.6f, [&Feet, &Hot](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::TunnelTrail(Sim, Cfg, Feet, Hot); });
			}
		}
		break;
	default:
		if (bSlippingOut)
		{
			SlipOut();
		}
		break;
	}
	StepFissures(Dt);
}

void ABSFissureur::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Une fois par image, pas à chaque pas fixe
	if (!IsActorBeingDestroyed())
	{
		DrawSlabs();
	}
}

void ABSFissureur::DressSlabs()
{
	UMaterialInterface* Skin = nullptr;
	FTransform Frame = FTransform::Identity;
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSFissureurFloor), false, this);
	const FVector Feet = GetFeet();
	const FVector Reach(0.0, 0.0, BSEnemyFx::FloorProbeUpCm);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Feet + Reach, Feet - Reach, FCollisionObjectQueryParams(ECC_WorldStatic), Params) && Hit.GetActor())
	{
		TArray<UProceduralMeshComponent*> Surfaces;
		Hit.GetActor()->GetComponents<UProceduralMeshComponent>(Surfaces);
		for (const UProceduralMeshComponent* Surface : Surfaces)
		{
			for (int32 i = 0; !Skin && i < Surface->GetNumMaterials(); ++i)
			{
				UMaterialInterface* Found = Surface->GetMaterial(i);
				for (const TCHAR* Name : SpecialsFloorSkins)
				{
					if (Found && Found->GetName() == Name)
					{
						Skin = Found;
						Frame = Surface->GetComponentTransform();
					}
				}
			}
		}
		TArray<UStaticMeshComponent*> Pieces;
		if (!Skin) { Hit.GetActor()->GetComponents<UStaticMeshComponent>(Pieces); }
		for (const UStaticMeshComponent* Piece : Pieces)
		{
			for (int32 i = 0; !Skin && i < Piece->GetNumMaterials(); ++i)
			{
				const UMaterialInterface* Found = Piece->GetMaterial(i);
				for (int32 Yard = 0; Found && Yard < 2; ++Yard)
				{
					if (Found->GetName() != SpecialsKitFloors[Yard]) { continue; }
					Skin = LoadObject<UMaterialInterface>(nullptr, SpecialsKitSlabs[Yard], nullptr, LOAD_NoWarn | LOAD_Quiet);
					Frame = Piece->GetComponentTransform();
				}
			}
		}
	}
	// Une matière change au vol si les dalles précédentes sont retombées : jamais deux repères dans le même maillage
	if (SlabVertices > 0)
	{
		return;
	}
	Slabs->SetWorldTransform(Frame);
	Slabs->SetMaterial(0, Skin ? Skin : LoadObject<UMaterialInterface>(nullptr, SpecialsSlabFallback, nullptr, LOAD_NoWarn | LOAD_Quiet));
}

void ABSFissureur::DrawSlabs()
{
	const BSFissureRules::ESlabs Now = BSFissureRules::Slabs(Fissures.Num(), SlabVertices);
	if (Now != BSFissureRules::ESlabs::Draw)
	{
		if (Now == BSFissureRules::ESlabs::Wipe)
		{
			Slabs->ClearAllMeshSections();
			SlabVertices = 0;
		}
		return;
	}
	FBSVfxMesh Rock;
	for (const FOpenFissure& Open : Fissures)
	{
		BSEnemyFx::FissureSlabs(&Rock, nullptr, Open.Zone, Open.Floor, Open.Seed, 1.f, Look);
	}
	const FTransform Frame = Slabs->GetComponentTransform();
	TArray<FVector> Normals;
	TArray<FColor> Colors;
	Normals.Reserve(Rock.Vertices.Num());
	Colors.Reserve(Rock.Vertices.Num());
	for (int32 i = 0; i + 2 < Rock.Vertices.Num(); i += 3)
	{
		FVector P[3];
		for (int32 k = 0; k < 3; ++k)
		{
			P[k] = Frame.InverseTransformPosition(Rock.Vertices[i + k]);
			Rock.Vertices[i + k] = P[k];
			Colors.Add(Rock.Colors[i + k].ToFColor(false));
		}
		const FVector Face = FVector::CrossProduct(P[1] - P[0], P[2] - P[0]).GetSafeNormal();
		Normals.Add(Face);
		Normals.Add(Face);
		Normals.Add(Face);
	}
	const TArray<FProcMeshTangent> NoTangents;
	if (SlabVertices == Rock.Vertices.Num())
	{
		Slabs->UpdateMeshSection(0, Rock.Vertices, Normals, Rock.UVs, Colors, NoTangents);
		return;
	}
	SlabVertices = Rock.Vertices.Num();
	// Unreal montre l'autre côté des triangles (voir BSArenaMeshBuilder) : sens inversé, normales toujours vers l'extérieur
	for (int32 i = 0; i + 2 < Rock.Triangles.Num(); i += 3)
	{
		const int32 Second = Rock.Triangles[i + 1];
		Rock.Triangles[i + 1] = Rock.Triangles[i + 2];
		Rock.Triangles[i + 2] = Second;
	}
	Slabs->CreateMeshSection(0, Rock.Vertices, Rock.Triangles, Normals, Rock.UVs, Colors, NoTangents, false);
}

void ABSFissureur::StepFissures(float Dt)
{
	if (Fissures.Num() == 0)
	{
		return;
	}
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	for (int32 i = Fissures.Num() - 1; i >= 0; --i)
	{
		FOpenFissure& Open = Fissures[i];
		const FBSFissure::FEvents Events = Open.Zone.Step(Dt);
		const FBSFissure& Zone = Open.Zone;
		const FVector Middle = Zone.Origin + Zone.Dir * (Zone.LengthCm * 0.5f);
		if (Zone.Age < Zone.Telegraph)
		{
			Open.CrustLeft -= Dt;
			if (Open.CrustLeft <= 0.f && Vfx)
			{
				Open.CrustLeft = SpecialsCrustEvery;
				const float Along = FMath::Frac(Zone.Age * 3.1f) * Zone.Age / FMath::Max(Zone.Telegraph, 0.01f);
				Vfx->Play(Middle, 0.6f, [&Zone, &Open, Along](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::FissureCrust(Sim, Cfg, Zone, Open.Floor, Along); });
			}
			continue;
		}
		if (Events.bOpened)
		{
			UBSAudioSubsystem::Cue(this, TEXT("fissureur.erupt"), Middle, EnemyId.ToString());
			BSEnemyCues::ShakeNear(this, TEXT("fissureur_eruption"), Middle);
			if (Vfx)
			{
				Vfx->Play(Middle, 1.6f, [&Zone, &Open, this](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::FissureErupt(Sim, Cfg, Zone, Open.Floor, Look); });
			}
			FBSEnemyCue Cue;
			Cue.Kind = EBSEnemyCue::FissureOpen;
			Cue.At = Zone.Origin;
			Cue.Dir = Zone.Dir;
			Cue.LengthCm = Zone.LengthCm;
			Cue.WidthCm = Zone.HalfWidthCm * 2.f;
			Cue.Seconds = Zone.Rush + Zone.BurnTime;
			Cue.Zone = Open.Seed;
			SendCue(Cue);
		}
		if (Events.bDone)
		{
			FBSEnemyCue Cue;
			Cue.Kind = EBSEnemyCue::FissureEnd;
			Cue.At = Zone.Origin;
			Cue.Zone = Open.Seed;
			SendCue(Cue);
			Fissures.RemoveAt(i);
			continue;
		}
		Open.EmberLeft -= Dt;
		if (Open.EmberLeft <= 0.f && Vfx)
		{
			Open.EmberLeft = Look.EmberEvery;
			const int32 Beat = Open.EmberBeat++;
			Vfx->Play(Middle, 0.6f, [&Zone, &Open, Beat, this](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::FissureEmber(Sim, Cfg, Zone, Open.Floor, Open.Seed, Beat, Look); });
		}
		if (Open.bShowOnly || (Events.StrikeReach <= 0.f && !Events.bBurn))
		{
			continue;
		}
		for (AActor* Hero : HeroesNear(Middle, Zone.LengthCm * 0.5f + Zone.HalfWidthCm + 100.f))
		{
			const FVector Feet = SpecialsFeet(*Hero);
			if (Zone.Contains(Feet, Events.StrikeReach) && !Open.Struck.Contains(Hero))
			{
				Open.Struck.Add(Hero);
				{
					const FBSNetFixedZone Split([Crack = Zone](const AActor& Who) { return Crack.Contains(SpecialsFeet(Who), Crack.LengthCm); });
					HitHero(Hero, Data.Damage, Brain.T.Knockback, Hero->GetActorLocation() - Zone.Dir * 100.f, true, false, TEXT("fissure"));
				}
				if (IsDead())
				{
					return; // la riposte du héros l'a tué : ses fissures n'existent plus
				}
			}
			if (Events.bBurn && Zone.Contains(Feet, Zone.LengthCm))
			{
				HitHero(Hero, Brain.T.BurnDps * Brain.T.BurnTick * DamageScale, 0.f, Hero->GetActorLocation(), true, true, TEXT("fissure_burn"));
				if (IsDead())
				{
					return;
				}
			}
		}
	}
	if (Fissures.Num() == 0)
	{
		HideOmen();
	}
}

TArray<FBSAttackZone> ABSFissureur::DangerZones() const
{
	TArray<FBSAttackZone> Out;
	for (const FOpenFissure& Open : Fissures) { Out.Add(BSDangerRules::OfFissure(Open.Zone)); }
	return Out;
}

void ABSFissureur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	auto Shown = Look;
	Shown.Omen = BSVfxDanger::Seen(Look.Omen);
	for (const FOpenFissure& Open : Fissures)
	{
		BSEnemyFx::Fissure(Glow, Dust, Open.Zone, Open.Floor, Open.Seed, View, Shown);
		BSEnemyFx::FissureSlabs(nullptr, &Glow, Open.Zone, Open.Floor, Open.Seed, EnergyRef, Shown);
	}
}

// ---------------------------------------------------------------- Soigneur

ABSSoigneur::ABSSoigneur()
{
	EnemyId = TEXT("soigneur");
	LateKind = EBSLateKind::PearlWire;
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(GetMesh(), TEXT("Lantern"));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetAttenuationRadius(SpecialsLampReach);
	Lamp->SetCastShadows(false);
	Lamp->SetIntensity(0.f);
}

void ABSSoigneur::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSSoigneurTuning::FromData(SpecialsGetter(D));
	FBSStreamDice Dice(Rng);
	Brain.Begin(Dice);
	HealColor = SpecialsColor(D, TEXT("heal_color"), HealColor);
	Lamp->SetLightColor(HealColor);
}

FVector ABSSoigneur::GetLantern() const
{
	static const FName LanternBone(TEXT("Lantern"));
	if (GetMesh() && GetMesh()->DoesSocketExist(LanternBone))
	{
		return GetMesh()->GetSocketLocation(LanternBone);
	}
	return GetFeet() + FVector(0.0, 0.0, LanternHeightCm * GetActorScale3D().Z);
}

FBSPatient ABSSoigneur::Describe(const ABSEnemyBase& Enemy) const
{
	FBSPatient P;
	P.Pos = Enemy.GetFeet();
	P.Health = Enemy.GetHealth();
	P.MaxHealth = Enemy.GetMaxHealth();
	P.Healed = Enemy.GetHealedTotal();
	P.bElite = Enemy.IsElite();
	P.bExcluded = &Enemy == this || Enemy.IsDead() || Enemy.IsInvulnerableNow() || Enemy.ActorHasTag(TEXT("Boss"));
	return P;
}

void ABSSoigneur::Survey(TArray<FBSPatient>& OutPatients, TArray<ABSEnemyBase*>& OutActors) const
{
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		FBSPatient P = Describe(**It);
		P.Index = OutActors.Num();
		OutPatients.Add(P);
		OutActors.Add(*It);
	}
}

void ABSSoigneur::FillSense(FBSEnemySense& Sense)
{
	const FVector Feet = GetFeet();
	Sense.Position = Feet;
	Sense.ArenaCenter = ArenaCentre();
	Sense.HeroPos = Target.IsValid() ? SpecialsFeet(*Target) : Feet;
	if (Phase == EBSEnemyPhase::Move && Sense.bDecisionTick)
	{
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
		{
			const ABSEnemyBase* Ally = *It;
			if (Ally != this && !Ally->IsDead() && Ally->EnemyId != EnemyId && !Ally->ActorHasTag(TEXT("Boss"))
				&& (Ally->GetFeet() - Feet).Size2D() <= Brain.T.AllyRadius)
			{
				Sum += Ally->GetFeet();
				++Count;
			}
		}
		Sense.bHasAllies = Count > 0;
		Sense.AlliesCenter = Count > 0 ? Sum / static_cast<double>(Count) : FVector::ZeroVector;
		if (Brain.WantsPatients(1.f / BSEnemyRules::TicksPerSecond))
		{
			TArray<FBSPatient> Patients;
			TArray<ABSEnemyBase*> Actors;
			Survey(Patients, Actors);
			Cares.Reset();
			for (const FBSPatient& P : BSHealRules::Select(Feet, Patients, Brain.T))
			{
				Cares.Add(Actors[P.Index]);
			}
		}
	}
	FVector Middle = FVector::ZeroVector;
	Sense.NumPatients = 0;
	for (const TWeakObjectPtr<ABSEnemyBase>& Care : Cares)
	{
		if (Care.IsValid())
		{
			Middle += Care->GetFeet();
			++Sense.NumPatients;
		}
	}
	Sense.PatientsCenter = Sense.NumPatients > 0 ? Middle / static_cast<double>(Sense.NumPatients) : Feet + Forward() * 100.f;
}

void ABSSoigneur::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::Heal)
	{
		return;
	}
	const FVector Feet = GetFeet();
	const FVector Lantern = GetLantern();
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	auto Burst = [this, Vfx](const FVector& At, bool bLantern)
	{
		if (Vfx)
		{
			Vfx->Play(At, 1.f, [this, &At, bLantern](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::HealBurst(Sim, Cfg, At, bLantern, HealColor); });
		}
	};
	for (int32 i = Cares.Num() - 1; i >= 0; --i)
	{
		ABSEnemyBase* Care = Cares[i].Get();
		// Revérifié à l'impulsion : mort, parti, sous terre ou déjà soigné par un autre entre-temps
		const FBSPatient P = Care ? Describe(*Care) : FBSPatient();
		if (!Care || !BSHealRules::IsValid(Feet, P, Brain.T))
		{
			Cares.RemoveAt(i);
			continue;
		}
		Care->ReceiveHeal(BSHealRules::Amount(P, Brain.T));
		Burst(Care->GetActorLocation(), false);
	}
	Burst(Lantern, true);
	UBSAudioSubsystem::Cue(this, TEXT("soigneur.heal"), Lantern, EnemyId.ToString());
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::HealPulse;
	Cue.At = Lantern;
	Cue.Seconds = Brain.T.Active;
	SendCue(Cue);
	OnPulse();
}

void ABSSoigneur::PerformLate(const FBSEnemyIntent& Intent)
{
	if (Intent.Enters(EBSEnemyPhase::Active))
	{
		WireBurns.Reset();
		ShowLateRelease();
	}
	StrikeZones(LateZones(), LateDamage(), Late.T.KnockbackMS, false, TEXT("late"), &WireBurns);
}

void ABSSoigneur::ShowLateRelease()
{
	// Le fil est l'image : seule la lanterne éclate quand il prend
	const FVector Lantern = GetLantern();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(Lantern, 0.8f, [this, &Lantern](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::HealBurst(Sim, Cfg, Lantern, true, BSVfxDanger::Seen(LateColor())); });
	}
	UBSAudioSubsystem::Cue(this, TEXT("late.soigneur"), Lantern, EnemyId.ToString());
}

void ABSSoigneur::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	if (IsLateAttacking() && NewPhase != EBSEnemyPhase::Dead)
	{
		return; // ni colonne ni filaments de soin : ce geste-là blesse
	}
	if (NewPhase == EBSEnemyPhase::Dead)
	{
		Lamp->SetVisibility(false); // la flamme meurt avec lui
	}
	FBSEnemyCue Cue;
	if (NewPhase == EBSEnemyPhase::Windup)
	{
		ShowOmen();
		Cue.Kind = EBSEnemyCue::HealOpen;
		Cue.Seconds = WindupDuration;
	}
	else if (NewPhase != EBSEnemyPhase::Active && GlowK > 0.f)
	{
		Cue.Kind = EBSEnemyCue::HealClose;
	}
	else
	{
		return;
	}
	Cue.At = GetLantern();
	SendCue(Cue);
}

void ABSSoigneur::OnStep(float Dt)
{
	if (IsLateAttacking() && Phase != EBSEnemyPhase::Recover)
	{
		// Le fil au lieu du soin : la lanterne bat, sans colonne de lumière
		const float Beat = Phase == EBSEnemyPhase::Active ? 0.8f + 0.2f * FMath::Sin(PhaseTime * 30.f) : 0.5f * TelegraphAmount;
		Lamp->SetIntensity((SpecialsLampIdle + SpecialsLampHeal * Beat) * FBSPresentationData::Get().FxLightCandela);
		return;
	}
	if (Phase == EBSEnemyPhase::Windup)
	{
		GlowK = FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.02f, 1.f);
	}
	else if (Phase == EBSEnemyPhase::Active)
	{
		GlowK = 1.f;
	}
	else if (GlowK > 0.f)
	{
		GlowK = FMath::Max(GlowK - Dt / SpecialsHealFade, 0.f);
		if (GlowK <= 0.f)
		{
			Cares.Reset();
			HideOmen();
		}
	}
	Lamp->SetIntensity((SpecialsLampIdle + SpecialsLampHeal * GlowK) * FBSPresentationData::Get().FxLightCandela);
}

void ABSSoigneur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FVector Lantern = GetLantern();
	BSEnemyFx::HealColumn(Glow, Lantern, GlowK, static_cast<float>(GetActorScale3D().Z), View, HealColor);
	for (const TWeakObjectPtr<ABSEnemyBase>& Care : Cares)
	{
		if (Care.IsValid() && !Care->IsDead())
		{
			BSEnemyFx::HealFilament(Glow, Lantern, Care->GetActorLocation(), GlowK, View, HealColor);
		}
	}
}

// ---------------------------------------------------------------- Volant

ABSVolant::ABSVolant()
{
	EnemyId = TEXT("volant");
	LateKind = EBSLateKind::Gust;
	CreateDefaultSubobject<UBSEnemyBody>(TEXT("Body"));
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->DefaultLandMovementMode = MOVE_Flying;
	Move->MaxFlySpeed = 5000.f;                  // la vitesse vient de l'IA
	Move->BrakingDecelerationFlying = 1000000.f; // sans vitesse voulue, il s'arrête net comme les autres
	// Il survole la horde et les héros : seul le décor l'arrête
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
}

void ABSVolant::SetupFromData(const FBSEnemyData& D)
{
	Brain.T = FBSVolantTuning::FromData(SpecialsGetter(D));
	FBSStreamDice Dice(Rng);
	Brain.Begin(Dice);
	AI.SeparationDistance = Brain.T.SeparationDistance; // ses voisins sont les autres Volants (IsFlying)
	Look.LineAlpha = D.GetNumber(TEXT("look.line_alpha"), 0.6f);
	Look.LineRadius = BSUnits::Meters(D.GetNumber(TEXT("look.line_radius"), 0.11f));
	Look.TipRadius = BSUnits::Meters(D.GetNumber(TEXT("look.line_tip_radius"), 0.03f));
	Look.StreakRadius = BSUnits::Meters(D.GetNumber(TEXT("look.streak_radius"), 0.28f));
	LineTargetCm = BSUnits::Meters(D.GetNumber(TEXT("look.line_target_height"), 1.f));
	StreakFadeS = FMath::Max(D.GetNumber(TEXT("look.streak_fade"), 0.35f), 0.01f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->GravityScale = 0.f;
	Move->SetMovementMode(MOVE_Flying);
	GroundZ = static_cast<float>(GetFeet().Z);
	ProbeGround();
}

void ABSVolant::ProbeGround()
{
	const FVector Feet = GetFeet();
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSVolantGround), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Feet + FVector(0.0, 0.0, 10.0), Feet - FVector(0.0, 0.0, SpecialsGroundProbe),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		GroundZ = static_cast<float>(Hit.ImpactPoint.Z); // au-dessus du vide, la dernière hauteur connue est gardée
	}
}

FVector ABSVolant::BodyCentre(const FVector& Feet) const
{
	return Feet + FVector(0.0, 0.0, Brain.T.CenterOffset * GetActorScale3D().Z);
}

FVector ABSVolant::LateOrigin() const
{
	const FVector Feet = GetFeet();
	return FVector(Feet.X, Feet.Y, static_cast<double>(GroundZ));
}

void ABSVolant::PerformLate(const FBSEnemyIntent& Intent)
{
	Super::PerformLate(Intent);
	if (IsDead())
	{
		return;
	}
	// Les Pétards allumés pris dans le souffle partent avec : la mèche arrive sur le héros
	const TArray<FBSAttackZone> Zones = LateZones();
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		const float PushMS = It->IsDead() ? 0.f : BSLateRules::GustPushMS(Late.T, It->GetFuseLeft(), It->KnockbackDecayMS2);
		if (PushMS <= 0.f)
		{
			continue;
		}
		const FVector Feet = It->GetFeet();
		if (Zones.ContainsByPredicate([&Feet](const FBSAttackZone& Zone) { return Zone.Contains(Feet); }))
		{
			It->Shove(FVector(Feet.X - LateOrigin().X, Feet.Y - LateOrigin().Y, 0.0).GetSafeNormal() * BSUnits::Meters(PushMS));
		}
	}
}

float ABSVolant::VerticalSpeedCm() const
{
	return Brain.VerticalSpeed(IsLateAttacking() ? EBSEnemyPhase::Move : Phase, PhaseTime, static_cast<float>(GetFeet().Z), GroundZ);
}

float ABSVolant::IncomingMultiplier(const FVector& From, bool bArea) const
{
	return GetStage() == EBSVolantStage::Ground ? Brain.T.GroundedDamageMult : 1.f;
}

FVector ABSVolant::NoTarget(float Dt)
{
	switch (Phase)
	{
	case EBSEnemyPhase::Windup:
		SetPhase(EBSEnemyPhase::Recover);
		return FVector::ZeroVector;
	case EBSEnemyPhase::Move:
		return Super::NoTarget(Dt);
	default:
		return Think(Dt); // le piqué, le sol et la remontée suivent leur cours
	}
}

void ABSVolant::FillSense(FBSEnemySense& Sense)
{
	Sense.Position = GetFeet();
	Sense.ArenaCenter = ArenaCentre();
	Sense.HeroPos = Target.IsValid() ? SpecialsFeet(*Target) : Sense.Position;
}

void ABSVolant::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::DiveSweep)
	{
		return;
	}
	const FVector Rise = BodyCentre(GetFeet()) - GetActorLocation();
	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSVolantDive), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, PrevLocation + Rise, GetActorLocation() + Rise, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Brain.T.HitRadius), Params);
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		if (Actor && !Actor->ActorHasTag(TEXT("Enemy")) && !Struck.Contains(Actor))
		{
			Struck.Add(Actor); // chaque héros une fois par piqué
			HitHero(Actor, Data.Damage, Brain.T.Knockback, GetActorLocation(), false);
		}
	}
}

void ABSVolant::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	if (IsLateAttacking() && NewPhase != EBSEnemyPhase::Dead)
	{
		return; // le coup d'aile se donne en l'air, sans piqué
	}
	const bool bWasDiving = bDiving;
	bDiving = NewPhase == EBSEnemyPhase::Active;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	const FVector Dir = (Brain.GetDiveTo() - Brain.GetDiveFrom()).GetSafeNormal();
	FBSEnemyCue Cue;
	switch (NewPhase)
	{
	case EBSEnemyPhase::Windup:
		ShowOmen();
		Cue.Kind = EBSEnemyCue::DiveAim;
		Cue.Seconds = WindupDuration;
		Cue.At = GetFeet();
		SendCue(Cue);
		break;
	case EBSEnemyPhase::Active:
	{
		Struck.Reset();
		StreakFade = 1.f;
		const FVector From = BodyCentre(GetFeet());
		if (Vfx)
		{
			Vfx->Play(From, 0.7f, [&From, &Dir](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DiveStart(Sim, Cfg, From, Dir); });
		}
		UBSAudioSubsystem::Cue(this, TEXT("volant.dive"), From, EnemyId.ToString());
		Cue.Kind = EBSEnemyCue::Dive;
		Cue.At = Brain.GetDiveFrom();
		Cue.Dir = Dir;
		Cue.LengthCm = static_cast<float>(FVector::Dist(Brain.GetDiveFrom(), Brain.GetDiveTo()));
		Cue.Seconds = Brain.GetDiveTime();
		Cue.Speed = Cue.LengthCm / BSUnits::CmPerMeter / FMath::Max(Cue.Seconds, 0.01f);
		SendCue(Cue);
		break;
	}
	case EBSEnemyPhase::Recover:
		if (bWasDiving) // un piqué fini, pas une préparation coupée
		{
			const FVector Feet = GetFeet();
			if (Vfx)
			{
				Vfx->Play(Feet, 4.f, [this, &Feet, &Dir](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DiveLand(Sim, Cfg, Feet, Dir, BSVfxDanger::Seen(TelegraphColor)); });
			}
			UBSAudioSubsystem::Cue(this, TEXT("volant.land"), Feet, EnemyId.ToString());
			Cue.Kind = EBSEnemyCue::DiveLand;
			Cue.At = Feet;
			Cue.Dir = Dir;
			SendCue(Cue);
			OnDiveLanded();
		}
		break;
	default:
		break;
	}
}

FString ABSVolant::StepBodyClip(bool bFinished, bool& bOutHold, bool& bOutLoop)
{
	const bool bStruck = GetHealth() < BodyHealth;
	BodyHealth = GetHealth();
	const FString Clip = GroundBody.Step(GetStage(), GetFeet().Z - GroundZ < SpecialsTouchdown, bStruck, bFinished);
	bOutHold = GroundBody.bHold;
	bOutLoop = Clip == TEXT("grounded") || Clip == TEXT("climb") || Clip == TEXT("idle");
	return Clip;
}

float ABSVolant::StepBodyLift(float Dt)
{
	if (!IsDead())
	{
		return 0.f;
	}
	const FVector Feet = GetFeet();
	const float Floor = FMath::Min(GroundZ - static_cast<float>(Feet.Z), 0.f);
	// Hauteurs du monde ; le maillage, lui, est à l'échelle de l'acteur (Élite)
	const float PerWorldCm = 1.f / FMath::Max(static_cast<float>(GetActorScale3D().Z), 0.01f);
	if (bCorpseLanded)
	{
		return Floor * PerWorldCm;
	}
	FallSpeed += SpecialsCorpseGravity * Dt;
	FallLift -= FallSpeed * Dt;
	if (FallLift > Floor)
	{
		return FallLift * PerWorldCm;
	}
	bCorpseLanded = true;
	if (Floor < -SpecialsCorpseMinFall)
	{
		const FVector At(Feet.X, Feet.Y, GroundZ);
		if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
		{
			const FVector Dir = Forward();
			Vfx->Play(At, 1.2f, [this, &At, &Dir](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DiveLand(Sim, Cfg, At, Dir, BSVfxDanger::Seen(TelegraphColor), 0.5f); });
		}
		UBSAudioSubsystem::Cue(this, TEXT("volant.land"), At, EnemyId.ToString());
	}
	return Floor * PerWorldCm;
}

void ABSVolant::OnStep(float Dt)
{
	if (IsDecisionTick())
	{
		ProbeGround();
	}
	if (!IsLateAttacking() && (Phase == EBSEnemyPhase::Windup || Phase == EBSEnemyPhase::Active))
	{
		return;
	}
	StreakFade = FMath::Max(StreakFade - Dt / StreakFadeS, 0.f);
	if (StreakFade <= 0.f)
	{
		HideOmen();
	}
}

TArray<FBSAttackZone> ABSVolant::DangerZones() const
{
	TArray<FBSAttackZone> Out = Super::DangerZones();
	if (!IsDead() && !IsLateAttacking() && BSDangerRules::IsLive(Phase))
	{
		Out.Add(BSDangerRules::OfDive(Phase == EBSEnemyPhase::Windup ? GetFeet() : Brain.GetDiveFrom(), Brain.GetAimPoint(), Brain.T));
	}
	return Out;
}

void ABSVolant::DrawDiveBand(FVector From, const FVector& Aim, float Share, const BSEnemyFx::FView& View, FBSVfxMesh& Glow) const
{
	From.Z = GroundZ;
	if (!DiveFloor.IsAround(From))
	{
		DiveFloor.Open(From, Brain.T.DiveMaxDistance + Brain.T.HitRadius + BSDangerRules::HeroRadiusCm + 60.f, FloorProbe());
	}
	BSEnemyFx::AttackZone(Glow, BSDangerRules::OfDive(From, FVector(Aim.X, Aim.Y, From.Z), Brain.T), DiveFloor, Share, EBSLateKind::Gust, View, BSVfxDanger::Seen(TelegraphColor));
}

void ABSVolant::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FVector Body = BodyCentre(GetFeet());
	if (Phase == EBSEnemyPhase::Windup)
	{
		// Du bec au buste du héros : le trajet exact du piqué, borné comme lui
		const FVector End = BSVolantRules::DiveEnd(GetFeet(), Brain.GetAimPoint(), Brain.T.DiveMaxDistance);
		BSEnemyFx::DiveLine(Glow, Body + Forward() * 50.f, End + FVector(0.0, 0.0, LineTargetCm),
			FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f), View, BSVfxDanger::Seen(TelegraphColor), Look);
		DrawDiveBand(GetFeet(), Brain.GetAimPoint(), FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f), View, Glow);
	}
	else if (Phase == EBSEnemyPhase::Active && !IsLateAttacking())
	{
		DrawDiveBand(Brain.GetDiveFrom(), Brain.GetAimPoint(), 1.f, View, Glow); // il vole encore : la bande blesse jusqu'au bout
	}
	if (StreakFade > 0.f)
	{
		BSEnemyFx::DiveStreak(Glow, BodyCentre(Brain.GetDiveFrom()), Body, StreakFade, View, BSVfxDanger::Seen(TelegraphColor), Look);
	}
}
