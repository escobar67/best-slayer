#include "Hero/Control/BSHeroDress.h"

#include "Arena/BSArenaStage.h"
#include "BestSlayer.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Control/BSHeroPoseAnimInstance.h"
#include "Misc/Paths.h"

namespace
{
	/** Arène posée dans le niveau ; vide au hub et dans les cartes d'essai. */
	FString HeroDressArenaId(UWorld* World)
	{
		if (!World) { return FString(); }
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			FBSArenaStage Stage;
			if (BSArenaStage::Describe(*It, Stage)) { return Stage.MapId; }
		}
		return FString();
	}

	void HeroDressErrors(const TArray<FString>& Errors)
	{
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Étoffe : %s"), *Error); }
	}
}

TSharedPtr<FBSHeroPoseSetup> BSHeroDress::Build(const FString& Hero, const USkeletalMeshComponent& Mesh)
{
	const TSharedPtr<FBSHeroPoseSetup> Out = MakeShared<FBSHeroPoseSetup>();
	// Décalage des rafales propre à chaque héros : deux capes voisines ne battent pas ensemble
	const AActor* Body = Mesh.GetOwner();
	Out->GustPhase = Body ? static_cast<float>(Body->GetUniqueID() % 64) * 0.1f : 0.f;

	TArray<FString> Errors;
	FBSFlatJson HeroJson;
	if (BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *Hero), HeroJson, Errors))
	{
		Out->Cape.Load(HeroJson);
		Out->bCapeArm = Out->Cape.bEnabled;
	}
	// Valeurs d'Unreal seulement ; fichier ou héros absent : rien ne change
	FBSFlatJson File;
	const FString Path = BSGamePaths::Project(TEXT("Data/etoffes.json"));
	if (FPaths::FileExists(Path) && BSFlatJsonLoader::LoadFile(Path, File, Errors))
	{
		Out->Cloth.Load(File, Hero);
		if (Out->Cloth.bWaiting)
		{
			// Corps sans cape (Fantassin du 31/12) : rien à simuler, et le bras gauche n'a plus à rester sous un tissu
			Out->Cloth.bEnabled = false;
			Out->Cape.bEnabled = false;
			Out->bCapeArm = false;
		}
		Out->bCapeArm = Out->bCapeArm && !Out->Cloth.bFreeArm;
	}
	HeroDressErrors(Errors);
	int32 Lost = 0;
	for (const FString& Bone : Out->Cloth.BoneNames())
	{
		if (Mesh.GetBoneIndex(FName(*Bone)) == INDEX_NONE) { ++Lost; }
	}
	if (Out->Cloth.bEnabled && Lost > 0)
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Étoffe de %s : %d os absents du modèle, elle reste raide. Relancer prepare-models.ps1 puis import_models.py."), *Hero, Lost);
	}
	return Out;
}

bool BSHeroDress::ReadWind(UWorld* World, FBSClothWind& Out)
{
	const FString Arena = HeroDressArenaId(World);
	FBSFlatJson File;
	TArray<FString> Errors;
	const FString Path = BSGamePaths::Project(TEXT("Data/etoffes.json"));
	if (FPaths::FileExists(Path) && BSFlatJsonLoader::LoadFile(Path, File, Errors)) { Out.Load(File, Arena); }
	HeroDressErrors(Errors);
	return !Arena.IsEmpty();
}

void BSHeroDress::Dress(USkeletalMeshComponent& Mesh, FName Hero)
{
	Mesh.SetAnimInstanceClass(UBSHeroPoseAnimInstance::StaticClass());
	if (UBSHeroPoseAnimInstance* Pose = Cast<UBSHeroPoseAnimInstance>(Mesh.GetAnimInstance()))
	{
		Pose->Configure(Build(Hero.ToString(), Mesh), TArray<UAnimSequence*>());
	}
}
