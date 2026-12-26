#include "Match/BSArenaShiftStage.h"

#include "Audio/BSAudioSubsystem.h"
#include "BSMatchShapes.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSEnemyHit.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Data/BSGamePaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSLateAttack.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetFixedZone.h"
#include "Presentation/BSBossStage.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSWaveWorld.h"

namespace
{
	constexpr double ShiftStepS = 1.0 / 60.0;
	constexpr int32 ShiftMostSteps = 8;
	/** Axe de bascule du marteau (cm) : PIVOT_M d'arena_traps.py. */
	constexpr float ShiftPivotCm = 145.f;
	/** Inclinaison du bras au repos, et tout en haut de l'élan (degrés). */
	constexpr float ShiftArmUp = 58.f, ShiftArmHigh = 71.f;
	/** Le bras tombe pendant ce dernier temps de l'annonce (s) : le coup part quand la tête touche le sol. */
	constexpr float ShiftFallS = 0.17f;
	/** Hauteur de l'éclair, dans la fourche du pylône et au-dessus des têtes (cm), et le temps (s) entre deux cassures du trait. */
	constexpr float ShiftArcHighCm = 246.f;
	constexpr double ShiftArcEveryS = 0.085;
	/** Le repère du repos apparaît en ce temps (s). */
	constexpr double ShiftRestInS = 0.5;
	/** Numéros de zone : le sol qui se fend, et le pas d'un repos au suivant. */
	constexpr int32 ShiftBreakZone = 128, ShiftRoundZone = 256;
	/** Clés des zones d'effets des fosses, sous celles des acteurs (ABSVfxWorld::ZoneKey part d'un million). */
	constexpr int32 ShiftPitKey = 990000;
	/** Au-dessus de cette hauteur, un corps en vol n'est pas dans l'acide (cm). */
	constexpr float ShiftWadeCm = 90.f;
	constexpr float ShiftReachUpCm = 260.f;
	/** Tête du marteau couchée au sol : rayon et demi-hauteur (cm). */
	const FVector2D ShiftHead(62.0, 78.0);
	/** Au-delà (cm), un marteau ne lève plus que son onde : un coup toutes les secondes et demie ne doit pas lasser. */
	constexpr float ShiftNearCm = 1900.f;
	/** Les GLB importés regardent +Y d'Unreal (voir BSMatchMarker). */
	constexpr float ShiftModelYawDeg = -90.f;
	/** Une fosse fait partie de l'arène : son encre reste sourde à côté des vraies annonces. */
	constexpr float ShiftPitInk = 0.6f;
	const FLinearColor ShiftStone(0.03f, 0.032f, 0.038f);
	const FLinearColor ShiftIron(0.045f, 0.043f, 0.042f);
	const FLinearColor ShiftAcid(0.018f, 0.032f, 0.008f);

	/** Hauteur enterrée au départ (cm). */
	float ShiftDepth(EBSArenaTrap Kind)
	{
		return Kind == EBSArenaTrap::Hammers ? 560.f : Kind == EBSArenaTrap::Pylons ? 350.f : 95.f;
	}
	/** Corps solide : rayon et demi-hauteur (cm) ; une fosse se traverse. */
	FVector2D ShiftBody(EBSArenaTrap Kind)
	{
		return Kind == EBSArenaTrap::Hammers ? FVector2D(92.0, 105.0) : Kind == EBSArenaTrap::Pylons ? FVector2D(46.0, 150.0) : FVector2D(0.0, 0.0);
	}
	const TCHAR* ShiftSound(EBSArenaTrap Kind, bool bSettle)
	{
		if (Kind == EBSArenaTrap::Hammers) { return bSettle ? TEXT("mue_pose") : TEXT("mue_sort"); }
		if (Kind == EBSArenaTrap::Pits) { return bSettle ? TEXT("mue_fosse") : TEXT("mue_creve"); }
		return bSettle ? TEXT("mue_pylone") : TEXT("mue_sort");
	}
	/** Prises : sons d'audio_cues.json, dits aux alliés par leur nom. */
	const TCHAR* const ShiftCatchOne = TEXT("mue_prise");
	const TCHAR* const ShiftCatchMany = TEXT("mue_prise_groupe");
	void ShiftPlay(const AActor& From, const TCHAR* EventId, const FVector& At)
	{
		if (UBSAudioSubsystem* Audio = From.GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(EventId, At, true); }
	}
}

ABSArenaShift::ABSArenaShift()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

ABSArenaShift* ABSArenaShift::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ABSArenaShift> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed()) { return *It; }
		}
	}
	return nullptr;
}

ABSArenaShift* ABSArenaShift::Ensure(UWorld& World, const FVector& Origin, bool bInHurts, const FString& Place)
{
	if (ABSArenaShift* Known = Find(&World))
	{
		return Known;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABSArenaShift* Made = World.SpawnActor<ABSArenaShift>(ABSArenaShift::StaticClass(), FTransform(Origin), Params);
	if (Made && !Made->Load(Place))
	{
		Made->Destroy();
		return nullptr;
	}
	if (Made) { Made->bHurts = bInHurts; }
	return Made;
}

bool ABSArenaShift::Load(const FString& Place)
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/arena_mue.json")), Json, Errors) || !Rules.Load(Json, Errors, Place))
	{
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Arène changeante : %s"), *Error); }
		return false;
	}
	// Chargés au début de la partie, pas dans l'image où ils sortent du sol
	const auto Model = [&Json](const TCHAR* Key) { return ABSMatchDirector::LoadMarkModel(Json.TextOr(FString(TEXT("models.")) + Key, FString())); };
	HammerBase = Model(TEXT("hammer_base"));
	HammerArm = Model(TEXT("hammer_arm"));
	Pit = Model(TEXT("pit"));
	Pylon = Model(TEXT("pylon"));
	if (!Rules.GetLook().Mark.IsEmpty()) { Chalk = FLinearColor::FromSRGBColor(FColor::FromHex(Rules.GetLook().Mark)); }
	return true;
}

bool ABSArenaShift::Arise(const FString& Boss, uint64 Seed, const FBSArenaShift::FFree& Free, const TArray<FVector2D>& Busy, bool bFormed)
{
	if (!Rules.Add(Boss, Seed, Free, Busy, bFormed))
	{
		return false;
	}
	Build();
	++Serial;
	return true;
}

bool ABSArenaShift::Recall(const FString& Packed)
{
	if (!Rules.Restore(Packed))
	{
		return false;
	}
	Build();
	++Serial;
	return true;
}

void ABSArenaShift::SetAwake(bool bAwake)
{
	if (Rules.IsAwake() != bAwake)
	{
		Rules.SetAwake(bAwake);
		++Serial;
		// Les cycles repartent de zéro : qui a été foudroyé à la vague d'avant peut l'être à nouveau
		for (FPiece& Piece : Pieces)
		{
			Piece.StruckTurn = -1;
			Piece.Struck.Reset();
		}
	}
}

bool ABSArenaShift::Take(const FString& Packed, bool bAwake, float Clock)
{
	if (!Rules.Unpack(Packed))
	{
		return false;
	}
	Rules.Follow(bAwake, static_cast<double>(Clock));
	Build();
	return true;
}

FVector ABSArenaShift::ToWorld(const FVector2D& Point) const
{
	return BSWaveWorld::ToWorld(Point, GetActorLocation());
}

FVector ABSArenaShift::FloorUnder(const FVector2D& Point) const
{
	const FVector At = ToWorld(Point);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSArenaShiftFloor), false, this);
	const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 200.0), At - FVector(0.0, 0.0, 300.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params) && !Hit.bStartPenetrating;
	return bFloor ? Hit.ImpactPoint : At;
}

bool ABSArenaShift::Covers(const FVector& At) const
{
	return Rules.Covers(BSWaveWorld::ToArena(At, GetActorLocation()));
}

bool ABSArenaShift::Reaches(const FVector& At, double MarginM) const
{
	return Rules.Reaches(BSWaveWorld::ToArena(At, GetActorLocation()), MarginM);
}

FVector ABSArenaShift::LandingFor(const UWorld* World, const FVector& At, float BodyCm)
{
	const ABSArenaShift* Traps = Find(World);
	if (!Traps)
	{
		return At;
	}
	const FVector2D Asked = BSWaveWorld::ToArena(At, Traps->GetActorLocation());
	const FVector2D Free = Traps->Rules.Clear(Asked, static_cast<double>(BodyCm) / 100.0);
	if (FVector2D::Distance(Asked, Free) < 0.001)
	{
		return At;
	}
	const FVector Moved = Traps->ToWorld(Free);
	return FVector(Moved.X, Moved.Y, At.Z);
}

float ABSArenaShift::ListPits(TArray<FVector>& Out) const
{
	const FBSTrapTuning* T = Rules.TuningOf(EBSArenaTrap::Pits);
	for (const FPiece& Piece : Pieces)
	{
		if (!Rules.GetSets().IsValidIndex(Piece.Set)) { continue; }
		const FBSTrapSet& Set = Rules.GetSets()[Piece.Set];
		if (Set.Kind == EBSArenaTrap::Pits && Rules.IsAwake() && Rules.IsFormed(Set)) { Out.Add(Piece.Feet); }
	}
	return T ? static_cast<float>(T->RadiusM * 100.0) : 0.f;
}

// --- Construction -----------------------------------------------------------------------------------------------------

void ABSArenaShift::AddMesh(USceneComponent& Parent, UStaticMesh& Mesh)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetStaticMesh(&Mesh);
	Part->SetupAttachment(&Parent);
	Part->SetRelativeRotation(FRotator(0.f, ShiftModelYawDeg, 0.f));
	Part->RegisterComponent();
}

void ABSArenaShift::Build()
{
	const TArray<FBSTrapSet>& Sets = Rules.GetSets();
	for (int32 S = 0; S < Sets.Num(); ++S)
	{
		if (Pieces.ContainsByPredicate([S](const FPiece& P) { return P.Set == S; }))
		{
			continue;
		}
		for (int32 I = 0; I < Sets[S].Spots.Num(); ++I)
		{
			FPiece Piece;
			Piece.Set = S;
			Piece.Unit = I;
			Piece.Feet = FloorUnder(Sets[S].Spots[I]);
			BuildPiece(Sets[S], Piece);
			// Partie reprise ou invité arrivé après coup : en place d'emblée, sans poussière ni bruit
			if (Rules.IsFormed(Sets[S])) { Piece.bBroke = Piece.bSettled = true; }
			Pieces.Add(MoveTemp(Piece));
		}
	}
}

void ABSArenaShift::BuildPiece(const FBSTrapSet& Set, FPiece& Piece)
{
	using EForm = BSMatchShapes::EForm;
	const auto Joint = [this](USceneComponent* Parent, const FVector& At)
	{
		USceneComponent* Made = NewObject<USceneComponent>(this);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(Parent);
		Made->SetRelativeLocation(At);
		Made->RegisterComponent();
		return Made;
	};
	USceneComponent* Base = Joint(Root, Piece.Feet - GetActorLocation());
	Piece.Base = Base;
	// Chaque pièce posée de travers : ni les fosses ni les pylônes ne se répètent
	const float Yaw = static_cast<float>((Piece.Unit * 137 + Set.Spots.Num() * 41) % 360);

	if (Set.Kind == EBSArenaTrap::Hammers)
	{
		USceneComponent* Arm = Joint(Base, FVector(0.0, 0.0, ShiftPivotCm));
		Piece.Arm = Arm;
		if (HammerBase) { AddMesh(*Base, *HammerBase); }
		else
		{
			BSMatchShapes::Add(*this, Base, EForm::Cube, FVector(0, 0, 20), FVector(150, 170, 40), FRotator::ZeroRotator, ShiftStone);
			for (const float Side : {-1.f, 1.f}) { BSMatchShapes::Add(*this, Base, EForm::Cube, FVector(0, 53 * Side, 100), FVector(70, 34, 190), FRotator::ZeroRotator, ShiftStone); }
		}
		if (HammerArm) { AddMesh(*Arm, *HammerArm); }
		else
		{
			BSMatchShapes::Add(*this, Arm, EForm::Cube, FVector(140, 0, 0), FVector(460, 34, 44), FRotator::ZeroRotator, ShiftIron);
			BSMatchShapes::Add(*this, Arm, EForm::Cube, FVector(370, 0, -70), FVector(100, 115, 150), FRotator::ZeroRotator, ShiftIron);
		}
	}
	else if (Set.Kind == EBSArenaTrap::Pits)
	{
		Base->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		if (Pit) { AddMesh(*Base, *Pit); }
		else
		{
			const float Wide = static_cast<float>(Rules.TuningOf(Set.Kind)->RadiusM * 200.0);
			BSMatchShapes::Add(*this, Base, EForm::Sphere, FVector::ZeroVector, FVector(Wide, Wide * 0.94f, 16), FRotator::ZeroRotator, ShiftAcid);
			for (int32 I = 0; I < 11; ++I)
			{
				const float Turn = 32.7f * static_cast<float>(I);
				BSMatchShapes::Add(*this, Base, EForm::Cube, FRotator(0.f, Turn, 0.f).Vector() * (Wide * 0.52f) + FVector(0, 0, 8), FVector(24, 78, 46),
					FRotator(-28.f, Turn, 0.f), ShiftStone);
			}
		}
	}
	else
	{
		Base->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		if (Pylon) { AddMesh(*Base, *Pylon); }
		else
		{
			BSMatchShapes::Add(*this, Base, EForm::Cube, FVector(0, 0, 40), FVector(70, 86, 80), FRotator::ZeroRotator, ShiftStone);
			for (const float Side : {-1.f, 1.f}) { BSMatchShapes::Add(*this, Base, EForm::Cube, FVector(0, 38 * Side, 190), FVector(34, 15, 270), FRotator::ZeroRotator, ShiftIron); }
		}
	}

	if (Set.Kind != EBSArenaTrap::Hammers)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Base);
		Lamp->SetRelativeLocation(FVector(0.0, 0.0, Set.Kind == EBSArenaTrap::Pylons ? ShiftArcHighCm : 70.f));
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetAttenuationRadius(Set.Kind == EBSArenaTrap::Pylons ? 620.f : 420.f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		Piece.Lamp = Lamp;
	}

	const FVector2D Size = ShiftBody(Set.Kind);
	if (Size.X > 0.0)
	{
		Piece.Body = MakeBody(Piece.Feet, Size);
		if (Set.Kind == EBSArenaTrap::Hammers) { Piece.Head = MakeBody(Piece.Feet, ShiftHead); }
	}

}

// --- Image ------------------------------------------------------------------------------------------------------------

void ABSArenaShift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Accumulated += static_cast<double>(DeltaSeconds);
	TArray<FBSTrapStrike> Hits;
	int32 Steps = 0;
	while (Accumulated >= ShiftStepS && Steps < ShiftMostSteps)
	{
		Accumulated -= ShiftStepS;
		++Steps;
		Rules.Step(ShiftStepS, Hits);
	}
	if (Steps == ShiftMostSteps) { Accumulated = 0.0; }
	for (const FBSTrapStrike& Hit : Hits)
	{
		if (bHurts) { Strike(Hit); }
	}
	FVector At;
	int32 Caught = 0;
	if (bHurts && Catch.Step(static_cast<double>(DeltaSeconds), Rules.GetLook().CatchS, At, Caught))
	{
		// Le directeur le joue ici et le dit aux alliés, qui montrent le même éclat (ShowCatch)
		const TCHAR* Name = Caught >= FBSTrapCatch::Group ? ShiftCatchMany : ShiftCatchOne;
		for (TActorIterator<ABSMatchDirector> It(GetWorld()); It; ++It) { It->TeamSound(Name, true, At, true); break; }
	}
	for (FPiece& Piece : Pieces)
	{
		if (!Rules.GetSets().IsValidIndex(Piece.Set)) { continue; }
		const FBSTrapSet& Set = Rules.GetSets()[Piece.Set];
		Rise(Piece, Set, DeltaSeconds);
		Show(Piece, Set);
	}
}

void ABSArenaShift::Rise(FPiece& Piece, const FBSTrapSet& Set, float DeltaSeconds)
{
	USceneComponent* Base = Piece.Base.Get();
	if (!Base)
	{
		return;
	}
	// L'un après l'autre : l'œil suit, et la caméra a le temps de les trouver
	const float Late = 0.14f * static_cast<float>(Piece.Unit);
	const float Whole = 1.f - 0.14f * static_cast<float>(FMath::Max(Set.Spots.Num() - 1, 0));
	const float K = FMath::Clamp((Rules.FormK(Set) - Late) / FMath::Max(Whole, 0.2f), 0.f, 1.f);
	const FVector Home = Piece.Feet - GetActorLocation();
	const bool bFirst = Piece.Unit == 0;
	if (K > 0.f && !Piece.bBroke)
	{
		Piece.bBroke = true;
		ShiftPlay(*this, ShiftSound(Set.Kind, false), Piece.Feet);
		if (bFirst) { Feel(Rules.GetLook().RiseShake); }
		if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
		{
			Vfx->Play(Piece.Feet, 0.9f, [&Piece](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::CorpseFall(Sim, Cfg, Piece.Feet, 0.55f, 1.2f, false); }, 2);
		}
	}
	if (K >= 1.f && !Piece.bSettled)
	{
		Piece.bSettled = true;
		ShiftPlay(*this, ShiftSound(Set.Kind, true), Piece.Feet);
		if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
		{
			Vfx->Play(Piece.Feet, 1.1f, [&Piece, bFirst](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::CorpseFall(Sim, Cfg, Piece.Feet, 0.8f, 1.4f, bFirst); }, 2);
		}
		ABSAaaWorld::Shock(this, TEXT("mue"), Piece.Feet, 180.f);
		Feel(Rules.GetLook().RiseShake * 0.5f);
	}
	if (K < 1.f)
	{
		if (K > 0.f) { ShowBreak(Piece, Set, K); }
		// Arraché par à-coups, comme hissé cran par cran, puis il dépasse d'un doigt et retombe
		const float Notch = (FMath::FloorToFloat(K * 5.f) + FMath::InterpEaseOut(0.f, 1.f, FMath::Frac(K * 5.f), 3.f)) / 5.f;
		const float Up = K > 0.9f ? 1.f + 0.02f * FMath::Sin((K - 0.9f) * 10.f * PI) : Notch * 1.02f;
		const float Shake = K > 0.f ? 2.5f * FMath::Sin(K * 190.f + 2.1f * static_cast<float>(Piece.Unit)) : 0.f;
		Base->SetRelativeLocation(Home + FVector(Shake, -Shake * 0.6f, (FMath::Min(Up, 1.02f) - 1.f) * ShiftDepth(Set.Kind)));
		Base->SetVisibility(K > 0.f, true);
		return;
	}
	Base->SetRelativeLocation(Home);
	Base->SetVisibility(true, true);
	Harden(Piece.Body.Get());
}

UCapsuleComponent* ABSArenaShift::MakeBody(const FVector& Feet, const FVector2D& Size)
{
	UCapsuleComponent* Body = NewObject<UCapsuleComponent>(this);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Body->SetCollisionObjectType(ECC_WorldStatic);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // il ne tire jamais la caméra vers le héros
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetCapsuleSize(static_cast<float>(Size.X), static_cast<float>(Size.Y));
	Body->SetupAttachment(Root);
	Body->SetRelativeLocation(Feet - GetActorLocation() + FVector(0.0, 0.0, Size.Y));
	Body->RegisterComponent();
	return Body;
}

void ABSArenaShift::Harden(UCapsuleComponent* Body) const
{
	if (!Body || Body->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
	{
		return;
	}
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSArenaShiftBody), false, this);
	if (!GetWorld()->OverlapAnyTestByObjectType(Body->GetComponentLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius() + 6.f, Body->GetScaledCapsuleHalfHeight()), Params))
	{
		Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

void ABSArenaShift::Show(FPiece& Piece, const FBSTrapSet& Set)
{
	const FBSTrapTuning* T = Rules.TuningOf(Set.Kind);
	const FBSTrapBeat Beat = Piece.Unit < Rules.UnitsOf(Set) ? Rules.BeatOf(Set, Piece.Unit) : FBSTrapBeat();
	const bool bNew = Beat.Phase != Piece.Shown;
	Piece.Shown = Beat.Phase;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!T)
	{
		return;
	}
	if (!Rules.IsFormed(Set)) { Piece.RestFrom = Now; }
	if (bNew && Beat.Phase == EBSTrapPhase::Rest)
	{
		Piece.RestFrom = Now;
		++Piece.Round;
	}
	const FBSTrapStrike Where = Rules.StrikeOf(Set, Piece.Unit, Beat.Turn);
	if (Beat.Phase == EBSTrapPhase::Rest && Rules.IsFormed(Set) && Piece.Unit < Rules.UnitsOf(Set)) { ShowRest(Piece, Where); }
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	UPointLightComponent* Lamp = Piece.Lamp.Get();

	if (Set.Kind == EBSArenaTrap::Hammers)
	{
		if (USceneComponent* Arm = Piece.Arm.Get())
		{
			const double Aim = Rules.AimOf(Set, Piece.Unit);
			const FVector Way = ToWorld(FVector2D(FMath::Cos(Aim), FMath::Sin(Aim))) - ToWorld(FVector2D(0.0, 0.0));
			float Pitch = ShiftArmUp;
			if (Beat.Phase == EBSTrapPhase::Rest && Beat.Turn > 0)
			{
				// Le cliquet le remonte cran par cran après chaque coup
				const float Lift = FMath::Clamp(Beat.K / 0.3f, 0.f, 1.f);
				const float Teeth = (FMath::FloorToFloat(Lift * 6.f) + FMath::InterpEaseOut(0.f, 1.f, FMath::Frac(Lift * 6.f), 3.f)) / 6.f;
				Pitch = ShiftArmUp * FMath::Min(Teeth, 1.f);
			}
			else if (Beat.Phase == EBSTrapPhase::Warn)
			{
				const float FallK = ShiftFallS / FMath::Max(static_cast<float>(T->WarnS), ShiftFallS * 2.f);
				const float Wind = FMath::Clamp(Beat.K / (1.f - FallK), 0.f, 1.f);
				const float Drop = FMath::Clamp((Beat.K - 1.f + FallK) / FallK, 0.f, 1.f);
				const float High = FMath::InterpEaseInOut(ShiftArmUp, ShiftArmHigh, Wind, 2.f) + 0.7f * Wind * FMath::Sin(static_cast<float>(Now) * 46.f);
				Pitch = FMath::Lerp(High, 0.f, Drop * Drop * Drop);
			}
			else if (Beat.Phase == EBSTrapPhase::Live)
			{
				// Rebond court de la tête sur la pierre
				const float Hop = FMath::Clamp(Beat.K / 0.3f, 0.f, 1.f);
				Pitch = 4.5f * FMath::Sin(Hop * PI) * (1.f - Hop);
			}
			Arm->SetRelativeRotation(FRotator(Pitch, FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)), 0.f));
		}
		const FVector At = ToWorld(Where.From) * FVector(1.0, 1.0, 0.0) + FVector(0.0, 0.0, Piece.Feet.Z);
		if (bNew && Beat.Phase == EBSTrapPhase::Warn) { ShiftPlay(*this, TEXT("mue_marteau_arme"), Piece.Feet); }
		if (bNew && Beat.Phase == EBSTrapPhase::Live)
		{
			const float RadiusCm = static_cast<float>(T->RadiusM * 100.0);
			ShiftPlay(*this, TEXT("mue_marteau"), At);
			ABSAaaWorld::Shock(this, TEXT("mue"), At, RadiusCm);
			const APlayerCameraManager* Eye = UGameplayStatics::GetPlayerCameraManager(this, 0);
			if (Vfx && (!Eye || FVector::Dist2D(Eye->GetCameraLocation(), At) < ShiftNearCm))
			{
				Vfx->Play(At, 0.8f, [this, &At, RadiusCm](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
				{
					if (Chalk.A > 0.f) { BSVfxRecipes::TrapSlam(Sim, Cfg, Chalk, At, RadiusCm); }
					else { BSVfxRecipes::BossDisc(Sim, Cfg, Cfg.SignatureOf(TEXT("contremaitre")), At, RadiusCm, false); }
				}, 2);
			}
			const APlayerController* Local = GetWorld()->GetFirstPlayerController();
			if (const APawn* Hero = Local ? Local->GetPawn() : nullptr)
			{
				const FBSTrapLook& Look = Rules.GetLook();
				Feel(FBSVfxConfig::FeltTrauma(Look.HammerShake, Look.HammerFeltM, static_cast<float>(FVector::Dist2D(Hero->GetActorLocation(), At)) / 100.f, 0.f));
			}
		}
		if (UCapsuleComponent* Head = Piece.Head.Get())
		{
			// Couchée, la tête barre le passage ; relevée, on passe dessous
			if (Beat.Phase != EBSTrapPhase::Live) { Head->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			else
			{
				if (bNew) { Head->SetWorldLocation(At + FVector(0.0, 0.0, ShiftHead.Y)); }
				Harden(Head);
			}
		}
		if (Beat.Phase == EBSTrapPhase::Warn) { ShowZone(Piece, Where, Beat, BSVfxDanger::Arrival(TEXT("faucheur"))); }
		return;
	}

	if (Set.Kind == EBSArenaTrap::Pits)
	{
		const float RadiusCm = static_cast<float>(T->RadiusM * 100.0);
		const FLinearColor Acid = Vfx ? BSVfxRecipes::ZoneKindOf(Vfx->GetConfig(), TEXT("poison")).Color : FLinearColor(0.42f, 0.86f, 0.1f);
		const bool bLive = Beat.Phase == EBSTrapPhase::Live;
		// Un gargouillis grave à la place de chaque fosse : on entend laquelle monte sans la regarder
		const double BoilS = Rules.GetLook().CrackleS * 2.0;
		if (bNew && Beat.Phase == EBSTrapPhase::Warn) { ShiftPlay(*this, TEXT("mue_fosse_bout"), Piece.Feet); }
		if (bNew && bLive)
		{
			Piece.NextCrackle = Now + BoilS;
			ShiftPlay(*this, TEXT("mue_fosse"), Piece.Feet);
		}
		else if (bLive && BoilS > 0.0 && Now >= Piece.NextCrackle)
		{
			Piece.NextCrackle = Now + BoilS;
			ShiftPlay(*this, TEXT("mue_fosse_bout"), Piece.Feet);
		}
		Burn(Piece, bLive, RadiusCm);
		if (Beat.Phase != EBSTrapPhase::Rest) { ShowZone(Piece, Where, Beat, FLinearColor(Acid.R * ShiftPitInk, Acid.G * ShiftPitInk, Acid.B * ShiftPitInk, Acid.A)); }
		if (Lamp)
		{
			const float Breath = 0.8f + 0.2f * FMath::Sin(static_cast<float>(Now) * 1.7f + 2.f * static_cast<float>(Piece.Unit));
			const float Out = Rules.IsFormed(Set) ? 1.f : 0.f;
			Lamp->SetLightColor(BSVfxDanger::Seen(Acid));
			Lamp->SetIntensity(Out * Breath * (bLive ? 5.f : Beat.Phase == EBSTrapPhase::Warn ? 1.2f + 3.f * Beat.K : 1.2f));
		}
		return;
	}

	// Pylônes : chacun porte le côté qui part de lui
	const FLinearColor Volt = Vfx ? BSVfxRecipes::ZoneKindOf(Vfx->GetConfig(), TEXT("foudre")).Color : FLinearColor(0.12f, 0.42f, 1.f);
	if (bNew && Beat.Phase == EBSTrapPhase::Warn) { ShiftPlay(*this, TEXT("mue_pylone_charge"), Piece.Feet); }
	if (bNew && Beat.Phase == EBSTrapPhase::Live) { ShiftPlay(*this, TEXT("mue_foudre"), (ToWorld(Where.From) + ToWorld(Where.To)) * 0.5); }
	if (Beat.Phase != EBSTrapPhase::Rest)
	{
		ShowZone(Piece, Where, Beat, Volt);
		const bool bLive = Beat.Phase == EBSTrapPhase::Live;
		// Le claquement ne dure pas : tant que la foudre blesse, on l'entend
		const double CrackleS = Rules.GetLook().CrackleS;
		if (bNew) { Piece.NextCrackle = Now + CrackleS * 0.5; }
		else if (bLive && CrackleS > 0.0 && Now >= Piece.NextCrackle)
		{
			Piece.NextCrackle = Now + CrackleS;
			ShiftPlay(*this, TEXT("mue_foudre_tient"), (ToWorld(Where.From) + ToWorld(Where.To)) * 0.5);
		}
		ShowArc(Piece, Where, Beat);
	}
	if (Lamp)
	{
		// Le pylône qui reçoit la foudre s'allume avec celui qui la lance
		const int32 Sides = Rules.UnitsOf(Set);
		float Power = Rules.IsFormed(Set) ? 1.2f : 0.f;
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			if (Side != Piece.Unit && (Side + 1) % Set.Spots.Num() != Piece.Unit) { continue; }
			const FBSTrapBeat Other = Rules.BeatOf(Set, Side);
			if (Other.Phase == EBSTrapPhase::Warn) { Power = FMath::Max(Power, 6.f + 20.f * Other.K); }
			if (Other.Phase == EBSTrapPhase::Live) { Power = FMath::Max(Power, 34.f); }
		}
		if (ABSAaaWorld::IsPhotosensitive(this)) { Power = FMath::Min(Power, 14.f); }
		Lamp->SetLightColor(BSVfxDanger::Seen(Volt));
		Lamp->SetIntensity(Power);
	}
}

void ABSArenaShift::ShowArc(const FPiece& Piece, const FBSTrapStrike& Where, const FBSTrapBeat& Beat)
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (!Vfx)
	{
		return;
	}
	const FVector Up(0.0, 0.0, Piece.Feet.Z + ShiftArcHighCm);
	const FVector A = ToWorld(Where.From) * FVector(1.0, 1.0, 0.0) + Up, B = ToWorld(Where.To) * FVector(1.0, 1.0, 0.0) + Up;
	const bool bLive = Beat.Phase == EBSTrapPhase::Live;
	// L'annonce est un trait posé qui s'épaissit ; la foudre qui blesse se brise sans cesse, sauf en effets réduits
	const int32 Shape = bLive && !ABSAaaWorld::IsPhotosensitive(this) ? static_cast<int32>(FMath::Fmod(GetWorld()->GetTimeSeconds() / ShiftArcEveryS, 4096.0)) : 1;
	Vfx->Sustain(static_cast<float>(Piece.Feet.Z), [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		BSVfxRecipes::TrapArc(Sim, Cfg, A, B, BSVfxRecipes::ZoneKindOf(Cfg, TEXT("foudre")).Color, Beat.K, bLive, Shape);
	});
}

void ABSArenaShift::ShowCatch(const UObject* Context, const FString& Sound, const FVector& At)
{
	const bool bMany = Sound == ShiftCatchMany;
	ABSVfxWorld* Vfx = bMany || Sound == ShiftCatchOne ? ABSVfxWorld::Find(Context) : nullptr;
	if (!Vfx)
	{
		return;
	}
	const ABSArenaShift* Traps = Find(Vfx->GetWorld());
	const FLinearColor Bone = Traps && Traps->Chalk.A > 0.f ? Traps->Chalk : FLinearColor(0.68f, 0.55f, 0.37f);
	Vfx->Play(At, 0.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::TrapCatch(Sim, Cfg, Bone, At, bMany ? FBSTrapCatch::Group : 1); }, 1);
}

void ABSArenaShift::Burn(FPiece& Piece, bool bOn, float RadiusCm)
{
	ABSVfxWorld* Vfx = Piece.bBurning != bOn ? ABSVfxWorld::Find(this) : nullptr;
	if (!Vfx)
	{
		return;
	}
	Piece.bBurning = bOn;
	const int32 Key = ShiftPitKey + Piece.Unit;
	Vfx->Play(Piece.Feet, 0.5f, [&Piece, bOn, RadiusCm, Key](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		if (bOn) { Sim.StartZone(BSVfxRecipes::MakeZone(BSVfxRecipes::ZoneKindOf(Cfg, TEXT("poison")), Key, Piece.Feet, RadiusCm * 0.94f, -1.f)); }
		else { Sim.StopZone(Key); }
	}, 1);
}

namespace
{
	/** Zone montrée d'un coup : exactement là où il touche le corps d'un héros. */
	FBSAaaZoneMark ShiftMark(const FBSTrapStrike& Where, const FVector& Middle, const FVector& Dir)
	{
		const FBSTrapMark Place = FBSTrapMark::Of(Where, BSDangerRules::HeroRadiusCm / 100.0);
		FBSAaaZoneMark Mark;
		Mark.Shape = Place.bLane ? 3 : 0;
		Mark.Center = Middle;
		if (Place.bLane) { Mark.Dir = Dir; }
		Mark.HalfAlong = static_cast<float>(Place.AlongM * 100.0);
		Mark.HalfAcross = static_cast<float>(Place.AcrossM * 100.0);
		return Mark;
	}
}

void ABSArenaShift::ShowZone(FPiece& Piece, const FBSTrapStrike& Where, const FBSTrapBeat& Beat, const FLinearColor& Color)
{
	const bool bLive = Beat.Phase == EBSTrapPhase::Live;
	const bool bPit = Where.Kind == EBSArenaTrap::Pits;
	const FVector From = ToWorld(Where.From), To = ToWorld(Where.To);
	const FVector Middle((From.X + To.X) * 0.5, (From.Y + To.Y) * 0.5, Piece.Feet.Z);
	FBSAaaZoneMark Mark = ShiftMark(Where, Middle, (To - From).GetSafeNormal2D());
	// La flaque garde sa matière, et sa margelle prend la pierre des pièges
	const bool bOwn = Chalk.A > 0.f;
	Mark.Color = bOwn && !bPit ? Chalk : Color;
	if (bOwn && bPit) { Mark.RimColor = Chalk; }
	if (bOwn) { Mark.Glow = Rules.GetLook().Glow; }
	Mark.Progress = bLive ? 1.f : Beat.K;
	Mark.bPersistent = bLive;
	Mark.bBoil = bPit;
	// Une fosse s'emplit, elle n'explose pas
	Mark.Flash = bLive || bPit ? 0.f : 1.f;
	// Du repère au danger : les mêmes dalles montent, sans saut
	const float Rest = Rules.GetLook().RestShare;
	if (Rest > 0.f && !bLive) { Mark.Share = FMath::Lerp(Rest, 1.f, FMath::Clamp(Beat.K * 5.f, 0.f, 1.f)); }
	Mark.Seed = 17 + Piece.Set * 40 + Piece.Unit;
	ABSAaaWorld::FeedZone(this, (Piece.Round % 1024) * ShiftRoundZone + Piece.Set * 16 + Piece.Unit, Mark);
}

void ABSArenaShift::ShowRest(FPiece& Piece, const FBSTrapStrike& Where)
{
	const float In = static_cast<float>(FMath::Clamp((GetWorld()->GetTimeSeconds() - Piece.RestFrom) / ShiftRestInS, 0.0, 1.0));
	const float Share = Rules.GetLook().RestShare * In;
	if (Share <= 0.f || Chalk.A <= 0.f)
	{
		return;
	}
	const FVector From = ToWorld(Where.From), To = ToWorld(Where.To);
	FBSAaaZoneMark Mark = ShiftMark(Where, FVector((From.X + To.X) * 0.5, (From.Y + To.Y) * 0.5, Piece.Feet.Z), (To - From).GetSafeNormal2D());
	Mark.Color = Chalk;
	Mark.Glow = Rules.GetLook().Glow;
	Mark.Flash = 0.f;
	Mark.Share = Share;
	Mark.bDormant = true;
	Mark.Seed = 17 + Piece.Set * 40 + Piece.Unit;
	ABSAaaWorld::FeedZone(this, (Piece.Round % 1024) * ShiftRoundZone + Piece.Set * 16 + Piece.Unit, Mark);
}

void ABSArenaShift::ShowBreak(const FPiece& Piece, const FBSTrapSet& Set, float K)
{
	const FBSTrapTuning* T = Rules.TuningOf(Set.Kind);
	const float Share = Rules.GetLook().BreakShare;
	if (!T || Share <= 0.f || Chalk.A <= 0.f)
	{
		return;
	}
	FBSAaaZoneMark Mark;
	Mark.Center = Piece.Feet;
	Mark.HalfAlong = Mark.HalfAcross = static_cast<float>(T->FootM * 100.0) + BSDangerRules::HeroRadiusCm;
	Mark.Color = Chalk;
	Mark.Glow = Rules.GetLook().Glow;
	Mark.Progress = K;
	Mark.Share = Share;
	Mark.bDormant = true;
	Mark.Seed = 61 + Piece.Set * 40 + Piece.Unit;
	ABSAaaWorld::FeedZone(this, ShiftBreakZone + Piece.Set * 16 + Piece.Unit, Mark);
}

void ABSArenaShift::Feel(float Trauma) const
{
	if (Trauma <= 0.01f)
	{
		return;
	}
	if (UBSBossStage* Shaker = GetWorld()->GetSubsystem<UBSBossStage>()) { Shaker->AddShake(Trauma); }
	const APlayerController* Local = GetWorld()->GetFirstPlayerController();
	const APawn* Hero = Local ? Local->GetPawn() : nullptr;
	if (UBSMatchHeroRig* Rig = Hero ? UBSMatchHeroRig::Of(Hero) : nullptr) { Rig->RumbleBy(Trauma); }
}

// --- Coups ------------------------------------------------------------------------------------------------------------

void ABSArenaShift::Strike(const FBSTrapStrike& Hit)
{
	const FBSTrapTuning* T = Rules.TuningOf(Hit.Kind);
	FPiece* Piece = Pieces.FindByPredicate([&Hit](const FPiece& P) { return P.Set == Hit.Set && P.Unit == Hit.Unit; });
	if (!T || !Piece)
	{
		return;
	}
	const bool bOnce = Hit.Kind == EBSArenaTrap::Pylons; // foudroyé une fois par passage, à l'instant où l'on touche l'éclair
	const bool bAcid = Hit.Kind == EBSArenaTrap::Pits;
	if (Piece->StruckTurn != Hit.Turn)
	{
		Piece->StruckTurn = Hit.Turn;
		Piece->Struck.Reset();
	}
	const FVector Origin = GetActorLocation();
	const double FloorZ = Piece->Feet.Z;
	const auto Touches = [&](const AActor& Body)
	{
		const double FeetZ = Body.GetActorLocation().Z - Body.GetSimpleCollisionHalfHeight();
		return FeetZ - FloorZ < (bAcid ? ShiftWadeCm : ShiftReachUpCm)
			&& Hit.Hits(BSWaveWorld::ToArena(Body.GetActorLocation(), Origin), Body.GetSimpleCollisionRadius() / 100.0);
	};
	const auto Origins = [&](const AActor& Body)
	{
		// Le recul repousse hors du trait de foudre ou loin de la tête du marteau
		const FVector From = ToWorld(Hit.From), To = ToWorld(Hit.To);
		return Hit.Kind == EBSArenaTrap::Pylons ? FMath::ClosestPointOnSegment(Body.GetActorLocation() * FVector(1.0, 1.0, 0.0), From * FVector(1.0, 1.0, 0.0), To * FVector(1.0, 1.0, 0.0)) + FVector(0.0, 0.0, FloorZ) : From;
	};

	const FVector A = ToWorld(Hit.From), B = ToWorld(Hit.To);
	const float ReachCm = static_cast<float>(FVector::Dist2D(A, B) * 0.5 + Hit.RadiusM * 100.0 + 260.0);
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSArenaShiftStrike), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, (A + B) * 0.5 + FVector(0.0, 0.0, 100.0), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ReachCm), Params);
	TSet<AActor*> Done;
	TArray<AActor*> Heroes;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Body = Overlap.GetActor();
		if (!Body || Done.Contains(Body)) { continue; }
		Done.Add(Body);
		if (Cast<IBSHeroDamageable>(Body)) { Heroes.Add(Body); continue; }
		if (!Touches(*Body) || (bOnce && Piece->Struck.Contains(Body->GetUniqueID()))) { continue; }
		if (ABSBossBase* Boss = Cast<ABSBossBase>(Body))
		{
			if (Boss->IsDead()) { continue; }
			// Un marteau ou la foudre compte dans sa jauge de déséquilibre comme un coup simple ; l'acide, jamais
			// Tous pièges confondus, un boss n'y laisse qu'une petite part de sa vie : le combat reste celui du héros
			float& Taken = BossTaken.FindOrAdd(Body);
			const float Weak = FMath::Max(Boss->TrapWeakness(), 0.01f);
			const float Hurt = Rules.BossRoom(Rules.DamageOf(Hit, EBSTrapVictim::Boss, Boss->GetMaxHealth()) * Weak, Boss->GetMaxHealth(), Taken) / Weak;
			if (Hurt <= 0.f) { continue; }
			Taken += Boss->ApplyResolvedHit(Hurt, Origins(*Body), bAcid ? TEXT("mue_acide") : TEXT("mue"), nullptr);
		}
		else if (ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Body))
		{
			if (Foe->IsDead() || Foe->IsLeaving() || Foe->IsInvulnerableNow()) { continue; }
			const UBSWaveSpawnInfo* Info = UBSWaveSpawnInfo::Of(Foe);
			// Poussé dedans par un héros : il y perd bien plus (pushed_mult) et l'élimination est à lui. Attiré : à celui qu'il poursuivait, une fois sur deux (chase_credit)
			AActor* Pusher = Foe->RecentPusher(static_cast<float>(Rules.PushCreditS));
			AActor* Owed = Pusher;
			const float Hurt = Rules.DamageOf(Hit, Info && Info->bElite ? EBSTrapVictim::Elite : EBSTrapVictim::Foe, Foe->GetMaxHealth(), Pusher != nullptr);
			AActor* Prey = Foe->GetLookTarget();
			if (!Owed && Prey && ABSEnemyBase::IsHero(Prey) && Hurt >= Foe->GetHealth() && Rules.CreditsChase(Prey->GetUniqueID())) { Owed = Prey; }
			Foe->ApplyResolvedHit(Hurt, bAcid ? 0.f : T->PushMS, Origins(*Body), true, Owed, TEXT("mue"));
			if (Pusher && Foe->IsDead()) { Catch.Note(FVector(Body->GetActorLocation().X, Body->GetActorLocation().Y, FloorZ)); }
			if (T->StunS > 0.f && !Foe->IsDead() && Foe->CanBeStunned()) { Foe->StunFromItem(T->StunS); }
		}
		else { continue; }
		if (bOnce) { Piece->Struck.Add(Body->GetUniqueID()); }
	}

	if (Heroes.Num() == 0)
	{
		return;
	}
	// Tout capturé par valeur : chez l'hôte, le coup d'un invité ne se joue qu'après le temps du trajet
	const FBSNetFixedZone Zone(FBSNetFixedZone::FInside([Hit, Origin](const AActor& Body)
	{
		return Hit.Hits(BSWaveWorld::ToArena(Body.GetActorLocation(), Origin), Body.GetSimpleCollisionRadius() / 100.0);
	}));
	for (AActor* Body : Heroes)
	{
		if (!Touches(*Body) || (bOnce && Piece->Struck.Contains(Body->GetUniqueID()))) { continue; }
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(Body);
		FBSEnemyHitPacket Packet;
		Packet.Damage = Rules.DamageOf(Hit, EBSTrapVictim::Hero, Rig ? Rig->GetMaxHealth() : 100.f);
		Packet.Knockback = bAcid ? 0.f : BSUnits::Meters(T->PushMS);
		Packet.From = Origins(*Body);
		Packet.DamageType = bAcid ? TEXT("poison") : bOnce ? TEXT("foudre") : TEXT("physique");
		Packet.bArea = true;
		Packet.bSoft = bAcid;
		Packet.Tag = TEXT("hazard");
		if (bOnce) { Piece->Struck.Add(Body->GetUniqueID()); }
		Cast<IBSHeroDamageable>(Body)->ReceiveEnemyHit(Packet);
	}
}
