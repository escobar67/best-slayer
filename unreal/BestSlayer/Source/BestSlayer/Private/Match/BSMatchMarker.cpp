#include "Match/BSMatchMarker.h"
#include "Match/BSMatchBlocks.h"

#include "Audio/BSAudioSubsystem.h"
#include "BSMatchShapes.h"
#include "Combat/BSEnemyHit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Character.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSAaaRift.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	/** Un segment lumineux des fissures de la Faille sur le coffre modélisé. */
	struct FBSRiftCrack
	{
		FVector Location;
		FVector Size;
		FRotator Rotation;
		float Glow;
	};

	/** Fissures du coffre (cm, repère du marqueur) : segments en zigzag qui partent du joint du couvercle (z 57), larges
	 *  au départ puis effilés et éteints en descendant ; chaque fissure a son propre tracé (pas de miroir). */
	TArray<FBSRiftCrack> RiftCracks()
	{
		TArray<FBSRiftCrack> Cracks;
		const auto Add = [&Cracks](const FVector& Location, const FVector& Size, const FRotator& Rotation, float Glow)
		{
			FBSRiftCrack& Crack = Cracks.AddDefaulted_GetRef();
			Crack.Location = Location;
			Crack.Size = Size;
			Crack.Rotation = Rotation;
			Crack.Glow = Glow;
		};
		// façade (x 31,6) : deux fissures différentes, larges au joint puis effilées, une avec une branche
		Add(FVector(31.6f, 40.f, 52), FVector(1, 2.4f, 10), FRotator(0, 0, 20), 10.f);
		Add(FVector(31.6f, 38.f, 43.5f), FVector(1, 1.4f, 9), FRotator(0, 0, -30), 6.f);
		Add(FVector(31.6f, 40.5f, 36), FVector(1, 0.8f, 7), FRotator(0, 0, 10), 3.f);
		Add(FVector(31.6f, 35.f, 46), FVector(1, 0.8f, 6), FRotator(0, 0, -60), 4.f);
		Add(FVector(31.6f, -41.f, 53), FVector(1, 2.2f, 8), FRotator(0, 0, -15), 10.f);
		Add(FVector(31.6f, -43.f, 46), FVector(1, 1.4f, 8), FRotator(0, 0, 25), 7.f);
		Add(FVector(31.6f, -41.5f, 39), FVector(1, 1.f, 8), FRotator(0, 0, -20), 4.f);
		Add(FVector(31.6f, -42.5f, 32.5f), FVector(1, 0.6f, 5), FRotator(0, 0, 30), 2.f);
		// flancs (y ±48,8) : une fissure courte et une longue
		Add(FVector(18.f, 48.8f, 52), FVector(2.4f, 1, 10), FRotator(20, 0, 0), 10.f);
		Add(FVector(16.f, 48.8f, 44), FVector(1.2f, 1, 8), FRotator(-35, 0, 0), 5.f);
		Add(FVector(-12.f, -48.8f, 53), FVector(2.2f, 1, 8), FRotator(-18, 0, 0), 9.f);
		Add(FVector(-10.5f, -48.8f, 46), FVector(1.4f, 1, 8), FRotator(22, 0, 0), 6.f);
		Add(FVector(-12.f, -48.8f, 39), FVector(0.8f, 1, 7), FRotator(-12, 0, 0), 3.f);
		return Cracks;
	}

	using MatchForm = BSMatchShapes::EForm;
	const FLinearColor MatchRift = FLinearColor(FColor(164, 92, 255));  // #a45cff, la Faille
	const FLinearColor MatchGold = FLinearColor(FColor(255, 201, 60));  // #ffc93c, les récompenses
	const FLinearColor MatchLast = FLinearColor(FColor(255, 233, 196)); // #ffe9c4, dernier ennemi d'une vague (feedback.json)
	const FLinearColor MatchCold = FLinearColor(FColor(158, 198, 206)); // acier froid du HUD
	const FLinearColor MatchStone(0.03f, 0.032f, 0.038f);
	const FLinearColor MatchWood(0.055f, 0.036f, 0.022f);
	const FLinearColor MatchIron(0.045f, 0.043f, 0.042f);
	const FLinearColor MatchCloth(0.10f, 0.052f, 0.028f);
	/** Retour du héros : durée du trait de lumière (s). */
	constexpr float MatchReturnBeamS = 0.9f;
	/** Lames de lumière du rideau d'une porte. */
	constexpr int32 MatchCurtainBlades = 9;
	/** Intensités des repères ramenées sous le blanc : le code couleur doit survivre au bloom. */
	constexpr float MatchGlowK = 0.42f;
	/** Lumière d'une porte : fermée, une lueur froide ; ouverte, sa teinte. Au-dessus, elle virait au blanc pur (captures du PC, 30/12). */
	constexpr float MatchGateGlow = 2.2f;
	/** Une pièce de porte plus près de l'œil que cela (cm) s'efface ; elle revient un peu plus loin, sans clignoter. */
	constexpr float MatchGateHideCm = 190.f;
	constexpr float MatchGateShowCm = 250.f;
	/** Porte entre l'œil et le combat (cm) : ses traits de lumière naissent à la première distance et sont entiers à la seconde. Plus près, il ne reste que la pierre :
	 *  un trait plein vu de près n'est plus de la lumière, c'est une barre peinte (captures du PC, 31/12). */
	constexpr float MatchGateDimCm = 650.f;
	constexpr float MatchGateFullCm = 1300.f;
	/** Pièces de la cassure de la Faille Instable, posées avant son trait vers le ciel. */
	constexpr int32 MatchBreachSlit = 3;
	/** Corps simples et trait de la Faille, posés en premier et remplacés par la déchirure dessinée. */
	constexpr int32 MatchRiftBodies = 4;
	/** Éclats simples d'une arrivée, posés en premier : montrés seulement sans l'acteur des effets. */
	constexpr int32 MatchSpawnBodies = 3;
	/** Signe d'équipe au-dessus d'un envoi : hauteur (cm), plus haut que l'éclat et qu'un héros, et force. */
	constexpr float MatchCrestZ = 240.f;
	constexpr float MatchCrestGlow = 2.6f; // sous le blanc : la teinte de l'équipe reste franche
	const FLinearColor MatchRiftCore(0.92f, 0.84f, 1.f);
	/** Les GLB importés regardent +Y d'Unreal (timon de l'épave vers +Z glTF) : même correction que presentation.json >
	 *  mesh_yaw_deg, pour que l'avant du repère soit +X. Repère glTF, pas un réglage de jeu. */
	constexpr float MatchModelYawDeg = -90.f;
}

ABSMatchMarker::ABSMatchMarker()
{
	PrimaryActorTick.bCanEverTick = true;
	Base = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	SetRootComponent(Base);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Base);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetAttenuationRadius(520.f);
	Light->SetCastShadows(false);
}

ABSMatchMarker* ABSMatchMarker::Drop(UWorld& World, EBSMatchMark InKind, const FVector& Feet, float YawDeg, float InLife, bool bRift, float Scale,
	UStaticMesh* InModel)
{
	const FTransform Xf(FRotator(0.f, YawDeg, 0.f), Feet);
	ABSMatchMarker* Mark = World.SpawnActorDeferred<ABSMatchMarker>(ABSMatchMarker::StaticClass(), Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Mark)
	{
		return nullptr;
	}
	Mark->Kind = InKind;
	Mark->Life = InLife;
	Mark->SizeK = FMath::Max(Scale, 0.1f);
	Mark->Model = InModel;
	Mark->FinishSpawning(Xf);
	Mark->Color = bRift ? MatchRift : MatchCold;
	Mark->bRiftBorn = bRift;
	Mark->Build();
	if (InKind == EBSMatchMark::Spawn) { Mark->Announce(FString()); }
	if (InKind == EBSMatchMark::Rift) { UBSAudioSubsystem::Hum(Mark, TEXT("portal_hum")); }
	return Mark;
}

UStaticMeshComponent* ABSMatchMarker::Put(int32 Form, const FVector& At, const FVector& Size, const FRotator& Turn, const FLinearColor& InColor, float Glow)
{
	UStaticMeshComponent* Mesh = BSMatchShapes::Add(*this, Base, static_cast<MatchForm>(Form), At, Size, Turn, InColor, Glow * MatchGlowK);
	if (Glow > 0.f)
	{
		Glowing.Add(Mesh);
		Shades.Add({InColor, Glow});
	}
	return Mesh;
}

bool ABSMatchMarker::PutModel()
{
	if (!Model)
	{
		return false;
	}
	// Échelle 1 : import_models.py ramène les mètres du GLB en centimètres (event_director.gd > convoy_visual : échelle 1)
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetStaticMesh(Model);
	Mesh->SetupAttachment(Base);
	Mesh->SetRelativeRotation(FRotator(0.f, MatchModelYawDeg, 0.f));
	Mesh->RegisterComponent();
	const BSMatchBlocks::EModel Which = Kind == EBSMatchMark::Altar ? BSMatchBlocks::EModel::Altar
		: Kind == EBSMatchMark::Merchant ? BSMatchBlocks::EModel::Merchant
		: Kind == EBSMatchMark::Chest ? BSMatchBlocks::EModel::Chest
		: Kind == EBSMatchMark::Convoy ? BSMatchBlocks::EModel::Convoy : BSMatchBlocks::EModel::None; // une porte ne bloque personne
	for (const FBSMarkerBlock& Block : BSMatchBlocks::Of(Which))
	{
		// Héros seuls : pions bloqués, tout le reste ignoré (caméra, coups, projectiles) ; hors navigation
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetMobility(EComponentMobility::Movable);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Box->SetCanEverAffectNavigation(false);
		Box->SetBoxExtent(Block.Extent);
		Box->SetupAttachment(Base);
		Box->SetRelativeLocation(Block.Center);
		Box->RegisterComponent();
		Blocks.Add(Box);
	}
	return true;
}

void ABSMatchMarker::LetEnemiesThrough(float DeltaSeconds)
{
	BlockScanLeft -= DeltaSeconds;
	UWorld* World = GetWorld();
	if (Blocks.Num() == 0 || BlockScanLeft > 0.f || !World)
	{
		return;
	}
	BlockScanLeft = 0.1f;
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Types;
	Types.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSMatchMarkerBlocks), false, this);
	World->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, Types, FCollisionShape::MakeSphere(450.f), Params);
	for (const FOverlapResult& Hit : Overlaps)
	{
		ACharacter* Body = Cast<ACharacter>(Hit.GetActor());
		if (!Body || Cast<IBSHeroDamageable>(Body))
		{
			continue;
		}
		for (UBoxComponent* Box : Blocks)
		{
			Body->GetCapsuleComponent()->IgnoreComponentWhenMoving(Box, true);
		}
	}
}

void ABSMatchMarker::PutBeam(float FromZ)
{
	constexpr float HighCm = 1500.f;
	const FVector Middle(0.f, 0.f, FromZ + HighCm * 0.5f);
	Put(static_cast<int32>(MatchForm::Cylinder), Middle, FVector(46, 46, HighCm), FRotator::ZeroRotator, Color, 1.6f);
	Put(static_cast<int32>(MatchForm::Cylinder), Middle, FVector(10, 10, HighCm), FRotator::ZeroRotator, FMath::Lerp(Color, FLinearColor::White, 0.35f), 7.f);
}

void ABSMatchMarker::PutCurtain()
{
	for (int32 i = 0; i < MatchCurtainBlades; ++i)
	{
		// Fuseaux effilés aux deux bouts : des filets d'énergie, pas des barres
		Curtain.Add(Put(static_cast<int32>(MatchForm::Sphere), FVector::ZeroVector, FVector(3, 5, 200), FRotator::ZeroRotator, Color, MatchGateGlow));
	}
	SpreadCurtain();
	Light->SetRelativeLocation(FVector(110, 0, 170));
}

float ABSMatchMarker::GateAway() const
{
	const APlayerController* Viewer = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Viewer || !Viewer->PlayerCameraManager) { return 1.f; }
	const float Far = static_cast<float>(FVector::Dist2D(Viewer->PlayerCameraManager->GetCameraLocation(), GetActorLocation()));
	return FMath::Clamp((Far - MatchGateDimCm) / (MatchGateFullCm - MatchGateDimCm), 0.f, 1.f);
}

void ABSMatchMarker::SpreadCurtain()
{
	const float Away = GateAway();
	const float K = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(Opening, 0.f, 1.f), 2.f);
	for (int32 i = 0; i < Curtain.Num(); ++i)
	{
		// De −1 à 1 ; les lames du bord restent les plus hautes, comme un rideau tiré
		const float Way = static_cast<float>(i) / static_cast<float>(MatchCurtainBlades - 1) * 2.f - 1.f;
		const float Side = Way < 0.f ? -1.f : 1.f;
		const float Y = Way * 7.f + Side * FMath::Pow(FMath::Abs(Way), 0.55f) * 132.f * K;
		const float Sway = FMath::Sin(Age * (1.3f + 0.21f * i) + 1.9f * i);
		const float High = FMath::Lerp(150.f + 14.f * Sway, 190.f + 90.f * FMath::Abs(Way) + 12.f * Sway, K);
		Curtain[i]->SetRelativeLocation(FVector(0.f, Y + 3.f * Sway * K, High * 0.5f + 6.f));
		// Au loin la lame garde son trait ; de près elle s'affine jusqu'à disparaître
		BSMatchShapes::Resize(Curtain[i], FVector(3.f, FMath::Lerp(4.f, 9.f, K), High) * FVector(FMath::Max(Away, 0.02f), FMath::Max(Away, 0.02f), 1.f));
	}
}

void ABSMatchMarker::Build()
{
	const auto Form = [](MatchForm F) { return static_cast<int32>(F); };
	switch (Kind)
	{
	case EBSMatchMark::Rift:
		Color = MatchRift;
		// Fente dressée, encadrée d'éclats de pierre arrachés. Les deux corps simples ne restent que sans le dessin des effets
		Put(Form(MatchForm::Sphere), FVector(0, 0, 190), FVector(26, 96, 330), FRotator(0, 0, 7), Color, 9.f);
		Put(Form(MatchForm::Sphere), FVector(2, 0, 190), FVector(28, 40, 270), FRotator(0, 0, 7), MatchRiftCore, 18.f);
		// Éclats de roche arrachés qui flottent tout autour : deux pointes inégales par éclat, jamais deux pareils
		for (int32 i = 0; i < 7; ++i)
		{
			const float Uneven = static_cast<float>((i * 5) % 7) / 6.f;
			const float Turn = 51.4f * static_cast<float>(i) + 17.f * Uneven;
			const float Girth = FMath::Lerp(22.f, 46.f, Uneven);
			const float Long = FMath::Lerp(58.f, 26.f, Uneven);
			const FVector At = FRotator(0.f, Turn, 0.f).Vector() * (118.f + 26.f * Uneven) + FVector(0, 0, 36.f + 47.f * static_cast<float>((i * 3) % 7));
			const FRotator Lean(24.f * Uneven - 10.f, Turn, 30.f - 58.f * Uneven);
			const FVector Axis = Lean.RotateVector(FVector::UpVector);
			Put(Form(MatchForm::Cone), At + Axis * (Long * 0.5f), FVector(Girth, Girth * 0.7f, Long), Lean, MatchStone, 0.f);
			Put(Form(MatchForm::Cone), At - Axis * (Long * 0.3f), FVector(Girth, Girth * 0.7f, Long * 0.6f), FRotationMatrix::MakeFromZ(-Axis).Rotator(), MatchStone, 0.f);
		}
		PutBeam(470.f);
		Light->SetRelativeLocation(FVector(60, 0, 190));
		break;
	case EBSMatchMark::Chest:
		Color = MatchGold;
		// Châsse modélisée (Data/match_models.json) : la lumière d'or fuit par la fente sous le toit et par la serrure
		if (PutModel())
		{
			// joint du couvercle : la Faille fuit en violet ; l'or reste au métal et à la serrure
			Put(Form(MatchForm::Cube), FVector(0, 0, 58.2f), FVector(64, 98, 2.4f), FRotator::ZeroRotator, MatchRift, 20.f);
			Put(Form(MatchForm::Cube), FVector(35, 0, 32), FVector(2, 2, 6), FRotator::ZeroRotator, Color, 10.f);
			// fissures de la Faille : partent du joint du couvercle et descendent en zigzag en s'éteignant
			for (const FBSRiftCrack& Crack : RiftCracks())
			{
				Put(Form(MatchForm::Cube), Crack.Location, Crack.Size, Crack.Rotation, MatchRift, Crack.Glow);
			}
			Light->SetRelativeLocation(FVector(40, 0, 90));
			break;
		}
		Put(Form(MatchForm::Cube), FVector(0, 0, 30), FVector(58, 88, 52), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(-4, 0, 62), FVector(56, 90, 14), FRotator(9, 0, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(2, 0, 56), FVector(56, 82, 4), FRotator::ZeroRotator, Color, 16.f);
		Put(Form(MatchForm::Cube), FVector(31, 0, 42), FVector(4, 14, 18), FRotator::ZeroRotator, Color, 10.f);
		Light->SetRelativeLocation(FVector(20, 0, 90));
		break;
	case EBSMatchMark::Spawn:
		// Couleur du genre d'attaque (Announce) ; violet pour une vague de Faille seulement
		// Trois éclats inégaux : hauteur réglée par Tick selon le temps qui reste
		Put(Form(MatchForm::Cone), FVector(0, 0, 75), FVector(26, 26, 150), FRotator(4, 0, -5), Color, 9.f);
		Put(Form(MatchForm::Cone), FVector(24, 26, 46), FVector(17, 17, 92), FRotator(-9, 0, 11), Color, 7.f);
		Put(Form(MatchForm::Cone), FVector(-22, -24, 35), FVector(15, 15, 70), FRotator(10, 0, -14), Color, 7.f);
		Light->SetRelativeLocation(FVector(0, 0, 70));
		break;
	case EBSMatchMark::Gate:
		Color = MatchCold;
		if (PutModel())
		{
			// Porte modélisée : la lumière court dans la rainure des rails, devant et derrière
			for (const float Side : {-1.f, 1.f})
			{
				for (const float Face : {-1.f, 1.f})
				{
					Put(Form(MatchForm::Cube), FVector(35 * Face, 172 * Side, 136), FVector(4, 5, 182), FRotator::ZeroRotator, Color, MatchGateGlow);
				}
			}
			PutCurtain();
			break;
		}
		for (const float Side : {-1.f, 1.f})
		{
			// Montants à redans, trait de lumière sur les deux faces : la porte se lit de l'arène comme de l'extérieur
			Put(Form(MatchForm::Cube), FVector(0, 176 * Side, 20), FVector(86, 78, 40), FRotator::ZeroRotator, MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(0, 176 * Side, 160), FVector(50, 48, 320), FRotator::ZeroRotator, MatchStone, 0.f);
			Put(Form(MatchForm::Cone), FVector(0, 192 * Side, 392), FVector(40, 40, 120), FRotator(0, 0, 9 * Side), MatchStone, 0.f);
			for (const float Face : {-1.f, 1.f})
			{
				Put(Form(MatchForm::Cube), FVector(26 * Face, 172 * Side, 168), FVector(5, 6, 236), FRotator::ZeroRotator, Color, MatchGateGlow);
			}
		}
		// Linteau brisé au milieu, sa clé descend dans l'ouverture
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cube), FVector(0, 88 * Side, 338), FVector(58, 190, 34), FRotator(0, 0, 5 * Side), MatchStone, 0.f);
		}
		Put(Form(MatchForm::Cube), FVector(0, 0, 334), FVector(66, 46, 62), FRotator(0, 0, 45), MatchIron, 0.f);
		PutCurtain();
		break;
	case EBSMatchMark::Altar:
		Color = MatchCold;
		// Presse à sceller modélisée : filet de la dalle et rainures des montants, offrande entre les mâchoires
		if (PutModel())
		{
			Put(Form(MatchForm::Cube), FVector(43, 0, 110), FVector(2, 134, 3.5f), FRotator::ZeroRotator, Color, 12.f);
			// sceau du pacte : disque froid à plat, centré sous le plateau de la presse (bas du plateau à 235 cm)
			FloatZ = 224.f;
			Floating = Put(Form(MatchForm::Cylinder), FVector(0, 0, FloatZ), FVector(42, 42, 6), FRotator::ZeroRotator, Color, 8.f);
			FloatingSeal = true;
			PutBeam();
			Light->SetRelativeLocation(FVector(60, 0, 200));
			break;
		}
		Put(Form(MatchForm::Cube), FVector(0, 0, 9), FVector(190, 250, 18), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 26), FVector(140, 200, 18), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 68), FVector(62, 110, 72), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(0, 0, 110), FVector(88, 150, 14), FRotator::ZeroRotator, MatchStone, 0.f);
		Put(Form(MatchForm::Cube), FVector(45, 0, 110), FVector(3, 134, 4), FRotator::ZeroRotator, Color, 12.f);
		for (const float Side : {-1.f, 1.f})
		{
			// Cornes : deux tronçons qui se referment au-dessus de la dalle
			Put(Form(MatchForm::Cube), FVector(-22, 104 * Side, 110), FVector(30, 30, 200), FRotator(0, 0, 6 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cone), FVector(-22, 82 * Side, 262), FVector(30, 30, 130), FRotator(0, 0, -26 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(-5, 104 * Side, 110), FVector(4, 6, 150), FRotator(0, 0, 6 * Side), Color, 9.f);
		}
		FloatZ = 176.f;
		FloatingSeal = false;
		Floating = Put(Form(MatchForm::Cube), FVector(0, 0, FloatZ), FVector(26, 26, 26), FRotator(45, 0, 35), Color, 18.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(50, 0, 180));
		break;
	case EBSMatchMark::Merchant:
	{
		Color = MatchGold;
		// Colporteur modélisé : flammes des deux lanternes et yeux sous le chapeau
		if (PutModel())
		{
			for (const float Side : {-1.f, 1.f})
			{
				Put(Form(MatchForm::Cube), FVector(74, 92 * Side, 205), FVector(12, 12, 18), FRotator::ZeroRotator, Color, 10.f);
			}
			for (const float Side : {-1.f, 1.f})
			{
				// yeux du colporteur penché sur sa malle (tête avancée au-dessus du comptoir)
				Put(Form(MatchForm::Sphere), FVector(7.4f, 5.f + 4.5f * Side, 178), FVector(1.5f, 2.5f, 1.2f), FRotator::ZeroRotator, Color, 6.f);
			}
			PutBeam();
			Light->SetRelativeLocation(FVector(80, 5, 200));
			break;
		}
		Put(Form(MatchForm::Cube), FVector(20, 0, 44), FVector(66, 220, 88), FRotator::ZeroRotator, MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(22, 0, 92), FVector(84, 244, 8), FRotator::ZeroRotator, MatchIron, 0.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cylinder), FVector(-60, 112 * Side, 140), FVector(9, 9, 280), FRotator::ZeroRotator, MatchIron, 0.f);
			Put(Form(MatchForm::Cylinder), FVector(66, 112 * Side, 118), FVector(9, 9, 236), FRotator::ZeroRotator, MatchIron, 0.f);
			// Lanternes pendues sous l'auvent
			Put(Form(MatchForm::Cube), FVector(74, 92 * Side, 208), FVector(16, 16, 24), FRotator::ZeroRotator, Color, 16.f);
		}
		// Auvent en pans inégaux, qui descend vers le client
		for (int32 i = 0; i < 5; ++i)
		{
			Put(Form(MatchForm::Cube), FVector(4, -104.f + 52.f * i, 262.f - (i % 2) * 4.f), FVector(164, 50, 5), FRotator(-17, 0, 0), i % 2 == 0 ? MatchCloth : MatchIron, 0.f);
		}
		// Le Marchand, tassé derrière son comptoir : manteau, tête basse et large chapeau, deux yeux qui luisent
		Put(Form(MatchForm::Cone), FVector(-44, 6, 92), FVector(92, 104, 184), FRotator(4, 0, -3), MatchStone, 0.f);
		Put(Form(MatchForm::Sphere), FVector(-36, 4, 160), FVector(38, 36, 42), FRotator::ZeroRotator, MatchIron, 0.f);
		Put(Form(MatchForm::Cylinder), FVector(-34, 4, 178), FVector(84, 84, 5), FRotator(-9, 0, 5), MatchCloth, 0.f);
		Put(Form(MatchForm::Cone), FVector(-39, 1, 203), FVector(44, 44, 52), FRotator(-9, 0, 12), MatchCloth, 0.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Sphere), FVector(-18, 4 + 8 * Side, 163), FVector(4, 6, 4), FRotator::ZeroRotator, Color, 14.f);
		}
		Put(Form(MatchForm::Cube), FVector(20, -66, 106), FVector(26, 30, 20), FRotator(0, 18, 0), MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(24, 4, 110), FVector(20, 20, 28), FRotator(0, -24, 0), MatchStone, 0.f);
		Put(Form(MatchForm::Sphere), FVector(20, 68, 108), FVector(26, 26, 26), FRotator::ZeroRotator, MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(-20, 166, 28), FVector(56, 60, 56), FRotator(0, 14, 0), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-26, 162, 74), FVector(40, 42, 36), FRotator(0, -20, 0), MatchWood, 0.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(110, 0, 190));
		break;
	}
	case EBSMatchMark::Convoy:
	{
		Color = MatchGold;
		// Épave modélisée (events.json > convoi_ecrase > model), colonne d'or au-dessus comme dans Godot
		if (PutModel())
		{
			PutBeam();
			// Au-dessus du plateau de l'épave (1,4 m de haut), pour éclairer le butin plutôt que le sol
			Light->SetRelativeLocation(FVector(0, 0, 220));
			break;
		}
		// Repli sans modèle importé. Avant vers +X ; une roue avant cassée fait piquer le plateau
		const FRotator Lean(-5, 0, 7);
		Put(Form(MatchForm::Cube), FVector(0, 0, 80), FVector(300, 170, 22), Lean, MatchWood, 0.f);
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cube), FVector(0, 82 * Side, 112 - 10 * Side), FVector(296, 9, 44), Lean, MatchIron, 0.f);
			for (const float End : {-1.f, 1.f})
			{
				const bool bBroken = Side > 0.f && End > 0.f;
				Put(Form(MatchForm::Cylinder), FVector(102 * End, (bBroken ? 134.f : 104.f) * Side, bBroken ? 42.f : 45.f), FVector(90, 90, 16),
					bBroken ? FRotator(0, 24, -62) : FRotator(0, 0, 90), MatchIron, 0.f);
			}
		}
		Put(Form(MatchForm::Cylinder), FVector(204, 22, 58), FVector(12, 12, 130), FRotator(68, 0, 0), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-74, -22, 136), FVector(84, 84, 74), FRotator(-5, 9, 7), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(-74, -22, 138), FVector(87, 87, 6), FRotator(-5, 9, 7), Color, 9.f);
		Put(Form(MatchForm::Cube), FVector(24, 24, 118), FVector(72, 66, 54), FRotator(-5, -16, 7), MatchWood, 0.f);
		Put(Form(MatchForm::Cube), FVector(24, 24, 120), FVector(75, 69, 5), FRotator(-5, -16, 7), Color, 9.f);
		Put(Form(MatchForm::Cylinder), FVector(-140, 74, 178), FVector(7, 7, 170), FRotator(-5, 0, 7), MatchIron, 0.f);
		Put(Form(MatchForm::Cube), FVector(-131, 86, 264), FVector(18, 18, 28), FRotator::ZeroRotator, Color, 16.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(-100, 60, 240));
		break;
	}
	case EBSMatchMark::Breach:
		Color = MatchRift;
		// Rocher fendu en deux, la lueur dans la cassure : pas encore ouvert, donc plus bas et plus massif que le portail
		for (const float Side : {-1.f, 1.f})
		{
			Put(Form(MatchForm::Cone), FVector(0, 62 * Side, 92), FVector(118, 92, 210), FRotator(0, 0, 13 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cone), FVector(26, 118 * Side, 44), FVector(72, 66, 104), FRotator(-14, 0, 30 * Side), MatchStone, 0.f);
			Put(Form(MatchForm::Cube), FVector(-34, 96 * Side, 26), FVector(74, 70, 58), FRotator(12, 30 * Side, 10 * Side), MatchStone, 0.f);
		}
		Put(Form(MatchForm::Cube), FVector(0, -5, 40), FVector(16, 13, 84), FRotator(0, 0, 14), Color, 14.f);
		Put(Form(MatchForm::Cube), FVector(0, 4, 106), FVector(16, 10, 72), FRotator(0, 0, -17), Color, 14.f);
		Put(Form(MatchForm::Cube), FVector(0, -3, 168), FVector(14, 7, 66), FRotator(0, 0, 11), Color, 14.f);
		PutBeam();
		Light->SetRelativeLocation(FVector(70, 0, 110));
		break;
	case EBSMatchMark::Finale:
		Color = MatchLast;
		// Gerbe d'éclats dressés, projetés vers l'extérieur
		for (int32 i = 0; i < 9; ++i)
		{
			const float Turn = 40.f * static_cast<float>(i) + (i % 2) * 11.f;
			const FVector Out = FRotator(0.f, Turn, 0.f).Vector() * (i % 3 == 0 ? 34.f : 58.f);
			const float High = 120.f + 34.f * static_cast<float>((i * 5) % 4);
			Put(Form(MatchForm::Cone), FVector(Out.X, Out.Y, 40.f + High * 0.4f), FVector(9, 9, High), FRotator(-34.f, Turn, 0), Color, 11.f);
		}
		Light->SetRelativeLocation(FVector(0, 0, 110));
		break;
	case EBSMatchMark::Return:
		Color = MatchCold;
		Put(Form(MatchForm::Cylinder), FVector(0, 0, 700), FVector(46, 46, 1400), FRotator::ZeroRotator, Color, 14.f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float Turn = 90.f * static_cast<float>(i);
			const FVector Out = FRotator(0.f, Turn, 0.f).Vector() * 74.f;
			Put(Form(MatchForm::Cone), FVector(Out.X, Out.Y, i % 2 == 0 ? 70.f : 118.f), FVector(9, 9, 54), FRotator(0, Turn, 0), Color, 12.f);
		}
		Light->SetRelativeLocation(FVector(0, 0, 150));
		break;
	}
	TearYaw = GetActorRotation().Yaw;
	Light->SetLightColor(Color);
	Tick(0.f);
}

void ABSMatchMarker::Shine(float K, int32 First, int32 Count)
{
	const int32 End = Count < 0 ? Glowing.Num() : FMath::Min(First + Count, Glowing.Num());
	for (int32 i = First; i < End; ++i)
	{
		// Jamais zéro : Paint garde alors l'ancienne intensité
		BSMatchShapes::Paint(Glowing[i], Shades[i].Color, FMath::Max(Shades[i].Glow * MatchGlowK * K, 0.001f));
	}
}

void ABSMatchMarker::SetOpen(bool bInOpen, bool bRift)
{
	bOpen = bInOpen;
	bOpenRift = bRift;
	Color = bRift ? MatchRift : MatchCold;
	Light->SetLightColor(Color);
	if (Kind == EBSMatchMark::Gate)
	{
		for (FShade& Shade : Shades) { Shade.Color = Color; }
	}
}

void ABSMatchMarker::Tint(const FLinearColor& InColor)
{
	Color = InColor;
	Light->SetLightColor(Color);
	for (FShade& Shade : Shades) { Shade.Color = Color; }
}

void ABSMatchMarker::Crest(bool bFoe)
{
	const auto Part = [this](MatchForm Form, float High, const FVector& Size, bool bDown)
	{
		// Pointe en bas : un demi-tour, la forme de révolution se lit pareil de tous les côtés
		UStaticMeshComponent* Mesh = Put(static_cast<int32>(Form), FVector(0, 0, High), Size, FRotator(bDown ? 180.f : 0.f, 0, 0), Color, MatchCrestGlow);
		CrestParts.Add({Mesh, High, Size});
	};
	if (bFoe)
	{
		Part(MatchForm::Cone, MatchCrestZ + 23.f, FVector(58, 58, 46), false);
		Part(MatchForm::Cone, MatchCrestZ - 23.f, FVector(58, 58, 46), true);
	}
	else
	{
		Part(MatchForm::Cylinder, MatchCrestZ + 21.f, FVector(56, 56, 34), false);
		Part(MatchForm::Cone, MatchCrestZ - 21.f, FVector(56, 56, 50), true);
	}
	Tick(0.f);
}

void ABSMatchMarker::Announce(const FString& TypeId)
{
	AnnounceTint(BSVfxDanger::Arrival(TypeId));
}

void ABSMatchMarker::AnnounceTint(const FLinearColor& Raw)
{
	Arrival = Raw;
	if (!bRiftBorn) { Tint(BSVfxDanger::Seen(Raw)); }
}

void ABSMatchMarker::Leave(float FadeS)
{
	if (FadeLeft < 0.f)
	{
		FadeTime = FMath::Max(FadeS, 0.01f);
		FadeLeft = FadeTime;
		// Le bourdonnement s'éteint avec l'image, un peu avant : le repère emporte sa boucle en partant
		UBSAudioSubsystem::EndHum(this, FadeTime * 0.85f);
	}
}

void ABSMatchMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	LetEnemiesThrough(DeltaSeconds);
	float Fade = 1.f;
	if (FadeLeft >= 0.f)
	{
		FadeLeft -= DeltaSeconds;
		if (FadeLeft <= 0.f)
		{
			Destroy();
			return;
		}
		Fade = FadeLeft / FadeTime;
	}
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 2.6f);
	const float Rise = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.45f, 0.f, 1.f), 3.f);
	float Candela = 0.f;
	switch (Kind)
	{
	case EBSMatchMark::Spawn:
	{
		// Montée continue jusqu'à la sortie, puis ils se dissipent en grandissant
		const float K = Life > 0.f ? FMath::Clamp(Age / Life, 0.f, 1.f) : 1.f;
		BreakGround();
		SetActorScale3D(FVector(FMath::Lerp(1.35f, 1.f, Fade), FMath::Lerp(1.35f, 1.f, Fade), FMath::Max((0.12f + 0.88f * K) * Fade, 0.01f)) * SizeK);
		Shine((0.45f + 1.8f * K * K) * Fade);
		// Le signe d'équipe est lisible dès la première image : il ne monte pas avec les éclats, il s'efface avec eux
		const float Tall = FMath::Max(static_cast<float>(GetActorScale3D().Z), 0.001f) / SizeK;
		for (int32 I = 0; I < CrestParts.Num(); ++I)
		{
			UStaticMeshComponent* Mesh = CrestParts[I].Mesh.Get();
			if (!Mesh) { continue; }
			Mesh->SetRelativeLocation(FVector(0.f, 0.f, CrestParts[I].High / Tall));
			BSMatchShapes::Resize(Mesh, FVector(CrestParts[I].Size.X, CrestParts[I].Size.Y, CrestParts[I].Size.Z / Tall) * Fade);
		}
		if (CrestParts.Num() > 0) { Shine(Fade, Glowing.Num() - CrestParts.Num()); }
		Candela = (2.f + 12.f * K) * Fade;
		break;
	}
	case EBSMatchMark::Gate:
		Opening = FMath::FInterpTo(Opening, bOpen ? 1.f : 0.f, DeltaSeconds, 5.f);
		SetActorScale3D(FVector(1.f, 1.f, FMath::Max(Rise * Fade, 0.01f)));
		Shine((0.35f + 0.5f * Pulse + 2.3f * Opening) * Fade);
		SpreadCurtain();
		ClearView();
		Candela = (4.f + 24.f * Opening) * Fade;
		break;
	case EBSMatchMark::Finale:
	{
		const float K = FMath::Clamp(Age / FMath::Max(Life, 0.1f), 0.f, 1.f);
		if (K >= 1.f)
		{
			Destroy();
			return;
		}
		SetActorScale3D(FVector(FMath::InterpEaseOut(0.4f, 1.9f, K, 3.f)) * SizeK);
		Shine(FMath::Square(1.f - K));
		Candela = 70.f * FMath::Square(1.f - K);
		break;
	}
	case EBSMatchMark::Return:
	{
		// Le trait s'éteint vite ; les éclats tournent jusqu'à la fin de la protection, puis s'écartent
		if (FadeLeft < 0.f && Age >= Life) { Leave(0.35f); }
		const float Beam = bBeam ? FMath::Square(1.f - FMath::Clamp(Age / MatchReturnBeamS, 0.f, 1.f)) : 0.f;
		if (Glowing.Num() > 0) { BSMatchShapes::Resize(Glowing[0], FVector(FMath::Max(46.f * Beam, 0.1f), FMath::Max(46.f * Beam, 0.1f), 1400.f)); }
		SetActorScale3D(FVector(FMath::Lerp(1.6f, 1.f, Fade), FMath::Lerp(1.6f, 1.f, Fade), 1.f));
		SetActorRotation(FRotator(0.f, Age * 210.f, 0.f));
		Shine(Fade);
		Candela = (6.f + 60.f * Beam) * Fade;
		break;
	}
	case EBSMatchMark::Rift:
		if (Fade < 1.f) { Shine(Fade); }
		TearOpen(DeltaSeconds, Fade);
		SetActorScale3D(FVector(FMath::Max(Rise * Fade, 0.01f)) * SizeK);
		Candela = (24.f + 14.f * Pulse) * Fade;
		break;
	default:
		if (Kind == EBSMatchMark::Breach)
		{
			// Ouverte, la cassure s'embrase : le rocher reste le centre des coffres
			Opening = FMath::FInterpTo(Opening, bOpen ? 1.f : 0.f, DeltaSeconds, 4.f);
			// La fente seule : le trait vers le ciel garde sa douceur au-dessus du combat
			if (Opening > 0.01f && Fade >= 1.f) { Shine(1.f + (0.3f + 0.35f * Pulse) * Opening, 0, MatchBreachSlit); }
		}
		if (Fade < 1.f) { Shine(Fade); }
		if (Floating)
		{
			const float Bob = FloatingSeal ? 2.f : 7.f;   // le sceau reste sous le plateau de la presse
			const FRotator Spin = FloatingSeal ? FRotator(0.f, Age * 40.f, 0.f) : FRotator(45.f, Age * 40.f, 35.f);
			Floating->SetRelativeLocationAndRotation(FVector(0.f, 0.f, FloatZ + Bob * FMath::Sin(Age * 1.7f)), Spin);
		}
		SetActorScale3D(FVector(FMath::Max(Rise * Fade, 0.01f)));
		Candela = (8.f + 6.f * Pulse + 26.f * Opening) * Fade;
		break;
	}
	Light->SetIntensity(Candela);
}

void ABSMatchMarker::ClearView()
{
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (!Viewer || !Viewer->PlayerCameraManager) { return; }
	const FVector Eye = Viewer->PlayerCameraManager->GetCameraLocation();
	ForEachComponent<UStaticMeshComponent>(false, [&Eye](UStaticMeshComponent* Piece)
	{
		// Une lame de lumière contre l'objectif barrait toute l'image et cachait le héros
		const float Gap = FMath::Sqrt(static_cast<float>(Piece->Bounds.GetBox().ComputeSquaredDistanceToPoint(Eye)));
		if (Gap < MatchGateHideCm) { Piece->SetVisibility(false); }
		else if (Gap > MatchGateShowCm) { Piece->SetVisibility(true); }
	});
	if (GateAway() <= 0.f)
	{
		for (int32 i = 0; i < Glowing.Num(); ++i) { if (Shades[i].Glow > 0.f) { Glowing[i]->SetVisibility(false); } }
	}
}

void ABSMatchMarker::BreakGround()
{
	// Une seule fois, au premier pas : la couleur de l'annonce est alors connue
	ABSVfxWorld* Vfx = bGroundBroken ? nullptr : ABSVfxWorld::Find(this);
	bGroundBroken = true;
	if (!Vfx)
	{
		return;
	}
	for (int32 i = 0; i < FMath::Min(MatchSpawnBodies, Glowing.Num()); ++i) { Glowing[i]->SetVisibility(false); }
	const FVector Feet = GetActorLocation();
	const float Left = Life > 0.f ? Life : FMath::Max(FadeLeft, 0.5f);
	const FLinearColor Lit = Shades.Num() > 0 ? Shades[0].Color : Color;
	const int32 Seed = FMath::RoundToInt(static_cast<float>(FMath::Abs(Feet.X * 0.13 + Feet.Y * 0.07))) % 997;
	Vfx->Play(Feet, Left, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::GroundBreak(Sim, Cfg, Feet, Lit, Left, SizeK, Seed); });
}

void ABSMatchMarker::TearOpen(float DeltaSeconds, float Fade)
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (!Vfx)
	{
		return;
	}
	const FBSVfxSheet& Look = Vfx->GetConfig().MatchRift;
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	if (Viewer && Viewer->PlayerCameraManager)
	{
		// Une déchirure vue par la tranche disparaît : elle se tourne lentement vers le joueur, ses pierres restent en place
		const FVector ToEye = Viewer->PlayerCameraManager->GetCameraLocation() - GetActorLocation();
		TearYaw = BSAaaRift::Turn(Look, TearYaw, ToEye.Rotation().Yaw, DeltaSeconds);
	}
	for (int32 i = 0; i < FMath::Min(MatchRiftBodies, Glowing.Num()); ++i) { Glowing[i]->SetVisibility(false); }
	BSAaaRift::FTear Tear;
	Tear.Foot = GetActorLocation();
	Tear.Toward = FRotator(0.f, TearYaw, 0.f).Vector();
	Light->SetWorldLocation(GetActorLocation() + Tear.Toward * (60.f * SizeK) + FVector(0, 0, 190.f * SizeK));
	Tear.AgeS = Age;
	Tear.Fade = Fade;
	Tear.SizeK = SizeK;
	Tear.EnergyRef = Vfx->GetEnergyRef();
	// La feuille est lue sur place : l'acteur des effets possède à la fois elle et ce dessin
	Vfx->SetOverlay(GetFName(), [&Look, Tear](const FVector& Eye, FBSVfxMesh& Glow, FBSVfxMesh& Dust) { BSAaaRift::Draw(Glow, Dust, Look, Tear, Eye); });
}

void ABSMatchMarker::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ABSVfxWorld* Vfx = Kind == EBSMatchMark::Rift ? ABSVfxWorld::Find(this) : nullptr) { Vfx->SetOverlay(GetFName(), nullptr); }
	Super::EndPlay(Reason);
}
