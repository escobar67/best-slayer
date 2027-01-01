#include "Arena/Cour/BSCourArenaActor.h"

#include "Arena/BSArenaLayout.h"
#include "Arena/BSDecorCells.h"
#include "../BSDecorNanite.h"
#include "BestSlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGamePaths.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "NavigationInvokerComponent.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaZoneDecal.h"

namespace BSCourActorImpl
{
	/** Étiquette des composants construits (voir ClearBuilt). */
	const FName CourBuiltTag(TEXT("CourConstruite"));
	/** Teinte et portée des bougies (`arena_cour.gd > _candelabra`). */
	const FBSRadomeRgb CourCandleColor = {1.f, 0.66f, 0.38f};
	constexpr float CourCandleRangeCm = 700.f;
	/** Lueur de la forge sous la porte (`forge_door.gd`), quand ses pièces manquent. */
	const FBSRadomeRgb CourForgeColor = {1.f, 0.48f, 0.2f};
	constexpr float CourForgeRangeCm = 1100.f;
	/** Lueur des galeries : gris-bleu de la nuit. */
	const FBSRadomeRgb CourGalleryColor = {0.72f, 0.79f, 0.92f};
	const FBSRadomeRgb CourDayGalleryColor = {1.f, 0.9f, 0.77f};
	/** Appoint : nuit presque neutre ; jour, pierre chaude qui renvoie le soleil. */
	const FBSRadomeRgb CourFillNight = {0.80f, 0.83f, 0.90f};
	const FBSRadomeRgb CourFillDay = {1.f, 0.87f, 0.70f};
	constexpr float CourGalleryRangeCm = 1000.f;
	/** Dernière lampe du registre des astres : blanc de lune éteinte, ni feu ni foudre. */
	const FBSRadomeRgb CourLastStarColor = {0.80f, 0.87f, 0.94f};
	constexpr float CourLastStarRangeCm = 2200.f;

	FLinearColor CourLinear(const FBSRadomeRgb& C)
	{
		return FLinearColor(FBSRadomeRgb::ToLinear(C.R), FBSRadomeRgb::ToLinear(C.G), FBSRadomeRgb::ToLinear(C.B));
	}

	template <typename TComponent>
	TComponent* CourNew(AActor* Owner, const FName& Name)
	{
		TComponent* C = NewObject<TComponent>(Owner, MakeUniqueObjectName(Owner, TComponent::StaticClass(), Name));
		C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		return C;
	}

	/** Matières qui ne se remplacent pas par la matière grise du moteur : sans la leur, la section n'est pas posée. */
	bool CourNeedsOwnMaterial(EBSCourMat Mat)
	{
		switch (Mat)
		{
		case EBSCourMat::Bougie:
		case EBSCourMat::Flamme:
		case EBSCourMat::Poussiere:
		case EBSCourMat::Escarbille:
		case EBSCourMat::Brume:
		case EBSCourMat::Ciel:
			return true;
		default:
			return false;
		}
	}

	/** Maillages Nanite du décor (build_cour.py), nommés par leur empreinte. */
	const FString CourNaniteFolder = TEXT("/Game/BestSlayer/Arena/Cour/Nanite");

	/** Vrai si le bloc est le même à chaque partie : ses morceaux se fabriquent une fois pour toutes. Le relief suit la graine. */
	bool CourIsFixed(const FBSCourBlock& Block)
	{
		return Block.Name != TEXT("Relief") && !Block.bShadowOnly;
	}

	/** Pierre et métal du bloc, à découper : [0] porte ombre, [1] non. */
	void CourToCut(const FBSCourBlock& Block, TArray<FBSDecorSource> (&Out)[2])
	{
		for (int32 i = 0; i < static_cast<int32>(EBSCourMat::Count); ++i)
		{
			const EBSCourMat Mat = static_cast<EBSCourMat>(i);
			const FBSCourSection& S = Block.Section(Mat);
			if (!S.IsEmpty() && FBSCourDecor::CanCut(Mat))
			{
				Out[Block.bCastShadow && FBSCourDecor::CastsShadow(Mat) ? 0 : 1].Add({&S.Vertices, &S.Triangles, i});
			}
		}
	}

	/** Maillage d'une cellule : une partie par matière. */
	TArray<FBSDecorMeshPart> CourParts(const FBSCourBlock& Block, const FBSDecorCell& Cell)
	{
		TArray<FBSDecorMeshPart> Out;
		for (const FBSDecorPart& Part : Cell.Parts)
		{
			const FBSCourSection& S = Block.Sections[Part.Id];
			FBSDecorMeshPart& Mesh = Out.AddDefaulted_GetRef();
			Mesh.Id = Part.Id;
			Mesh.Vertices = BSDecorCells::Pick(S.Vertices, Part.Vertices);
			Mesh.Normals = BSDecorCells::Pick(S.Normals, Part.Vertices);
			Mesh.Tangents = BSDecorCells::Pick(S.Tangents, Part.Vertices);
			Mesh.Colors = BSDecorCells::Pick(S.Colors, Part.Vertices);
			Mesh.Triangles = Part.Triangles;
		}
		return Out;
	}

	/** Boîte ou maillage invisible, qui arrête tout et compte pour la navigation. */
	void CourBlocks(UPrimitiveComponent* C)
	{
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		C->SetCanEverAffectNavigation(true);
		C->SetHiddenInGame(true);
	}
}

FString ABSCourArenaActor::MaterialPath(const FString& Place, const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("MI_Cour_%s_%s"), *Place, *Name);
	return FString::Printf(TEXT("/Game/BestSlayer/Arena/Cour/%s.%s"), *Asset, *Asset);
}

FString ABSCourArenaActor::CalibrationPath()
{
	return BSGamePaths::Project(TEXT("Data/arena_render_cour.json"));
}

ABSCourArenaActor::ABSCourArenaActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// après la caméra : le contre-jour et la lumière du héros ne traînent pas d'une image
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	RootComponent = Root;

	Star = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Astre"));
	Star->SetupAttachment(Root);
	Star->SetMobility(EComponentMobility::Movable);
	Rim = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("ContreJour"));
	Rim->SetupAttachment(Root);
	Rim->SetMobility(EComponentMobility::Movable);
	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Appoint"));
	Fill->SetupAttachment(Root);
	Fill->ComponentTags.Add(TEXT("NuitNeon"));   // baisse avec l'astre (BSMatchNight) : sinon il deviendrait la lumière principale
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetVisibility(false);
	HeroLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LumiereHeros"));
	HeroLight->SetupAttachment(Root);
	HeroLight->SetMobility(EComponentMobility::Movable);
	HeroLight->SetVisibility(false);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	SkyAtmosphere->SetupAttachment(Root);
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("LumiereDuCiel"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Brouillard"));
	Fog->SetupAttachment(Root);
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostTraitement"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;

	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Navigation"));
}

void ABSCourArenaActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ABSCourArenaActor::BeginPlay()
{
	Super::BeginPlay();
	if (!bBuilt)
	{
		Rebuild();
	}
	const bool bSun = bBuilt && Layout.Look.bDay;
	BSAaaZoneDecal::SetPlace(GetWorld(), bSun ? TEXT("cour_jour") : TEXT("cour_nuit"), bSun);
	for (const FString& Error : BuildErrors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Cour des Astres Morts : %s"), *Error);
	}
}

void ABSCourArenaActor::SetMatchSeed(int32 Seed)
{
	if (Seed == MatchSeed && bBuilt)
	{
		return;
	}
	MatchSeed = Seed;
	if (!bBuilt)
	{
		Rebuild();
	}
	else if (!Layout.IsObservatory())
	{
		RebuildRelief();
	}
}

void ABSCourArenaActor::RebuildRelief()
{
	for (USceneComponent* C : SeedBound)
	{
		if (IsValid(C))
		{
			Built.Remove(C);
			C->DestroyComponent();
		}
	}
	SeedBound.Reset();
	Layout.Generate(FBSCourLayout::ReliefSeedOf(static_cast<uint64>(static_cast<uint32>(MatchSeed))));
	Layout.ClearBossWay();
	const int32 First = Built.Num();
	BuildCollisions();
	const TUniquePtr<FBSCourDecor> Source = MakeUnique<FBSCourDecor>();
	FBSCourDecor::BuildRelief(Layout, *Source);
	BuildDecor(*Source);
	BuildMarkers();
	MarkSeedBound(First);
}

void ABSCourArenaActor::MarkSeedBound(int32 First)
{
	for (int32 i = First; i < Built.Num(); ++i)
	{
		SeedBound.AddUnique(Built[i]);
	}
}

void ABSCourArenaActor::Rebuild()
{
	BuildErrors.Reset();
	ClearBuilt();
	bBuilt = false;
	EBSCourPlace Place = EBSCourPlace::Nuit;
	if (!FBSCourLayout::PlaceOf(MapId.ToString(), Place))
	{
		BuildErrors.Add(FString::Printf(TEXT("carte « %s » inconnue (cour, cour_jour, astres_morts)"), *MapId.ToString()));
		return;
	}
	FBSFlatJson Arena, Waves, Maps, Grade, Render;
	bool bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_layout.json"), Arena, BuildErrors);
	bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, BuildErrors) && bRead;
	bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), Maps, BuildErrors) && bRead;
	bRead = BSFlatJsonLoader::LoadDataFile(TEXT("arena_grade.json"), Grade, BuildErrors) && bRead;
	bRead = BSFlatJsonLoader::LoadFile(CalibrationPath(), Render, BuildErrors) && bRead;
	FBSCourLayout Loaded;
	if (!bRead || !FBSCourLayout::Parse(Place, Arena, Waves, Maps, Grade, Render, Loaded, BuildErrors))
	{
		return;
	}
	Layout = Loaded;
	Calib = FBSCourCalibration::Parse(Render);
	Layout.Generate(FBSCourLayout::ReliefSeedOf(static_cast<uint64>(static_cast<uint32>(MatchSeed))));
	Layout.ClearBossWay();

	BuildCollisions();
	BuildMarkers();
	MarkSeedBound(0);
	const TUniquePtr<FBSCourDecor> Source = MakeUnique<FBSCourDecor>();   // plusieurs Mo : pas sur la pile
	FBSCourDecor::Build(Layout, *Source);
	NanitePieces = ClassicPieces = 0;
	const bool bPaintedSky = BuildDecor(*Source);
	if (BSDecorNanite::IsEnabled() && ClassicPieces > 0)
	{
		UE_LOG(LogBestSlayer, Display, TEXT("%s : %d morceaux du décor sans maillage Nanite à jour, construits au lancement (%d prêts) ; lancer unreal/tools/arena/cour/build_cour.py"),
			*MapId.ToString(), ClassicPieces, NanitePieces);
	}
	BuildLighting(*Source, bPaintedSky);
	bBuilt = true;
}

TArray<FString> ABSCourArenaActor::BakeDecor()
{
	using namespace BSCourActorImpl;
	TArray<FString> Out;
	if (!bBuilt)
	{
		Rebuild();
	}
	if (!bBuilt)
	{
		return Out;   // JSON illisibles : voir GetBuildErrors
	}
	const TUniquePtr<FBSCourDecor> Source = MakeUnique<FBSCourDecor>();
	FBSCourDecor::Build(Layout, *Source);
	for (const FBSCourBlock& Block : Source->Blocks)
	{
		if (!CourIsFixed(Block))
		{
			continue;
		}
		TArray<FBSDecorSource> ToCut[2];
		CourToCut(Block, ToCut);
		for (const TArray<FBSDecorSource>& Side : ToCut)
		{
			for (const FBSDecorCell& Cell : BSDecorCells::Split(Side))
			{
				const TArray<FBSDecorMeshPart> Parts = CourParts(Block, Cell);
				const FString Key = BSDecorCells::Key(Parts);
				if (BSDecorNanite::Find(CourNaniteFolder, Key) || BSDecorNanite::Make(CourNaniteFolder, Key, Parts))
				{
					Out.AddUnique(BSDecorNanite::PackageOf(CourNaniteFolder, Key));
				}
			}
		}
	}
	return Out;
}

void ABSCourArenaActor::ClearBuilt()
{
	for (USceneComponent* C : Built)
	{
		if (IsValid(C))
		{
			C->DestroyComponent();
		}
	}
	Built.Reset();
	// composants enregistrés dans une carte : la liste Built est Transient et ne les connaît plus (même cas que La Fonderie)
	TArray<USceneComponent*> Leftovers;
	GetComponents(Leftovers);
	for (USceneComponent* C : Leftovers)
	{
		if (IsValid(C) && C->ComponentHasTag(BSCourActorImpl::CourBuiltTag))
		{
			C->DestroyComponent();
		}
	}
	SeedBound.Reset();
	Braziers.Reset();
	Spinners.Reset();
	SpinRest.Reset();
	SpinSpeed.Reset();
}

void ABSCourArenaActor::Adopt(USceneComponent* Component)
{
	Component->SetFlags(RF_Transient);   // la carte enregistre l'acteur, pas ce qu'il construit
	Component->ComponentTags.AddUnique(BSCourActorImpl::CourBuiltTag);
	Component->SetupAttachment(Root);
	Component->RegisterComponent();
	Built.Add(Component);
}

void ABSCourArenaActor::BuildCollisions()
{
	using namespace BSCourActorImpl;
	FBSCourCollision Shapes;
	FBSCourCollision::Build(Layout, Shapes);
	for (const FBSCourBox& B : Shapes.Boxes)
	{
		UBoxComponent* Box = CourNew<UBoxComponent>(this, FName(B.Name));
		Box->SetBoxExtent(B.HalfExtent, false);
		Box->SetRelativeLocationAndRotation(B.Center, FRotator(0.f, B.YawDeg, 0.f));
		CourBlocks(Box);
		Adopt(Box);
	}
	const TArray<FVector2D> NoUV;
	const TArray<FLinearColor> NoColor;
	const TArray<FProcMeshTangent> NoTangent;
	if (Shapes.FloorVertices.Num() > 0)
	{
		UProceduralMeshComponent* Floor = CourNew<UProceduralMeshComponent>(this, TEXT("SolCollision"));
		Floor->bUseComplexAsSimpleCollision = true;
		Floor->bUseAsyncCooking = false;   // le sol porte dès la première image
		CourBlocks(Floor);
		Adopt(Floor);
		TArray<FVector> Up;
		Up.Init(FVector::UpVector, Shapes.FloorVertices.Num());
		Floor->CreateMeshSection_LinearColor(0, Shapes.FloorVertices, Shapes.FloorTriangles, Up, NoUV, NoColor, NoTangent, true, false);
	}
	if (Shapes.Hulls.Num() > 0)
	{
		UProceduralMeshComponent* Ramps = CourNew<UProceduralMeshComponent>(this, TEXT("RampesCollision"));
		Ramps->bUseComplexAsSimpleCollision = false;
		Ramps->bUseAsyncCooking = false;
		CourBlocks(Ramps);
		Adopt(Ramps);
		// les volumes convexes ne donnent pas de bornes au composant : une section invisible les porte, pour la navigation
		TArray<FVector> Points, Up;
		TArray<int32> Triangles;
		for (const FBSCourHull& H : Shapes.Hulls)
		{
			Points.Append(H.Points);
		}
		Up.Init(FVector::UpVector, Points.Num());
		for (int32 i = 0; i + 2 < Points.Num(); i += 3)
		{
			Triangles.Append({i, i + 1, i + 2});
		}
		Ramps->CreateMeshSection_LinearColor(0, Points, Triangles, Up, NoUV, NoColor, NoTangent, false, false);
		// tous d'un coup : chaque appel recalcule la physique du composant
		TArray<TArray<FVector>> Convex;
		for (const FBSCourHull& H : Shapes.Hulls)
		{
			Convex.Add(H.Points);
		}
		Ramps->SetCollisionConvexMeshes(Convex);
	}
}

UMaterialInterface* ABSCourArenaActor::LoadCourMaterial(EBSCourMat Mat)
{
	const FString Path = MaterialPath(FBSCourDecor::PlaceName(Layout.Place), FBSCourDecor::MaterialName(Mat));
	UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Loaded)
	{
		BuildErrors.AddUnique(FString::Printf(TEXT("matière %s absente (lancer unreal/tools/arena/cour/build_cour.py)"), *Path));
	}
	return Loaded;
}

bool ABSCourArenaActor::BuildDecor(const FBSCourDecor& Source)
{
	using namespace BSCourActorImpl;
	const bool bNanite = BSDecorNanite::IsEnabled();
	bool bPaintedSky = false;
	const TArray<FVector2D> NoUV;
	for (const FBSCourBlock& Block : Source.Blocks)
	{
		const auto Pose = [this, &Block](UMeshComponent& Mesh, bool bShadow)
		{
			Mesh.SetMobility(EComponentMobility::Movable);
			Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh.SetCanEverAffectNavigation(false);
			Mesh.SetCastShadow(bShadow);
			if (Block.bShadowOnly)
			{
				Mesh.SetVisibility(false);
				Mesh.bCastHiddenShadow = true;
				Mesh.bAffectDynamicIndirectLighting = false;
			}
			Mesh.SetRelativeTransform(FTransform(Block.AxisX, Block.AxisY, Block.AxisZ, Block.Origin));
			Adopt(&Mesh);
			if (Block.Name == TEXT("Relief"))
			{
				SeedBound.AddUnique(&Mesh);
			}
			if (Block.SpinRad != 0.0)
			{
				Mesh.bAffectDistanceFieldLighting = false;   // Lumen sans rayons matériels referait sa carte de distances à chaque image
				Spinners.Add(&Mesh);
				SpinRest.Add(Mesh.GetRelativeTransform().GetRotation());
				SpinSpeed.Add(Block.SpinRad);
			}
		};
		const auto NewMesh = [this, &Block, &Pose](const TCHAR* Suffix, bool bShadow)
		{
			UProceduralMeshComponent* Mesh = CourNew<UProceduralMeshComponent>(this, *(FString(TEXT("Decor")) + Block.Name + Suffix));
			Pose(*Mesh, bShadow);
			return Mesh;
		};
		const auto AddSection = [&NoUV](UProceduralMeshComponent& Mesh, UMaterialInterface* Material, const TArray<FVector>& Vertices,
			const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV1, const TArray<FLinearColor>& Colors,
			const TArray<FVector>& Along)
		{
			TArray<FProcMeshTangent> Tangents;
			Tangents.Reserve(Along.Num());
			for (const FVector& T : Along)
			{
				Tangents.Emplace(T, false);
			}
			const int32 Index = Mesh.GetNumSections();
			// bSRGBConversion à faux : ton, ouverture, phase et taille restent linéaires dans les canaux
			Mesh.CreateMeshSection_LinearColor(Index, Vertices, Triangles, Normals, NoUV, UV1, NoUV, NoUV, Colors, Tangents, false, false);
			Mesh.SetMaterial(Index, Material);
		};
		UMaterialInterface* Materials[static_cast<int32>(EBSCourMat::Count)] = {};
		TArray<FBSDecorSource> ToCut[2];
		CourToCut(Block, ToCut);
		// ce qui ne se découpe pas garde trois composants au plus par bloc, ciel à part
		UProceduralMeshComponent* Whole[3] = {nullptr, nullptr, nullptr};
		for (int32 i = 0; i < static_cast<int32>(EBSCourMat::Count); ++i)
		{
			const EBSCourMat Mat = static_cast<EBSCourMat>(i);
			const FBSCourSection& S = Block.Section(Mat);
			if (S.IsEmpty())
			{
				continue;
			}
			Materials[i] = LoadCourMaterial(Mat);
			if (!Materials[i] && CourNeedsOwnMaterial(Mat))
			{
				continue;   // pas de matière : ni coque ni carrés gris
			}
			const bool bSky = Mat == EBSCourMat::Ciel;
			const int32 Kind = bSky ? 2 : (Block.bCastShadow && FBSCourDecor::CastsShadow(Mat) ? 0 : 1);
			if (FBSCourDecor::CanCut(Mat))
			{
				continue;   // dans ToCut
			}
			UProceduralMeshComponent*& Mesh = Whole[Kind];
			if (!Mesh)
			{
				static const TCHAR* const Suffix[3] = {TEXT(""), TEXT("SansOmbre"), TEXT("Ciel")};
				Mesh = NewMesh(Suffix[Kind], Kind == 0);
				Mesh->SetBoundsScale(1.05f);   // la boîte n'a plus la pierre voisine pour marge : le vent pousse l'étoffe d'une dizaine de cm
				if (bSky)
				{
					Mesh->bAffectDynamicIndirectLighting = false;
					Mesh->bAffectDistanceFieldLighting = false;
					Mesh->ComponentTags.AddUnique(TEXT("CielPeint"));   // la « Nuit Néon » l'assombrit (BSMatchNight)
					Mesh->MarkRenderStateDirty();
				}
			}
			AddSection(*Mesh, Materials[i], S.Vertices, S.Triangles, S.Normals, S.UV1, S.Colors, S.Tangents);
			bPaintedSky = bPaintedSky || bSky;
		}
		for (int32 Kind = 0; Kind < 2; ++Kind)
		{
			for (const FBSDecorCell& Cell : BSDecorCells::Split(ToCut[Kind]))
			{
				const TArray<FBSDecorMeshPart> Parts = CourParts(Block, Cell);
				UStaticMesh* Ready = bNanite && CourIsFixed(Block) ? BSDecorNanite::Find(CourNaniteFolder, BSDecorCells::Key(Parts)) : nullptr;
				if (Ready)
				{
					UStaticMeshComponent* Fixed = CourNew<UStaticMeshComponent>(this, *(FString(TEXT("Nanite")) + Block.Name));
					Fixed->SetStaticMesh(Ready);
					for (int32 P = 0; P < Parts.Num(); ++P)
					{
						Fixed->SetMaterial(P, Materials[Parts[P].Id]);
					}
					Pose(*Fixed, Kind == 0);
					++NanitePieces;
					continue;
				}
				ClassicPieces += CourIsFixed(Block) ? 1 : 0;
				UProceduralMeshComponent* Mesh = NewMesh(Kind == 0 ? TEXT("Cellule") : TEXT("CelluleSansOmbre"), Kind == 0);
				for (const FBSDecorMeshPart& Part : Parts)
				{
					AddSection(*Mesh, Materials[Part.Id], Part.Vertices, Part.Triangles, Part.Normals, NoUV, Part.Colors, Part.Tangents);
				}
			}
		}
	}
	return bPaintedSky;
}

void ABSCourArenaActor::BuildLighting(const FBSCourDecor& Source, bool bPaintedSky)
{
	using namespace BSCourActorImpl;
	const FBSCourLook& L = Layout.Look;

	Star->SetRelativeRotation(BSArenaSpace::GodotLightDirectionToUnreal(L.StarRotationDeg).Rotation());
	Star->SetIntensity(L.StarEnergy * Calib.StarLuxPerEnergy);
	Star->SetLightColor(CourLinear(L.StarColor), true);
	Star->LightSourceAngle = L.StarSoftDeg;
	Star->SetAtmosphereSunLight(!bPaintedSky);
	Star->SetCastShadows(true);
	Star->SetSpecularScale(Calib.StarSpecular);
	Star->DynamicShadowDistanceMovableLight = 12000.f;   // la cour et ses galeries ; au-delà, les tours sont en silhouette
	Star->DynamicShadowCascades = 4;
	Star->SetVolumetricScatteringIntensity(L.bDay ? 1.f : 1.4f);
	Star->MarkRenderStateDirty();

	Rim->SetVisibility(L.RimEnergy > 0.f);
	Rim->SetRelativeRotation(FRotator(-L.RimElevationDeg, 180.f, 0.f));
	Rim->SetIntensity(L.RimEnergy * Calib.RimLuxPerEnergy);
	Rim->SetLightColor(CourLinear(L.RimColor), true);
	Rim->SpecularScale = 0.f;   // comme Godot : un liseré, pas de reflet qui court sur le sol mouillé
	Rim->SetAtmosphereSunLight(false);
	Rim->ForwardShadingPriority = -1;
	Rim->SetCastShadows(false);
	Rim->SetVolumetricScatteringIntensity(0.f);
	Rim->SetIndirectLightingIntensity(0.f);
	Rim->MarkRenderStateDirty();

	// l'astre laisse les galeries et les faces nord dans le noir : l'appoint les révèle sans charger les reflets du sol mouillé
	const FVector StarDir = BSArenaSpace::GodotLightDirectionToUnreal(L.StarRotationDeg);
	const float FillLux = L.bDay ? Calib.DayFillLux : Calib.NightFillLux;
	Fill->SetVisibility(FillLux > 0.f);
	Fill->SetRelativeRotation(FRotator(-Calib.FillElevationDeg, FVector(-StarDir.X, -StarDir.Y, 0.0).Rotation().Yaw, 0.f));
	Fill->SetIntensity(FillLux);
	Fill->SetLightColor(CourLinear(L.bDay ? CourFillDay : CourFillNight), true);
	Fill->SpecularScale = 0.f;
	Fill->SetAtmosphereSunLight(false);
	Fill->ForwardShadingPriority = -2;
	Fill->SetCastShadows(false);
	Fill->SetVolumetricScatteringIntensity(0.f);
	Fill->SetIndirectLightingIntensity(0.f);
	Fill->MarkRenderStateDirty();

	HeroLight->SetIntensityUnits(ELightUnits::Candelas);
	HeroLight->SetIntensity(L.HeroEnergy * Calib.HeroCdPerEnergy);
	HeroLight->SetLightColor(CourLinear(L.HeroColor), true);
	HeroLight->SetAttenuationRadius(L.HeroRange * 100.f);
	HeroLight->SetCastShadows(false);
	HeroLight->SpecularScale = 0.2f;
	HeroLight->SetVolumetricScatteringIntensity(0.f);

	SkyAtmosphere->SetVisibility(!bPaintedSky);
	SkyLight->SetIntensity(L.AmbientEnergy * Calib.SkyLightPerEnergy * (L.bDay ? Calib.DaySkyGain : Calib.NightSkyGain));
	// le ciel capté porte déjà sa teinte : l'ambiante de Godot ne garde qu'un tiers de sa couleur, sinon les ombres virent au bleu cru
	const FLinearColor Ambient = CourLinear(L.AmbientColor);
	const float Grey = 0.2126f * Ambient.R + 0.7152f * Ambient.G + 0.0722f * Ambient.B;
	const FLinearColor Balance = L.bDay ? Calib.DaySkyTint : FLinearColor::White;   // de jour, le ciel bleu peindrait toute la pierre à l'ombre
	SkyLight->SetLightColor(FLinearColor(FMath::Lerp(Grey, Ambient.R, 0.33f) * Balance.R, FMath::Lerp(Grey, Ambient.G, 0.33f) * Balance.G, FMath::Lerp(Grey, Ambient.B, 0.33f) * Balance.B));
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->SetLowerHemisphereColor(CourLinear(L.FogColor) * 0.25f);
	SkyLight->MarkRenderStateDirty();

	Fog->SetFogDensity(L.FogDensity * Calib.FogDensityScale);
	Fog->SetFogHeightFalloff(Calib.FogHeightFalloff);
	Fog->SetFogInscatteringColor(CourLinear(L.FogColor));
	Fog->SetFogMaxOpacity(0.85f);
	Fog->SetStartDistance(L.FogStartM * 100.f);
	Fog->SetFogCutoffDistance(bPaintedSky ? 60000.f : 0.f);   // le ciel peint garde ses couleurs
	// mer de brume : tout le vide sous FogTopM, presque rien à la hauteur où l'on se bat
	Fog->SecondFogData.FogDensity = L.bDay ? 0.12f : 0.4f;
	Fog->SecondFogData.FogHeightFalloff = 2.f;
	Fog->SecondFogData.FogHeightOffset = L.FogTopM * 100.f - 2000.f;
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogDistance(L.VolFogLength * 100.f);
	Fog->SetVolumetricFogAlbedo(CourLinear(L.VolFogAlbedo).ToFColor(true));
	Fog->SetVolumetricFogScatteringDistribution(FMath::Clamp(L.VolFogAnisotropy, -0.9f, 0.9f));
	Fog->SetVolumetricFogExtinctionScale(Calib.VolumetricExtinctionScale * L.VolFogScale);
	Fog->MarkRenderStateDirty();

	const bool bDoor = !Layout.Door.bPresent || BuildForgeDoor();
	for (const FBSCourLight& Li : Source.Lights)
	{
		float Cd = 0.f, Range = 0.f, Specular = 0.3f;
		FBSRadomeRgb Tint;
		const TCHAR* Name = TEXT("Bougies");
		switch (Li.Kind)
		{
		case EBSCourLight::Brazier:
			Name = TEXT("Brasero");
			Cd = L.BrazierEnergy * Calib.BrazierCdPerEnergy;
			Specular = 0.04f;   // au-delà, une tache orange couvre le sol mouillé : cette couleur annonce le feu
			Range = L.BrazierRange * 100.f;
			Tint = L.BrazierColor;
			break;
		case EBSCourLight::Focal:
			Name = TEXT("LueurAstrolabe");
			Cd = L.FocalEnergy * Calib.FocalCdPerEnergy;
			Range = L.FocalRange * 100.f;
			Tint = L.FocalColor;
			Specular = 0.f;
			break;
		case EBSCourLight::Door:
			if (bDoor)
			{
				continue;   // BSBossStage éclaire la vraie porte
			}
			Name = TEXT("LueurForge");
			Cd = Calib.DoorSpillCd;
			Range = CourForgeRangeCm;
			Tint = CourForgeColor;
			break;
		case EBSCourLight::LastStar:
			if (L.bDay)
			{
				continue;
			}
			Name = TEXT("DerniereLampe");
			Cd = Calib.LastStarCd;
			Range = CourLastStarRangeCm;
			Tint = CourLastStarColor;
			Specular = 0.f;
			break;
		case EBSCourLight::Gallery:
			Name = TEXT("LueurGalerie");
			Cd = L.bDay ? Calib.DayGalleryCd : Calib.GalleryCd;
			Range = CourGalleryRangeCm;
			Tint = L.bDay ? CourDayGalleryColor : CourGalleryColor;
			Specular = 0.f;
			break;
		default:
			Cd = L.CandleEnergy * Calib.CandleCdPerEnergy;
			Range = CourCandleRangeCm;
			Specular = 0.f;   // sinon une tache pâle traîne sur le sol mouillé, loin de la bougie
			Tint = CourCandleColor;
			break;
		}
		if (Cd <= 0.f)
		{
			continue;
		}
		UPointLightComponent* P = CourNew<UPointLightComponent>(this, Name);
		P->SetMobility(EComponentMobility::Movable);
		P->SetRelativeLocation(Li.Location);
		P->SetIntensityUnits(ELightUnits::Candelas);
		P->SetIntensity(Cd);
		P->SetLightColor(CourLinear(Tint), true);
		P->SetAttenuationRadius(Range);
		P->SetCastShadows(Li.Kind == EBSCourLight::Brazier && Calib.bBrazierShadows);
		P->SpecularScale = Specular;
		if (Li.Kind == EBSCourLight::Gallery)
		{
			P->ComponentTags.Add(TEXT("NuitNeon"));
		}
		P->SourceRadius = Li.Kind == EBSCourLight::Focal ? 120.f : (Li.Kind == EBSCourLight::Gallery ? 60.f : 14.f);
		Adopt(P);
		if (Li.Kind == EBSCourLight::Brazier)
		{
			Braziers.Add(P);
		}
	}

	FPostProcessSettings& S = PostProcess->Settings;
	S = FPostProcessSettings();
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = FMath::Log2(FMath::Max(L.Exposure, 0.01f)) + Calib.ExposureEV;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, L.Saturation);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, L.Contrast);
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = L.GlowIntensity * Calib.BloomScale;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = L.GlowThreshold;
	S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionRadius = L.SsaoRadius * 100.f;
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = FMath::Clamp(L.SsaoIntensity * 0.4f, 0.f, 1.f);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = L.VignetteAlpha;
	const FString GradePath = MaterialPath(FBSCourDecor::PlaceName(Layout.Place), TEXT("Etalonnage"));
	if (UMaterialInterface* GradeMaterial = LoadObject<UMaterialInterface>(nullptr, *GradePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		S.AddBlendable(GradeMaterial, 1.f);
	}
	else
	{
		BuildErrors.Add(FString::Printf(TEXT("étalonnage %s absent (lancer unreal/tools/arena/cour/build_cour.py)"), *GradePath));
	}

	const float Radius = GetPlayHalfCm() * 1.5f;
	NavInvoker->SetGenerationRadii(Radius, Radius * 1.4f);
}

bool ABSCourArenaActor::BuildForgeDoor()
{
	// Mêmes pièces et même calage que ABSArenaActor::BuildForgeDoor (env_porte_forge.glb importé par build_fonderie.py) :
	// abscisse attendue du centre de chaque pièce, en mètres, dans le repère de la porte
	struct FCourPiece { const TCHAR* Name; double CenterXM; };
	static const FCourPiece Pieces[] = {
		{TEXT("Cadre"), 0.0}, {TEXT("BattantG"), -1.619}, {TEXT("BattantD"), 1.619}, {TEXT("BarreG"), -1.165}, {TEXT("BarreD"), 1.165}};
	const FVector Sill = BSRadomeSpace::ToUnreal(FVector(Layout.Door.SillX, Layout.Rules.TerraceHeight, Layout.Door.AlongM));
	const FVector Court = BSRadomeSpace::DirToUnreal(FVector(-1.0, 0.0, 0.0));
	TArray<UMeshComponent*> Ready;
	const FRotator Rot = FRotationMatrix::MakeFromYZ(Court, FVector::UpVector).Rotator() + FRotator(0.f, Calib.DoorMeshYawDeg, 0.f);
	for (const FCourPiece& P : Pieces)
	{
		const FString DoorDir = TEXT("/Game/BestSlayer/Arena/Fonderie/Porte/");
		const FString SmPath = FString::Printf(TEXT("%sSM_Porte_%s.SM_Porte_%s"), *DoorDir, P.Name, P.Name);
		const FString SkPath = FString::Printf(TEXT("%sSK_Porte_%s.SK_Porte_%s"), *DoorDir, P.Name, P.Name);
		UStaticMesh* Sm = LoadObject<UStaticMesh>(nullptr, *SmPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		USkeletalMesh* Sk = Sm ? nullptr : LoadObject<USkeletalMesh>(nullptr, *SkPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Sm && !Sk)
		{
			BuildErrors.Add(FString::Printf(TEXT("porte de forge : %s absent (lancer unreal/tools/arena/build_fonderie.py) ; grille de fournaise seule"), *SmPath));
			return false;
		}
		const FBox B = Sm ? Sm->GetBoundingBox() : Sk->GetBounds().GetBox();
		const double Scale = B.GetSize().Z < 100.0 ? 100.0 : 1.0;
		const FVector Offset(P.CenterXM * 100.0 - B.GetCenter().X * Scale, 0.0, 0.0);
		const FName CompName = *FString::Printf(TEXT("Porte%s"), P.Name);
		UMeshComponent* C = nullptr;
		if (Sm)
		{
			UStaticMeshComponent* Solid = BSCourActorImpl::CourNew<UStaticMeshComponent>(this, CompName);
			Solid->SetStaticMesh(Sm);
			C = Solid;
		}
		else
		{
			USkeletalMeshComponent* Soft = BSCourActorImpl::CourNew<USkeletalMeshComponent>(this, CompName);
			Soft->SetSkeletalMesh(Sk);
			C = Soft;
		}
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // présentation seulement, comme Godot
		C->SetCanEverAffectNavigation(false);
		C->SetRelativeTransform(FTransform(Rot, Sill + Rot.RotateVector(Offset), FVector(Scale)));
		C->ComponentTags.Add(TEXT("PorteForge"));
		Ready.Add(C);
	}
	for (UMeshComponent* C : Ready)
	{
		Adopt(C);   // la porte entière ou rien : BSBossStage attend ses cinq pièces
	}
	return true;
}

FTransform ABSCourArenaActor::OnGround(const FVector2D& Point, const FVector2D& LookAt) const
{
	const FVector From = BSRadomeSpace::ToUnreal(FVector(Point.X, Layout.WalkHeight(Point), Point.Y));
	const FVector To = BSRadomeSpace::ToUnreal(FVector(LookAt.X, 0.0, LookAt.Y));
	return FTransform((To - From).GetSafeNormal2D().Rotation(), From) * GetActorTransform();
}

void ABSCourArenaActor::BuildMarkers()
{
	const FTransform ToLocal = GetActorTransform().Inverse();
	auto Arrow = [this, &ToLocal](const TCHAR* Name, const FTransform& World, const FColor& Color)
	{
		UArrowComponent* A = BSCourActorImpl::CourNew<UArrowComponent>(this, FName(Name));
		A->SetRelativeTransform(World * ToLocal);
		A->SetArrowColor(Color);
		A->ArrowSize = 2.f;
		A->SetHiddenInGame(true);
		Adopt(A);
	};
	for (const FVector2D& G : Layout.GatePoints)
	{
		Arrow(TEXT("PorteDeVague"), OnGround(G, FVector2D::ZeroVector), FColor(170, 90, 255));
	}
	for (const FTransform& H : GetHeroStarts())
	{
		Arrow(TEXT("DepartHeros"), H, FColor(80, 200, 255));
	}
	Arrow(TEXT("PlaceBoss"), GetBossDoor(), FColor(255, 110, 30));
}

TArray<FVector> ABSCourArenaActor::GetGatePoints() const
{
	TArray<FVector> Out;
	for (const FVector2D& G : Layout.GatePoints)
	{
		Out.Add(OnGround(G, FVector2D::ZeroVector).GetLocation());
	}
	return Out;
}

TArray<FTransform> ABSCourArenaActor::GetHeroStarts() const
{
	TArray<FTransform> Out;
	for (const FVector2D& H : Layout.HeroSpawns)
	{
		Out.Add(OnGround(H, H + FVector2D(0.0, -1.0)));   // −z = nord : l'astrolabe en face
	}
	return Out;
}

FTransform ABSCourArenaActor::GetHeroStart() const
{
	const TArray<FTransform> Starts = GetHeroStarts();
	return Starts.IsEmpty() ? GetActorTransform() : Starts[0];
}

TArray<FVector> ABSCourArenaActor::GetEnemySpawns() const
{
	TArray<FVector> Out;
	for (const FVector2D& P : Layout.EnemySpawns)
	{
		Out.Add(OnGround(P, FVector2D::ZeroVector).GetLocation());
	}
	return Out;
}

FTransform ABSCourArenaActor::GetBossDoor() const
{
	return OnGround(Layout.BossEntry(), FVector2D::ZeroVector);
}

void ABSCourArenaActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBuilt)
	{
		return;
	}
	Clock += DeltaSeconds;
	for (int32 i = 0; i < Spinners.Num(); ++i)
	{
		if (IsValid(Spinners[i]))
		{
			Spinners[i]->SetRelativeRotation(SpinRest[i] * FQuat(FVector::UpVector, FMath::Fmod(Clock * SpinSpeed[i], 2.0 * UE_DOUBLE_PI)));
		}
	}
	const float Base = Layout.Look.BrazierEnergy * Calib.BrazierCdPerEnergy;
	for (int32 i = 0; i < Braziers.Num(); ++i)
	{
		if (IsValid(Braziers[i]))
		{
			const float K = FBSCourDecor::BrazierFlicker(static_cast<float>(FMath::Fmod(Clock, 3600.0)), i);
			Braziers[i]->SetIntensity(Base * (1.f + (K - 1.f) * 0.6f));
		}
	}
	FollowCamera();
}

void ABSCourArenaActor::FollowCamera()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const FBSCourLook& L = Layout.Look;
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager)
	{
		HeroLight->SetVisibility(false);
		return;
	}
	const FVector Forward = PC->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		return;   // caméra à la verticale : on garde la dernière direction
	}
	// le contre-jour vient de derrière les sujets, vers la caméra, en légère plongée
	const FRotator Travel(-L.RimElevationDeg, (-Forward).Rotation().Yaw, 0.f);
	Rim->SetWorldRotation(Travel);
	const APawn* Hero = PC->GetPawn();
	HeroLight->SetVisibility(Hero != nullptr && L.HeroEnergy > 0.f);
	if (Hero)
	{
		// depuis les pieds, comme Godot : l'origine du pion d'Unreal est au milieu de sa capsule
		const FVector Feet = Hero->GetActorLocation() - FVector(0.0, 0.0, Hero->GetSimpleCollisionHalfHeight());
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
		HeroLight->SetWorldLocation(Feet + Right * (L.HeroOffset.X * 100.0) + FVector::UpVector * (L.HeroOffset.Y * 100.0) - Forward * (L.HeroOffset.Z * 100.0));
	}
}
