#include "Presentation/BSRecyclerShow.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSRecycleur.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSAssetPaths.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/BSArrivalFx.h"
#include "Presentation/BSBossArrival.h"
#include "Presentation/BSEndStage.h"
#include "Presentation/BSRecyclerScraps.h"
#include "Sound/SoundBase.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "Vfx/BSVfxWorld.h"

namespace BSRecyclerShowDetail
{
	constexpr double ShowCm = 100.0;
	/** Écart entre deux gerbes du jet des scies, et entre deux braises semées en vol (s). */
	constexpr float StreamStepS = 0.06f;
	constexpr float TrailStepS = 0.05f;
	/** Niveau des scies en combat, sous les coups (dB). */
	constexpr float FightDb = -10.f;
	const FName BlurKey(TEXT("scies_recycleur"));
	const FName DropParam(TEXT("BuildOffset"));
	const FName HeatParam(TEXT("BuildHeat"));
	const FName HotParam(TEXT("BuildHeatColor"));

	/** Vecteur du repère d'un os glTF (y en haut) vers celui de l'os importé dans Unreal. */
	FVector BoneAxes(const FBSVfxSheet& Sheet, const TCHAR* Block, int32 Index)
	{
		const FString Row = FBSFlatJson::Key(FString(Block), Index);
		return FVector(Sheet.N(FBSFlatJson::Key(Row, 0), 0.f), Sheet.N(FBSFlatJson::Key(Row, 2), 0.f), Sheet.N(FBSFlatJson::Key(Row, 1), 0.f));
	}

	/** Rang de pièce d'un emplacement « piece0_p07 » (glb_split_parts.py) ; −1 sinon. */
	int32 PartOfSlot(const FString& Slot)
	{
		const int32 At = Slot.Find(TEXT("_p"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (At == INDEX_NONE || Slot.Len() < At + 4 || !FChar::IsDigit(Slot[At + 2]) || !FChar::IsDigit(Slot[At + 3]))
		{
			return -1;
		}
		return static_cast<int32>(Slot[At + 2] - TEXT('0')) * 10 + static_cast<int32>(Slot[At + 3] - TEXT('0'));
	}

	void ShowSlot(USkeletalMeshComponent& Mesh, int32 Slot, bool bShow)
	{
		for (int32 Lod = 0; Lod < Mesh.GetNumLODs(); ++Lod)
		{
			Mesh.ShowMaterialSection(Slot, Slot, bShow, Lod);
		}
	}
}

void FBSRecyclerShow::Begin(ABSGrandRecycleur& Boss, ABSRecyclerScraps* InScraps, const FBSFlatJson& BossJson)
{
	using namespace BSRecyclerShowDetail;
	Scraps = InScraps;
	Arrive.Take(BossJson, TEXT("grand_recycleur.arrival"), TEXT("grand_recycleur.arrival"));
	SawLook.Take(BossJson, TEXT("grand_recycleur.model.rouages_vivants"), TEXT("grand_recycleur.model.rouages_vivants"));
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	Saws.Reset();
	for (int32 I = 0; I < SawLook.Json.ArrayNum(TEXT("bones")); ++I)
	{
		FSaw Saw;
		Saw.Spin.Bone = FName(*SawLook.Json.TextOr(FBSFlatJson::Key(TEXT("bones"), I), FString()));
		if (Mesh->GetBoneIndex(Saw.Spin.Bone) == INDEX_NONE)
		{
			continue;
		}
		Saw.Spin.Axis = BoneAxes(SawLook, TEXT("axis_local"), I).GetSafeNormal();
		Saw.Spin.Center = BoneAxes(SawLook, TEXT("center_local"), I) * ShowCm;
		// Repère d'Unreal en miroir de celui de glTF : le sens de rotation s'inverse
		Saw.Dir = -SawLook.N(FBSFlatJson::Key(TEXT("spin_dir"), I), 1.f);
		Saw.NextBurst = Boss.GetShoulderSparkDelay(I, 0);
		Saws.Add(Saw);
	}
}

// --- Corps qui se forme -----------------------------------------------------------------------------------------------

void FBSRecyclerShow::BeginBuild(ABSGrandRecycleur& Boss)
{
	using namespace BSRecyclerShowDetail;
	bBuilding = true;
	Power = 0.f;
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	// Corps encore caché : ses os doivent bouger quand même, les morceaux s'y accrochent
	PoseOption = static_cast<uint8>(Mesh->VisibilityBasedAnimTickOption);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	PartBones.Reset();
	for (int32 P = 0; P < Arrive.Json.ArrayNum(TEXT("lego.parts")); ++P)
	{
		TArray<FName> Bones;
		const FString Row = FBSFlatJson::Key(TEXT("lego.parts"), P);
		for (int32 B = 0; B < Arrive.Json.ArrayNum(Row); ++B)
		{
			const FName Bone(*Arrive.Json.TextOr(FBSFlatJson::Key(Row, B), FString()));
			if (Mesh->GetBoneIndex(Bone) != INDEX_NONE)
			{
				Bones.Add(Bone);
			}
		}
		PartBones.Add(Bones);
	}
	Sections.Reset();
	const TArray<FName> Slots = Mesh->GetMaterialSlotNames();
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		FSection Section;
		Section.Slot = I;
		Section.Part = PartOfSlot(Slots[I].ToString());
		if (Section.Part < 0)
		{
			continue;
		}
		Section.Look = Mesh->CreateDynamicMaterialInstance(I);
		if (UMaterialInstanceDynamic* Look = Section.Look.Get())
		{
			const FLinearColor Hot = Arrive.Color(TEXT("lego.hot_color"));
			Look->SetVectorParameterValue(HotParam, Hot * Arrive.N(TEXT("lego.hot_energy"), 1.5f));
		}
		ShowSlot(*Mesh, I, false);
		Sections.Add(Section);
	}
	if (Mesh->GetSkeletalMeshAsset() && Sections.Num() == 0)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Grand Recycleur : modèle non découpé en pièces (prepare-models.ps1), il apparaît d'un bloc"));
	}
}

FVector FBSRecyclerShow::SawsMiddle(const ABSGrandRecycleur& Boss) const
{
	FVector Sum = FVector::ZeroVector;
	for (const FSaw& Saw : Saws)
	{
		Sum += Boss.GetMesh()->GetBoneLocation(Saw.Spin.Bone);
	}
	return Saws.Num() > 0 ? Sum / static_cast<double>(Saws.Num()) : Boss.GetActorLocation() + FVector(0, 0, 100);
}

void FBSRecyclerShow::TickBuild(ABSGrandRecycleur& Boss, FBSBossArrival& Arrival, APlayerController* Viewer, float Dt, const FVector& ShakeCm)
{
	using namespace BSRecyclerShowDetail;
	USkeletalMeshComponent* Mesh = Boss.GetMesh();
	FBSAssembleModel& Build = Arrival.GetBuild();
	const float T = Arrival.GetTime();
	if (Mesh->GetSkeletalMeshAsset())
	{
		TArray<FVector> Centers;
		for (int32 P = 0; P < Build.PartNum(); ++P)
		{
			FVector Sum = FVector::ZeroVector;
			const int32 Count = PartBones.IsValidIndex(P) ? PartBones[P].Num() : 0;
			for (int32 B = 0; B < Count; ++B)
			{
				Sum += Mesh->GetBoneLocation(PartBones[P][B]);
			}
			Centers.Add(Count > 0 ? Sum / static_cast<double>(Count) : Boss.GetActorLocation());
		}
		Build.SetPartCenters(Centers);
	}
	const float DropCm = Arrive.N(TEXT("lego.drop_m"), 0.7f) * 100.f;
	for (const FSection& Section : Sections)
	{
		// Modèle découpé avec plus de pièces que les données : le surplus vient avec la dernière
		const FBSBuildPart Part = Build.Part(FMath::Min(Section.Part, Build.PartNum() - 1), T);
		ShowSlot(*Mesh, Section.Slot, Part.bOn);
		if (UMaterialInstanceDynamic* Look = Section.Look.Get(); Look && Part.bOn)
		{
			Look->SetVectorParameterValue(DropParam, FLinearColor(0.f, 0.f, Part.Drop * DropCm, 0.f));
			Look->SetScalarParameterValue(HeatParam, Part.Heat);
		}
	}
	if (ABSRecyclerScraps* Held = Scraps.Get())
	{
		TArray<FVector> Flying;
		for (int32 Rank = 0; Rank < Build.PieceNum(); ++Rank)
		{
			const FBSScrapPose Pose = Build.Pose(Rank, T);
			Held->Hold(Build.SourceOf(Rank), Pose);
			if (Pose.bFlying)
			{
				Flying.Add(Pose.At);
			}
		}
		TrailClock += Dt;
		ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss);
		if (TrailClock >= TrailStepS && Flying.Num() > 0 && Vfx)
		{
			TrailClock = 0.f;
			Vfx->Play(Boss.GetActorLocation(), 0.5f, [this, &Flying](FBSVfxSim& Sim, const FBSVfxConfig& Fx)
			{
				for (const FVector& At : Flying)
				{
					BSArrivalFx::ScrapTrail(Sim, Fx, Arrive, At);
				}
			});
		}
	}
	TickShot(Boss, Build, T, Viewer, ShakeCm);
	Power = Build.GetTiming().SpinPower(T, FMath::Max(Build.PieceNum(), 1));
}

void FBSRecyclerShow::TickShot(ABSGrandRecycleur& Boss, const FBSAssembleModel& Build, float T, APlayerController* Viewer, const FVector& ShakeCm)
{
	const FVector Saws3 = SawsMiddle(Boss);
	FVector Eye;
	// Réglage « Plans cinématiques » lu une fois par arrivée ; une fin de partie garde sa caméra
	if (!CloseUpWanted.IsSet())
	{
		CloseUpWanted = BSMenuOptions::CinematicOf(BSMenuDataLoader::LoadSettings()) == 0 && Arrive.N(TEXT("spin.close_up"), 1.f) > 0.f;
	}
	const UBSEndStage* End = Boss.GetWorld()->GetSubsystem<UBSEndStage>();
	if (!Viewer || !CloseUpWanted.GetValue() || (End && End->IsActive()) || Saws.Num() == 0 || !Build.SawShot(T, Saws3, Eye))
	{
		if (bShot)
		{
			EndShot();
		}
		return;
	}
	UWorld* W = Boss.GetWorld();
	// Un mur ou une machine entre les scies et l'œil : la caméra se rapproche
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRecyclerShot), false, &Boss);
	if (W->SweepSingleByChannel(Wall, Saws3, Eye, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(20.f), Params))
	{
		Eye = Wall.Location;
	}
	const FRotator Look = (Saws3 - Eye).Rotation();
	if (!CloseUp.IsValid())
	{
		ACameraActor* Camera = W->SpawnActor<ACameraActor>(Eye, Look);
		if (!Camera)
		{
			return;
		}
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		CloseUp = Camera;
	}
	ACameraActor* Camera = CloseUp.Get();
	Camera->SetActorLocationAndRotation(Eye + Look.RotateVector(FVector(0.0, ShakeCm.X, ShakeCm.Y)), Look + FRotator(0.0, 0.0, ShakeCm.Z));
	int32 Wide = 16, Tall = 9;
	Viewer->GetViewportSize(Wide, Tall);
	const float Aspect = Tall > 0 ? static_cast<float>(Wide) / static_cast<float>(Tall) : 16.f / 9.f;
	Camera->GetCameraComponent()->SetFieldOfView(
		FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Arrive.N(TEXT("spin.fov_deg"), 50.f)) * 0.5f) * Aspect)));
	if (!bShot)
	{
		bShot = true;
		Watcher = Viewer;
		Viewer->SetViewTargetWithBlend(Camera, Arrive.N(TEXT("spin.in_s"), 0.6f), VTBlend_EaseInOut, 2.f);
	}
	else if (T >= Build.SpinEnd() && Viewer->GetPawn() && Viewer->GetViewTarget() == Camera)
	{
		// La caméra est de retour derrière le héros pile au cri
		Viewer->SetViewTargetWithBlend(Viewer->GetPawn(), Arrive.N(TEXT("spin.out_s"), 0.5f), VTBlend_EaseInOut, 2.f);
	}
}

void FBSRecyclerShow::EndShot()
{
	bShot = false;
	APlayerController* Viewer = Watcher.Get();
	ACameraActor* Camera = CloseUp.Get();
	if (Viewer && Camera && Viewer->GetPawn() && Viewer->GetViewTarget() == Camera)
	{
		Viewer->SetViewTargetWithBlend(Viewer->GetPawn(), 0.2f, VTBlend_EaseInOut, 2.f);
	}
	if (Camera)
	{
		Camera->SetLifeSpan(2.f); // le fondu de retour finit avant
	}
	CloseUp.Reset();
}

void FBSRecyclerShow::EndBuild(ABSGrandRecycleur* Boss)
{
	using namespace BSRecyclerShowDetail;
	if (!bBuilding)
	{
		return;
	}
	bBuilding = false;
	if (bShot)
	{
		EndShot();
	}
	Power = 1.f;
	if (Boss)
	{
		Boss->GetMesh()->VisibilityBasedAnimTickOption = static_cast<EVisibilityBasedAnimTickOption>(PoseOption);
		for (const FSection& Section : Sections)
		{
			ShowSlot(*Boss->GetMesh(), Section.Slot, true);
			if (UMaterialInstanceDynamic* Look = Section.Look.Get())
			{
				Look->SetVectorParameterValue(DropParam, FLinearColor(0.f, 0.f, 0.f, 0.f));
				Look->SetScalarParameterValue(HeatParam, 0.f);
			}
		}
	}
	if (ABSRecyclerScraps* Held = Scraps.Get())
	{
		Held->Swallow();
	}
}

// --- Scies d'épaule ---------------------------------------------------------------------------------------------------

void FBSRecyclerShow::TickWhine(ABSGrandRecycleur& Boss)
{
	using namespace BSRecyclerShowDetail;
	if (Boss.IsDead() || Power <= 0.f)
	{
		if (UAudioComponent* Sound = Whine.Get())
		{
			Sound->FadeOut(Arrive.N(TEXT("spin.fade_s"), 1.2f), 0.f);
			Whine.Reset();
		}
		return;
	}
	const UBSAudioSubsystem* Audio = Boss.GetWorld()->GetSubsystem<UBSAudioSubsystem>();
	const float Bus = Audio ? Audio->GetBusLinear(Arrive.S(TEXT("spin.bus"))) : 1.f;
	float Db = FMath::Lerp(Arrive.N(TEXT("spin.volume_db.0"), -16.f), Arrive.N(TEXT("spin.volume_db.1"), -1.f), Power);
	if (!bBuilding)
	{
		// En combat : un fond sous les coups et les annonces, qui dit de quel côté il est par sa force
		const APlayerController* Ears = Boss.GetWorld()->GetFirstPlayerController();
		const APawn* Hero = Ears ? Ears->GetPawn() : nullptr;
		const float AwayM = Hero ? static_cast<float>(FVector::Dist(Hero->GetActorLocation(), Boss.GetActorLocation()) / ShowCm) : 10.f;
		Db = FightDb - 14.f * FMath::Clamp((AwayM - 5.f) / 25.f, 0.f, 1.f);
	}
	WhineDb = FMath::FInterpTo(WhineDb, Db, Boss.GetWorld()->GetDeltaSeconds(), bBuilding ? 12.f : 1.6f);
	const float Volume = FMath::Max(FMath::Pow(10.f, WhineDb / 20.f) * Bus, 0.01f);
	const float Pitch = FMath::Lerp(Arrive.N(TEXT("spin.pitch.0"), 0.45f), Arrive.N(TEXT("spin.pitch.1"), 1.f), Power);
	if (!Whine.IsValid())
	{
		USoundBase* Loop = LoadObject<USoundBase>(nullptr, *BSAssetPaths::GodotToUnreal(Arrive.S(TEXT("spin.sound"))), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Loop)
		{
			return;
		}
		// Plein cadre sur les scies : le son n'est pas placé dans l'espace, la caméra est à leur pied
		Whine = UGameplayStatics::SpawnSound2D(&Boss, Loop, Volume, Pitch);
	}
	if (UAudioComponent* Sound = Whine.Get())
	{
		Sound->SetVolumeMultiplier(Volume);
		Sound->SetPitchMultiplier(Pitch);
	}
}

void FBSRecyclerShow::DrawBlur(ABSGrandRecycleur& Boss, float Rpm)
{
	using namespace BSRecyclerShowDetail;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss);
	if (!Vfx)
	{
		return;
	}
	const float From = SawLook.N(TEXT("blur.min_rpm"), 260.f);
	const float Share = FMath::Clamp((Rpm - From) / FMath::Max(SawLook.N(TEXT("blur.full_rpm"), 700.f) - From, 1.f), 0.f, 1.f);
	if (Share <= 0.f || Boss.IsHidden() || Boss.IsDead() || !Boss.GetMesh()->GetSkeletalMeshAsset())
	{
		Vfx->SetOverlay(BlurKey, nullptr);
		return;
	}
	TArray<BSArrivalFx::FSawDisc> Discs;
	for (const FSaw& Saw : Saws)
	{
		const FTransform Bone = Boss.GetMesh()->GetSocketTransform(Saw.Spin.Bone);
		const float Size = static_cast<float>(ShowCm * Bone.GetScale3D().GetAbsMax());
		BSArrivalFx::FSawDisc Disc;
		Disc.Center = Bone.TransformPosition(Saw.Spin.Center);
		Disc.Axis = Bone.TransformVectorNoScale(Saw.Spin.Axis).GetSafeNormal();
		Disc.RadiusCm = SawLook.N(TEXT("blur.radius_bone"), 0.47f) * Size;
		Disc.FaceA = SawLook.N(TEXT("blur.faces_bone.0"), 0.03f) * Size;
		Disc.FaceB = SawLook.N(TEXT("blur.faces_bone.1"), -0.09f) * Size;
		Disc.AngleRad = Saw.Spin.Angle;
		Disc.Dir = Saw.Dir;
		Disc.Share = Share;
		Discs.Add(Disc);
	}
	const float EnergyRef = Vfx->GetEnergyRef();
	Vfx->SetOverlay(BlurKey, [Discs, Look = SawLook, EnergyRef](const FVector&, FBSVfxMesh& Glow, FBSVfxMesh& Dust)
	{
		for (const BSArrivalFx::FSawDisc& Disc : Discs)
		{
			BSArrivalFx::DrawSawBlur(Glow, Dust, Look, Disc, EnergyRef);
		}
	});
}

void FBSRecyclerShow::Silence(UObject* Context)
{
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(Context))
	{
		Vfx->SetOverlay(BSRecyclerShowDetail::BlurKey, nullptr);
	}
	if (UAudioComponent* Sound = Whine.Get())
	{
		Sound->FadeOut(0.4f, 0.f);
		Whine.Reset();
	}
}

bool FBSRecyclerShow::SawEdge(const ABSGrandRecycleur& Boss, const FSaw& Saw, FVector& OutAt, FVector& OutAlong) const
{
	const USkeletalMeshComponent* Mesh = Boss.GetMesh();
	const FTransform Bone = Mesh->GetSocketTransform(Saw.Spin.Bone);
	const FVector Center = Bone.TransformPosition(Saw.Spin.Center);
	const FVector Axis = Bone.TransformVectorNoScale(Saw.Spin.Axis).GetSafeNormal();
	// Bord extérieur bas de la lame : là où elle racle l'épaule, bien visible de face
	const FVector Outward = BSVfxMath::Flat(Center - Boss.GetActorLocation());
	FVector Edge = Outward - FVector(0, 0, 0.35);
	Edge -= Axis * FVector::DotProduct(Edge, Axis);
	if (Edge.SizeSquared() < 1.0e-4)
	{
		return false;
	}
	Edge = Edge.GetSafeNormal();
	OutAt = Center + Edge * (static_cast<double>(SawLook.N(TEXT("blur.radius_bone"), 0.47f)) * BSRecyclerShowDetail::ShowCm * Bone.GetScale3D().GetAbsMax());
	OutAlong = (FVector::CrossProduct(Axis, Edge) * static_cast<double>(Saw.Dir)).GetSafeNormal() + Edge * 0.35;
	return true;
}

void FBSRecyclerShow::TickSaws(ABSGrandRecycleur& Boss, float Dt)
{
	using namespace BSRecyclerShowDetail;
	// L'arrivée et les scies suivent la même horloge, même si le boss attend le retour d'un héros
	const float Rpm = Boss.IsDead() ? 0.f : SawLook.N(TEXT("rpm"), 720.f) * Power;
	const float SparkFrom = SawLook.N(TEXT("spark_min_rpm"), 180.f);
	const float Share = FMath::Clamp((Rpm - SparkFrom) / FMath::Max(SawLook.N(TEXT("spark_full_rpm"), 1000.f) - SparkFrom, 1.f), 0.f, 1.f);
	TickWhine(Boss);
	DrawBlur(Boss, Rpm);
	TArray<FBSBoneSpin> Spins;
	for (FSaw& Saw : Saws)
	{
		Saw.Spin.Angle = FMath::Fmod(Saw.Spin.Angle + Saw.Dir * FBSSawSpin::AngleAfter(Rpm, Dt), UE_TWO_PI);
		Spins.Add(Saw.Spin);
	}
	if (UBSClipAnimInstance* Anim = Cast<UBSClipAnimInstance>(Boss.GetMesh()->GetAnimInstance()))
	{
		Anim->SetSpins(Spins);
	}
	if (Share <= 0.f || Boss.IsHidden() || !Boss.GetMesh()->GetSkeletalMeshAsset())
	{
		return;
	}
	StreamClock += Dt;
	StreamDebt += SawLook.N(TEXT("stream.rate"), 90.f) * Share * Dt;
	if (StreamClock < StreamStepS)
	{
		return;
	}
	const float Passed = StreamClock;
	StreamClock = 0.f;
	const int32 Count = FMath::FloorToInt(StreamDebt);
	StreamDebt -= static_cast<float>(Count);
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(&Boss);
	TArray<FVector, TInlineAllocator<2>> At, Along;
	TArray<bool, TInlineAllocator<2>> Big;
	for (int32 I = 0; I < Saws.Num(); ++I)
	{
		FSaw& Saw = Saws[I];
		FVector Where, Way;
		if (!SawEdge(Boss, Saw, Where, Way))
		{
			continue;
		}
		Saw.NextBurst -= Passed;
		const bool bBurst = Saw.NextBurst <= 0.f;
		if (bBurst)
		{
			++Saw.Bursts;
			Saw.NextBurst = Boss.GetShoulderSparkDelay(I, Saw.Bursts);
			if (UBSAudioSubsystem* Audio = Boss.GetWorld()->GetSubsystem<UBSAudioSubsystem>())
			{
				Audio->PlayEvent(SawLook.S(TEXT("crackle_event")), Where);
			}
		}
		At.Add(Where);
		Along.Add(Way);
		Big.Add(bBurst);
	}
	if (!Vfx || At.Num() == 0)
	{
		return;
	}
	const int32 Gush = FMath::RoundToInt(SawLook.N(TEXT("spark_count"), 10.f));
	Vfx->Play(Boss.GetActorLocation(), 0.4f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Fx)
	{
		for (int32 I = 0; I < At.Num(); ++I)
		{
			if (Count > 0 || Big[I])
			{
				BSArrivalFx::SawSparks(Sim, Fx, SawLook, At[I], Along[I], Count + (Big[I] ? Gush : 0), Big[I]);
			}
		}
	});
}

bool FBSRecyclerShow::TickDeath(const FVector& At, float Dt)
{
	ABSRecyclerScraps* Held = Scraps.Get();
	if (bScattered || !Held)
	{
		return true;
	}
	DeadFor += Dt;
	if (DeadFor >= Held->GetConfig().N(TEXT("scatter_delay_s"), 0.5f))
	{
		bScattered = true;
		Held->Scatter(At);
	}
	return bScattered;
}
