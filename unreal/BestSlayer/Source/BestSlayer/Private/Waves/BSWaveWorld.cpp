#include "Waves/BSWaveWorld.h"

#include "BestSlayer.h"
#include "Bosses/BSCrapaud.h"
#include "Combat/BSEnemyHit.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Enemies/Elites/BSEliteEnemies.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSPlayActors.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSArenaShiftStage.h"

namespace
{
	/** Le rayon cherche le sol de FreeProbeHeight au-dessus d'Origin jusqu'à cette profondeur (cm), comme Godot. */
	constexpr float WaveFloorDepthCm = 300.f;
	/** Jeu sous la capsule de place libre (cm). */
	constexpr float WaveFreeLiftCm = 5.f;

	float WaveCapsuleHalf(const ACharacter* Body)
	{
		return Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	}

	FVector WaveFeet(const FVector2D& Point, const FVector& Origin, const FBSWaveWorldGround& Ground)
	{
		FVector Feet;
		return Ground.FindFloor(Point, Feet) ? Feet : BSWaveWorld::ToWorld(Point, Origin);
	}
}

const UBSWaveSpawnInfo* UBSWaveSpawnInfo::Of(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UBSWaveSpawnInfo>() : nullptr;
}

bool FBSWaveWorldGround::FindFloor(const FVector2D& Point, FVector& OutFeet, bool* bOutNothing) const
{
	if (bOutNothing)
	{
		*bOutNothing = false;
	}
	if (!World)
	{
		return false;
	}
	const FVector At = BSWaveWorld::ToWorld(Point, Origin);
	const FVector Above(0.f, 0.f, static_cast<float>(Tables.FreeProbeHeight * 100.0));
	const FVector Below(0.f, 0.f, WaveFloorDepthCm);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSWaveWorldFloor), false);
	if (!World->LineTraceSingleByObjectType(Hit, At + Above, At - Below, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		if (bOutNothing)
		{
			*bOutNothing = true;
		}
		return false;
	}
	// Ni pente, ni dessus plat d'une caisse : le sol de l'arène seulement
	if (Hit.ImpactNormal.Z < Tables.GroundMinNormalY || FMath::Abs(Hit.ImpactPoint.Z - Origin.Z) > Tables.GroundTolerance * 100.0)
	{
		return false;
	}
	OutFeet = Hit.ImpactPoint;
	return true;
}

bool FBSWaveWorldGround::IsCalm(const FVector2D& Point) const
{
	constexpr double RoomM = 1.5; // un héros tient à côté de l'autel ou du portail sans être touché
	const ABSArenaShift* Traps = ABSArenaShift::Find(World);
	return !(Traps && Traps->Reaches(BSWaveWorld::ToWorld(Point, Origin), RoomM)) && IsFree(Point);
}

bool FBSWaveWorldGround::IsFree(const FVector2D& Point) const
{
	if (!World)
	{
		return false;
	}
	bool bNoFloor = false;
	FVector Feet;
	if (!FindFloor(Point, Feet, &bNoFloor))
	{
		if (!bNoFloor)
		{
			return false; // pente, estrade ou bassin
		}
		Feet = BSWaveWorld::ToWorld(Point, Origin); // aucun sol sous le point : accepté, comme Godot
	}
	if (const ABSArenaShift* Traps = ABSArenaShift::Find(World); Traps && Traps->Covers(Feet))
	{
		return false; // piège laissé par un boss
	}
	const float Radius = static_cast<float>(Tables.ClearanceRadius * 100.0);
	const float HalfHeight = FMath::Max(static_cast<float>(Tables.ClearanceHeight * 50.0), Radius);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSWaveWorldFree), false);
	return !World->OverlapAnyTestByObjectType(Feet + FVector(0.f, 0.f, WaveFreeLiftCm + HalfHeight), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params);
}

bool FBSWaveWorldGround::SeesPoint(const FVector2D& From, const FVector2D& To) const
{
	if (!World)
	{
		return false;
	}
	const FVector Eye(0.f, 0.f, Tables.SpawnViewHeight * 100.0);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSWaveWorldView), false);
	return !World->LineTraceSingleByObjectType(Hit, BSWaveWorld::ToWorld(From, Origin) + Eye, BSWaveWorld::ToWorld(To, Origin) + Eye,
		FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

FVector BSWaveWorld::ToWorld(const FVector2D& Point, const FVector& Origin)
{
	return Origin + BSUnits::GodotXZToUE(Point.X, Point.Y);
}

FVector2D BSWaveWorld::ToArena(const FVector& Location, const FVector& Origin)
{
	const FVector Rel = Location - Origin;
	return FVector2D(Rel.Y / 100.0, -Rel.X / 100.0); // inverse de GodotXZToUE
}

TArray<FString> BSWaveWorld::SpawnableTypes()
{
	return {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"),
		TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};
}

TSubclassOf<ABSEnemyBase> BSWaveWorld::ClassFor(const FString& TypeId, bool bElite)
{
	if (TypeId == TEXT("faucheur"))
	{
		return bElite ? ABSEliteFaucheur::StaticClass() : ABSPlayFaucheur::StaticClass();
	}
	if (TypeId == TEXT("tireur"))
	{
		return bElite ? ABSEliteTireur::StaticClass() : ABSPlayTireur::StaticClass();
	}
	if (TypeId == TEXT("tank"))
	{
		return bElite ? ABSEliteTank::StaticClass() : ABSPlayTank::StaticClass();
	}
	if (TypeId == TEXT("petard"))
	{
		return bElite ? ABSElitePetard::StaticClass() : ABSPlayPetard::StaticClass();
	}
	if (TypeId == TEXT("fissureur"))
	{
		return bElite ? ABSEliteFissureur::StaticClass() : ABSPlayFissureur::StaticClass();
	}
	if (TypeId == TEXT("soigneur"))
	{
		return bElite ? ABSEliteSoigneur::StaticClass() : ABSPlaySoigneur::StaticClass();
	}
	if (TypeId == TEXT("volant"))
	{
		return bElite ? ABSEliteVolant::StaticClass() : ABSPlayVolant::StaticClass();
	}
	if (TypeId == TEXT("arpenteur"))
	{
		return bElite ? ABSEliteArpenteur::StaticClass() : ABSPlayArpenteur::StaticClass();
	}
	if (TypeId == TEXT("bourdon"))
	{
		return bElite ? ABSEliteBourdon::StaticClass() : ABSPlayBourdon::StaticClass();
	}
	if (TypeId == TEXT("glaneur"))
	{
		return bElite ? ABSEliteGlaneur::StaticClass() : ABSPlayGlaneur::StaticClass();
	}
	return nullptr;
}

bool BSWaveWorld::LoadTables(FBSWaveSelection Selection, FBSWaveTables& Out)
{
	if (Selection.AvailableTypes.Num() == 0)
	{
		Selection.AvailableTypes = SpawnableTypes();
	}
	FBSFlatJson Waves;
	FBSFlatJson Enemies;
	FBSFlatJson Maps;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Maps, Errors); // absent : aucun réglage de carte
	const bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), Enemies, Errors);
	const bool bBuilt = bRead && FBSWaveTables::Build(Waves, Enemies, Maps, Selection, Out, Errors);
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Vagues : %s"), *Error);
	}
	if (bBuilt && Out.MissingTypes.Num() > 0)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("Vagues : types pas encore portés, retirés du tirage : %s"), *FString::Join(Out.MissingTypes, TEXT(", ")));
	}
	return bBuilt;
}

TArray<FVector2D> BSWaveWorld::LivingHeroes(const UWorld* World, const FVector& Origin, TArray<FVector2D>* OutFacings)
{
	TArray<FVector2D> Out;
	if (OutFacings)
	{
		OutFacings->Reset();
	}
	if (!World)
	{
		return Out;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		if (const IBSHeroDamageable* Hero = Cast<IBSHeroDamageable>(Pawn); Hero && !Hero->IsTargetable())
		{
			continue;
		}
		Out.Add(ToArena(Pawn->GetActorLocation(), Origin));
		if (OutFacings)
		{
			// Le regard de la caméra, pas le corps : le boss final arrive à l'écran
			const FRotator View(0.f, Player->GetControlRotation().Yaw, 0.f);
			OutFacings->Add(ToArena(View.Vector(), FVector::ZeroVector));
		}
	}
	return Out;
}

TArray<FBSWaveHazard> BSWaveWorld::ListHazards(const UWorld* World)
{
	TArray<FBSWaveHazard> Out;
	if (!World)
	{
		return Out;
	}
	for (TActorIterator<ABSEliteZone> It(World); It; ++It)
	{
		if (It->IsDangerous())
		{
			FBSWaveHazard& Zone = Out.AddDefaulted_GetRef();
			Zone.Center = It->GetActorLocation();
			Zone.RadiusCm = It->GetRadiusCm();
		}
	}
	for (TActorIterator<ABSCrapaud> It(World); It; ++It)
	{
		for (const FBSCrapaudGroundMark& Puddle : It->GetPuddles())
		{
			FBSWaveHazard& Zone = Out.AddDefaulted_GetRef();
			Zone.Center = Puddle.Center;
			Zone.RadiusCm = Puddle.RadiusCm;
		}
	}
	if (const ABSArenaShift* Traps = ABSArenaShift::Find(World))
	{
		TArray<FVector> Pits;
		const float RadiusCm = Traps->ListPits(Pits);
		for (const FVector& Center : Pits)
		{
			FBSWaveHazard& Zone = Out.AddDefaulted_GetRef();
			Zone.Center = Center;
			Zone.RadiusCm = RadiusCm;
		}
	}
	return Out;
}

TArray<FVector2D> BSWaveWorld::CollectHazards(const UWorld* World, const FVector& Origin)
{
	TArray<FVector2D> Out;
	for (const FBSWaveHazard& Zone : ListHazards(World))
	{
		Out.Add(ToArena(Zone.Center, Origin));
	}
	return Out;
}

void BSWaveWorld::ClearHazards(const UWorld* World)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<ABSEliteZone> It(World); It; ++It)
	{
		It->Extinguish();
	}
}

ABSEnemyBase* BSWaveWorld::SpawnOrder(UWorld* World, const FBSWaveOrder& Order, const FVector& Origin, const FBSWaveWorldGround& Ground,
	const TArray<FVector2D>& Heroes, AActor* SpawnOwner)
{
	const TSubclassOf<ABSEnemyBase> Class = ClassFor(Order.Entry.TypeId, Order.Entry.bElite);
	if (!World || !Class)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Vagues : « %s » n'est pas porté, apparition ignorée"), *Order.Entry.TypeId);
		return nullptr;
	}
	// Face au héros le plus proche : il voit l'ennemi arriver
	FVector2D Look = Order.At * -1.0;
	double Best = 0.0;
	for (int32 i = 0; i < Heroes.Num(); ++i)
	{
		const double Dist = BSWavePlacer::Distance(Heroes[i], Order.At);
		if (i == 0 || Dist < Best)
		{
			Best = Dist;
			Look = Heroes[i] - Order.At;
		}
	}
	const float Yaw = BSUnits::GodotXZToUE(Look.X, Look.Y).Rotation().Yaw;
	const FVector Feet = WaveFeet(Order.At, Origin, Ground);
	const FTransform Xf(FRotator(0.f, Yaw, 0.f), Feet + FVector(0.f, 0.f, WaveCapsuleHalf(Class->GetDefaultObject<ABSEnemyBase>())));
	ABSEnemyBase* Enemy = World->SpawnActorDeferred<ABSEnemyBase>(Class, Xf, SpawnOwner, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return nullptr;
	}
	Enemy->SetArena(Origin);
	Enemy->AISeed = Order.AISeed;
	Enemy->Wave = Order.Wave;
	Enemy->HealthScale = static_cast<float>(Order.HealthScale);
	Enemy->DamageScale = static_cast<float>(Order.DamageScale);
	UBSEliteComponent* Elite = Enemy->FindComponentByClass<UBSEliteComponent>();
	if (Elite)
	{
		Elite->Affix = Order.Entry.Affix;
		Elite->Affix2 = Order.Entry.Affix2;
	}
	// Créée avant FinishSpawning : qui réagit à l'apparition la trouve déjà
	UBSWaveSpawnInfo* Info = NewObject<UBSWaveSpawnInfo>(Enemy);
	Info->Wave = Order.Wave;
	Info->HoldsWave = Order.HoldsWave;
	Info->bAmbush = Order.bAmbush;
	Info->bBossAdd = Order.bBossAdd;
	Info->XpScale = static_cast<float>(Order.XpScale);
	Info->Share = static_cast<float>(Order.Share);
	Info->bElite = Elite != nullptr;
	Info->Affix = Order.Entry.Affix;
	Info->Affix2 = Order.Entry.Affix2;

	Enemy->FinishSpawning(Xf);
	if (Elite)
	{
		// Affixes vérifiés par l'Élite ; sans enemies.json, il reste un ennemi normal
		Info->bElite = Elite->IsPromoted();
		Info->Affix = Elite->Affix;
		Info->Affix2 = Elite->Affix2;
		Info->XpMult = Elite->GetXpMult();
	}
	if (!Info->IsRegistered())
	{
		Info->RegisterComponent();
	}
	return Enemy;
}

void BSWaveWorld::Bring(ABSEnemyBase* Enemy, const FVector2D& Point, const FVector& Origin, const FBSWaveWorldGround& Ground)
{
	if (!Enemy)
	{
		return;
	}
	Enemy->GetCharacterMovement()->StopMovementImmediately();
	Enemy->TeleportTo(WaveFeet(Point, Origin, Ground) + FVector(0.f, 0.f, WaveCapsuleHalf(Enemy)), Enemy->GetActorRotation());
}
