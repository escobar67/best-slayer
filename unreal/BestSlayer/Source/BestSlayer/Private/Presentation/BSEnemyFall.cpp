#include "Presentation/BSEnemyFall.h"

#include "Animation/BSCrowdVariety.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Presentation/BSBossRemains.h"
#include "Presentation/BSClipAnimInstance.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxWorld.h"

namespace BSEnemyFallDetail
{
	const TCHAR* const Block = TEXT("enemy_ragdoll");
	constexpr double MetreCm = 100.0;
	/** Rayons vers les murs, leur portée et leur hauteur au-dessus du sol : un muret arrête aussi un corps qui glisse. */
	constexpr int32 WallRays = 24;
	constexpr double WallRangeCm = 1000.0;
	/** Dans le dos du coup, il ne fait que s'adosser. */
	constexpr double WallBackCm = 250.0;
	constexpr double WallUpCm = 30.0;
	/** Le sol se cherche sous le corps qui bouge, pas à chaque image. */
	constexpr float FloorEveryS = 0.08f;
	constexpr double FloorDownCm = 600.0;
	/** Un ennemi tué enfoui perce le sol en ce temps, comme sa mort animée (FBSFissureurBrain::CorpseRise). */
	constexpr double SurfaceS = 0.1;
	/** En dessous, une patte qui passe un peu sous la dalle, pas un corps enterré. */
	constexpr double BuriedMinCm = 40.0;

	TAutoConsoleVariable<int32> CVarFalls(TEXT("bs.Anim.Pantins"),
		1,
		TEXT("1 (défaut) : les petits ennemis tués tombent en pantin (feedback.json > enemy_ragdoll). 0 : clip de mort pour tous."),
		ECVF_Default);

	/** Réglages d'un type, seuls : la chute les relit par leur nom à chaque mort. */
	const FBSFlatJson& Sheet(const FString& Id)
	{
		static const FBSFlatJson All = []
		{
			FBSFlatJson Whole, Kept;
			TArray<FString> Errors;
			BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Whole, Errors);
			for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Warning, TEXT("Pantins : %s"), *Error); }
			for (const FBSFlatJson::FEntry& Entry : Whole.Entries)
			{
				if (Entry.Key.StartsWith(TEXT("enemy_ragdoll."))) { Kept.Entries.Add(Entry); }
			}
			return Kept;
		}();
		// Chacun à sa propre adresse : un type ajouté ne déplace pas ceux que l'appelant lit encore
		static TMap<FString, TUniquePtr<FBSFlatJson>> PerType;
		if (const TUniquePtr<FBSFlatJson>* Known = PerType.Find(Id)) { return **Known; }
		TUniquePtr<FBSFlatJson> Mine = MakeUnique<FBSFlatJson>();
		const FString Types(TEXT("enemy_ragdoll.types."));
		for (const FBSFlatJson::FEntry& Entry : All.Entries)
		{
			if (!Entry.Key.StartsWith(Types) || Entry.Key.StartsWith(Types + Id + TEXT("."))) { Mine->Entries.Add(Entry); }
		}
		return *PerType.Add(Id, MoveTemp(Mine));
	}

	FString Key(const TCHAR* Name) { return FString(Block) + TEXT(".") + Name; }

	/** Dépouilles en scène, de la plus ancienne à la plus récente : une chute ne se pose que sur les précédentes. */
	TArray<FBSEnemyFall*>& Fallen()
	{
		static TArray<FBSEnemyFall*> All;
		return All;
	}

	FQuat ToQuat(const FBSPoseQuat& Q) { return FQuat(Q.X, Q.Y, Q.Z, Q.W); }
}

void FBSEnemyFall::Preload(const FString& Kind)
{
	BSEnemyFallDetail::Sheet(FString());
	BSEnemyFallDetail::Sheet(Kind);
}

float FBSEnemyFall::LatestDissolveS()
{
	return BSEnemyFallDetail::Sheet(FString()).NumberOr(BSEnemyFallDetail::Key(TEXT("dissolve_latest_s")), 2.2f);
}

float FBSEnemyFall::FreshBlowS()
{
	return BSEnemyFallDetail::Sheet(FString()).NumberOr(BSEnemyFallDetail::Key(TEXT("blow_fresh_s")), 0.25f);
}

bool FBSEnemyFall::MayDissolve(float AgeS) const
{
	using namespace BSEnemyFallDetail;
	const FBSFlatJson& Json = Sheet(FString());
	return AgeS >= Json.NumberOr(Key(TEXT("dissolve_at_s")), 1.35f) && LainS >= Json.NumberOr(Key(TEXT("dissolve_rest_s")), 0.3f);
}

bool FBSEnemyFall::Begin(ABSEnemyBase& Enemy, const FVector& Blow, bool bHeavy, const FVector& Carried, int64 Id)
{
	using namespace BSEnemyFallDetail;
	End();
	USkeletalMeshComponent* Mesh = Enemy.GetMesh();
	UBSClipAnimInstance* Anim = Mesh ? Cast<UBSClipAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	const FString Kind = Enemy.EnemyId.ToString();
	const FBSFlatJson& Json = Sheet(Kind);
	const FString Row = Key(TEXT("types.")) + Kind;
	if (!Anim || !Mesh->GetSkeletalMeshAsset() || CVarFalls.GetValueOnGameThread() == 0 || !Json.BoolOr(Key(TEXT("enabled")), true) || !Json.HasObject(Row))
	{
		return false;
	}
	// Au-delà du plafond de la qualité choisie, la mort animée : elle ne coûte rien
	const UGameUserSettings* Video = UGameUserSettings::GetGameUserSettings();
	const int32 Quality = Video ? FMath::Clamp(Video->GetVisualEffectQuality(), 0, 2) : 2;
	int32 Living = 0;
	// Un corps à moitié défait ne compte plus ; un mort hors champ laisse la seconde moitié des places à ceux qu'on voit
	for (const FBSEnemyFall* Other : Fallen()) { Living += Other->bHolds && Other->World.Get() == Enemy.GetWorld() ? 1 : 0; }
	const int32 Most = Json.IntOr(FBSFlatJson::Key(Key(TEXT("max")), Quality), 0);
	if (Living >= (Mesh->WasRecentlyRendered(0.3f) ? Most : Most / 2)) { return false; }

	if (!Fall.Setup(Json, Row, Mesh->GetComponentScale().Z * MetreCm, Block)) { return false; }
	const TArray<FTransform> Rest = FBSBossRemains::RestPose(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	const FString Prefix = Json.TextOr(Row + TEXT(".prefix"), FString());
	Bones.Reset();
	Tips.Reset();
	TArray<FVector> Now;
	for (const FString& Joint : Fall.GetJoints())
	{
		int32 Plus = INDEX_NONE;
		const bool bTip = Joint.FindChar(TEXT('+'), Plus);
		const FName Bone = FBSBossRemains::BoneNamed(Mesh, Prefix + (bTip ? Joint.Left(Plus) : Joint));
		const TArray<float> At = Json.Numbers(Row + TEXT(".tips.") + Joint);
		if (Bone.IsNone() || (bTip && At.Num() != 3))
		{
			UE_LOG(LogBestSlayer, Warning, TEXT("Pantin de %s : %s manque dans le modèle, il garde son clip de mort"), *Kind, *Joint);
			return false;
		}
		Bones.Add(Bone);
		Tips.Add(bTip ? Rest[Mesh->GetBoneIndex(Bone)].InverseTransformPosition(FVector(static_cast<double>(At[0]), static_cast<double>(At[1]), static_cast<double>(At[2])) * MetreCm) : FVector::ZeroVector);
		Now.Add(Mesh->GetBoneTransform(Mesh->GetBoneIndex(Bone)).TransformPosition(Tips.Last()));
	}
	Laid.Reset();
	LaidFrom.Reset();
	for (int32 I = 0; I < Fall.NumParts(); ++I)
	{
		const FName Bone = Bones[Fall.GetJoints().Find(Fall.PartBone(I))];
		Laid.Add(Bone);
		LaidFrom.Add(Mesh->GetBoneTransform(Mesh->GetBoneIndex(Bone)));
	}
	FloorZ = Enemy.GetGroundPoint().Z;
	FHitResult Ground;
	bFloor = FloorBelow(Enemy, Enemy.GetActorLocation(), 2500.0, Ground) == EFloor::Found;
	if (bFloor) { FloorZ = Ground.ImpactPoint.Z; }
	World = Enemy.GetWorld();
	Sound = Json.TextOr(Row + TEXT(".sound"), FString());

	double Lowest = FloorZ;
	for (const FVector& At : Now) { Lowest = FMath::Min(Lowest, At.Z); }
	BuriedCm = BuriedFromCm = FloorZ - Lowest > BuriedMinCm ? FloorZ - Lowest : 0.0;
	// Le calcul part de la surface : resté dessous, il remonterait au pas et retomberait en retard
	for (FVector& At : Now) { At.Z += BuriedCm; }

	const FVector Ahead = Enemy.GetActorForwardVector();
	const FVector Front = FVector(Ahead.X, Ahead.Y, 0.0).GetSafeNormal();
	const FVector Flat(Blow.X, Blow.Y, 0.0);
	// Mort sans coup (brûlure) : il tombe à la renverse
	const FVector Away = Flat.IsNearlyZero() ? Front * -1.0 : Flat.GetSafeNormal();
	Fall.Start(Now, Now, 0.0, Front, FloorZ, WallsAround(Enemy, Away));
	if (bFloor) { Fall.SetFloor(Ground.ImpactPoint, Ground.ImpactNormal); }
	TArray<FBSFallBump> Under;
	Lean(Under); // pas encore inscrit : toutes les dépouilles de la scène sont plus anciennes
	Fall.SetBumps(Under);
	Fall.Throw(FBSFallThrow::Make(Json, Block, Kind, Away, bHeavy, Carried, BSCrowdVariety::Signed(Id, 211)));

	// Les deux bouts les plus éloignés au moment de la mort : le plus haut est sa tête
	double Longest = -1.0;
	for (int32 I = 0; I < Now.Num(); ++I)
	{
		for (int32 J = 0; J < Now.Num(); ++J)
		{
			const double Long = (Now[J] - Now[I]).Size();
			if (Now[J].Z >= Now[I].Z && Long > Longest)
			{
				Longest = Long;
				Feet = I;
				Head = J;
			}
		}
	}

	// Projeté loin du point de sa mort : son corps suit même hors de l'écran, et sa boîte s'étend jusqu'à lui
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	BoundsScale = 3.f;
	Mesh->SetBoundsScale(BoundsScale);
	Anim->SetRate(0.f); // les os que la chute ne tient pas (doigts, mâchoire) restent où la mort les a pris
	SinceFloor = LainS = 0.f;
	bOn = bHolds = true;
	Fallen().Add(this);
	Pose(*Mesh);
	return true;
}

void FBSEnemyFall::End()
{
	LetGo();
	BSEnemyFallDetail::Fallen().Remove(this);
	bOn = false;
}

void FBSEnemyFall::LetGo()
{
	using namespace BSEnemyFallDetail;
	if (!bHolds) { return; }
	bHolds = false;
	const FVector Here = Middle();
	const double NearCm = static_cast<double>(Sheet(FString()).NumberOr(Key(TEXT("near_m")), 3.f)) * MetreCm;
	for (int32 I = Fallen().Find(this) + 1; I > 0 && I < Fallen().Num(); ++I)
	{
		FBSEnemyFall& Later = *Fallen()[I];
		if (Later.World == World && FVector::Dist2D(Later.Middle(), Here) < NearCm) { Later.Fall.Wake(); }
	}
}

FVector FBSEnemyFall::Middle() const
{
	FVector Sum = FVector::ZeroVector;
	for (const FVector& At : Fall.GetPoints()) { Sum += At; }
	return Sum / static_cast<double>(FMath::Max(Fall.GetPoints().Num(), 1));
}

void FBSEnemyFall::Line(FVector& OutFeet, FVector& OutHead) const
{
	OutFeet = Fall.GetPoints()[Feet];
	OutHead = Fall.GetPoints()[Head];
}

void FBSEnemyFall::Lean(TArray<FBSFallBump>& Out) const
{
	using namespace BSEnemyFallDetail;
	const double NearCm = static_cast<double>(Sheet(FString()).NumberOr(Key(TEXT("near_m")), 3.f)) * MetreCm;
	const FVector Here = Middle();
	for (const FBSEnemyFall* Other : Fallen())
	{
		if (Other == this) { break; }
		if (Other->bHolds && Other->World == World && FVector::Dist2D(Other->Middle(), Here) < NearCm) { Other->Fall.AddBumps(Out); }
	}
}

FBSEnemyFall::EFloor FBSEnemyFall::FloorBelow(const ABSEnemyBase& Enemy, const FVector& At, double DownCm, FHitResult& Hit) const
{
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyFallFloor), false, &Enemy);
	if (!Enemy.GetWorld()->LineTraceSingleByObjectType(Hit, At, At - FVector(0.0, 0.0, DownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Params)) { return EFloor::Void; }
	if (Hit.bStartPenetrating) { return EFloor::Unknown; }
	if (Hit.ImpactNormal.Z < 0.995)
	{
		// Une rampe penche aussi un peu plus loin ; le chanfrein d'une dalle, non
		FHitResult Beside;
		const FVector Next = At + FVector(22.0, 13.0, 0.0);
		const bool bSame = Enemy.GetWorld()->LineTraceSingleByObjectType(Beside, Next, Next - FVector(0.0, 0.0, DownCm), FCollisionObjectQueryParams(ECC_WorldStatic), Params) &&
			!Beside.bStartPenetrating && FVector::DotProduct(Beside.ImpactNormal, Hit.ImpactNormal) > 0.99;
		if (!bSame) { Hit.ImpactNormal = FVector(0.0, 0.0, 1.0); }
	}
	return EFloor::Found;
}

TArray<FBSFallWall> FBSEnemyFall::WallsAround(const ABSEnemyBase& Enemy, const FVector& Away) const
{
	using namespace BSEnemyFallDetail;
	TArray<FBSFallWall> Hits;
	const FVector From(Enemy.GetActorLocation().X, Enemy.GetActorLocation().Y, FloorZ + WallUpCm);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSEnemyFallWall), false, &Enemy);
	for (int32 I = 0; I < WallRays; ++I)
	{
		const double Turn = static_cast<double>(I) * 2.0 * PI / WallRays;
		const FVector Ray(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
		FHitResult Hit;
		if (Enemy.GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Ray * (FVector::DotProduct(Ray, Away) > -0.3 ? WallRangeCm : WallBackCm), FCollisionObjectQueryParams(ECC_WorldStatic), Params) &&
			!Hit.bStartPenetrating && FMath::Abs(Hit.ImpactNormal.Z) < 0.6)
		{
			FBSFallWall Wall;
			Wall.At = Hit.ImpactPoint;
			Wall.Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0).GetSafeNormal();
			Hits.Add(Wall);
		}
	}
	return BSFallWalls::Merge(From, Hits, WallRays);
}

void FBSEnemyFall::Tick(ABSEnemyBase& Enemy, float Dt)
{
	using namespace BSEnemyFallDetail;
	USkeletalMeshComponent* Mesh = Enemy.GetMesh();
	if (!bOn || !Mesh) { return; }
	// L'arrêt sur image du coup fatal tient aussi le mort : il part quand la scène repart
	if (!Fall.IsAtRest() && !Mesh->bPauseAnims && !ABSAaaWorld::IsHitstop(&Enemy))
	{
		SinceFloor += Dt;
		if (SinceFloor >= FloorEveryS)
		{
			SinceFloor = 0.f;
			const FVector At = Middle();
			FollowFloor(Enemy, At);
			const float Need = 3.f + static_cast<float>(FVector::Dist2D(At, Mesh->GetComponentLocation()) / 60.0);
			if (Need > BoundsScale + 1.f)
			{
				BoundsScale = Need + 1.f;
				Mesh->SetBoundsScale(BoundsScale);
			}
		}
		BuriedCm = FMath::Max(BuriedCm - BuriedFromCm * Dt / SurfaceS, 0.0);
		TArray<FBSFallBump> Under;
		Lean(Under);
		Fall.SetBumps(Under);
		if (Fall.Step(Dt) > 0.f) { Land(Enemy, Fall.GetCrash(), true); }
		if (Fall.HitWall()) { Land(Enemy, Fall.GetKnock(), false); }
	}
	LainS = Fall.IsAtRest() ? LainS + Dt : 0.f;
	Pose(*Mesh);
}

void FBSEnemyFall::FollowFloor(const ABSEnemyBase& Enemy, const FVector& At)
{
	using namespace BSEnemyFallDetail;
	if (!bFloor) { return; } // aucun sol à sa mort : le décor ne répond pas, il reste où le jeu le posait
	const double Under = Fall.FloorAt(At), Up = static_cast<double>(Sheet(FString()).NumberOr(Key(TEXT("step_up_m")), 0.35f)) * MetreCm;
	FHitResult Ground;
	const EFloor Seen = FloorBelow(Enemy, FVector(At.X, At.Y, FMath::Max(At.Z, Under + Up)), FloorDownCm, Ground);
	// Il descend une marche, suit une rampe, monte sur un rebord bas ; plus haut, c'est un mur
	if (Seen == EFloor::Found && Ground.ImpactPoint.Z < Under + Up) { Fall.SetFloor(Ground.ImpactPoint, Ground.ImpactNormal); }
	// Projeté dans le vide : il y tombe
	else if (Seen == EFloor::Void) { Fall.SetFloor(FVector(At.X, At.Y, Under - FloorDownCm)); }
}

void FBSEnemyFall::Pose(USkeletalMeshComponent& Mesh)
{
	UBSClipAnimInstance* Anim = Cast<UBSClipAnimInstance>(Mesh.GetAnimInstance());
	if (!Anim) { return; }
	const FTransform Space = Mesh.GetComponentTransform();
	FBSBoneLay Lay;
	Lay.Bones = Laid;
	for (int32 I = 0; I < Laid.Num(); ++I)
	{
		const FQuat Turn = BSEnemyFallDetail::ToQuat(Fall.PartTurn(I)) * LaidFrom[I].GetRotation();
		Lay.Places.Add(FTransform(Turn.GetNormalized(), Fall.PartAt(I) - FVector(0.0, 0.0, BuriedCm), LaidFrom[I].GetScale3D()).GetRelativeTransform(Space));
	}
	Anim->SetLay(Lay);
}

void FBSEnemyFall::Land(ABSEnemyBase& Enemy, const FVector& At, bool bGround) const
{
	using namespace BSEnemyFallDetail;
	const FBSFlatJson& Json = Sheet(FString());
	// Une vague fauchée d'un coup touche le sol d'un bloc : un choc à la fois, sinon ils se couvrent
	static double Last = 0.0;
	const double Now = Enemy.GetWorld()->GetTimeSeconds();
	const bool bHeard = Now >= Last && Now - Last < static_cast<double>(Json.NumberOr(Key(TEXT("landing.gap_s")), 0.06f));
	if (!bHeard && !Sound.IsEmpty())
	{
		Last = Now;
		UBSAudioSubsystem::Cue(&Enemy, Sound, At);
	}
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Enemy);
	const int32 Count = Json.IntOr(Key(TEXT("landing.dust")), 3);
	if (Vfx && Count > 0 && bGround)
	{
		const FLinearColor Dust = BSVfxMath::HexToLinear(Json.TextOr(Key(TEXT("landing.dust_color")), TEXT("#6A625A")), FLinearColor(0.15f, 0.13f, 0.11f));
		FBSVfxEmit Puff;
		Puff.Count = Count;
		Puff.Size = Json.NumberOr(Key(TEXT("landing.dust_size")), 0.8f) * static_cast<float>(Enemy.GetActorScale3D().Z);
		Puff.Speed = 1.2f;
		Puff.Life = 0.9f;
		Puff.Alpha = 0.7f;
		Puff.Radius = 45.f;
		constexpr int32 Ambient = 3;
		Vfx->Play(At, 1.2f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { Sim.Burst(Cfg.Bursts.Smoke, Puff, At + FVector(0.0, 0.0, 14.0), FVector(0.0, 0.0, 1.0), Dust); }, Ambient);
	}
}
