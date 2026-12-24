#include "Enemies/Elites/BSEliteComponent.h"

#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Internationalization/Text.h"
#include "Materials/MaterialInterface.h"
#include "Progression/BSGameRng.h"

void UBSEliteDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FBSFlatJson Enemies;
	TArray<FString> Errors;
	bReady = BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), Enemies, Errors) && FBSEliteTables::Build(Enemies, Tables, Errors);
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
	Worn = BSEliteRules::ResolveAffixes(Affix, Affix2, Tables.Affixes, &Fallback);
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

	// Tout le corps grandit (capsule, modèle, membres attachés) ; les pieds restent au sol
	const float Scale = static_cast<float>(Tables.Scale);
	const float HalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Body->SetActorScale3D(Body->GetActorScale3D() * Scale);
	Body->AddActorWorldOffset(FVector(0.f, 0.f, HalfHeight * (Scale - 1.f)), false, nullptr, ETeleportType::TeleportPhysics);
	// Au-dessus de tout le modèle : les ailes relevées du Volant ne cachent plus son nom
	const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Body);
	BuildLabel(FMath::Max(HalfHeight * Scale, Enemy ? (Enemy->GetModelTopCm() - HalfHeight) * Scale : 0.f));
	return true;
}

void UBSEliteComponent::BuildLabel(float HeadCm)
{
	if (Worn.First.IsEmpty())
	{
		return;
	}
	LabelText = Tables.Affixes.LabelOf(Worn.First);
	if (!Worn.Second.IsEmpty())
	{
		LabelText += TEXT(" · ");
		LabelText += Tables.Affixes.LabelOf(Worn.Second);
	}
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
	LabelComponent->SetWorldLocation(GetOwner()->GetActorLocation() + FVector(0.f, 0.f, HeadCm + LabelLiftCm));
	SetComponentTickEnabled(true);
}

void UBSEliteComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (LabelComponent && Player && Player->PlayerCameraManager)
	{
		// Toujours lisible : le texte fait face à la caméra
		const FRotator View = Player->PlayerCameraManager->GetCameraRotation();
		LabelComponent->SetWorldRotation(FRotator(-View.Pitch, View.Yaw + 180.f, 0.f));
	}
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
	return FLinearColor::White;
}

void UBSEliteComponent::NotifyAttack(const FVector& At, float WaveDamageScale)
{
	if (bPromoted && Worn.Has(BSEliteRules::Burning))
	{
		ABSEliteZone::SpawnZone(GetWorld(), BSEliteRules::AtWave(Tables.Affixes.Pool, WaveDamageScale), At, GetOwner());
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
	if (bPromoted && Worn.Has(BSEliteRules::Unstable))
	{
		ABSEliteZone::SpawnZone(GetWorld(), BSEliteRules::AtWave(Tables.Affixes.Burst, WaveDamageScale), At, GetOwner());
	}
}
