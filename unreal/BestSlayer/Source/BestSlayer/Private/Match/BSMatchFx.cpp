#include "Match/BSMatchFx.h"

#include "BestSlayer.h"
#include "Blueprint/UserWidget.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetForeseen.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSDemainFx.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	/** Code couleur du jeu, en linéaire. */
	FLinearColor MatchDamageColor(FName Type)
	{
		if (Type == TEXT("feu")) { return FLinearColor::FromSRGBColor(FColor(255, 138, 31)); }
		if (Type == TEXT("faille")) { return FLinearColor::FromSRGBColor(FColor(155, 77, 255)); }
		if (Type == TEXT("foudre")) { return FLinearColor::FromSRGBColor(FColor(63, 168, 255)); }
		return FLinearColor(0.62f, 0.78f, 0.86f);
	}

	bool MatchHeavyTag(FName Tag)
	{
		return Tag == TEXT("finisher") || Tag == TEXT("dash_attack") || Tag == TEXT("plunge") || Tag == TEXT("pique") || Tag == TEXT("ultimate");
	}
}

ABSMatchFx::ABSMatchFx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : les traits lui font face
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetTranslucentSortPriority(5);
}

void ABSMatchFx::BeginPlay()
{
	Super::BeginPlay();
	FBSCombatFxConfig::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Config); // échec déjà signalé par ABSCombatFx
	Numbers.Cfg = Config.Numbers;
	const FBSPresentationData& P = FBSPresentationData::Get();
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *P.FxMaterial))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Material, this);
		Mid->SetScalarParameterValue(TEXT("Gain"), P.FxGain);
		Mesh->SetMaterial(0, Mid);
	}
	else
	{
		Mesh->SetVisibility(false);
	}
	for (int32 i = 0; i < Config.LightsMax; ++i)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetUsingAbsoluteLocation(true);
		Light->SetupAttachment(RootComponent);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.f);
		Light->SetAttenuationRadius(FMath::Min(Config.LightRangeM * 100.f, ABSAaaWorld::HitLightRangeCm));
		Light->SetCastShadows(false);
		Light->SetLightingChannels(true, true, false);
		BSSoftLamp::Dress(*Light, Light->AttenuationRadius);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		Lights.Add(Light);
		LightAges.Add(1e6f);
		LightPeaks.Add(0.f);
	}
}

void ABSMatchFx::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBSMatchHeroRig* R = Rig.Get())
	{
		R->OnHit.RemoveAll(this);
		R->OnSwing.RemoveAll(this);
		R->OnHurt.RemoveAll(this);
	}
	if (NumbersWidget)
	{
		NumbersWidget->Numbers = nullptr;
		NumbersWidget->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void ABSMatchFx::Bind()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	UBSMatchHeroRig* Found = Player ? UBSMatchHeroRig::Of(Player->GetPawn()) : nullptr;
	if (!Found || Found->HeroId == TEXT("fantassin"))
	{
		return; // ABSCombatFx dessine déjà ses coups
	}
	Rig = Found;
	Found->OnHit.AddUObject(this, &ABSMatchFx::ShowHit);
	Found->OnSwing.AddUObject(this, &ABSMatchFx::ShowSwing);
	Found->OnHurt.AddUObject(this, &ABSMatchFx::ShowHurt);
	if (!NumbersWidget && Player->IsLocalController())
	{
		NumbersWidget = CreateWidget<UBSDamageNumbersWidget>(Player, UBSDamageNumbersWidget::StaticClass());
		if (NumbersWidget)
		{
			NumbersWidget->Numbers = &Numbers;
			NumbersWidget->AddToViewport(5); // sous le HUD (10) et les cartes (20)
		}
	}
}

void ABSMatchFx::ShowHit(const FBSMatchHit& Hit)
{
	const AActor* Hero = Rig.IsValid() ? Rig->GetOwner() : nullptr;
	const AActor* Target = Hit.Target.Get();
	if (!Hero || !Target)
	{
		return;
	}
	float Radius = 40.f;
	float Half = 90.f;
	if (const ACharacter* Body = Cast<ACharacter>(Target))
	{
		Radius = Body->GetCapsuleComponent()->GetScaledCapsuleRadius();
		Half = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FVector Center = Target->GetActorLocation();
	const FVector ToHero = (Hero->GetActorLocation() - Center).GetSafeNormal2D();
	FVector At = Center + ToHero * (Radius + 12.f);
	At.Z = FMath::Clamp(Hero->GetActorLocation().Z + 25.0, Center.Z - Half * 0.6, Center.Z + Half * 0.8);
	const IBSHittable* Hittable = Cast<IBSHittable>(Target);
	if (Hittable) { Hittable->GetStrikePoint(Hero->GetActorLocation(), At); }
	const bool bFinisher = Hit.Tag == TEXT("finisher");
	const bool bHeavy = Hit.bCrit || MatchHeavyTag(Hit.Tag);
	const FBSImpactTier& Tier = Hit.bArea ? Config.Area
		: (Hit.bCrit ? Config.Crit : (bFinisher ? Config.Finisher : (bHeavy ? Config.Heavy : Config.Light)));
	// Un coup physique garde la couleur de son héros
	const bool bPhysical = Hit.DamageType.IsNone() || Hit.DamageType == TEXT("physique");
	const FLinearColor* Own = Hit.bItem ? nullptr : ABSAaaWorld::OwnTint(this, Hit.DamageType); // Brèche et Demain-9 : leur propre type garde leur couleur
	const FLinearColor Color = Own ? *Own : !bPhysical ? MatchDamageColor(Hit.DamageType) : Hit.bItem ? BSAaaRecipes::ItemSteel() : ABSAaaWorld::HeroTint(this, MatchDamageColor(Hit.DamageType)); // un objet frappe en acier, éclat et lumière
	Sim.bFlares = !ABSAaaWorld::ReplacesFlares(this);
	// Percée et Élan de Demain-9 : ABSVfxWorld pose déjà l'étoile et sa lumière sur la cible, une seule par touche
	const ABSVfxWorld* Vfx = FBSDemainFx::OwnsImpact(Hit.Tag.ToString()) ? ABSVfxWorld::Find(this) : nullptr;
	if (!(Vfx && Vfx->ShowsFire() && Vfx->Follows(Hero)) && !ABSAaaWorld::WasBlocked(Target)) // paré : le bouclier répond seul (FX-09)
	{
		if (Sim.bFlares) { Sim.AddImpact(Config, Tier, bHeavy && !Hit.bArea, At, Hit.Direction, Color); } // sinon ABSAaaWorld montre la matière du coup
		// Écran chargé : la lumière d'un petit coup baisse la première, jamais celle d'un gros coup
		Flash(At + ToHero * 15.f, Tier.LightEnergy * ABSVfxWorld::Count(this, bHeavy ? 2 : 4, 0.f), Color);
	}
	if (!FBSNetForeseen::IsGuessing()) { ShowNumber(*Target, Hit.Damage, Hit.bCrit, Hit.DamageType, 0.f, Hit.bItem); } // coup deviné par l'invité : l'hôte donnera le chiffre
}

void ABSMatchFx::ShowNumber(const AActor& Target, int32 Damage, bool bCrit, FName Type, float BlockedWithinS, bool bItem)
{
	const AActor* Hero = Rig.IsValid() ? Rig->GetOwner() : nullptr;
	if (!Hero)
	{
		return;
	}
	float Radius = 40.f;
	float Half = 90.f;
	if (const ACharacter* Body = Cast<ACharacter>(&Target))
	{
		Radius = Body->GetCapsuleComponent()->GetScaledCapsuleRadius();
		Half = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FVector Center = Target.GetActorLocation();
	const FVector ToHero = (Hero->GetActorLocation() - Center).GetSafeNormal2D();
	FVector At = Center + ToHero * (Radius + 12.f);
	At.Z = FMath::Clamp(Hero->GetActorLocation().Z + 25.0, Center.Z - Half * 0.6, Center.Z + Half * 0.8);
	const IBSHittable* Hittable = Cast<IBSHittable>(&Target);
	const bool bOwnPoint = Hittable && Hittable->GetStrikePoint(Hero->GetActorLocation(), At);
	FVector Label = At;
	// Au-dessus de la barre de vie des petits, à hauteur de regard sur un boss
	Label.Z = bOwnPoint ? At.Z + 110.0 : FMath::Min(Center.Z + Half + 52.0, At.Z + 110.0);
	Numbers.bBusy = ABSVfxWorld::IsCrowded(this);
	const int32 Before = Numbers.GetBorn();
	Numbers.Add(static_cast<int32>(Target.GetUniqueID()), static_cast<float>(GetWorld()->GetTimeSeconds()), static_cast<float>(Damage), bCrit, Label,
		Numbers.Cfg.ColorOf(Type, ABSCombatFx::KeptShare(Target, Type, BlockedWithinS), bItem ? nullptr : ABSAaaWorld::OwnTint(this, Type)));
	if (Numbers.GetBorn() != Before) { ABSVfxWorld::Count(this, 3, bCrit ? Numbers.Cfg.CritLifeS : Numbers.Cfg.LifeS); } // un chiffre de plus à l'écran, comme Godot
}

void ABSMatchFx::ShowSwing(const FVector& Dir, float ReachCm, float HalfAngleDeg, int32 Step)
{
	if (!Rig.IsValid() || ABSVfxWorld::Find(this))
	{
		return; // ABSVfxWorld trace déjà la lame des kits
	}
	const bool bFinisher = Step >= 2;
	const bool bEven = Step % 2 == 0;
	const FBSSlashLook& Look = bFinisher ? Config.SlashFinisher : Config.SlashCombo;
	const float Side = bEven ? 1.f : -1.f;
	Sim.AddArc(Rig->GetOwner()->GetActorLocation() + FVector(0, 0, 25), Dir, ReachCm, FMath::Max(HalfAngleDeg, 45.f), Side,
		bFinisher ? Config.TiltDeg[2] : Config.TiltDeg[bEven ? 0 : 1] * Side, Look.WidthM * 100.f, Look.LifeS, MatchDamageColor(TEXT("faille")));
}

void ABSMatchFx::ShowHurt(const FVector& From)
{
	if (!Rig.IsValid())
	{
		return;
	}
	const FVector At = Rig->GetOwner()->GetActorLocation();
	const FVector Push = (At - From).GetSafeNormal2D();
	Sim.AddSparks(At + FVector(0, 0, 20) - Push * 30.f, Push + FVector(0, 0, 0.45), 60.f, Config.HurtSparks, Config.SparkSpeedMS * 100.f,
		0.32f, Config.HurtColor);
}

void ABSMatchFx::Flash(const FVector& At, float Energy, const FLinearColor& Color)
{
	if (ABSAaaWorld::IsPhotosensitive(this) || Lights.Num() == 0)
	{
		return;
	}
	// À tour de rôle : la plus ancienne sert au nouveau coup
	UPointLightComponent* Light = Lights[NextLight];
	LightAges[NextLight] = 0.f;
	LightPeaks[NextLight] = Energy * FBSPresentationData::Get().FxLightCandela;
	Light->SetWorldLocation(At);
	Light->SetLightColor(Color);
	Light->SetIntensity(LightPeaks[NextLight]);
	Light->SetVisibility(true);
	NextLight = (NextLight + 1) % Lights.Num();
}

void ABSMatchFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Rig.IsValid())
	{
		Bind();
	}
	const float FxS = ABSAaaWorld::IsHitstop(this) ? 0.f : DeltaSeconds;
	Sim.Step(FxS);
	Numbers.Prune(static_cast<float>(GetWorld()->GetTimeSeconds()));
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		LightAges[i] += FxS;
		const float Left = FMath::Max(1.f - LightAges[i] / FMath::Max(Config.LightLifeS, 0.02f), 0.f);
		Lights[i]->SetIntensity(LightPeaks[i] * Left * Left);
		Lights[i]->SetVisibility(Left > 0.f);
	}
	PushMesh();
}

void ABSMatchFx::PushMesh()
{
	const bool bEmpty = Sim.IsEmpty();
	if (bEmpty && !bDrawn)
	{
		return;
	}
	bDrawn = !bEmpty;
	FVector Eye = GetActorLocation();
	FRotator EyeTurn;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->GetPlayerViewPoint(Eye, EyeTurn);
	}
	if (const ABSVfxWorld* World = ABSVfxWorld::Find(this)) { Sim.EyeCm = World->GetConfig().Budget.EyeCm; }
	Sim.Build(Eye, Buffer);
	Buffer.Pad(FBSCombatFxSim::MaxVertices, Rig.IsValid() ? Rig->GetOwner()->GetActorLocation() : GetActorLocation());
	TArray<FColor> Colors;
	Colors.Reserve(Buffer.Colors.Num());
	for (const FLinearColor& C : Buffer.Colors)
	{
		Colors.Add(C.ToFColor(false)); // linéaire : le matériau lit la couleur de sommet telle quelle
	}
	const TArray<FVector> NoNormals;
	const TArray<FVector2D> NoUV;
	const TArray<FProcMeshTangent> NoTangents;
	if (Mesh->GetNumSections() == 0)
	{
		Mesh->CreateMeshSection(0, Buffer.Vertices, Buffer.Triangles, NoNormals, NoUV, Colors, NoTangents, false);
	}
	else
	{
		Mesh->UpdateMeshSection(0, Buffer.Vertices, NoNormals, NoUV, Colors, NoTangents);
	}
}
