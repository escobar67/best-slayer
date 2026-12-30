#include "Net/BSNetBossDangers.h"

#include "../Match/BSMatchShapes.h"
#include "Bosses/Astrarique/BSAstrarique.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSCrapaud.h"
#include "Bosses/BSRecycleur.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/BSNetSpace.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSVfxDanger.h"

namespace BSNetBossDangersImpl
{
	/** Familles d'identifiants, loin de ceux que les boss donnent à leurs propres zones. */
	constexpr int32 SpitIds = 1000000;
	constexpr int32 PoolIds = 2000000;
	constexpr int32 JetId = 3000000;
	constexpr int32 MoonIds = 4000000;
	constexpr int32 WeightId = 5000000;
	constexpr int32 MarkIds = 6000000;
	constexpr int32 BeamId = 7000000;
	constexpr int32 DialIds = 8000000;
	constexpr int32 GrinderIds = 9000000;

	// Mêmes teintes que chez l'hôte (UBSMatchCrapaudFx, UBSAstrariqueVisuals)
	const FLinearColor Bile(0.30f, 0.90f, 0.06f);
	const FLinearColor DryBile(0.11f, 0.34f, 0.03f);
	const FLinearColor Grinder = FLinearColor::FromSRGBColor(FColor(255, 138, 31));
	const FLinearColor Stone(0.13f, 0.11f, 0.17f);
	/** Rayon visuel du poids du Pendule (cm) et hauteur du cœur d'un rayon au-dessus du sol. */
	constexpr float WeightRadiusCm = 110.f;
	constexpr float BeamHeightCm = 110.f;
	constexpr float SpitArcCm = 700.f;
	constexpr float DialLiftCm = 8.f;
	constexpr int32 FanSteps = 14;
	/** Part d'un quartier laissée libre de chaque côté : la frontière sûre se voit. */
	constexpr float FanInset = 0.04f;

	FBSNetZone Base(int32 NetId, int32 Id, EBSBossZoneShape Shape, const TCHAR* Attack, const FVector& CenterCm, const FLinearColor& Color)
	{
		FBSNetZone Z;
		Z.Boss = NetId;
		Z.Id = Id;
		Z.Shape = static_cast<int32>(Shape);
		Z.Seed = Id % 1000;
		Z.Center = BSNetSpace::ToNet(CenterCm);
		Z.Color = Color;
		Z.Attack = FString(Attack);
		return Z;
	}

	float M(double Cm) { return static_cast<float>(FMath::Clamp(Cm / BSNetSpace::CmPerM, 0.0, static_cast<double>(BSNetEvents::SizeMax))); }

	FBSNetZone Line(int32 NetId, int32 Id, const TCHAR* Attack, const FVector& FromCm, const FVector& Dir, double LengthCm, double WidthCm, const FLinearColor& Color)
	{
		FBSNetZone Z = Base(NetId, Id, EBSBossZoneShape::Corridor, Attack, FromCm, Color);
		Z.Dir = BSNetSpace::DirToNet(Dir.GetSafeNormal2D());
		Z.SizeA = M(LengthCm);
		Z.SizeB = M(WidthCm);
		return Z;
	}

	void GatherToad(const ABSCrapaud& Toad, int32 NetId, TArray<FBSNetZone>& Out)
	{
		for (const FBSCrapaudGroundMark& Spit : Toad.GetMortarMarks())
		{
			FBSNetZone Z = Base(NetId, SpitIds + Spit.Id, EBSBossZoneShape::Disc, TEXT("spit"), Spit.Center, Bile);
			Z.SizeA = M(Spit.RadiusCm);
			Z.SizeB = Spit.bInFlight ? 1.f : 0.f;
			Z.Progress = Spit.Progress;
			Out.Add(Z);
		}
		for (const FBSCrapaudGroundMark& Pool : Toad.GetPuddles())
		{
			FBSNetZone Z = Base(NetId, PoolIds + Pool.Id, EBSBossZoneShape::Disc, TEXT("pool"), Pool.Center, DryBile);
			Z.SizeA = M(Pool.RadiusCm);
			Z.Progress = 1.f;
			Out.Add(Z);
		}
		const EBSCrapaudJetStep Step = Toad.GetJetStep();
		const FVector Dir = Toad.GetJetDirection();
		if (Step == EBSCrapaudJetStep::None || Dir.IsNearlyZero())
		{
			return;
		}
		const FVector Foot(Toad.GetActorLocation().X, Toad.GetActorLocation().Y, Toad.GetLockPoint().Z);
		const TCHAR* Name = Step == EBSCrapaudJetStep::Aim ? TEXT("jet_aim") : (Step == EBSCrapaudJetStep::Locked ? TEXT("jet") : TEXT("jet_fire"));
		FBSNetZone Z = Line(NetId, JetId + static_cast<int32>(Step), Name, Foot, Dir, Toad.GetJetLengthCm(), Toad.GetReticleRadiusCm() * 2.f, Bile);
		Z.Progress = Step == EBSCrapaudJetStep::Locked ? Toad.GetCorridorProgress() : 1.f;
		Out.Add(Z);
	}

	void GatherRecycler(const ABSGrandRecycleur& Recycler, int32 NetId, TArray<FBSNetZone>& Out)
	{
		if (!Recycler.AreGrindersActive())
		{
			return;
		}
		const double Edge = BSUnits::Meters(Recycler.ArenaHalfSizeM);
		const double Inner = Recycler.GetGrinderInnerEdgeCm();
		const double Mid = (Edge + Inner) * 0.5;
		const FVector Along[] = {FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0)};
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Side(Along[I].Y, -Along[I].X, 0.0);
			FBSNetZone Z = Line(NetId, GrinderIds + I, TEXT("grinder"), Recycler.ArenaCenter + Side * Mid - Along[I] * Edge, Along[I], Edge * 2.0, Edge - Inner, Grinder);
			Z.Progress = 1.f;
			Out.Add(Z);
		}
	}

	void GatherAstral(const ABSAstrarique& Astral, int32 NetId, TArray<FBSNetZone>& Out)
	{
		const FLinearColor Violet = Astral.GetAstralColor();
		const FBSAstrariqueOrbits& Orbits = Astral.GetOrbits();
		const bool bTurning = Astral.GetOrbitClock() >= 0.f;
		for (int32 I = 0; I < Orbits.Orbs.Num(); ++I)
		{
			const FBSAstrariqueRing& Ring = Orbits.Rings[Orbits.Orbs[I].Ring];
			const FVector At = Astral.GetOrbLocation(I);
			const FVector Hub(Orbits.Center.X, Orbits.Center.Y, At.Z);
			FBSNetZone Z = Base(NetId, MoonIds + I, EBSBossZoneShape::Disc, TEXT("moon"), Hub, Violet);
			Z.Dir = BSNetSpace::DirToNet((At - Hub).GetSafeNormal());
			Z.SizeA = M((At - Hub).Size());
			Z.SizeB = Astral.GetAttackValue(TEXT("orbits"), TEXT("orb_radius"), 0.7f);
			Z.Spin = bTurning ? FMath::DegreesToRadians(Ring.SpeedDeg) : 0.f;
			Out.Add(Z);
		}
		FVector Weight;
		if (Astral.GetWeightLocation(Weight))
		{
			FBSNetZone Z = Base(NetId, WeightId, EBSBossZoneShape::Disc, TEXT("weight"), Weight, Violet);
			Z.SizeA = M(WeightRadiusCm);
			Out.Add(Z);
		}
		for (int32 I = 0; I < Astral.GetMarksLit(); ++I)
		{
			FBSNetZone Z = Base(NetId, MarkIds + I, EBSBossZoneShape::Disc, TEXT("mark"), Astral.GetMarkLocation(I), Violet);
			Z.SizeA = Astral.GetAttackValue(TEXT("alignment"), TEXT("mark_radius"), 1.2f);
			Z.Progress = 1.f;
			Out.Add(Z);
		}
		if (Astral.IsBeamOn())
		{
			FBSNetZone Z = Line(NetId, BeamId, TEXT("beam"), Astral.GetAxisStart(), Astral.GetAxisDirection(),
				Astral.GetAttackValue(TEXT("alignment"), TEXT("length"), 30.f) * BSNetSpace::CmPerM,
				Astral.GetAttackValue(TEXT("alignment"), TEXT("width"), 2.2f) * BSNetSpace::CmPerM, Violet);
			Z.Progress = 1.f;
			Out.Add(Z);
		}
		const int32 Stage = Astral.GetDialStage();
		if (Stage >= 0)
		{
			FBSNetZone Z = Base(NetId, DialIds + Stage, EBSBossZoneShape::Disc, Stage == 0 ? TEXT("dial_a") : TEXT("dial_b"), Astral.GetAttackCenter(), Violet);
			Z.Dir = BSNetSpace::DirToNet(BSAstrariqueMath::DirFromAngle(Astral.GetDialStartAngle()));
			Z.SizeA = Astral.GetAttackValue(TEXT("dial"), TEXT("radius"), 14.f);
			Z.SizeB = static_cast<float>(Astral.GetDialSectors());
			Z.Progress = Astral.GetDialProgress();
			Out.Add(Z);
		}
	}

	/** Danger dessiné en volume seulement : son disque au sol dirait autre chose que ce qu'il frappe. */
	bool VolumeOnly(const FString& Attack)
	{
		return Attack == TEXT("moon") || Attack == TEXT("weight") || Attack == TEXT("jet_aim") || Attack.StartsWith(TEXT("dial_"));
	}
}

FBSNetZone BSNetBossDangers::Convert(const FBSBossZone& Zone, int32 NetId)
{
	FBSNetZone Out;
	Out.Boss = NetId;
	Out.Id = Zone.Id;
	Out.Shape = static_cast<int32>(Zone.Shape);
	Out.Seed = Zone.EdgeSeed;
	Out.Center = BSNetSpace::ToNet(Zone.Center);
	Out.Dir = BSNetSpace::DirToNet(Zone.Direction);
	Out.SizeA = BSNetBossDangersImpl::M(Zone.SizeA);
	Out.SizeB = BSNetBossDangersImpl::M(Zone.SizeB);
	Out.Color = Zone.Color;
	Out.Attack = Zone.Attack.IsNone() ? FString() : Zone.Attack.ToString();
	Out.Progress = Zone.Progress;
	return Out;
}

void BSNetBossDangers::Gather(const ABSBossBase& Boss, int32 NetId, TArray<FBSNetZone>& Out)
{
	for (const FBSBossZone& Zone : Boss.Zones)
	{
		Out.Add(Convert(Zone, NetId));
	}
	if (const ABSCrapaud* Toad = Cast<ABSCrapaud>(&Boss)) { BSNetBossDangersImpl::GatherToad(*Toad, NetId, Out); }
	else if (const ABSGrandRecycleur* Recycler = Cast<ABSGrandRecycleur>(&Boss)) { BSNetBossDangersImpl::GatherRecycler(*Recycler, NetId, Out); }
	else if (const ABSAstrarique* Astral = Cast<ABSAstrarique>(&Boss)) { BSNetBossDangersImpl::GatherAstral(*Astral, NetId, Out); }
}

// --- Invité -----------------------------------------------------------------------------------------------------------

UBSNetDangerView::UBSNetDangerView()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UBSNetDangerView::FShape& UBSNetDangerView::ShapeOf(int32 Id)
{
	for (FShape& S : Shapes)
	{
		if (S.Id == Id)
		{
			S.bSeen = true;
			return S;
		}
	}
	FShape Fresh;
	Fresh.Id = Id;
	Fresh.bSeen = true;
	Shapes.Add(Fresh);
	return Shapes.Last();
}

void UBSNetDangerView::Drop(FShape& Shape)
{
	if (UStaticMeshComponent* Mesh = Shape.Outer.Get()) { Mesh->DestroyComponent(); }
	if (UStaticMeshComponent* Mesh = Shape.Inner.Get()) { Mesh->DestroyComponent(); }
	if (UProceduralMeshComponent* Mesh = Shape.Fan.Get()) { Mesh->DestroyComponent(); }
}

UStaticMeshComponent* UBSNetDangerView::Put(int32 Form, const FLinearColor& Color, float Glow)
{
	UStaticMeshComponent* Mesh = BSMatchShapes::Add(*GetOwner(), nullptr, static_cast<BSMatchShapes::EForm>(Form), FVector::ZeroVector, FVector(1.0, 1.0, 1.0),
		FRotator::ZeroRotator, Color, Glow);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	return Mesh;
}

void UBSNetDangerView::ShowBall(const FBSNetZone& Zone, const FVector& At, float RadiusCm, float DeltaSeconds)
{
	FShape& S = ShapeOf(Zone.Id);
	if (!S.Outer.IsValid())
	{
		// Pierre pleine, qui porte une ombre, dans un halo de la couleur du boss
		S.Inner = Put(static_cast<int32>(BSMatchShapes::EForm::Sphere), BSNetBossDangersImpl::Stone, 0.f);
		S.Outer = Put(static_cast<int32>(BSMatchShapes::EForm::Sphere), BSVfxDanger::Seen(Zone.Color), 3.f);
		S.At = At;
	}
	S.Grow = FMath::Min(S.Grow + DeltaSeconds * 4.f, 1.f);
	S.At = FMath::VInterpTo(S.At, At, DeltaSeconds, 30.f);
	const double Wide = RadiusCm * 2.0 * S.Grow;
	S.Inner->SetWorldLocation(S.At);
	S.Outer->SetWorldLocation(S.At);
	BSMatchShapes::Resize(S.Inner.Get(), FVector(Wide, Wide, Wide));
	BSMatchShapes::Resize(S.Outer.Get(), FVector(Wide, Wide, Wide) * 1.16);
}

void UBSNetDangerView::ShowSpit(const FBSNetZone& Zone)
{
	FShape& S = ShapeOf(Zone.Id);
	if (S.FlightFrom < 0.f)
	{
		S.FlightFrom = Zone.Progress;
		S.Outer = Put(static_cast<int32>(BSMatchShapes::EForm::Sphere), BSVfxDanger::Seen(Zone.Color), 9.f);
		BSMatchShapes::Resize(S.Outer.Get(), FVector(54.0, 54.0, 78.0));
	}
	const double T = FMath::Clamp((Zone.Progress - S.FlightFrom) / FMath::Max(1.f - S.FlightFrom, 0.01f), 0.f, 1.f);
	const FVector Mouth = GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 150.0;
	S.Outer->SetWorldLocation(FMath::Lerp(Mouth, BSNetSpace::ToCm(Zone.Center), T) + FVector(0.0, 0.0, 4.0 * BSNetBossDangersImpl::SpitArcCm * T * (1.0 - T)));
}

void UBSNetDangerView::ShowBeam(const FBSNetZone& Zone, float WidthCm, float HeightCm, bool bCore)
{
	FShape& S = ShapeOf(Zone.Id);
	if (!S.Outer.IsValid())
	{
		S.Outer = Put(static_cast<int32>(BSMatchShapes::EForm::Cylinder), BSVfxDanger::Seen(Zone.Color), bCore ? 14.f : 6.f);
		if (bCore) { S.Inner = Put(static_cast<int32>(BSMatchShapes::EForm::Cylinder), FMath::Lerp(BSVfxDanger::Seen(Zone.Color), FLinearColor::White, 0.7f), 30.f); }
	}
	const FVector Dir = BSNetSpace::DirToUnreal(Zone.Dir).GetSafeNormal();
	const double Length = Zone.SizeA * BSNetSpace::CmPerM;
	const FVector Mid = BSNetSpace::ToCm(Zone.Center) + Dir * Length * 0.5 + FVector(0.0, 0.0, HeightCm);
	const FRotator Turn = FRotationMatrix::MakeFromZ(Dir).Rotator();
	S.Outer->SetWorldLocationAndRotation(Mid, Turn);
	BSMatchShapes::Resize(S.Outer.Get(), FVector(WidthCm, WidthCm, Length));
	if (UStaticMeshComponent* Core = S.Inner.Get())
	{
		Core->SetWorldLocationAndRotation(Mid, Turn);
		BSMatchShapes::Resize(Core, FVector(WidthCm * 0.4, WidthCm * 0.4, Length));
	}
}

void UBSNetDangerView::ShowDial(const FBSNetZone& Zone)
{
	FShape& S = ShapeOf(Zone.Id);
	const int32 Sectors = FMath::Clamp(FMath::RoundToInt(Zone.SizeB), 2, 24);
	if (!S.Fan.IsValid())
	{
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/BestSlayer/Materials/Play/M_Orb.M_Orb"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Parent)
		{
			return; // sans son matériau, un éventail opaque cacherait le sol au lieu de l'annoncer
		}
		UProceduralMeshComponent* Fan = NewObject<UProceduralMeshComponent>(GetOwner());
		Fan->SetupAttachment(GetOwner()->GetRootComponent());
		Fan->SetUsingAbsoluteLocation(true);
		Fan->SetUsingAbsoluteRotation(true);
		Fan->SetUsingAbsoluteScale(true);
		Fan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Fan->SetCanEverAffectNavigation(false);
		Fan->SetCastShadow(false);
		Fan->RegisterComponent();
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, Fan);
		Mid->SetVectorParameterValue(TEXT("Color"), BSVfxDanger::Seen(Zone.Color));
		const int32 Stage = Zone.Attack == TEXT("dial_b") ? 1 : 0;
		const float Radius = static_cast<float>(Zone.SizeA * BSNetSpace::CmPerM);
		const float Width = UE_TWO_PI / static_cast<float>(Sectors);
		const FVector First = BSNetSpace::DirToUnreal(Zone.Dir);
		const float Start = FMath::Atan2(static_cast<float>(First.Y), static_cast<float>(First.X));
		TArray<FVector> Points;
		TArray<int32> Faces;
		TArray<FVector> Normals;
		TArray<FVector2D> Uvs;
		TArray<FLinearColor> Tints;
		TArray<FProcMeshTangent> Tangents;
		const auto Corner = [&Points, &Normals, &Uvs](float Angle, float Reach)
		{
			Points.Add(BSAstrariqueMath::DirFromAngle(Angle) * Reach);
			Normals.Add(FVector::UpVector);
			Uvs.Add(FVector2D(0.5, 0.5));
			return Points.Num() - 1;
		};
		for (int32 Q = 0; Q < Sectors; ++Q)
		{
			if (!BSAstrariqueMath::InDialStage(Q, Stage))
			{
				continue;
			}
			const float From = Start + Width * (static_cast<float>(Q) + BSNetBossDangersImpl::FanInset);
			const float Span = Width * (1.f - 2.f * BSNetBossDangersImpl::FanInset);
			for (int32 I = 0; I < BSNetBossDangersImpl::FanSteps; ++I)
			{
				// Bord cassé par plaques, jamais un arc net au sol
				const float Edge = Radius * BSAstrariqueMath::BrokenEdge(Q * 31 + I, 0.05f);
				const float A = From + Span * static_cast<float>(I) / static_cast<float>(BSNetBossDangersImpl::FanSteps);
				const float B = From + Span * static_cast<float>(I + 1) / static_cast<float>(BSNetBossDangersImpl::FanSteps);
				const int32 Hub = Corner(A, 0.f);
				const int32 Left = Corner(A, Edge);
				const int32 Right = Corner(B, Edge);
				for (const int32 Index : {Hub, Right, Left, Hub, Left, Right}) { Faces.Add(Index); }
			}
		}
		Fan->CreateMeshSection_LinearColor(0, Points, Faces, Normals, Uvs, Tints, Tangents, false);
		Fan->SetMaterial(0, Mid);
		Fan->SetWorldLocation(BSNetSpace::ToCm(Zone.Center) + FVector(0.0, 0.0, BSNetBossDangersImpl::DialLiftCm));
		S.Fan = Fan;
	}
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(S.Fan->GetMaterial(0)))
	{
		// La lueur monte avec le compte à rebours, et s'emballe juste avant le coup
		const float P = Zone.Progress;
		Mid->SetScalarParameterValue(TEXT("Intensity"), 0.35f + 1.4f * P + (P > 0.85f ? 3.f * (P - 0.85f) / 0.15f : 0.f));
	}
}

void UBSNetDangerView::Show(const TArray<FBSNetZone>& All, int32 NetId, float DeltaSeconds)
{
	ABSBossBase* Boss = Cast<ABSBossBase>(GetOwner());
	if (!Boss)
	{
		return;
	}
	for (FShape& S : Shapes) { S.bSeen = false; }
	Boss->Zones.Reset();
	for (const FBSNetZone& Z : All)
	{
		if (Z.Boss != NetId)
		{
			continue;
		}
		const FVector CenterCm = BSNetSpace::ToCm(Z.Center);
		if (!BSNetBossDangersImpl::VolumeOnly(Z.Attack))
		{
			FBSBossZone Ground;
			Ground.Id = Z.Id;
			Ground.Attack = Z.Attack.IsEmpty() ? NAME_None : FName(*Z.Attack);
			Ground.EdgeSeed = Z.Seed;
			Ground.Shape = static_cast<EBSBossZoneShape>(Z.Shape);
			Ground.Center = CenterCm;
			Ground.Direction = BSNetSpace::DirToUnreal(Z.Dir);
			Ground.SizeA = static_cast<float>(Z.SizeA * BSNetSpace::CmPerM);
			Ground.SizeB = static_cast<float>(Z.Attack == TEXT("spit") ? 0.0 : Z.SizeB * BSNetSpace::CmPerM);
			Ground.Color = Z.Color;
			Ground.Progress = Z.Progress;
			Boss->Zones.Add(Ground);
		}
		if (Z.Attack == TEXT("moon"))
		{
			ShowBall(Z, CenterCm + BSNetSpace::DirToUnreal(Z.Dir) * Z.SizeA * BSNetSpace::CmPerM, static_cast<float>(Z.SizeB * BSNetSpace::CmPerM), DeltaSeconds);
		}
		else if (Z.Attack == TEXT("weight")) { ShowBall(Z, CenterCm, static_cast<float>(Z.SizeA * BSNetSpace::CmPerM), DeltaSeconds); }
		else if (Z.Attack == TEXT("spit") && Z.SizeB > 0.5f) { ShowSpit(Z); }
		else if (Z.Attack == TEXT("jet_aim")) { ShowBeam(Z, 9.f, BSNetBossDangersImpl::BeamHeightCm, false); }
		else if (Z.Attack == TEXT("jet_fire") || Z.Attack == TEXT("beam"))
		{
			ShowBeam(Z, static_cast<float>(FMath::Max(Z.SizeB * 0.6 * BSNetSpace::CmPerM, 40.0)), BSNetBossDangersImpl::BeamHeightCm, true);
		}
		else if (Z.Attack.StartsWith(TEXT("dial_"))) { ShowDial(Z); }
	}
	for (int32 I = Shapes.Num() - 1; I >= 0; --I)
	{
		if (!Shapes[I].bSeen)
		{
			Drop(Shapes[I]);
			Shapes.RemoveAt(I);
		}
	}
}
