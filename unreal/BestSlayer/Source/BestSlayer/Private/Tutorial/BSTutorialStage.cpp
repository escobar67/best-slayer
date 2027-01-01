#include "Tutorial/BSTutorialStage.h"

#include "Arena/BSArenaLayout.h"
#include "BestSlayer.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSHeroReflexLink.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchShapes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSCombatFx.h"
#include "Presentation/BSPresentationData.h"
#include "Tutorial/BSTrainingController.h"
#include "Tutorial/BSTrainingHeroes.h"
#include "UI/Menus/BSMenuHubActor.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTravel.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"
#include "Core/BSLangue.h"

namespace BSTutorialStageDetail
{
	/** Même endroit que le parvis des menus : loin de l'arène de la carte ouverte (cm). */
	static const FVector& HubOrigin()
	{
		static const FVector At(0.0, 200000.0, 0.0);
		return At;
	}
	/** Candelas par unité d'énergie de Godot (lampes du parvis). */
	constexpr float CdPerEnergy = 14.f;
	/** Le nom d'un mannequin montre ses chiffres tant qu'on le frappe (s). */
	constexpr float MeterShownS = 5.f;
	/** Sous ce niveau (cm), le héros est tombé du parvis. */
	constexpr double FallCm = 2000.0;
	/** Une recharge qui remonte d'autant (part) vient d'être lancée. */
	constexpr float CooldownJump = 0.2f;
	/** Envol de la carte prise, puis retour d'une nouvelle (s). */
	constexpr float CardLeaveS = 0.6f;
	constexpr float CardBackS = 1.6f;

	static FLinearColor Srgb(int32 R, int32 G, int32 B) { return FLinearColor(FColor(static_cast<uint8>(R), static_cast<uint8>(G), static_cast<uint8>(B))); }
	static FLinearColor Srgb(const FBSMenuColor& C) { return Srgb(FMath::RoundToInt(C.R * 255.f), FMath::RoundToInt(C.G * 255.f), FMath::RoundToInt(C.B * 255.f)); }
	static FLinearColor RewardGold() { return Srgb(255, 201, 92); }
	static FLinearColor EmberOrange() { return Srgb(255, 122, 40); }
}

ABSTutorialStage::ABSTutorialStage()
{
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	SetRootComponent(Base);
	Zone = CreateDefaultSubobject<UDecalComponent>(TEXT("Zone"));
	Zone->SetupAttachment(Base);
	Zone->SetUsingAbsoluteLocation(true);
	Zone->SetUsingAbsoluteRotation(true);
	Zone->SetUsingAbsoluteScale(true);
	Zone->SetFadeScreenSize(0.f);
	Zone->SetVisibility(false);
}

void ABSTutorialStage::SetHub(ABSMenuHubActor* InHub) { Hub = InHub; }

FVector ABSTutorialStage::PointAt(const FVector2D& Plan, float UpM) const
{
	const ABSMenuHubActor* Place = Hub.Get();
	return Place != nullptr ? Place->PointToWorld(static_cast<float>(Plan.X), UpM, static_cast<float>(Plan.Y)) : GetActorLocation();
}

// --- Mise en place -------------------------------------------------------------------------------------------------

bool ABSTutorialStage::Begin(ABSTrainingController& InPlayer)
{
	ABSMenuHubActor* Place = Hub.Get();
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(InPlayer.GetPawn());
	if (Place == nullptr || Rig == nullptr || !Super::Begin(InPlayer))
	{
		return false;
	}
	TArray<FString> Errors;
	FBSFlatJson Json;
	FBSFlatJson Loot;
	FBSFlatJson Art;
	const bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("tutorial.json"), Json, Errors) && BSTutorial::Parse(Json, Config, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Asset(TEXT("ui/cards/card_art.json")), Art, Errors); // sans elle : cartes sans emblème
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Tutoriel : %s"), *Error);
	}
	if (!bRead)
	{
		return false;
	}
	const FBSMenuCatalog& Catalog = InPlayer.GetCatalog();
	const FString HeroId = Rig->HeroId.ToString();
	FBSTutorialKit Kit;
	Kit.bSkill = Rig->GetSkillCooldown() >= 0.f;
	Kit.bUltimate = Rig->GetUltimate() >= 0.f;
	Model.Reset(Config, Kit);
	Drill.Configure(Config.ZoneWindup, Config.ZoneInterval);
	Samples = BSTutorial::SampleCards(Loot, Art, HeroId, Config.CardRarities);

	const FBSMenuColor Rift = BSTutorial::LessonColor(EBSTutorialLesson::Rift);
	const FBSMenuColor Gold = BSTutorial::LessonColor(EBSTutorialLesson::Reward);
	Stations = {
		{TEXT("wardrobe"), Catalog.T(TEXT("tuto.station.wardrobe")), -11.f, 3.f, {0.4f, 0.8f, 1.f, 1.f}},
		{TEXT("forge"), Catalog.T(TEXT("tuto.station.forge")), 11.f, 3.f, Gold},
		{TEXT("cards"), Catalog.T(TEXT("tuto.station.cards")), static_cast<float>(Config.Cards.X), static_cast<float>(Config.Cards.Y), Gold},
		{TEXT("rift"), Catalog.T(TEXT("tuto.station.rift")), static_cast<float>(Config.Rift.X), static_cast<float>(Config.Rift.Y), Rift}};

	// Le mannequin du parvis laisse la place à ceux de la leçon
	if (ABSMenuHubDummy* Old = Place->GetDummy()) { Old->Destroy(); }
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FVector2D& At : Config.Dummies)
	{
		ABSMenuHubDummy* Dummy = GetWorld()->SpawnActor<ABSMenuHubDummy>(ABSMenuHubDummy::StaticClass(), FTransform(PointAt(At, 0.95f)), Params);
		if (Dummy == nullptr) { continue; }
		FTarget Target;
		Target.Dummy = Dummy;
		Target.At = At;
		Dummy->OnDummyHit.AddUObject(this, &ABSTutorialStage::HandleStruck, Targets.Num());
		Targets.Add(Target);
	}
	BuildForge();
	BuildAltar(Loot);
	// Portail plus petit que celui de l'arène, tourné vers le départ du héros
	const FVector RiftFeet = PointAt(Config.Rift, 0.f);
	const float RiftYaw = static_cast<float>((Place->GetHeroStart().GetLocation() - RiftFeet).GetSafeNormal2D().Rotation().Yaw);
	ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Rift, RiftFeet, RiftYaw, 0.f, true, 0.6f);
	AddLamp(FVector(Config.Rift.X, 1.6, Config.Rift.Y + 0.6), FLinearColor(FColor(164, 92, 255)), 1.8f, 4.5f, false);

	const FString& InkPath = FBSPresentationData::Get().ZoneMaterial;
	if (UMaterialInterface* Ink = InkPath.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *InkPath))
	{
		ZoneInk = UMaterialInstanceDynamic::Create(Ink, Zone);
		ZoneInk->SetScalarParameterValue(TEXT("Seed"), 0.37f);
		ZoneInk->SetScalarParameterValue(TEXT("Shape"), 0.f);
		ZoneInk->SetVectorParameterValue(TEXT("Color"), BSTutorialStageDetail::Srgb(ZoneTint));
		Zone->SetDecalMaterial(ZoneInk);
	}
	const float RadiusCm = Config.ZoneRadius * 100.f;
	if (ZoneInk == nullptr)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Tutoriel : matériau des zones %s absent (unreal/tools/setup_play_materials.py), zone montrée par une lumière"), *InkPath);
		constexpr float HighCm = 400.f;
		ZoneLight = NewObject<USpotLightComponent>(this);
		ZoneLight->SetupAttachment(Base);
		ZoneLight->SetMobility(EComponentMobility::Movable);
		ZoneLight->SetIntensityUnits(ELightUnits::Candelas);
		ZoneLight->SetAttenuationRadius(HighCm * 1.6f);
		const float Edge = FMath::RadiansToDegrees(FMath::Atan2(RadiusCm, HighCm));
		ZoneLight->SetInnerConeAngle(Edge * 0.94f);
		ZoneLight->SetOuterConeAngle(Edge);
		ZoneLight->SetCastShadows(false);
		ZoneLight->SetVisibility(false);
		ZoneLight->RegisterComponent();
	}
	Zone->DecalSize = FVector(FBSPresentationData::Get().DecalDepthM * 50.f, RadiusCm, RadiusCm);
	Zone->MarkRenderStateDirty();

	BSTrainingHeroes::SetShield(InPlayer.GetPawn(), true);
	Overlay = MakeShared<FBSTutorialOverlay>(Catalog, Config, Model);
	ReadHero(*Overlay);
	WriteSounds(*Overlay);
	OnSettings();
	InPlayer.SetOverlay(Overlay);
	BindCombos();
	PlayCue(TEXT("hero.arrival"));
	return true;
}

void ABSTutorialStage::AddLamp(const FVector& At, const FLinearColor& Color, float Energy, float RangeM, bool bFire)
{
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetupAttachment(Base);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetRelativeLocation(BSArenaSpace::ToUnreal(At));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(Energy * BSTutorialStageDetail::CdPerEnergy);
	Lamp->SetLightColor(Color, false);
	Lamp->SetAttenuationRadius(RangeM * 100.f);
	Lamp->SetCastShadows(false);
	Lamp->RegisterComponent();
	FGlowLamp Entry;
	Entry.Lamp = Lamp;
	Entry.Candela = Energy * BSTutorialStageDetail::CdPerEnergy;
	Entry.Phase = static_cast<float>(Lamps.Num()) * 1.9f;
	Entry.bFire = bFire;
	Lamps.Add(Entry);
}

void ABSTutorialStage::AddBlock(const FVector& Center, const FVector& Size)
{
	UBoxComponent* Box = NewObject<UBoxComponent>(this);
	Box->SetupAttachment(Base);
	Box->SetRelativeLocation(BSArenaSpace::ToUnreal(Center));
	Box->SetBoxExtent(FVector(Size.Z, Size.X, Size.Y) * 50.0);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // un meuble n'avance pas la caméra
	Box->RegisterComponent();
}

/** Enclume sur son billot, marteau posé dessus, et brasero dont les braises éclairent le fer. */
void ABSTutorialStage::BuildForge()
{
	using namespace BSTutorialStageDetail;
	using BSMatchShapes::EForm;
	USceneComponent* Root = NewObject<USceneComponent>(this);
	Root->SetupAttachment(Base);
	Root->SetRelativeLocation(BSArenaSpace::ToUnreal(FVector(12.35, 0.0, 3.0)));
	Root->SetRelativeRotation(FRotator(0.f, 18.f, 0.f));
	Root->RegisterComponent();
	const FLinearColor Wood = Srgb(74, 54, 40);
	const FLinearColor Iron = Srgb(48, 50, 54);
	const FLinearColor Worn = Srgb(120, 124, 130);
	const FLinearColor Bronze = Srgb(128, 98, 62);
	const auto Put = [this, Root](EForm Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& Color, float Glow = 0.f)
	{
		return BSMatchShapes::Add(*this, Root, Form, At, Size, Turn, Color, Glow);
	};
	const FRotator Straight = FRotator::ZeroRotator;
	Put(EForm::Cylinder, FVector(0, 0, 26), FVector(62, 62, 52), Straight, Wood);
	Put(EForm::Cylinder, FVector(0, 0, 12), FVector(65, 65, 5), Straight, Iron);
	Put(EForm::Cylinder, FVector(0, 0, 42), FVector(65, 65, 5), Straight, Iron);
	Put(EForm::Cube, FVector(0, 0, 57), FVector(40, 30, 10), Straight, Iron);
	Put(EForm::Cube, FVector(0, 0, 68), FVector(24, 18, 14), Straight, Iron);
	Put(EForm::Cube, FVector(-4, 0, 82), FVector(56, 24, 15), Straight, Iron);
	Put(EForm::Cube, FVector(-4, 0, 90), FVector(55, 22, 1.6), Straight, Worn);
	Put(EForm::Cone, FVector(38, 0, 83), FVector(18, 18, 34), FRotator(-90.f, 0.f, 0.f), Iron);
	Put(EForm::Cylinder, FVector(-6, 3, 93), FVector(3.4, 3.4, 34), FRotator(90.f, 58.f, 0.f), Wood);
	Put(EForm::Cube, FVector(2, 16, 95), FVector(9, 9, 16), FRotator(0.f, 58.f, 90.f), Worn);
	// Brasero : cuve de bronze sur trois pieds, braises irrégulières
	const FVector Fire(70, 34, 0);
	for (int32 I = 0; I < 3; ++I)
	{
		const double A = UE_DOUBLE_TWO_PI * static_cast<double>(I) / 3.0;
		Put(EForm::Cube, Fire + FVector(FMath::Cos(A) * 17.0, FMath::Sin(A) * 17.0, 27), FVector(4, 4, 56), FRotator(0.f, static_cast<float>(120 * I), 0.f), Iron);
	}
	Put(EForm::Cylinder, Fire + FVector(0, 0, 60), FVector(48, 48, 14), Straight, Bronze);
	Put(EForm::Cylinder, Fire + FVector(0, 0, 68), FVector(53, 53, 4), Straight, Iron);
	for (int32 I = 0; I < 7; ++I)
	{
		const double A = 2.4 * static_cast<double>(I);
		const double R = 5.0 + 2.2 * static_cast<double>(I);
		const float Side = 9.f + static_cast<float>((I * 5) % 4) * 1.5f;
		Put(EForm::Cube, Fire + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 70.0 + static_cast<double>(I % 3)), FVector(Side, Side, Side * 0.8f),
			FRotator(static_cast<float>(23 * I), static_cast<float>(41 * I), 0.f), EmberOrange(), 1.6f + 0.5f * static_cast<float>(I % 3));
	}
	AddBlock(FVector(12.35, 0.5, 3.0), FVector(0.8, 1.0, 0.8));
	AddLamp(FVector(12.7, 1.15, 2.3), EmberOrange(), 1.9f, 4.2f, true);
}

/** Autel : socle de pierre à trois degrés, trois cartes en éventail à la couleur de leur rareté. */
void ABSTutorialStage::BuildAltar(const FBSFlatJson& Loot)
{
	using namespace BSTutorialStageDetail;
	using BSMatchShapes::EForm;
	USceneComponent* Root = NewObject<USceneComponent>(this);
	Root->SetupAttachment(Base);
	Root->SetRelativeLocation(BSArenaSpace::ToUnreal(FVector(Config.Cards.X, 0.0, Config.Cards.Y)));
	Root->RegisterComponent();
	const FLinearColor Stone = Srgb(82, 78, 84);
	const FLinearColor Dark = Srgb(58, 56, 62);
	const FRotator Straight = FRotator::ZeroRotator;
	BSMatchShapes::Add(*this, Root, EForm::Cylinder, FVector(0, 0, 8), FVector(140, 140, 16), Straight, Dark);
	BSMatchShapes::Add(*this, Root, EForm::Cylinder, FVector(0, 0, 50), FVector(88, 88, 70), Straight, Stone);
	BSMatchShapes::Add(*this, Root, EForm::Cylinder, FVector(0, 0, 92), FVector(112, 112, 16), Straight, Dark);
	for (int32 I = 0; I < 4; ++I)
	{
		// Quatre arêtes de pierre : le socle garde une silhouette taillée, pas un simple cylindre
		const double A = UE_DOUBLE_PI * (0.5 * static_cast<double>(I) + 0.25);
		BSMatchShapes::Add(*this, Root, EForm::Cube, FVector(FMath::Cos(A) * 44.0, FMath::Sin(A) * 44.0, 50), FVector(16, 16, 78),
			FRotator(0.f, static_cast<float>(90 * I) + 45.f, 0.f), Dark);
	}
	const int32 Num = Config.CardRarities.Num();
	for (int32 I = 0; I < Num; ++I)
	{
		FCard Card;
		if (Samples.IsValidIndex(I)) { Card.Id = Samples[I].Id; }
		const double K = static_cast<double>(I) - static_cast<double>(Num - 1) * 0.5;
		Card.Rest = FVector(-FMath::Abs(K) * 5.0, K * 36.0, 175.0 - FMath::Abs(K) * 8.0);
		USceneComponent* Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(Root);
		Pivot->SetRelativeLocationAndRotation(Card.Rest, FRotator(0.f, 0.f, static_cast<float>(K) * 16.f));
		Pivot->RegisterComponent();
		const FString Hex = Loot.TextOr(TEXT("rarities.") + Config.CardRarities[I] + TEXT(".color"), FString(TEXT("#ffffff")));
		const FLinearColor Tint = FLinearColor(FColor::FromHex(Hex));
		const FLinearColor Glass = FLinearColor(Tint.R * 0.08f + 0.01f, Tint.G * 0.08f + 0.01f, Tint.B * 0.08f + 0.012f);
		// Carte sombre au cadre lumineux et au losange de rareté : lisible de loin comme une carte, pas comme une plaque
		BSMatchShapes::Add(*this, Pivot, EForm::Cube, FVector::ZeroVector, FVector(3, 42, 62), Straight, Glass);
		for (const double Side : {-1.0, 1.0})
		{
			BSMatchShapes::Add(*this, Pivot, EForm::Cube, FVector(0, Side * 20.0, 0), FVector(4, 1.8, 62), Straight, Tint, 2.4f);
			BSMatchShapes::Add(*this, Pivot, EForm::Cube, FVector(0, 0, Side * 30.0), FVector(4, 42, 1.8), Straight, Tint, 2.4f);
		}
		BSMatchShapes::Add(*this, Pivot, EForm::Cube, FVector(0, 0, 5), FVector(5, 13, 13), FRotator(0.f, 0.f, 45.f), Tint, 3.2f);
		BSMatchShapes::Add(*this, Pivot, EForm::Cube, FVector(0, 0, -17), FVector(4, 24, 1.4), Straight, Tint, 1.4f);
		Card.Pivot = Pivot;
		Cards.Add(Card);
	}
	AddBlock(FVector(Config.Cards.X, 0.5, Config.Cards.Y), FVector(1.1, 1.0, 1.1));
	AddLamp(FVector(Config.Cards.X, 1.6, Config.Cards.Y + 0.5), RewardGold(), 1.6f, 3.2f, false);
	AddLamp(FVector(Config.Cards.X, 1.8, Config.Cards.Y - 0.4), RewardGold(), 1.2f, 3.5f, false);
}

// --- Leçon ---------------------------------------------------------------------------------------------------------

void ABSTutorialStage::Record(const FString& EventId, float Amount)
{
	if (!Overlay.IsValid() || !Model.Record(EventId, Amount))
	{
		return;
	}
	Overlay->NoteDone(Model.GetLastDone());
	PlayCue(Model.IsComplete() ? TEXT("victory") : TEXT("menu_mode_pick"));
}

void ABSTutorialStage::HandleStruck(int32 Damage, const FString& Tag, int32 Index)
{
	const ABSTrainingController* PC = Player.Get();
	if (!Targets.IsValidIndex(Index) || PC == nullptr || !Overlay.IsValid())
	{
		return;
	}
	FTarget& Target = Targets[Index];
	Target.LastAt = Overlay->Time;
	const APawn* Body = PC->GetPawn();
	const UBSHeroCombatComponent* Fantassin = Body != nullptr ? Body->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
	const FString Named = Fantassin != nullptr ? Links.Read(Tag, Fantassin->GetCombat().IsReturnCutActive(), Index, Overlay->Time) : Tag;
	Target.Meter.Hit(Overlay->Time, Damage, BSMenuHub::MoveName(PC->GetCatalog().Texts, Named));
	for (const FString& EventId : BSTutorial::EventsOfHit(Tag))
	{
		Record(EventId);
	}
}

void ABSTutorialStage::NoteSwing(int32 Step, bool bFinisher)
{
	const ABSTrainingController* PC = Player.Get();
	if (PC == nullptr || !Overlay.IsValid() || !Model.IsCurrent(TEXT("combo")))
	{
		return; // « Frapper un mannequin » vient d'abord : le vide n'apprend rien
	}
	const FVector Feet = HeroFeet();
	const double ViewYaw = PC->GetControlRotation().Yaw;
	for (const FTarget& Target : Targets)
	{
		const FVector To = PointAt(Target.At, 0.f) - Feet;
		const float Off = static_cast<float>(FRotator::NormalizeAxis(To.Rotation().Yaw - ViewYaw));
		if (BSTutorial::ClosesCombo(Step, bFinisher, To.Size2D() * 0.01, Off))
		{
			Record(TEXT("combo_finisher"));
			return;
		}
	}
}

void ABSTutorialStage::OnSettings()
{
	ZoneTint = Adapted(FBSMenuColor::Hex(0xE0331F)); // rouge du corps à corps, comme les annonces du Faucheur
	if (Overlay.IsValid()) { Overlay->Danger.Melee = ZoneTint; }
	if (ZoneInk != nullptr) { ZoneInk->SetVectorParameterValue(TEXT("Color"), BSTutorialStageDetail::Srgb(ZoneTint)); }
}

void ABSTutorialStage::BindCombos()
{
	const ACharacter* Body = Hero();
	if (Body == nullptr)
	{
		return;
	}
	BSHeroReflexLink::Listen(*Body, this, [this](const FBSHeroReflexEvent& Event) { ShowCombo(Coach.Hear(Event)); });
	if (UBSHeroCombatComponent* Fantassin = Body->FindComponentByClass<UBSHeroCombatComponent>())
	{
		FantassinMoves = Fantassin->OnCombatEvent.AddWeakLambda(this, [this](const FBSCombatEventData& Event)
		{
			switch (Event.Type)
			{
			case EBSCombatEvent::SwingStart: NoteSwing(Event.Step, Event.bFinisher || Event.bMoulinet); break;
			case EBSCombatEvent::LungeStart: Opening = Event.bCharge ? TEXT("charge_followup") : TEXT("dash_followup"); break;
			case EBSCombatEvent::PlungeDive: Opening = TEXT("plunge_followup"); break;
			case EBSCombatEvent::FollowUpOpened: ShowCombo(Opening); break;
			case EBSCombatEvent::ReturnCutReady: ShowCombo(TEXT("return_cut_ready")); break;
			case EBSCombatEvent::ReturnCutSpent: ShowCombo(TEXT("return_cut_spent")); break;
			case EBSCombatEvent::ChargeReady: ShowCombo(TEXT("charge_ready")); break;
			case EBSCombatEvent::ChargeFull: ShowCombo(TEXT("charge_full")); break;
			default: break;
			}
		});
	}
	if (UBSSevereKitComponent* Severe = Body->FindComponentByClass<UBSSevereKitComponent>())
	{
		Severe->OnSevereEventBP.AddUniqueDynamic(this, &ABSTutorialStage::HandleSevereMove);
	}
	if (UBSDemain9KitComponent* Demain = Body->FindComponentByClass<UBSDemain9KitComponent>())
	{
		Demain->OnDemain9EventBP.AddUniqueDynamic(this, &ABSTutorialStage::HandleDemain9Move);
	}
	if (UBSBrecheComponent* Breche = Body->FindComponentByClass<UBSBrecheComponent>())
	{
		BrecheMoves = Breche->OnBrecheEvent.AddWeakLambda(this, [this](const FBSBrecheEventInfo& Event)
		{
			if (Event.Kind == EBSBrecheEventKind::SwingStart) { NoteSwing(Event.Step, false); }
			else if (Event.Kind == EBSBrecheEventKind::ComboCue) { ShowCombo(Event.Name.ToString()); }
		});
	}
}

void ABSTutorialStage::HandleSevereMove(const FBSSevereEventInfo& Event)
{
	if (Event.Kind == EBSSevereEventKind::Attacked) { NoteSwing(Event.Step, false); }
	else if (Event.Kind == EBSSevereEventKind::ComboCue) { ShowCombo(Event.Name.ToString()); }
}

void ABSTutorialStage::HandleDemain9Move(const FBSDemain9EventInfo& Event)
{
	if (Event.Kind == EBSDemain9EventKind::SwingStart) { NoteSwing(Event.Step, Event.bFinisher); }
	if (Event.Kind != EBSDemain9EventKind::Cue) { return; }
	if (Event.Cue == EBSDemain9CueKind::DashFollowUp) { ShowCombo(TEXT("dash_followup")); }
	else if (Event.Cue == EBSDemain9CueKind::EchoRipe) { ShowCombo(TEXT("echo_ripe")); }
	else if (Event.Cue == EBSDemain9CueKind::ChargeFollowUp) { ShowCombo(TEXT("charge_followup")); }
}

void ABSTutorialStage::ShowCombo(const FString& Kind)
{
	const ABSTrainingController* PC = Player.Get();
	const FString Text = PC != nullptr ? BSTutorial::ComboText(PC->GetCatalog().Texts, Kind, PC->IsOnGamepad()) : FString();
	if (Overlay.IsValid() && !Text.IsEmpty()) { Overlay->NoteCombo(Text); }
}

void ABSTutorialStage::WatchHero(float Dt)
{
	ACharacter* Body = Hero();
	const UBSMatchHeroRig* Rig = HeroRig();
	if (Body == nullptr || Rig == nullptr || !Rig->IsReady())
	{
		bSeen = false;
		return;
	}
	const ABSMenuHubActor* Place = Hub.Get();
	if (Place != nullptr && Body->GetActorLocation().Z < Place->GetActorLocation().Z - BSTutorialStageDetail::FallCm)
	{
		Body->GetCharacterMovement()->StopMovementImmediately();
		Body->SetActorLocation(Place->GetHeroStart().GetLocation() + FVector(0.0, 0.0, 10.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (const FBSHeroReflex* Reflex = BSHeroReflexLink::Of(*Body)) { ShowCombo(Coach.Watch(*Reflex)); }
	const FVector Feet = HeroFeet();
	const bool bFalling = Body->GetCharacterMovement()->IsFalling();
	const float Dash = Rig->GetDashCooldown();
	const float Skill = Rig->GetSkillCooldown();
	const float Ultimate = Rig->GetUltimate();
	if (bSeen)
	{
		const float StepM = static_cast<float>(FVector::Dist2D(Feet, LastFeet)) * 0.01f;
		if (StepM > 0.0005f && StepM < BSTutorial::MaxStepM) { Record(TEXT("move"), StepM); }
		if (bFalling && !bWasFalling && Body->GetVelocity().Z > 100.0) { Record(TEXT("jumped")); }
		if (Dash - LastDash > BSTutorialStageDetail::CooldownJump) { Record(TEXT("dashed")); }
		if (Skill - LastSkill > BSTutorialStageDetail::CooldownJump) { Record(TEXT("skill_used")); }
		if (LastUltimate - Ultimate > 0.5f) { Record(TEXT("ultimate_used")); }
	}
	bSeen = true;
	LastFeet = Feet;
	bWasFalling = bFalling;
	LastDash = Dash;
	LastSkill = Skill;
	RefillUltimate(Dt);
	LastUltimate = Rig->GetUltimate();
}

void ABSTutorialStage::StepDrill(float Dt)
{
	const ABSTrainingController* PC = Player.Get();
	// Une seule leçon à la fois : la zone n'apparaît que lorsque la consigne la demande, l'action précédente relue
	const bool bActive = Model.IsCurrent(TEXT("telegraph")) && PC != nullptr && !PC->IsBusy() && !Overlay->IsFlashing();
	switch (Drill.Step(Dt, bActive))
	{
	case FBSTutorialDrill::EStep::Announce:
	{
		const FVector Feet = HeroFeet();
		DrillFeet = FVector(Feet.X, Feet.Y, PointAt(FVector2D::ZeroVector, 0.f).Z);
		Zone->SetWorldLocationAndRotation(DrillFeet, FRotator(-90.f, 137.f * Clock, 0.f));
		PlayAt(TEXT("telegraph_faucheur"), DrillFeet);
		break;
	}
	case FBSTutorialDrill::EStep::Strike: Strike(); break;
	default: break;
	}
	Zone->SetVisibility(Drill.IsWinding());
	if (ZoneLight != nullptr)
	{
		ZoneLight->SetVisibility(Drill.IsWinding());
		ZoneLight->SetWorldLocationAndRotation(DrillFeet + FVector(0.0, 0.0, 400.0), FRotator(-90.f, 0.f, 0.f));
		ZoneLight->SetLightColor(BSTutorialStageDetail::Srgb(ZoneTint), false);
		ZoneLight->SetIntensity(BSTutorialStageDetail::CdPerEnergy * (4.f + 10.f * Drill.Ratio()));
	}
	if (ZoneInk != nullptr && Drill.IsWinding())
	{
		ZoneInk->SetScalarParameterValue(TEXT("Progress"), Drill.Ratio());
	}
}

void ABSTutorialStage::Strike()
{
	const FVector At = DrillFeet;
	const float RadiusCm = Config.ZoneRadius * 100.f;
	const FLinearColor Tint = BSTutorialStageDetail::Srgb(ZoneTint);
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(At, 0.6f, [&At, &Tint, RadiusCm](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			FBSVfxZoneKind Red = Cfg.Fire;
			Red.Color = Tint;
			Red.Hot = BSTutorialStageDetail::Srgb(255, 150, 120);
			BSVfxRecipes::ZoneStrike(Sim, Cfg, Red, At, RadiusCm);
		});
	}
	PlayAt(TEXT("imp_faucheur_masse"), At);
	const FVector Feet = HeroFeet();
	const bool bDodged = BSTutorial::Dodged(FVector2D(At.X, At.Y) * 0.01, FVector2D(Feet.X, Feet.Y) * 0.01, Config.ZoneRadius);
	if (UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>()) { Shaker->AddShake(bDodged ? 0.16f : 0.38f); }
	if (bDodged)
	{
		Record(TEXT("telegraph_dodged"));
		return;
	}
	const float ViewYaw = Player.IsValid() ? static_cast<float>(Player->GetControlRotation().Yaw) : 0.f;
	Overlay->NoteHit(static_cast<float>(FRotator::NormalizeAxis((At - Feet).Rotation().Yaw - ViewYaw)));
	if (FVector::Dist2D(At, Feet) < 60.0) { Overlay->Danger.NoteHurtAround(); } // au cœur de la zone, le coup n'a pas de côté
	PlayCueAt(TEXT("hero.hurt"), Feet, Overlay->Hero.Id);
	if (UBSMatchHeroRig* Rig = HeroRig()) { Rig->RumbleBy(0.45f); }
}

// --- Écran ---------------------------------------------------------------------------------------------------------

bool ABSTutorialStage::Project(const FVector& World, FBSMenuPoint& Out) const
{
	const ABSTrainingController* PC = Player.Get();
	if (PC == nullptr)
	{
		return false;
	}
	int32 ViewW = 0;
	int32 ViewH = 0;
	PC->GetViewportSize(ViewW, ViewH);
	const double ToBase = ViewH > 0 ? 1080.0 / static_cast<double>(ViewH) : 1.0;
	FVector2D Pixels = FVector2D::ZeroVector;
	if (PC->ProjectWorldLocationToScreen(World, Pixels, true))
	{
		Out = FBSMenuPoint{static_cast<float>(Pixels.X * ToBase), static_cast<float>(Pixels.Y * ToBase)};
		return true;
	}
	// Derrière la caméra : le point ne dit plus que le côté vers lequel se tourner
	const FRotator View(0.f, PC->GetControlRotation().Yaw, 0.f);
	const FVector Side = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
	const bool bRight = FVector::DotProduct(World - HeroFeet(), Side) >= 0.0;
	Out = FBSMenuPoint{bRight ? static_cast<float>(ViewW * ToBase) : 0.f, 540.f};
	return false;
}

void ABSTutorialStage::ReadScreen()
{
	const ABSTrainingController* PC = Player.Get();
	const ABSMenuHubActor* Place = Hub.Get();
	if (PC == nullptr || Place == nullptr)
	{
		return;
	}
	ReadHero(*Overlay);
	const FVector2D At = Place->WorldToPlan(HeroFeet());
	NearStation = PC->IsScreenOpen() ? -1 : BSMenuHub::Nearest(Stations, static_cast<float>(At.X), static_cast<float>(At.Y));
	Overlay->Labels.Reset();
	for (int32 I = 0; I < Stations.Num(); ++I)
	{
		const FBSMenuStation& S = Stations[I];
		const FVector2D Plan(S.X, S.Z);
		FBSMenuHubLabel Label;
		Label.Text = PC->GetCatalog().T(FString(TEXT("tuto.station.")) + S.Id); // la langue peut changer pendant la leçon
		Label.Tint = S.Color;
		Label.bInside = I == NearStation;
		Label.Distance = static_cast<float>(FVector2D::Distance(At, Plan));
		Label.bInFront = Project(PointAt(Plan, S.Id == TEXT("cards") ? 2.5f : BSMenuHub::LabelHeight), Label.Anchor);
		Overlay->Labels.Add(Label);
	}
	for (FTarget& Target : Targets)
	{
		Target.Meter.Tick(Overlay->Time);
		if (Overlay->Time - Target.LastAt > BSTutorialStageDetail::MeterShownS)
		{
			continue; // un mannequin au repos se passe de nom : l'écran reste dégagé
		}
		FBSMenuHubLabel Label;
		Label.Text = BS_TR("Mannequin");
		Label.Sub = FString::FromInt(Target.Meter.GetLast());
		if (!Target.Meter.GetLastMove().IsEmpty()) { Label.Sub += TEXT("  ·  ") + BSLangue::Tr(Target.Meter.GetLastMove()); }
		Label.Sub += FString(TEXT("  ·  ")) + BS_SAY("%d dégâts/s", FMath::RoundToInt(Target.Meter.Dps(Overlay->Time)));
		Label.Distance = static_cast<float>(FVector2D::Distance(At, Target.At));
		Label.bInFront = Project(PointAt(Target.At, BSMenuHub::DummyLabelHeight), Label.Anchor);
		Overlay->Labels.Add(Label);
	}
	PlaceGuide();
}

void ABSTutorialStage::PlaceGuide()
{
	FBSTutorialGuide& Guide = Overlay->Guide;
	Guide = FBSTutorialGuide();
	const FBSTutorialGoal* Goal = Model.Current();
	const ABSMenuHubActor* Place = Hub.Get();
	if (Goal == nullptr || Place == nullptr || Overlay->IsFlashing())
	{
		return;
	}
	const FVector2D At = Place->WorldToPlan(HeroFeet());
	FVector2D To = FVector2D::ZeroVector;
	float UpM = 1.5f;
	if (Goal->Id == TEXT("card")) { To = Config.Cards; UpM = 1.75f; }
	else if (Goal->Id == TEXT("rift")) { To = Config.Rift; }
	else if ((Goal->Id == TEXT("hit") || Goal->Id == TEXT("combo")) && Targets.Num() > 0)
	{
		double Best = TNumericLimits<double>::Max();
		for (const FTarget& Target : Targets)
		{
			const double D = FVector2D::Distance(At, Target.At);
			if (D < Best)
			{
				Best = D;
				To = Target.At;
			}
		}
	}
	else
	{
		return;
	}
	Guide.Distance = static_cast<float>(FVector2D::Distance(At, To));
	// Sur place, le repère n'apprend plus rien : le nom de la station et sa touche prennent le relais
	Guide.bOn = Guide.Distance > BSMenuHub::Radius + 0.3f;
	Guide.bInFront = Project(PointAt(To, UpM), Guide.Anchor);
}

void ABSTutorialStage::OnInteract()
{
	ABSTrainingController* PC = Player.Get();
	if (PC == nullptr || PC->IsBusy() || !Stations.IsValidIndex(NearStation))
	{
		return;
	}
	const FBSMenuCatalog& Catalog = PC->GetCatalog();
	const FString HeroId = Overlay->Hero.Id;
	const FString& Id = Stations[NearStation].Id;
	if (Id == TEXT("wardrobe"))
	{
		PC->ShowScreen(MakeShared<FBSTutorialWardrobe>(Catalog, HeroId), EBSTrainingHold::Hero);
	}
	else if (Id == TEXT("forge"))
	{
		// L'écran traduit ces clés et y met la touche d'interaction du moment
		PC->ShowScreen(MakeShared<FBSTutorialInfo>(Catalog, FBSTutorialInfo::ETopic::Forge, Config.ForgeLines, HeroId), EBSTrainingHold::Hero);
	}
	else if (Id == TEXT("cards"))
	{
		PC->ShowScreen(MakeShared<FBSTutorialCards>(Catalog, Config.CardLines, Samples, PC->GetSettings().bOfferReserve), EBSTrainingHold::Hero);
	}
	else if (Id == TEXT("rift"))
	{
		PlayAt(TEXT("rift_open"), PointAt(Config.Rift, 1.2f));
		PC->ShowScreen(MakeShared<FBSTutorialInfo>(Catalog, FBSTutorialInfo::ETopic::Rift, Config.RiftLines, HeroId), EBSTrainingHold::Hero);
		bRiftPanel = true;
	}
}

void ABSTutorialStage::OnScreenEvent(const FBSMenuEvent& Event)
{
	ABSTrainingController* PC = Player.Get();
	if (PC == nullptr)
	{
		return;
	}
	if (Event.Id == TEXT("close"))
	{
		PC->CloseScreen();
		if (bRiftPanel)
		{
			bRiftPanel = false;
			Record(TEXT("rift_opened"));
		}
		if (bCardTaken)
		{
			bCardTaken = false;
			Record(TEXT("card_picked"));
		}
	}
	else if (Event.Id == TEXT("card"))
	{
		for (int32 I = 0; I < Cards.Num(); ++I)
		{
			if (Cards[I].Id == Event.Arg)
			{
				TakenCard = I;
				TakenAge = 0.f;
			}
		}
		bCardTaken = true; // l'envol se voit tout de suite, l'étape se valide panneau fermé
	}
	else if (Event.Id == TEXT("home"))
	{
		PC->GoHome();
	}
	else if (Event.Id == TEXT("wardrobe"))
	{
		PC->ShowScreen(MakeShared<FBSTutorialWardrobe>(PC->GetCatalog(), Overlay->Hero.Id), EBSTrainingHold::Hero);
	}
	else if (Event.Id == TEXT("hero"))
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, ABSTutorialGameMode::Address(Event.Arg));
	}
}

// --- Boucle --------------------------------------------------------------------------------------------------------

void ABSTutorialStage::TickDecor(float Dt)
{
	using namespace BSTutorialStageDetail;
	const bool bCalm = Overlay->Env.bReduceMotion;
	if (TakenCard >= 0)
	{
		TakenAge += Dt;
		if (TakenAge > CardLeaveS + CardBackS) { TakenCard = -1; }
	}
	for (int32 I = 0; I < Cards.Num(); ++I)
	{
		USceneComponent* Pivot = Cards[I].Pivot.Get();
		if (Pivot == nullptr) { continue; }
		// Dix centimètres en 1,4 s, chaque carte un peu après l'autre
		const double Float = bCalm ? 5.0 : 5.0 - 5.0 * FMath::Cos(UE_DOUBLE_PI * static_cast<double>(Clock) / 1.4 - 0.7 * static_cast<double>(I));
		double Rise = 0.0;
		float Size = 1.f;
		if (I == TakenCard)
		{
			const float Out = FMath::Clamp(TakenAge / CardLeaveS, 0.f, 1.f);
			const float Back = FMath::Clamp((TakenAge - CardLeaveS - CardBackS * 0.6f) / (CardBackS * 0.4f), 0.f, 1.f);
			Rise = TakenAge < CardLeaveS ? 45.0 * static_cast<double>(Out * Out) : 0.0;
			Size = TakenAge < CardLeaveS ? 1.f - Out * Out : FMath::InterpEaseOut(0.f, 1.f, Back, 3.f);
		}
		Pivot->SetRelativeLocation(Cards[I].Rest + FVector(0.0, 0.0, Float + Rise));
		Pivot->SetRelativeScale3D(FVector(FMath::Max(Size, 0.001f)));
	}
	for (const FGlowLamp& Entry : Lamps)
	{
		UPointLightComponent* Lamp = Entry.Lamp.Get();
		if (Lamp == nullptr) { continue; }
		// Feu : deux sinus sans rapport simple ; ailleurs, une respiration lente
		const float K = Entry.bFire ? 1.f + 0.08f * FMath::Sin(Clock * 7.3f + Entry.Phase) + 0.05f * FMath::Sin(Clock * 12.9f + Entry.Phase * 2.1f)
			: 1.f + 0.1f * FMath::Sin(Clock * 1.6f + Entry.Phase);
		Lamp->SetIntensity(Entry.Candela * (bCalm ? 1.f : K));
	}
}

void ABSTutorialStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Overlay.IsValid())
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Clock += Dt;
	WatchHero(Dt);
	StepDrill(Dt);
	TickDecor(Dt);
	ReadScreen();
	ABSTrainingController* PC = Player.Get();
	if (!bEndShown && PC != nullptr && !PC->IsBusy() && Overlay->IsBannerOver())
	{
		bEndShown = true;
		PC->ShowScreen(MakeShared<FBSTutorialEnd>(PC->GetCatalog(), Model, Overlay->Hero.Id, ZoneTint), EBSTrainingHold::Hero);
	}
}

// --- Mode de jeu ---------------------------------------------------------------------------------------------------

ABSTutorialGameMode::ABSTutorialGameMode()
{
	DefaultPawnClass = ABSTrainingSevere::StaticClass();
	PlayerControllerClass = ABSTrainingController::StaticClass();
	HUDClass = AHUD::StaticClass();
}

FString ABSTutorialGameMode::Address(const FString& Hero)
{
	return FString(TEXT("game=/Script/BestSlayer.BSTutorialGameMode")) + (Hero.IsEmpty() ? FString() : FString(TEXT("?BSHero=")) + Hero);
}

void ABSTutorialGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	FString Wanted = UGameplayStatics::ParseOption(Options, TEXT("BSHero"));
	if (Wanted.IsEmpty()) { FParse::Value(FCommandLine::Get(), TEXT("BSHero="), Wanted); }
	const FString Known = BSMatchPlay::HeroIdOf(Wanted);
	if (!Known.IsEmpty()) { HeroId = Known; }
	else if (!Wanted.IsEmpty()) { UE_LOG(LogBestSlayer, Warning, TEXT("Tutoriel : héros « %s » inconnu, Sévère à la place"), *Wanted); }
}

UClass* ABSTutorialGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	UClass* Class = BSTrainingHeroes::ClassFor(HeroId);
	return Class != nullptr ? Class : Super::GetDefaultPawnClassForController_Implementation(InController);
}

ABSMenuHubActor* ABSTutorialGameMode::EnsureHub()
{
	if (HubActor == nullptr && GetWorld() != nullptr)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HubActor = GetWorld()->SpawnActor<ABSMenuHubActor>(ABSMenuHubActor::StaticClass(), FTransform(BSTutorialStageDetail::HubOrigin()), Params);
	}
	return HubActor;
}

void ABSTutorialGameMode::RestartPlayer(AController* NewPlayer)
{
	const ABSMenuHubActor* Place = EnsureHub();
	if (Place == nullptr)
	{
		Super::RestartPlayer(NewPlayer);
		return;
	}
	// Chaque héros a sa taille : ses pieds au sol, pas son centre à la hauteur d'un autre
	FTransform Start = Place->GetHeroStart();
	const UClass* Class = BSTrainingHeroes::ClassFor(HeroId);
	if (const ACharacter* Default = Class != nullptr ? Cast<ACharacter>(Class->GetDefaultObject()) : nullptr)
	{
		FVector At = Start.GetLocation();
		At.Z = Place->GetActorLocation().Z + Default->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 5.0;
		Start.SetLocation(At);
	}
	RestartPlayerAtTransform(NewPlayer, Start);
}

void ABSTutorialGameMode::StartPlay()
{
	ABSMenuHubActor* Place = EnsureHub();
	Super::StartPlay();
	UWorld* World = GetWorld();
	ABSTrainingController* PC = World != nullptr ? Cast<ABSTrainingController>(World->GetFirstPlayerController()) : nullptr;
	if (Place == nullptr || PC == nullptr || PC->GetPawn() == nullptr)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Tutoriel : pas de héros, rien n'est posé"));
		return;
	}
	if (const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(PC->GetPawn()))
	{
		PC->SetControlRotation(FRotator(Rig->GetStartPitchDeg(), Place->GetHeroStart().Rotator().Yaw, 0.f));
	}
	World->SpawnActor<ABSCombatFx>(ABSCombatFx::StaticClass(), FTransform::Identity);
	World->SpawnActor<ABSMatchFx>(ABSMatchFx::StaticClass(), FTransform::Identity);
	ABSVfxWorld::Ensure(*World);
	ABSTutorialStage* Lesson = World->SpawnActor<ABSTutorialStage>(ABSTutorialStage::StaticClass(), FTransform(Place->GetActorLocation()));
	if (Lesson == nullptr)
	{
		return;
	}
	Lesson->SetHub(Place);
	if (!Lesson->Begin(*PC))
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Tutoriel : données illisibles, voir les erreurs au-dessus"));
		Lesson->Destroy();
		UBSMenuSubsystem::WantHome();
		UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World, true)), true, BSMenuTravel::WaitingOptions());
	}
}
