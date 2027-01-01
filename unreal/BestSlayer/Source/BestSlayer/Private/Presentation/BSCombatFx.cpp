#include "Presentation/BSCombatFx.h"

#include "../UI/BSHudPaint.h"
#include "BestSlayer.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHittable.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/BSSettingsSubsystem.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Hero/BSHeroCharacter.h"
#include "Match/BSBuildFormComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetForeseen.h"
#include "Presentation/BSModelPresenter.h"
#include "Presentation/BSPresentationData.h"
#include "Presentation/BSShaderWarmup.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSSoftLamp.h"
#include "Vfx/BSVfxWorld.h"

namespace BSCombatFxActor
{
	/** Demi-hauteur et rayon du corps d'un personnage (cm). */
	void BodyOf(const AActor* Actor, float& OutRadius, float& OutHalf)
	{
		OutRadius = 40.f;
		OutHalf = 90.f;
		if (const ACharacter* Ch = Cast<ACharacter>(Actor))
		{
			OutRadius = Ch->GetCapsuleComponent()->GetScaledCapsuleRadius();
			OutHalf = Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
	}
}

// --- Chiffres de dégâts ---------------------------------------------------------------------------------------------

void UBSDamageNumbersWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Font = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 42.f, TEXT("Bold"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSDamageNumbersWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	APlayerController* PC = GetOwningPlayer();
	if (!Numbers || !PC || !PC->PlayerCameraManager || !GetWorld() || Numbers->GetItems().Num() == 0)
	{
		return;
	}
	const double S = FMath::Max(BSHudPaint::Scale1080(MyGeometry), 0.01f);
	const auto Project = [&](const FVector& At, FVector2D& Out)
	{
		const bool bSeen = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, At, Out, false);
		Out = Out / S;
		return bSeen;
	};
	TArray<FBSNumberView> Views;
	for (const FBSDamageNumber& N : Numbers->GetItems())
	{
		FBSNumberView& V = Views.AddDefaulted_GetRef();
		FVector2D Above;
		V.bVisible = Project(N.At, V.Anchor) && Project(N.At + FVector(0, 0, 100), Above);
		V.PxPerCm = V.bVisible ? static_cast<float>(FMath::Max(V.Anchor.Y - Above.Y, 0.0) * 0.01) : 0.f;
	}
	FBSScreenBox Hero;
	const APawn* Pawn = PC->GetPawn();
	const UBSMatchHeroRig* Rig = Pawn ? Pawn->FindComponentByClass<UBSMatchHeroRig>() : nullptr;
	if (Pawn && !(Rig && Rig->IsDead()))
	{
		const FBSDamageNumberConfig& Cfg = Numbers->Cfg;
		const FVector Low = Pawn->GetActorLocation() - FVector(0, 0, Pawn->GetSimpleCollisionHalfHeight());
		const FVector Right = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
		const FVector Mid = Low + FVector(0, 0, 100);
		FVector2D Feet, Head, Left, Far;
		if (Project(Low, Feet) && Project(Low + FVector(0, 0, Cfg.HeroHeightM * 100.f), Head)
			&& Project(Mid - Right * (Cfg.HeroWidthM * 50.f), Left) && Project(Mid + Right * (Cfg.HeroWidthM * 50.f), Far))
		{
			const double Wide = FMath::Abs(Far.X - Left.X);
			Hero = {Feet.X - Wide * 0.5, Head.Y, Wide, FMath::Max(Feet.Y - Head.Y, 1.0)};
		}
	}
	Numbers->Arrange(static_cast<float>(GetWorld()->GetTimeSeconds()), InDeltaTime, static_cast<float>(UBSSettingsSubsystem::Current().NumberSize), Views, Hero);
}

int32 UBSDamageNumbersWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	APlayerController* PC = GetOwningPlayer();
	if (!Numbers || !PC || !GetWorld())
	{
		return Layer;
	}
	const float NowS = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float S = BSHudPaint::Scale1080(AllottedGeometry);
	const float Asked = static_cast<float>(UBSSettingsSubsystem::Current().NumberSize);
	for (const FBSDamageNumber& N : Numbers->GetItems())
	{
		FBSDamageNumberLook L = Numbers->Look(N, NowS);
		L.SizePx *= Asked;
		FVector2D Pos;
		if (L.Alpha <= 0.01f || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, N.At + FVector(0, 0, L.RiseCm), Pos, false))
		{
			continue;
		}
		const FText Label = FText::FromString(FString::FromInt(FMath::RoundToInt(N.Total)) + (N.bCrit ? TEXT(" !") : TEXT("")));
		const FSlateFontInfo Sized = BSHudPaint::Sized(Font, static_cast<float>(FMath::RoundToInt(L.SizePx * S)));
		const FLinearColor Color = BSHudPaint::WithAlpha(N.bCrit ? Numbers->Cfg.CritColor : N.Color, L.Alpha * (1.f - N.Veil));
		const FVector2D Shift = Numbers->Cfg.bLayout ? N.Offset : FVector2D(N.Side * 26.f, 0.0);
		++Layer;
		BSHudPaint::TextCenteredScaled(OutDrawElements, Layer, AllottedGeometry, static_cast<float>(Pos.X + Shift.X * S),
			static_cast<float>(Pos.Y + Shift.Y * S) - L.SizePx * S * 0.5f, Label, Sized, Color, L.Pop, 3.f * S);
		++Layer; // l'ombre et le texte occupent deux couches
	}
	return Layer;
}

// --- Effets dans le monde -------------------------------------------------------------------------------------------

ABSCombatFx::ABSCombatFx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // après la caméra : les traits lui font face
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bUseAsyncCooking = true;
	Mesh->SetTranslucentSortPriority(5);
}

void ABSCombatFx::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->SpawnActor<ABSShaderWarmup>(ABSShaderWarmup::StaticClass(), FTransform::Identity);
	if (!FBSCombatFxConfig::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Config))
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets de coup : feedback.json ou heroes/fantassin.json illisible, réglages de secours"));
	}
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
		UE_LOG(LogBestSlayer, Warning, TEXT("Effets de coup : matériau %s absent (unreal/tools/setup_play_materials.py)"), *P.FxMaterial);
		Mesh->SetVisibility(false);
	}

	for (int32 I = 0; I < Config.LightsMax; ++I)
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
		LightStates.Add(FLightState());
	}

	SpawnHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ABSCombatFx::WatchActor));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		WatchActor(*It);
	}
	BindHero();
}

void ABSCombatFx::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindHero();
	if (GetWorld())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	if (NumbersWidget)
	{
		NumbersWidget->Numbers = nullptr;
		NumbersWidget->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void ABSCombatFx::BindHero()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ABSHeroCharacter* Found = PC ? Cast<ABSHeroCharacter>(PC->GetPawn()) : nullptr;
	if (Found && Found == Hero.Get() && !Rig.IsValid())
	{
		if (UBSMatchHeroRig* Wheel = UBSMatchHeroRig::Of(Found)) // posé après le héros par le directeur de partie
		{
			Rig = Wheel;
			ItemHandle = Wheel->OnHit.AddUObject(this, &ABSCombatFx::HandleItemHit);
		}
	}
	if (!Found || !Found->Combat || Hero.Get() == Found)
	{
		return;
	}
	UnbindHero();
	Hero = Found;
	EventHandle = Found->Combat->OnCombatEvent.AddUObject(this, &ABSCombatFx::HandleCombatEvent);
	HitHandle = Found->Combat->OnHitLanded.AddUObject(this, &ABSCombatFx::HandleHitLanded);
	Found->Combat->OnHeroHurtBP.AddUniqueDynamic(this, &ABSCombatFx::HandleHeroHurt);

	if (!NumbersWidget && PC->IsLocalController())
	{
		NumbersWidget = CreateWidget<UBSDamageNumbersWidget>(PC, UBSDamageNumbersWidget::StaticClass());
		if (NumbersWidget)
		{
			NumbersWidget->Numbers = &Numbers;
			NumbersWidget->AddToViewport(5); // sous le HUD de combat (10) et les cartes (20)
		}
	}
	const FBSPresentationData& P = FBSPresentationData::Get();
	UMaterialInterface* Zone = P.ZoneMaterial.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *P.ZoneMaterial);
	if (Zone && !WarmZone)
	{
		float Radius = 0.f;
		float Half = 0.f;
		BSCombatFxActor::BodyOf(Found, Radius, Half);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Zone, this);
		Mid->SetScalarParameterValue(TEXT("Glow"), 0.f);
		WarmZone = NewObject<UDecalComponent>(this);
		WarmZone->SetUsingAbsoluteLocation(true);
		WarmZone->SetUsingAbsoluteRotation(true);
		WarmZone->SetupAttachment(RootComponent);
		WarmZone->DecalSize = FVector(30.f, 3.f, 3.f);
		WarmZone->SetFadeScreenSize(0.f);
		WarmZone->SetWorldLocationAndRotation(Found->GetActorLocation() - FVector(0, 0, Half), FRotator(-90.f, 0.f, 0.f));
		WarmZone->SetDecalMaterial(Mid);
		WarmZone->RegisterComponent();
	}
}

void ABSCombatFx::UnbindHero()
{
	if (ABSHeroCharacter* Old = Hero.Get())
	{
		if (Old->Combat)
		{
			Old->Combat->OnCombatEvent.Remove(EventHandle);
			Old->Combat->OnHitLanded.Remove(HitHandle);
			Old->Combat->OnHeroHurtBP.RemoveDynamic(this, &ABSCombatFx::HandleHeroHurt);
		}
	}
	if (UBSMatchHeroRig* Wheel = Rig.Get()) { Wheel->OnHit.Remove(ItemHandle); }
	Rig.Reset();
	Hero.Reset();
}

void ABSCombatFx::WatchActor(AActor* Actor)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor))
	{
		Enemy->OnDied.AddUniqueDynamic(this, &ABSCombatFx::HandleEnemyDied);
	}
	else if (ABSBossBase* NewBoss = Cast<ABSBossBase>(Actor))
	{
		Bosses.Add(NewBoss);
		NewBoss->OnBossDied.AddUniqueDynamic(this, &ABSCombatFx::HandleBossDied);
	}
}

/** Avec les gestes d'un pack, l'arc passe à la pointe de la lame (lames-impact.json) et non au bout de la zone touchée ; il grandit toujours avec la portée. */
static constexpr float PackTipPart = 0.82f;

void ABSCombatFx::HandleCombatEvent(const FBSCombatEventData& Event)
{
	const ABSHeroCharacter* H = Hero.Get();
	if (!H)
	{
		return;
	}
	const FVector Chest = H->GetActorLocation() + FVector(0, 0, 25);
	// Lame de lumière des effets AAA ; l'arc plein ne sert plus que de repli, sans le monde des effets
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	const auto Sword = [&](const FVector& Dir, float ReachCm, float HalfDeg, float Side, float Tilt, bool bFinisher, const FBSSlashLook& Look, float Weight = 1.f, float CarryCm = 0.f, float CarryS = 0.2f)
	{
		FBSFormSwing Cut;
		Cut.Center = Chest;
		Cut.Dir = Dir;
		Cut.ReachCm = ReachCm;
		Cut.HalfDeg = HalfDeg;
		Cut.Side = Side;
		Cut.TiltDeg = Tilt;
		Cut.bFinisher = bFinisher;
		Cut.Weight = Weight;
		if (Vfx && UBSBuildFormComponent::Swing(H, Cut)) { return; } // une transformation a sa propre forme de coup
		if (Vfx)
		{
			Vfx->Play(Chest, Look.LifeS, [&](FBSVfxSim& Air, const FBSVfxConfig& Cfg) { BSAaaRecipes::SwordArc(Air, Cfg, Chest, Dir, ReachCm, HalfDeg, Side, Tilt, bFinisher, Config.HeroColor, Weight, CarryCm, CarryS); });
			return;
		}
		Sim.AddArc(Chest, Dir, ReachCm, HalfDeg, Side, Tilt, Look.WidthM * 100.f, Look.LifeS, Config.HeroColor);
	};
	// Gestes d'un pack : la traînée suit le trajet de leur lame, pas celui des anciens gestes
	const UBSModelPresenter* const Body = H->FindComponentByClass<UBSModelPresenter>();
	if (Event.Type == EBSCombatEvent::SwingActive && Event.IsFirstActive())
	{
		// L'axe et l'ouverture du coup entier : l'événement ne porte que la première tranche balayée
		const FVector Axis = H->Combat ? H->Combat->GetCombat().AttackDir() : Event.Dir;
		const float HalfDeg = H->Combat ? H->Combat->GetCombat().GetConfig().HalfAngleDeg : Event.HalfAngleDeg;
		const float Reach = Event.Reach * 100.f;
		if (Event.bMoulinet)
		{
			float Side = 1.f;
			float Tilt = 8.f;
			// Avec le pack, l'arc passe à la pointe de la lame et s'éteint avec le tour
			const bool bPackCut = Body && Body->PackSlash(TEXT("spin"), Side, Tilt);
			Sword(Event.Dir, bPackCut ? Reach * PackTipPart : Reach, 180.f, Side, Tilt, false, Config.SlashSpin, bPackCut ? 0.75f : 1.f);
		}
		else if (!Event.bDisc) // le disque collé au corps double le secteur du même coup
		{
			const bool bEven = Event.Step % 2 == 0;
			float Side = Event.bFinisher || bEven ? 1.f : -1.f;
			const FBSSlashLook& Look = Event.bFinisher ? Config.SlashFinisher : Config.SlashCombo;
			float Tilt = Event.bFinisher ? Config.TiltDeg[2] : Config.TiltDeg[bEven ? 0 : 1] * Side;
			const bool bPackCut = Body && Body->PackSlash(Event.bFinisher ? TEXT("combo_3") : (bEven ? TEXT("combo_1") : TEXT("combo_2")), Side, Tilt);
			// Tranche de retour : entaille plus large et plus longue (`hero_hit_present.gd` : 1,14 contre 0,9 et 0,32 s contre 0,27)
			const bool bReturnCut = H->Combat && H->Combat->GetCombat().IsReturnCutActive();
			FBSSlashLook Cut = Look;
			Cut.WidthM *= bReturnCut ? 1.27f : 1.f;
			Cut.LifeS *= bReturnCut ? 1.19f : 1.f;
			Sword(Axis, bPackCut ? Reach * PackTipPart : Reach, FMath::Max(HalfDeg, Event.bFinisher ? 80.f : 45.f), Side, Tilt, Event.bFinisher, Cut, (bReturnCut ? 1.23f : 1.f) * (bPackCut ? 0.75f : 1.f));
		}
	}
	else if (Event.Type == EBSCombatEvent::LungeStart)
	{
		float Side = 1.f;
		float Tilt = -8.f;
		float CarryCm = 0.f;
		float CarryS = 0.2f;
		float ReachCm = 240.f;
		if (Body && H->Combat && Body->PackSlash(Event.bCharge ? TEXT("charge") : TEXT("dash"), Side, Tilt))
		{
			const FBSCombatConfig& C = H->Combat->GetCombat().GetConfig();
			ReachCm = 200.f;
			CarryCm = Event.Reach * 100.f; // toute la course de la percée
			CarryS = Event.Reach / FMath::Max(Event.bCharge ? C.ChargeStrikeSpeed : C.DashAttackStrikeSpeed, 1.f);
		}
		Sword(Event.Dir, ReachCm, 60.f, Side, Tilt, false, Config.SlashDash, 1.f, CarryCm, CarryS);
	}
	else if (Event.Type == EBSCombatEvent::PlungeLand)
	{
		// Réception : gerbe d'éclats vers le haut, jamais d'anneau plat au sol
		const FVector Tip = Event.To * 100.f;
		Sim.AddSparks(Tip, FVector(0, 0, 1), 75.f, Config.Finisher.Sparks, Config.SparkSpeedMS * 100.f, Config.SparkLifeS * 1.4f, Config.HeroColor);
		Flash(Tip + FVector(0, 0, 60), Config.Heavy.LightEnergy, Config.HeroColor);
	}
}

void ABSCombatFx::HandleHitLanded(AActor* Target, const FBSHitPacket& Packet, int32 FinalDamage)
{
	const ABSHeroCharacter* H = Hero.Get();
	if (!H || !Target)
	{
		return;
	}
	float Radius = 0.f;
	float Half = 0.f;
	BSCombatFxActor::BodyOf(Target, Radius, Half);
	const FVector Center = Target->GetActorLocation();
	const FVector ToHero = (H->GetActorLocation() - Center).GetSafeNormal2D();
	// Point de contact : bord du corps face au héros, à hauteur de lame
	FVector At = Center + ToHero * (Radius + 12.f);
	At.Z = FMath::Clamp(H->GetActorLocation().Z + 25.0, Center.Z - Half * 0.6, Center.Z + Half * 0.8);
	const IBSHittable* Hittable = Cast<IBSHittable>(Target);
	if (Hittable) { Hittable->GetStrikePoint(H->GetActorLocation(), At); }

	const bool bFinisher = Packet.Tag == EBSHitTag::Finisher;
	const bool bHeavy = bFinisher || Packet.bCrit || Packet.Tag == EBSHitTag::DashAttack || Packet.Tag == EBSHitTag::PlungeStab
		|| Packet.Tag == EBSHitTag::ChargeThrust || Packet.Tag == EBSHitTag::RisingSlash || Packet.Tag == EBSHitTag::Devour
		|| Packet.Tag == EBSHitTag::RustBurst;
	const FBSImpactTier& Tier = Packet.bArea ? Config.Area
		: (Packet.bCrit ? Config.Crit : (bFinisher ? Config.Finisher : (bHeavy ? Config.Heavy : Config.Light)));
	Sim.bFlares = !ABSAaaWorld::ReplacesFlares(this);
	// Paré : le bouclier répond seul (FX-09). Matière et planche d'ABSAaaWorld remplacent les étincelles simples.
	if (Sim.bFlares && !ABSAaaWorld::WasBlocked(Target)) { Sim.AddImpact(Config, Tier, bHeavy && !Packet.bArea, At, Packet.Direction, Config.HeroColor); }
	// Écran chargé : la lumière d'un petit coup baisse la première, jamais celle d'un gros coup
	if (!ABSAaaWorld::WasBlocked(Target)) { Flash(At + ToHero * 15.f, Tier.LightEnergy * ABSVfxWorld::Count(this, bHeavy ? 2 : 4, 0.f), Config.HeroColor); }
	if (!FBSNetForeseen::IsGuessing()) { ShowNumber(*Target, FinalDamage, Packet.bCrit, Packet.DamageType); } // coup deviné par l'invité : l'hôte donnera le chiffre
}

void ABSCombatFx::HandleItemHit(const FBSMatchHit& Hit)
{
	// Impact et lumière d'un objet : ABSAaaWorld ; il ne manque que son chiffre
	const AActor* Target = Hit.Target.Get();
	if (Hit.bItem && Target && Hit.Damage > 0) { ShowNumber(*Target, Hit.Damage, Hit.bCrit, Hit.DamageType); }
}

float ABSCombatFx::KeptShare(const AActor& Target, FName Type, float BlockedWithinS)
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(&Target);
	if (!Enemy)
	{
		return 1.f; // un boss encaisse tout : ses paliers d'armure ne touchent pas les dégâts
	}
	const FBSEnemyData& Stats = Enemy->GetStats();
	const float* Shield = ABSAaaWorld::WasBlocked(&Target, BlockedWithinS) ? Stats.Numbers.Find(TEXT("shield_reduction")) : nullptr;
	return FBSDamageNumberConfig::KeptShare(Type, Stats.GetResistance(Type), Stats.Armor, Shield ? *Shield : 0.f);
}

void ABSCombatFx::ShowNumber(const AActor& Target, int32 Damage, bool bCrit, FName Type, float BlockedWithinS)
{
	const ABSHeroCharacter* H = Hero.Get();
	const ABSBossBase* Boss = Cast<ABSBossBase>(&Target);
	if (!H || (Boss && Boss->IsDead())) // un boss qui tombe ne se couvre plus de chiffres
	{
		return;
	}
	float Radius = 0.f;
	float Half = 0.f;
	BSCombatFxActor::BodyOf(&Target, Radius, Half);
	const FVector Center = Target.GetActorLocation();
	const FVector ToHero = (H->GetActorLocation() - Center).GetSafeNormal2D();
	FVector At = Center + ToHero * (Radius + 12.f);
	At.Z = FMath::Clamp(H->GetActorLocation().Z + 25.0, Center.Z - Half * 0.6, Center.Z + Half * 0.8);
	const IBSHittable* Hittable = Cast<IBSHittable>(&Target);
	const bool bOwnPoint = Hittable && Hittable->GetStrikePoint(H->GetActorLocation(), At);
	FVector Label = At;
	// Au-dessus de la barre de vie des petits, à hauteur de regard sur un boss
	Label.Z = bOwnPoint ? At.Z + 110.0 : FMath::Min(Center.Z + Half + 52.0, At.Z + 110.0);
	Numbers.bBusy = ABSVfxWorld::IsCrowded(this);
	const int32 Before = Numbers.GetBorn();
	Numbers.Add(static_cast<int32>(Target.GetUniqueID()), static_cast<float>(GetWorld()->GetTimeSeconds()), static_cast<float>(Damage), bCrit, Label,
		Numbers.Cfg.ColorOf(Type, KeptShare(Target, Type, BlockedWithinS), ABSAaaWorld::OwnTint(this, Type)));
	if (Numbers.GetBorn() != Before) { ABSVfxWorld::Count(this, 3, bCrit ? Numbers.Cfg.CritLifeS : Numbers.Cfg.LifeS); } // un chiffre de plus à l'écran, comme Godot
}

void ABSCombatFx::HandleHeroHurt(const FBSHeroHurtInfo& Hurt)
{
	const ABSHeroCharacter* H = Hero.Get();
	if (!H || !Hurt.bLanded || Hurt.bSoft)
	{
		return;
	}
	const FVector From = Hurt.Source ? (H->GetActorLocation() - Hurt.Source->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	Sim.AddSparks(H->GetActorLocation() + FVector(0, 0, 20) - From * 30.f, From + FVector(0, 0, 0.45), 60.f, Config.HurtSparks,
		Config.SparkSpeedMS * 100.f, 0.32f, Config.HurtColor);
}

void ABSCombatFx::DeathBurst(const FVector& At, float Mult)
{
	const FLinearColor C = Config.DeathColor;
	// ABSAaaWorld montre déjà la mort d'un ennemi par sa matière : la gerbe ne reste que pour un boss
	if (Mult > 1.5f || !ABSAaaWorld::ReplacesFlares(this))
	{
		Sim.AddSparks(At, FVector(0, 0, 1), 110.f, FMath::RoundToInt(Config.DeathSparks * Mult), Config.DeathSpeedMS * 100.f * Mult,
			Config.DeathLifeS * Mult, C);
	}
	Flash(At, Config.Heavy.LightEnergy * Mult, C);
}

void ABSCombatFx::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	if (Enemy)
	{
		DeathBurst(Enemy->GetActorLocation(), 1.f);
	}
}

void ABSCombatFx::HandleBossDied()
{
	// L'événement ne dit pas lequel : on éclate ceux qui viennent de tomber (deux boss possibles)
	for (int32 I = Bosses.Num() - 1; I >= 0; --I)
	{
		const ABSBossBase* Fallen = Bosses[I].Get();
		if (Fallen && !Fallen->IsDead())
		{
			continue;
		}
		if (Fallen)
		{
			DeathBurst(Fallen->GetActorLocation(), 2.2f);
		}
		Bosses.RemoveAt(I);
	}
	if (Bosses.Num() == 0) { Numbers.Clear(); }
}

void ABSCombatFx::Flash(const FVector& At, float Energy, const FLinearColor& Color)
{
	const float Candela = Energy * FBSPresentationData::Get().FxLightCandela;
	if (Candela <= 0.f || Lights.Num() == 0 || ABSAaaWorld::IsPhotosensitive(this))
	{
		return;
	}
	// La plus avancée dans sa vie (ou une éteinte) sert au nouveau coup
	int32 Best = 0;
	float BestLeft = TNumericLimits<float>::Max();
	for (int32 I = 0; I < LightStates.Num(); ++I)
	{
		const float Left = LightStates[I].Life - LightStates[I].Age;
		if (Left < BestLeft)
		{
			BestLeft = Left;
			Best = I;
		}
	}
	LightStates[Best].Age = 0.f;
	LightStates[Best].Life = FMath::Max(Config.LightLifeS, 0.02f);
	LightStates[Best].Candela = Candela;
	UPointLightComponent* Light = Lights[Best];
	Light->SetWorldLocation(At);
	Light->SetLightColor(Color);
	Light->SetIntensity(Candela);
	Light->SetVisibility(true);
}

void ABSCombatFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BindHero();
	if (WarmZone)
	{
		WarmLeftS -= DeltaSeconds;
		if (WarmLeftS <= 0.f)
		{
			WarmZone->DestroyComponent();
			WarmZone = nullptr;
			WarmLeftS = 0.f;
		}
	}
	// Arrêt sur image : étincelles et lumières tiennent la pose avec le héros
	const float FxS = ABSAaaWorld::IsHitstop(this) ? 0.f : DeltaSeconds;
	Sim.Step(FxS);
	Numbers.Prune(static_cast<float>(GetWorld()->GetTimeSeconds()));
	for (int32 I = 0; I < Lights.Num(); ++I)
	{
		FLightState& State = LightStates[I];
		if (State.Life <= 0.f)
		{
			continue;
		}
		State.Age += FxS;
		const float Left = 1.f - State.Age / State.Life;
		if (Left <= 0.f)
		{
			State = FLightState();
			Lights[I]->SetVisibility(false);
			continue;
		}
		Lights[I]->SetIntensity(State.Candela * Left * Left);
	}
	PushMesh();
}

void ABSCombatFx::PushMesh()
{
	const bool bEmpty = Sim.IsEmpty();
	if (bEmpty && !bDrawn && Mesh->GetNumSections() > 0)
	{
		return;
	}
	FVector Eye = GetActorLocation();
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FRotator EyeRot;
		PC->GetPlayerViewPoint(Eye, EyeRot);
	}
	if (const ABSVfxWorld* World = ABSVfxWorld::Find(this)) { Sim.EyeCm = World->GetConfig().Budget.EyeCm; }
	Sim.Build(Eye, Buffer);
	const ABSHeroCharacter* H = Hero.Get();
	Buffer.Pad(FBSCombatFxSim::MaxVertices, H ? H->GetActorLocation() : GetActorLocation());
	bDrawn = !bEmpty;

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
		// Taille fixe : le tampon est mis à jour sans recréer la section
		Mesh->UpdateMeshSection(0, Buffer.Vertices, NoNormals, NoUV, Colors, NoTangents);
	}
}
