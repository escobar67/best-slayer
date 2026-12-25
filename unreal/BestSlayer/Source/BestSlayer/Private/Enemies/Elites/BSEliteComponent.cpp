#include "Enemies/Elites/BSEliteComponent.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/BSAssetPaths.h"
#include "Data/BSGameDataTypes.h"
#include "Data/BSGamePaths.h"
#include "Audio/BSAudioSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/Elites/BSEliteEcho.h"
#include "Enemies/Elites/BSEliteTrophy.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Internationalization/Text.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Progression/BSGameRng.h"
#include "Vfx/BSVfxWorld.h"
#include "Core/BSLangue.h"

namespace BSEliteBonds
{
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B) { return FLinearColor::FromSRGBColor(FColor(R, G, B)); }
	/** Aucune de ces teintes n'est une couleur de danger : turquoise terni, chair, laine. */
	FLinearColor Swap() { return Srgb(94, 206, 190); }
	FLinearColor Leech() { return Srgb(232, 158, 170); }
	FLinearColor Brace() { return Srgb(196, 204, 176); }
	/** Violet de la Faille : l'entaille du Rémanent est un danger. */
	FLinearColor Echo() { return Srgb(176, 98, 255); }
	/** Galvanisants vivants, tous mondes confondus : lue à chaque coup, elle évite de parcourir toute la foule. */
	TArray<TWeakObjectPtr<UBSEliteComponent>>& Bracers()
	{
		static TArray<TWeakObjectPtr<UBSEliteComponent>> List;
		return List;
	}
	FName Key(const UActorComponent& Of) { return FName(*FString::Printf(TEXT("EliteBonds_%u"), Of.GetUniqueID())); }
}

void UBSEliteDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FBSFlatJson Enemies;
	TArray<FString> Errors;
	bReady = BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), Enemies, Errors) && FBSEliteTables::Build(Enemies, Tables, Errors);
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/trophees_elite.json")), Trophies, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Élites : %s"), *Error);
	}
}

const FBSEliteTables* UBSEliteDataSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	const UBSEliteDataSubsystem* Found = Game ? Game->GetSubsystem<UBSEliteDataSubsystem>() : nullptr;
	return Found && Found->IsReady() ? &Found->GetTables() : nullptr;
}

UBSEliteComponent::UBSEliteComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // allumé avec l'étiquette
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UBSEliteComponent::Promote(FName TypeId, int32 AISeed, FBSEnemyData& Data, FBSEnemyAIData& AI, float& Health, float& MaxHealth, float& SpeedCm)
{
	ACharacter* Body = Cast<ACharacter>(GetOwner());
	const FBSEliteTables* Found = UBSEliteDataSubsystem::Find(this);
	if (!Body || !Found || bPromoted)
	{
		return false;
	}
	Tables = *Found;
	Mods = Tables.ModsOf(TypeId.ToString());
	// Les vagues donnent toujours un affixe ; sinon (entraînement, tests) il vient de la graine de cet ennemi
	FBSGameRng Fallback(static_cast<uint64>(AISeed));
	Worn = BSEliteRules::ResolveAffixes(Affix, Affix2, Tables.Affixes, &Fallback, TypeId.ToString());
	Affix = Worn.First;
	Affix2 = Worn.Second;

	FBSEliteBody Base;
	Base.Health = MaxHealth;
	Base.Damage = Data.Damage;
	Base.KnockbackResist = Data.KnockbackResist;
	Base.Armor = Data.Armor;
	Base.Speed = SpeedCm;
	const FBSEliteBody Raised = BSEliteRules::ApplyBody(Base, Mods, Worn, Tables);
	MaxHealth = Health = static_cast<float>(Raised.Health);
	Data.Damage = static_cast<float>(Raised.Damage);
	Data.KnockbackResist = static_cast<float>(Raised.KnockbackResist);
	Data.Armor = static_cast<float>(Raised.Armor);
	SpeedCm = static_cast<float>(Raised.Speed);
	AI.SeparationDistance *= static_cast<float>(Tables.Scale);
	AI.Targeting = AI.EliteTargeting; // relu par l'ennemi à chaque choix de cible
	bPromoted = true;
	if (Worn.Has(BSEliteRules::Bracing))
	{
		BSEliteBonds::Bracers().Add(this);
	}

	// Tout le corps grandit (capsule, modèle, membres attachés) ; les pieds restent au sol
	const float Scale = static_cast<float>(Tables.Scale);
	const float HalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Body->SetActorScale3D(Body->GetActorScale3D() * Scale);
	Body->AddActorWorldOffset(FVector(0.f, 0.f, HalfHeight * (Scale - 1.f)), false, nullptr, ETeleportType::TeleportPhysics);
	// Au-dessus de tout le modèle : les ailes relevées du Volant ne cachent plus son nom
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Body);
	HeadCm = FMath::Max(2.f * HalfHeight, Enemy ? Enemy->GetModelTopCm() : 0.f) * Scale;
	BuildLabel();
	return true;
}

void UBSEliteComponent::BuildLabel()
{
	if (Worn.First.IsEmpty())
	{
		return;
	}
	LabelText = BSLangue::Tr(Tables.Affixes.LabelOf(Worn.First));
	if (!Worn.Second.IsEmpty())
	{
		LabelText += TEXT(" · ");
		LabelText += BSLangue::Tr(Tables.Affixes.LabelOf(Worn.Second));
	}
	if (bNemesis) { LabelText = BS_TR("Ton tueur") + FString(TEXT(" · ")) + LabelText; }
	LabelText = FText::FromString(LabelText).ToUpper().ToString(); // majuscules accentuées comprises

	LabelComponent = NewObject<UTextRenderComponent>(GetOwner(), TEXT("EliteLabel"));
	LabelComponent->SetupAttachment(GetOwner()->GetRootComponent());
	LabelComponent->SetUsingAbsoluteScale(true);
	LabelComponent->SetUsingAbsoluteRotation(true);
	LabelComponent->SetHorizontalAlignment(EHTA_Center);
	LabelComponent->SetVerticalAlignment(EVRTA_TextCenter);
	LabelComponent->SetWorldSize(LabelSizeCm);
	// Texte non éclairé, lisible dans une arène sombre (Label3D de Godot) ; sans ce matériau du moteur, celui par défaut
	if (UMaterialInterface* Unlit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		LabelComponent->SetTextMaterial(Unlit);
	}
	else
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Élites : matériau UnlitText introuvable, étiquette éclairée par la scène"));
	}
	LabelComponent->SetTextRenderColor(GetAffixColor().ToFColorSRGB());
	LabelComponent->SetText(FText::FromString(LabelText));
	LabelComponent->SetCastShadow(false);
	LabelComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LabelComponent->RegisterComponent();
	PlaceLabel(0.0);
	SetComponentTickEnabled(true);
}

void UBSEliteComponent::PlaceLabel(double TrophyTopCm)
{
	const ACharacter* Body = Cast<ACharacter>(GetOwner());
	if (!LabelComponent || !Body) { return; }
	LabelAtCm = static_cast<float>(BSEliteStack::LabelCm(HeadCm, TrophyTopCm, LabelLiftCm));
	LabelComponent->SetWorldLocation(Body->GetActorLocation() + FVector(0.f, 0.f, LabelAtCm - Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
}

double UBSEliteComponent::GetCardFromCm() const
{
	return BSEliteStack::CardFromCm(HeadCm, LabelAtCm, LabelLiftCm);
}

void UBSEliteComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	if (Self && Self->HasLeft())
	{
		SetLabelShown(false); // il a cédé l'arène au boss : son nom ne flotte pas au-dessus d'un corps qui se défait
		return;
	}
	if (!bTrophySought)
	{
		PlantTrophy();
	}
	if (!bBondsShown && (Worn.Has(BSEliteRules::Swapping) || Worn.Has(BSEliteRules::Leeching) || Worn.Has(BSEliteRules::Bracing)))
	{
		if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
		{
			bBondsShown = true;
			Vfx->SetOverlay(BSEliteBonds::Key(*this), [WeakThis = TWeakObjectPtr<UBSEliteComponent>(this), EnergyRef = Vfx->GetEnergyRef()](const FVector& Camera, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
			{
				if (const UBSEliteComponent* Elite = WeakThis.Get())
				{
					Elite->DrawBonds(Camera, EnergyRef, Glow);
				}
			});
		}
	}
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (LabelComponent && Player && Player->PlayerCameraManager)
	{
		// Toujours lisible : le texte fait face à la caméra
		const FRotator View = Player->PlayerCameraManager->GetCameraRotation();
		LabelComponent->SetWorldRotation(FRotator(-View.Pitch, View.Yaw + 180.f, 0.f));
	}
}

const FName UBSEliteComponent::TrophyTag(TEXT("TropheesElite"));

void UBSEliteComponent::PlantTrophy()
{
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(GetOwner());
	USkeletalMeshComponent* Body = Enemy ? Enemy->GetMesh() : nullptr;
	const USkeletalMesh* Model = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	const UGameInstance* Game = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UBSEliteDataSubsystem* Shared = Game ? Game->GetSubsystem<UBSEliteDataSubsystem>() : nullptr;
	if (!Model || !Shared || GetNetMode() == NM_DedicatedServer)
	{
		return; // le modèle peut arriver après la promotion
	}
	bTrophySought = true;
	// Les grands modèles dépassent leur capsule (coiffe du Soigneur, compas de l'Arpenteur) : leur nom passe au-dessus d'eux
	HeadCm = FMath::Max(HeadCm, static_cast<float>(Model->GetImportedBounds().GetBox().Max.Z * Body->GetRelativeScale3D().Z) * GetBodyScale());
	PlaceLabel(0.0);
	FBSEliteTrophy Spot;
	if (!Spot.Load(Shared->GetTrophies(), Enemy->EnemyId.ToString()))
	{
		return;
	}
	UStaticMesh* Arms = LoadObject<UStaticMesh>(nullptr, *BSAssetPaths::PropMesh(Spot.Mesh), nullptr, LOAD_NoWarn | LOAD_Quiet);
	const FReferenceSkeleton& Rest = Model->GetRefSkeleton();
	int32 Bone = Body->GetBoneIndex(FName(*Spot.Bone));
	if (Bone == INDEX_NONE)
	{
		Bone = Body->GetBoneIndex(FName(*Spot.Bone.Replace(TEXT("mixamorig:"), TEXT("mixamorig_"))));
	}
	if (!Arms || Bone == INDEX_NONE)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Élites : trophées non posés sur %s (modèle importé : %s, os %s)"), *Enemy->EnemyId.ToString(), Arms ? TEXT("oui") : TEXT("non"), *Spot.Bone);
		return;
	}
	FTransform Joint = Rest.GetRefBonePose()[Bone];
	for (int32 Up = Rest.GetParentIndex(Bone); Up >= 0; Up = Rest.GetParentIndex(Up))
	{
		Joint = Joint * Rest.GetRefBonePose()[Up];
	}
	const double BodyScale = Body->GetRelativeScale3D().Z;
	const FTransform AtRest(FQuat::FindBetweenNormals(FVector(0, 0, 1), Spot.Up()), Spot.InBody(BodyScale), FVector(static_cast<double>(Spot.Size) / FMath::Max(BodyScale, 1.0e-3)));

	UStaticMeshComponent* Trophy = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("EliteTrophy"));
	Trophy->SetStaticMesh(Arms);
	Trophy->SetupAttachment(Body, Body->GetBoneName(Bone));
	Trophy->SetRelativeTransform(AtRest.GetRelativeTransform(Joint));
	Trophy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trophy->SetReceivesDecals(false);
	Trophy->SetLightingChannels(Body->LightingChannels.bChannel0, Body->LightingChannels.bChannel1, Body->LightingChannels.bChannel2); // un corps sombre a sa lampe : ses trophées aussi
	Trophy->ComponentTags.Add(TrophyTag);
	Trophy->RegisterComponent();
	const TArray<FName> Slots = Trophy->GetMaterialSlotNames();
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		if (!Slots[I].ToString().Contains(TEXT("lueur")))
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Groove = UMaterialInstanceDynamic::Create(Trophy->GetMaterial(I), Trophy))
		{
			Groove->SetVectorParameterValue(TEXT("EmissiveFactor"), GetAffixColor());
			Groove->SetScalarParameterValue(TEXT("Glow"), Spot.Glow);
			Trophy->SetMaterial(I, Groove);
		}
	}
	Trophy->SetVisibility(Body->IsVisible());
	PlaceLabel(Spot.TopCm(Arms->GetBounds().GetBox().Max.Z, static_cast<double>(GetBodyScale())));
}

void UBSEliteComponent::SetLabelShown(bool bShown)
{
	if (LabelComponent)
	{
		LabelComponent->SetVisibility(bShown);
	}
}

FLinearColor UBSEliteComponent::GetAffixColor() const
{
	// enemy_base.gd > _affix_color (sRGB) : la couleur du premier affixe
	if (Worn.First == BSEliteRules::Fast) { return FLinearColor::FromSRGBColor(FColor(255, 255, 153)); }
	if (Worn.First == BSEliteRules::Armored) { return FLinearColor::FromSRGBColor(FColor(191, 204, 230)); }
	if (Worn.First == BSEliteRules::Burning) { return FLinearColor::FromSRGBColor(FColor(255, 140, 38)); }
	if (Worn.First == BSEliteRules::Unstable) { return FLinearColor::FromSRGBColor(FColor(89, 179, 255)); }
	if (Worn.First == BSEliteRules::Swapping) { return BSEliteBonds::Swap(); }
	if (Worn.First == BSEliteRules::Echoing) { return BSEliteBonds::Echo(); }
	if (Worn.First == BSEliteRules::Leeching) { return BSEliteBonds::Leech(); }
	if (Worn.First == BSEliteRules::Bracing) { return BSEliteBonds::Brace(); }
	return FLinearColor::White;
}

void UBSEliteComponent::LookAround(TArray<BSEliteRules::FNear>& OutNear, TArray<ABSEnemyBase*>& OutActors, bool bSwap) const
{
	const ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	if (!Self || !GetWorld())
	{
		return;
	}
	// Tenir un bout du Fil de perle cloue sur place : l'échange déplacerait d'un coup un fil qui brûle
	TArray<const ABSEnemyBase*> Tied;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); bSwap && It; ++It)
	{
		if (const ABSEnemyBase* End = It->GetWireAlly()) { Tied.Add(End); }
	}
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Other = *It;
		if (Other == Self)
		{
			continue;
		}
		const EBSEnemyPhase Now = Other->GetPhase();
		BSEliteRules::FNear Near;
		Near.DistM = FVector::Dist2D(Other->GetActorLocation(), Self->GetActorLocation()) / BSUnits::CmPerMeter;
		Near.bFit = !Other->IsDead() && !Other->IsInvulnerableNow() && !Other->IsElite() && !Other->ActorHasTag(TEXT("Boss"));
		if (bSwap)
		{
			// Une attaque annoncée ne se déplace pas : il ne prend que la place de qui marche ou récupère, du même étage que lui
			Near.bFit = Near.bFit && Other->IsFlying() == Self->IsFlying() && (Now == EBSEnemyPhase::Move || Now == EBSEnemyPhase::Recover)
				&& FMath::Abs(Other->GetFeet().Z - Self->GetFeet().Z) < 150.0 && !Tied.Contains(Other) && !Tied.Contains(Self);
		}
		OutNear.Add(Near);
		OutActors.Add(Other);
	}
}

float UBSEliteComponent::PassOn(float Damage, AActor* Source)
{
	if (!bPromoted || !Worn.Has(BSEliteRules::Leeching) || Damage <= 0.f)
	{
		return Damage;
	}
	TArray<BSEliteRules::FNear> Around;
	TArray<ABSEnemyBase*> Actors;
	LookAround(Around, Actors, false);
	const int32 Host = BSEliteRules::Nearest(Around, Tables.Affixes.LeechRange);
	if (Host == INDEX_NONE)
	{
		return Damage; // isolé, il prend tout
	}
	const float Given = Damage * static_cast<float>(Tables.Affixes.LeechShare);
	Actors[Host]->ApplyResolvedHit(Given, 0.f, GetOwner()->GetActorLocation(), true, Source);
	return Damage - Given;
}

ABSEnemyBase* UBSEliteComponent::SwapPartner(const ABSEnemyBase& Self) const
{
	TArray<BSEliteRules::FNear> Around;
	TArray<ABSEnemyBase*> Actors;
	LookAround(Around, Actors, true);
	const int32 Pick = BSEliteRules::FarthestWithRoom(Around, Tables.Affixes.SwapRange, [&](int32 I)
	{
		return Self.HasRoomAt(Actors[I]->GetFeet()) && Actors[I]->HasRoomAt(Self.GetFeet());
	});
	return Pick == INDEX_NONE ? nullptr : Actors[Pick];
}

void UBSEliteComponent::NotifyStruck(float Now)
{
	ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	if (!bPromoted || !Self || !Worn.Has(BSEliteRules::Swapping) || !SwapCount.Hit(Tables.Affixes, static_cast<double>(Now)))
	{
		return;
	}
	const EBSEnemyPhase Phase = Self->GetPhase();
	ABSEnemyBase* Other = SwapPartner(*Self);
	// Une attaque lancée ou un étourdissement le clouent : le rompre, c'est lui fermer la porte
	if (!Other || (Phase != EBSEnemyPhase::Move && Phase != EBSEnemyPhase::Recover))
	{
		SwapCount.Refund();
		return;
	}
	const FVector Mine = Self->GetFeet(), Theirs = Other->GetFeet();
	Self->JumpTo(Theirs);
	Other->JumpTo(Mine);
	ShowSwap(*Self, Mine, Theirs);
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::Swap;
	Cue.Enemy = Self;
	Cue.Other = Other;
	Cue.At = Mine;
	Cue.Dir = Theirs - Mine;
	BSEnemyCues::OnCue().Broadcast(Cue);
}

void UBSEliteComponent::ShowSwap(const AActor& Elite, const FVector& FromFeet, const FVector& ToFeet)
{
	const FVector Lift(0.0, 0.0, BSEnemyFx::BondLiftCm);
	const FVector A = FromFeet + Lift, B = ToFeet + Lift;
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Elite))
	{
		Vfx->Play(A, 1.f, [&A, &B](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::SwapBurst(Sim, Cfg, A, B, BSEliteBonds::Swap()); });
	}
	UBSAudioSubsystem::Cue(&Elite, TEXT("elite.swap"), A);
	UBSAudioSubsystem::Cue(&Elite, TEXT("elite.swap"), B);
}

bool UBSEliteComponent::IsHardened(const ABSEnemyBase& Enemy)
{
	for (const TWeakObjectPtr<UBSEliteComponent>& Weak : BSEliteBonds::Bracers())
	{
		const UBSEliteComponent* Elite = Weak.Get();
		const ABSEnemyBase* Post = Elite ? Cast<ABSEnemyBase>(Elite->GetOwner()) : nullptr;
		if (Post && Post != &Enemy && !Post->IsDead() && Post->GetWorld() == Enemy.GetWorld()
			&& FVector::Dist2D(Post->GetActorLocation(), Enemy.GetActorLocation()) <= Elite->Tables.Affixes.BraceRange * BSUnits::CmPerMeter)
		{
			return true;
		}
	}
	return false;
}

void UBSEliteComponent::DrawBonds(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow) const
{
	const ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	if (!Self || Self->IsDead() || Self->IsInvulnerableNow())
	{
		return;
	}
	const BSEnemyFx::FView View{Camera, static_cast<float>(GetWorld()->GetTimeSeconds()), EnergyRef};
	const FVector Lift(0.0, 0.0, BSEnemyFx::BondLiftCm), From = Self->GetFeet() + Lift;
	TArray<BSEliteRules::FNear> Around;
	TArray<ABSEnemyBase*> Actors;
	LookAround(Around, Actors, false);
	if (Worn.Has(BSEliteRules::Leeching))
	{
		const int32 Host = BSEliteRules::Nearest(Around, Tables.Affixes.LeechRange);
		if (Host != INDEX_NONE) { BSEnemyFx::Bond(Glow, From, Actors[Host]->GetFeet() + Lift, BSEnemyFx::EBond::Leech, View, BSEliteBonds::Leech()); }
	}
	if (Worn.Has(BSEliteRules::Bracing))
	{
		int32 Shown = 0;
		for (int32 I = 0; I < Actors.Num() && Shown < 8; ++I)
		{
			if (!Actors[I]->IsDead() && !Actors[I]->IsInvulnerableNow() && Around[I].DistM <= Tables.Affixes.BraceRange)
			{
				BSEnemyFx::Bond(Glow, From, Actors[I]->GetFeet() + Lift, BSEnemyFx::EBond::Brace, View, BSEliteBonds::Brace());
				++Shown;
			}
		}
	}
	if (Worn.Has(BSEliteRules::Swapping))
	{
		// Le lien montre l'allié avec qui il échangera vraiment : même choix, place des deux corps comprise
		const ABSEnemyBase* Partner = SwapPartner(*Self);
		if (Partner) { BSEnemyFx::Bond(Glow, From, Partner->GetFeet() + Lift, BSEnemyFx::EBond::Swap, View, BSEliteBonds::Swap()); }
	}
}

void UBSEliteComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	BSEliteBonds::Bracers().RemoveAll([this](const TWeakObjectPtr<UBSEliteComponent>& Weak) { return !Weak.IsValid() || Weak.Get() == this; });
	ABSVfxWorld* Vfx = bBondsShown ? ABSVfxWorld::Find(this) : nullptr;
	if (Vfx)
	{
		Vfx->SetOverlay(BSEliteBonds::Key(*this), nullptr);
	}
	Super::EndPlay(EndPlayReason);
}

void UBSEliteComponent::LeaveEcho(const FVector& At, float WaveDamageScale)
{
	const ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	const FVector Dir = Self ? Self->GetActorForwardVector().GetSafeNormal2D() : FVector::ZeroVector;
	if (Dir.IsNearlyZero())
	{
		return;
	}
	const FBSEliteAffixes& A = Tables.Affixes;
	FBSEliteEchoSpec Spec;
	Spec.Zone = BSEliteRules::EchoZone(A, At, Self->GetGroundPoint().Z, Dir);
	Spec.WarnS = static_cast<float>(A.EchoDelay);
	Spec.Damage = static_cast<float>(A.EchoDamage) * WaveDamageScale;
	Spec.KnockbackMS = static_cast<float>(A.EchoKnockback);
	Spec.DamageType = FName(*A.EchoDamageType);
	ABSEliteEcho::Leave(GetWorld(), Spec, GetOwner());
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::Echo;
	Cue.Enemy = Cast<ABSEnemyBase>(GetOwner());
	Cue.At = Spec.Zone.Origin;
	Cue.Dir = Dir;
	Cue.LengthCm = Spec.Zone.FarCm;
	Cue.WidthCm = Spec.Zone.HalfWidthCm * 2.f;
	Cue.Seconds = Spec.WarnS;
	BSEnemyCues::OnCue().Broadcast(Cue);
}

void UBSEliteComponent::NotifyAttack(const FVector& At, float WaveDamageScale)
{
	if (bPromoted && Worn.Has(BSEliteRules::Burning))
	{
		ABSEliteZone::SpawnZone(GetWorld(), BSEliteRules::AtWave(Tables.Affixes.Pool, WaveDamageScale), At, GetOwner());
	}
	if (bPromoted && Worn.Has(BSEliteRules::Echoing))
	{
		LeaveEcho(At, WaveDamageScale);
	}
}

void UBSEliteComponent::NotifyDeath(const FVector& At, float WaveDamageScale)
{
	if (LabelComponent)
	{
		LabelComponent->DestroyComponent();
		LabelComponent = nullptr;
		SetComponentTickEnabled(false);
	}
	if (const ABSEnemyBase* Gone = Cast<ABSEnemyBase>(GetOwner()); Gone && Gone->IsLeaving())
	{
		return; // chassé par un boss : ni explosion ni écho pendant que la caméra regarde ailleurs
	}
	if (bPromoted && Worn.Has(BSEliteRules::Unstable))
	{
		ABSEliteZone::SpawnZone(GetWorld(), BSEliteRules::AtWave(Tables.Affixes.Burst, WaveDamageScale), At, GetOwner());
	}
	const ABSEnemyBase* Self = Cast<ABSEnemyBase>(GetOwner());
	if (bPromoted && Worn.Has(BSEliteRules::Echoing) && Self && Self->GetLateKind() == EBSLateKind::FourFuses)
	{
		LeaveEcho(At, WaveDamageScale); // le Pétard ne frappe qu'en mourant
	}
}
