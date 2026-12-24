#include "PvP/BSPvpArenaActor.h"

#include "Arena/BSArenaLayout.h"
#include "Arena/BSArenaMeshBuilder.h"
#include "BestSlayer.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpFx.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "PvP/BSPvpModel.h"

namespace BSPvpArenaImpl
{
	constexpr int32 MatCount = static_cast<int32>(EBSPvpMat::Count);
	/** Hauteur du foyer des braseros de la fosse et de leur lampe (cm). */
	constexpr float PitFireZ = 100.f;
	constexpr float PitLampZ = 160.f;
	constexpr float CurtainHeight = 260.f;

	FBSPvpJsonNumbers Read(const TCHAR* File, TArray<FString>& Errors)
	{
		return FBSPvpJsonNumbers::FromFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), File), Errors);
	}

	float Num(const IBSPvpNumbers& From, const TCHAR* Key, float Default)
	{
		double Value = 0.0;
		return From.Number(Key, Value) ? static_cast<float>(Value) : Default;
	}

	/** Remplace la matière du kit de la Fonderie finissant par From par sa sœur To, rangée au même endroit ; garde la
	 *  première si l'autre n'a pas été construite. */
	void SwapMatter(UStaticMeshComponent& Mesh, const TCHAR* From, const TCHAR* To)
	{
		for (int32 I = 0; I < Mesh.GetNumMaterials(); ++I)
		{
			UMaterialInterface* M = Mesh.GetMaterial(I);
			if (!M || !M->GetName().EndsWith(From)) { continue; }
			const FString Path = M->GetPathName().Replace(From, To);
			if (UMaterialInterface* Calm = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { Mesh.SetMaterial(I, Calm); }
			else { UE_LOG(LogBestSlayer, Warning, TEXT("Débordement : matière %s absente, l'ancienne reste (lancer unreal/tools/arena/build_fonderie.py)"), *Path); }
		}
	}
}

ABSPvpArena::ABSPvpArena()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	Furniture = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mobilier"));
	Furniture->SetupAttachment(Root);
	Furniture->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Furniture->SetCanEverAffectNavigation(false);
}

void ABSPvpArena::OnConstruction(const FTransform& Transform)
{
	// Pas celle de la Fonderie : elle bâtirait d'abord la cour du solo
	AActor::OnConstruction(Transform);
	BuildCourt();
}

void ABSPvpArena::BeginPlay()
{
	Super::BeginPlay();
	Effects = ABSPvpEffects::Ensure(*GetWorld());
	if (ABSPvpEffects* Fx = Effects.Get())
	{
		Fx->SetLayer(this, [this](const FVector& Eye, float Now, FBSVfxMesh& Solid, FBSVfxMesh& Glow, FBSVfxMesh&)
		{
			Paint(Eye, Now, Solid, Glow);
		});
	}
}

void ABSPvpArena::BuildCourt()
{
	using namespace BSPvpArenaImpl;
	TArray<FString> Errors;
	const FString DataDir = UBSGameDataSubsystem::ResolveDataDirectory();
	FBSArenaLayout Court;
	FBSPvpData Data;
	const FBSPvpJsonNumbers Yard = Read(TEXT("arena_debordement.json"), Errors);
	if (!FBSArenaLayoutLoader::Load(DataDir, TEXT("fonderie"), Court, Errors) || !BSPvpData::Load(DataDir, Data, Errors) || !Yard.IsValid())
	{
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Arène du Débordement : %s"), *Error); }
		return;
	}
	// Mêmes clés que Godot : half, wall, plinths et islands remplacent celles de La Fonderie
	Court.Half = Num(Yard, TEXT("half"), Data.Half);
	Court.GameplayHalf = Court.Half;
	Plan = FBSDebordementLayout::Build(Yard, Data.Debordement, Court.BayCount());
	Court.WallHeight = Plan.WallHeight;
	Court.WallThickness = Plan.WallThickness;
	Court.GatePoints.Reset();
	Court.Plinths.Reset();
	for (const FBSDebordementLayout::FPlinth& P : Plan.Plinths)
	{
		FBSArenaPlinth& Out = Court.Plinths.AddDefaulted_GetRef();
		Out.Pos = P.At;
		Out.Radius = P.Radius;
		Out.Height = P.Height;
	}
	Court.Islands.Reset();
	for (const FBSDebordementLayout::FIsland& I : Plan.Islands)
	{
		FBSArenaIsland& Out = Court.Islands.AddDefaulted_GetRef();
		Out.Kind = I.Kind;
		Out.Pos = I.At;
		Out.RotDeg = I.YawDeg;
		Out.Size = I.Size;
	}
	Court.HeroStart = BSDebordementRules::SpawnPoints(EBSPvpTeam::Rouge, 1, Data.Debordement)[0];

	// Décor calmé autour des Fanaux (`decor_tame`) : feux sourds, alcôves froides, porte presque éteinte
	const FBSPvpArenaLook& Look = Plan.Look;
	Court.Lighting.Brazier.Energy *= Look.ForgeMult;
	Court.Lighting.Alcove.Color = ABSPvpEffects::Tint(Look.AlcoveColor);
	Court.Lighting.Alcove.Energy *= Look.AlcoveMult;
	Court.Lighting.Door.Color = ABSPvpEffects::Tint(Look.DoorColor);
	Court.Lighting.Door.Energy *= Look.DoorMult;
	// Deux jeux de valeurs, avec et sans décor modélisé, calmés de la même façon
	FBSArenaRenderCalibration Light, Fallback;
	FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Light, Errors);
	TArray<FString> Same;   // même fichier : ses erreurs sont déjà notées
	FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Fallback, Same, false);
	for (FBSArenaRenderCalibration* Set : {&Light, &Fallback})
	{
		Set->DoorSillEnergy *= Look.DoorMult;
		Set->AlcoveColor = Court.Lighting.Alcove.Color;   // les teintes calmées priment sur celles du décor modélisé
		Set->DoorColor = Court.Lighting.Door.Color;
		FString FillColor;
		if (Yard.Text(TEXT("decor_tame.arch_fill.color"), FillColor))
		{
			Set->BayFillColor = ABSPvpEffects::Tint(FillColor);
			Set->BayFillCd = Num(Yard, TEXT("decor_tame.arch_fill.energy"), 0.f) * Set->AlcoveCdPerEnergy;
			Set->BayFillRangeM = Num(Yard, TEXT("decor_tame.arch_fill.range_m"), Set->BayFillRangeM);
		}
	}

	Portcullis.Reset();
	Barriers.Reset();
	GateLamps.Reset();
	PitLamps.Reset();
	BuildFrom(Court, &Light, &Fallback);
	CalmFonderie();
	CalmFloor(Yard, Read(TEXT("arena_fonderie.json"), Errors));
	BuildFurniture();
	BuildWalls();
}

void ABSPvpArena::CalmFonderie()
{
	// Feux et vapeur éteints près des Fanaux : ils volaient le regard à la tour, ou passaient pour sa fumée
	const TArray<TObjectPtr<USceneComponent>> Decors = Built; // figé : un foyer éteint s'ajoute à Built en route
	for (USceneComponent* Part : Decors)
	{
		// Soleil de la porte du boss (décor modélisé) : forge éteinte, la fente prend le fer du battant
		UStaticMeshComponent* Iron = Cast<UStaticMeshComponent>(Part);
		if (Iron && Iron->GetName().StartsWith(TEXT("Decor_vantail")))
		{
			UMaterialInterface* Fonte = nullptr;
			for (int32 I = 0; I < Iron->GetNumMaterials(); ++I)
			{
				UMaterialInterface* M = Iron->GetMaterial(I);
				if (M && M->GetName().EndsWith(TEXT("_Fonte"))) { Fonte = M; }
			}
			for (int32 I = 0; Fonte && I < Iron->GetNumMaterials(); ++I)
			{
				UMaterialInterface* M = Iron->GetMaterial(I);
				if (M && M->GetName().EndsWith(TEXT("_Lueur"))) { Iron->SetMaterial(I, Fonte); }
			}
		}
		if (UInstancedStaticMeshComponent* Set = Cast<UInstancedStaticMeshComponent>(Part))
		{
			for (const TCHAR* Module : {TEXT("vapeur"), TEXT("flamme"), TEXT("escarbilles")})
			{
				if (!Set->GetName().StartsWith(FString(TEXT("Decor_")) + Module)) { continue; }
				for (int32 I = Set->GetInstanceCount() - 1; I >= 0; --I)
				{
					FTransform At;
					if (Set->GetInstanceTransform(I, At, false) && Plan.Quiets(Module, At.GetLocation())) { Set->RemoveInstance(I); }
				}
			}
			// Néons sourds et gris chaud dans toute la cour : leur ambre était celui de l'adversaire (`neon_mult`, `neon_color`)
			BSPvpArenaImpl::SwapMatter(*Set, TEXT("_Tube"), TEXT("_TubeCalme"));
			CoolForges(*Set);
			continue;
		}
		UPointLightComponent* Lamp = Cast<UPointLightComponent>(Part);
		if (!Lamp || !Lamp->GetName().StartsWith(TEXT("Brasero")))
		{
			continue;
		}
		if (Plan.IsNearFanal(Lamp->GetRelativeLocation(), Plan.Look.ForgeColdM)) { Lamp->SetVisibility(false); }
	}
}

void ABSPvpArena::CoolForges(UInstancedStaticMeshComponent& Set)
{
	// Fours et vasques proches d'un Fanal : même modèle, charbon froid à la place de la braise. Une matière vaut pour
	// toutes les copies d'un module : celles à éteindre passent dans un module jumeau
	bool bHot = false;
	for (int32 I = 0; I < Set.GetNumMaterials(); ++I)
	{
		const UMaterialInterface* M = Set.GetMaterial(I);
		bHot |= M && (M->GetName().EndsWith(TEXT("_Gueule")) || M->GetName().EndsWith(TEXT("_Braise")) || M->GetName().EndsWith(TEXT("_Coulee")));
	}
	TArray<FTransform> Cold;
	for (int32 I = bHot ? Set.GetInstanceCount() - 1 : -1; I >= 0; --I)
	{
		FTransform At;
		if (!Set.GetInstanceTransform(I, At, false) || !Plan.IsNearFanal(At.GetLocation(), Plan.Look.ForgeColdM)) { continue; }
		Cold.Add(At);
		Set.RemoveInstance(I);
	}
	if (Cold.Num() == 0)
	{
		return;
	}
	UInstancedStaticMeshComponent* Twin = NewObject<UInstancedStaticMeshComponent>(this,
		MakeUniqueObjectName(this, UInstancedStaticMeshComponent::StaticClass(), TEXT("Froid")));
	Twin->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Twin->SetupAttachment(Root);
	Twin->SetMobility(EComponentMobility::Movable);
	Twin->SetStaticMesh(Set.GetStaticMesh());
	Twin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Twin->SetCanEverAffectNavigation(false);
	Twin->SetCastShadow(Set.CastShadow);
	Built.Add(Twin);
	Twin->RegisterComponent();
	for (int32 I = 0; I < Set.GetNumMaterials(); ++I) { Twin->SetMaterial(I, Set.GetMaterial(I)); }
	for (const TCHAR* Hot : {TEXT("_Gueule"), TEXT("_Braise"), TEXT("_Coulee")}) { BSPvpArenaImpl::SwapMatter(*Twin, Hot, TEXT("_Charbon")); }
	Twin->AddInstances(Cold, false, false);
}

void ABSPvpArena::CalmFloor(const IBSPvpNumbers& Court, const IBSPvpNumbers& Forge)
{
	using namespace BSPvpArenaImpl;
	// Centre de chaque moitié mat : eau et contraste repoussés vers les murs (clés `floor` de l'arène PvP). La matière
	// garde les réglages propres à Unreal : seules les valeurs que l'arène change sont corrigées, en rapport.
	// Ancien décor seulement : le sol modélisé de la grande cour porte déjà son eau et sa mousse
	// (fonderie_look.py > court_floor). Sa pierre garde le ton et le contraste du solo, choisis pour Unreal et déjà sombres.
	for (int32 I = 0; Decor && I < Decor->GetNumMaterials(); ++I)
	{
		UMaterialInterface* Base = Decor->GetMaterial(I);
		if (!Base || Base->GetName() != TEXT("MI_Fonderie_Sol"))
		{
			continue;
		}
		const auto Ratio = [&](const TCHAR* Key) { return Num(Court, Key, 1.f) / FMath::Max(Num(Forge, Key, 1.f), 0.001f); };
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		FLinearColor Contrast = Mid->K2_GetVectorParameterValue(TEXT("Contraste"));
		Contrast.R = Num(Court, TEXT("floor.center_contrast"), Contrast.R);
		Contrast.B = Num(Court, TEXT("floor.contrast_inner"), Contrast.B);
		Contrast.A = Num(Court, TEXT("floor.contrast_outer"), Contrast.A);
		Mid->SetVectorParameterValue(TEXT("Contraste"), Contrast);
		FLinearColor Tone = Mid->K2_GetVectorParameterValue(TEXT("Ton"));
		Tone.G *= Ratio(TEXT("floor.value"));
		Mid->SetVectorParameterValue(TEXT("Ton"), Tone);
		FLinearColor Water = Mid->K2_GetVectorParameterValue(TEXT("Eau"));
		Water.R *= Ratio(TEXT("floor.wet_amount"));
		Water.B = Num(Court, TEXT("floor.wet_inner"), Water.B);
		Water.A = Num(Court, TEXT("floor.wet_outer"), Water.A);
		Mid->SetVectorParameterValue(TEXT("Eau"), Water);
		FLinearColor Puddles = Mid->K2_GetVectorParameterValue(TEXT("Flaques"));
		Puddles.A = Num(Court, TEXT("floor.puddle_rough"), Puddles.A);
		Mid->SetVectorParameterValue(TEXT("Flaques"), Puddles);
		FLinearColor Edge = Mid->K2_GetVectorParameterValue(TEXT("Bordure"));
		Edge.R += Plan.Half - Num(Forge, TEXT("half"), Plan.Half);
		Mid->SetVectorParameterValue(TEXT("Bordure"), Edge);
		Decor->SetMaterial(I, Mid);
	}
}

UMaterialInterface* ABSPvpArena::Matter(EBSPvpMat Mat)
{
	// Matière de la Fonderie et sa clarté moyenne (« Valeur » de build_fonderie.py) : la teinte des données, divisée par
	// elle, redonne la couleur voulue par `layout.materials`
	const TCHAR* Name = TEXT("MI_Fonderie_Braise");
	float Mean = 0.f;
	switch (Mat)
	{
	case EBSPvpMat::Plaque: Name = TEXT("MI_Fonderie_Acier"); Mean = 0.2f; break;
	case EBSPvpMat::Fer: Name = TEXT("MI_Fonderie_Rouille"); Mean = 0.33f; break;
	case EBSPvpMat::Pierre: Name = TEXT("MI_Fonderie_Pierre"); Mean = 1.f; break;
	default: break;
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *MaterialPath(Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base || Mean <= 0.f)
	{
		return Base;
	}
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
	const FLinearColor Tint = ABSPvpEffects::Tint(Plan.Look.MatTint[static_cast<int32>(Mat)]);
	Mid->SetVectorParameterValue(TEXT("Teinte"), FLinearColor(Tint.R / Mean, Tint.G / Mean, Tint.B / Mean));
	return Mid;
}

UProceduralMeshComponent* ABSPvpArena::NewMesh(const TCHAR* Name)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this, MakeUniqueObjectName(this, UProceduralMeshComponent::StaticClass(), Name));
	Mesh->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->RegisterComponent();
	Built.Add(Mesh);
	return Mesh;
}

void ABSPvpArena::BuildFurniture()
{
	using namespace BSPvpArenaImpl;
	// Une fabrique par matière, pour le mobilier fixe puis pour chaque herse
	const int32 Movers = Plan.Gates.Num();
	TArray<FBSArenaMeshBuilder> Parts;
	Parts.SetNum((Movers + 1) * MatCount);
	Nets.Reset();
	for (const FBSPvpPart& P : Plan.Parts)
	{
		const int32 Group = P.Gate >= 0 && P.Gate < Movers ? P.Gate + 1 : 0;
		FBSArenaMeshBuilder& Shop = Parts[Group * MatCount + static_cast<int32>(P.Mat)];
		BSPvpModel::Faces(P, [&](const FVector& A, const FVector& B, const FVector& C)
		{
			if (P.Mat == EBSPvpMat::Filet)
			{
				Nets.Add(FNet{A, B, C, Group - 1});
			}
			else
			{
				Shop.AddTri(A, B, C);
			}
		});
	}
	UMaterialInterface* Matters[MatCount] = {};
	for (int32 M = 0; M < MatCount; ++M)
	{
		if (static_cast<EBSPvpMat>(M) != EBSPvpMat::Filet) { Matters[M] = Matter(static_cast<EBSPvpMat>(M)); }
	}
	Furniture->ClearAllMeshSections();
	for (int32 Group = 0; Group <= Movers; ++Group)
	{
		UProceduralMeshComponent* Mesh = Furniture;
		if (Group > 0)
		{
			Mesh = NewMesh(TEXT("Herse"));
			Portcullis.Add(Mesh);
		}
		int32 Section = 0;
		for (int32 M = 0; M < MatCount; ++M)
		{
			const FBSArenaMeshBuilder& Shop = Parts[Group * MatCount + M];
			if (!Shop.IsEmpty()) { Shop.Commit(Mesh, Section++, Matters[M]); }
		}
	}
	for (const FBSPvpGate& G : Plan.Gates)
	{
		UPointLightComponent* Lamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(Plan.Look.BreachColor), 5.5f);
		Lamp->SetRelativeLocation(BSArenaSpace::GroundToUnreal(G.Center, G.LampY));
		GateLamps.Add(Lamp);
		Built.Add(Lamp);
	}
	for (const FVector2D& At : Plan.PitFires)
	{
		UPointLightComponent* Lamp = ABSPvpEffects::AddLamp(*this, ABSPvpEffects::Tint(Plan.Look.PitFireColor), 9.f);
		Lamp->SetRelativeLocation(BSArenaSpace::GroundToUnreal(At) + FVector(0.f, 0.f, PitLampZ));
		PitLamps.Add(Lamp);
		Built.Add(Lamp);
	}
}

void ABSPvpArena::BuildWalls()
{
	for (const FBSPvpCollider& C : Plan.Colliders)
	{
		if (C.Fanal >= 0)
		{
			continue; // le Fanal porte les siennes
		}
		const bool bBarrier = C.Barrier >= 0;
		const TCHAR* Name = bBarrier ? TEXT("Passage") : TEXT("Mur");
		UBoxComponent* Box = NewObject<UBoxComponent>(this, MakeUniqueObjectName(this, UBoxComponent::StaticClass(), Name));
		Box->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Box->SetupAttachment(Root);
		const float Wide = C.Radius > 0.f ? C.Radius * 2.f : 0.f;
		const FVector Size(Wide > 0.f ? Wide : C.Size.X, C.Size.Y, Wide > 0.f ? Wide : C.Size.Z);
		Box->SetBoxExtent(FVector(Size.Z, Size.X, Size.Y) * 50.0, false);
		Box->SetRelativeLocationAndRotation(BSArenaSpace::ToUnreal(C.Center), FRotator(0.f, BSArenaSpace::YawToUnreal(C.YawDeg), 0.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		// Le mur se voit à 1,4 m et arrête jusqu'à 6 m : la caméra passe au-dessus sans buter dans le vide
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCanEverAffectNavigation(true);
		Box->SetHiddenInGame(true);
		Box->RegisterComponent();
		Built.Add(Box);
		if (bBarrier) { Barriers.Add(Box); }
	}
}

void ABSPvpArena::SetBreaches(bool bOpen, bool bWarn)
{
	Gates.Set(bOpen, bWarn);
	if (bOpen == bBreachesOpen)
	{
		return;
	}
	bBreachesOpen = bOpen;
	for (UBoxComponent* Barrier : Barriers)
	{
		// Ouverte, elle n'est plus un mur pour les coups et les percées des héros ; elle arrête encore les monstres
		Barrier->SetCollisionObjectType(bOpen ? ECC_WorldDynamic : ECC_WorldStatic);
		for (const TWeakObjectPtr<UPrimitiveComponent>& Body : Bodies)
		{
			if (Body.IsValid()) { Body->IgnoreComponentWhenMoving(Barrier, bOpen); }
		}
	}
}

void ABSPvpArena::LetThrough(UPrimitiveComponent* Body)
{
	if (!Body)
	{
		return;
	}
	Bodies.AddUnique(Body);
	for (UBoxComponent* Barrier : Barriers) { Body->IgnoreComponentWhenMoving(Barrier, bBreachesOpen); }
}

void ABSPvpArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Gates.Tick(DeltaSeconds);
	const float K = Gates.Drop();
	for (int32 I = 0; I < Portcullis.Num() && I < Plan.Gates.Num(); ++I)
	{
		Portcullis[I]->SetVisibility(K < 0.995f);
		Portcullis[I]->SetRelativeLocation(FVector(Gates.Shake() * 100.f, 0.f, -100.f * Plan.Gates[I].Drop * K));
	}
	const ABSPvpEffects* Fx = Effects.Get();
	if (!Fx)
	{
		return;
	}
	for (UPointLightComponent* Lamp : GateLamps) { Fx->Glow(Lamp, Gates.Light(Plan.Look)); }
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 I = 0; I < PitLamps.Num(); ++I)
	{
		const float Flicker = 1.f + 0.07f * FMath::Sin(Now * 7.3f + 1.7f * I) + 0.05f * FMath::Sin(Now * 13.1f + 0.9f * I);
		Fx->Glow(PitLamps[I], 1.6f * Plan.Look.PitFireEnergy * Flicker);
	}
}

void ABSPvpArena::Paint(const FVector& Eye, float Now, FBSVfxMesh& Solid, FBSVfxMesh& Glow)
{
	using namespace BSPvpArenaImpl;
	const FBSPvpArenaLook& Look = Plan.Look;
	const FVector Origin = GetActorLocation();
	const FLinearColor Pale = ABSPvpEffects::Tint(Look.BreachColor);
	const float K = Gates.Drop();
	const FLinearColor Lit = BSVfxMath::WithAlpha(Pale, 0.12f * Gates.Glow(Look));
	const FVector2D Crisp(0.0, -1.0);
	for (const FNet& N : Nets)
	{
		const double Fall = N.Gate >= 0 ? -100.0 * Plan.Gates[N.Gate].Drop * K : 0.0;
		const FVector Shift = Origin + FVector(0.0, 0.0, Fall);
		Glow.Tri(N.A + Shift, N.B + Shift, N.C + Shift, Lit, Lit, Lit, Crisp, Crisp, Crisp);
	}
	for (const FBSPvpBanner& B : Plan.Banners)
	{
		FBSPvpBannerLook Cloth;
		Cloth.bAlly = B.Team == Viewer;
		Cloth.WidthCm = B.Width * 100.f;
		Cloth.Aspect = Look.BannerAspect;
		Cloth.ChargeSize = Look.ChargeSize;
		Cloth.Cloth = ABSPvpEffects::Tint(Cloth.bAlly ? Look.ClothAlly : Look.ClothEnemy);
		Cloth.Charge = ABSPvpEffects::Tint(Cloth.bAlly ? Look.ChargeAlly : Look.ChargeEnemy);
		FBSPvpFrame F;
		F.At = Origin + BSArenaSpace::ToUnreal(B.Top);
		F.X = FVector(-B.Normal.Y, B.Normal.X, 0.0);
		F.Y = FVector::CrossProduct(F.Z, F.X);
		BSPvpFx::Banner(Solid, F, Cloth, Now);
	}
	const float Veil = Gates.Curtain(Look);
	for (const FBSPvpGate& G : Plan.Gates)
	{
		if (Veil > 0.f)
		{
			BSPvpFx::Curtain(Glow, FBSPvpFrame::Upright(Origin + BSArenaSpace::GroundToUnreal(G.Center), 90.f), G.Width * 100.f, CurtainHeight, Pale, Veil, Now);
		}
	}
	for (int32 I = 0; I < Plan.PitFires.Num(); ++I)
	{
		BSPvpFx::Brazier(Glow, Eye, Origin + BSArenaSpace::GroundToUnreal(Plan.PitFires[I]) + FVector(0.f, 0.f, PitFireZ), ABSPvpEffects::Tint(Look.PitFireColor), Now, I);
	}
}
