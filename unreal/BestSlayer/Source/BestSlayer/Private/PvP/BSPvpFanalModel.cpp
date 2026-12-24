#include "PvP/BSPvpFanalModel.h"

namespace BSPvpFanalModelImpl
{
	/** Cassure du fût (m au-dessus du sol) et sa dent (cm) : `collapse_ruin_m[1]`. */
	constexpr float RuinM = 5.2f;
	constexpr float ToothCm = 90.f;
	/** Éboulis (`collapse_rubble` : x, z, taille en m, repère de Godot). */
	constexpr float Rocks[16][3] = {{3.14f, -1.59f, .8f}, {4.4f, .5f, .5f}, {6.63f, .43f, .4f}, {7.18f, -2.75f, .3f}, {3.98f, 1.4f, .45f}, {4.69f, -2.94f, .35f},
		{8.34f, -1.16f, .3f}, {-2.9f, 2.6f, .55f}, {-3.4f, -1.5f, .5f}, {2.4f, 3.3f, .4f}, {2.9f, .9f, .6f}, {-2.7f, -.4f, .6f}, {.7f, 2.9f, .55f}, {1.2f, -2.8f, .5f},
		{-1.f, -3.f, .45f}, {-1.6f, 2.6f, .4f}};

	float Ease(float T)
	{
		const float K = FMath::Clamp(T, 0.f, 1.f);
		return K * K * (3.f - 2.f * K);
	}

	EBSFanalGroup GroupOf(const FString& Node)
	{
		if (Node == TEXT("tour")) { return EBSFanalGroup::Shaft; }
		if (Node == TEXT("nacelle")) { return EBSFanalGroup::Cradle; }
		if (Node == TEXT("lanterne")) { return EBSFanalGroup::Head; }
		if (Node == TEXT("fleche")) { return EBSFanalGroup::Spire; }
		if (Node == TEXT("pinacle_0")) { return EBSFanalGroup::Pinnacle0; }
		if (Node == TEXT("pinacle_1")) { return EBSFanalGroup::Pinnacle1; }
		if (Node == TEXT("pinacle_2")) { return EBSFanalGroup::Pinnacle2; }
		return EBSFanalGroup::Base;
	}

	/** Tourne V de Deg autour de l'axe unitaire Axis. */
	FVector Spin(const FVector& V, const FVector& Axis, float Deg)
	{
		const float C = FMath::Cos(FMath::DegreesToRadians(Deg)), S = FMath::Sin(FMath::DegreesToRadians(Deg));
		return V * C + FVector::CrossProduct(Axis, V) * S + Axis * (FVector::DotProduct(Axis, V) * (1.0 - C));
	}
	FBSPvpFrame Spin(FBSPvpFrame F, const FVector& Axis, float Deg)
	{
		F.X = Spin(F.X, Axis, Deg);
		F.Y = Spin(F.Y, Axis, Deg);
		F.Z = Spin(F.Z, Axis, Deg);
		return F;
	}

	/** Champ dont les zéros dessinent les fissures : lent et étiré en hauteur, cassé par un pli plus fin. */
	float Crack(const FVector& P)
	{
		const float X = static_cast<float>(P.X) * 0.0135f, Y = static_cast<float>(P.Y) * 0.0135f, Z = static_cast<float>(P.Z) * 0.0062f;
		const float Wx = 1.5f * FMath::Sin(Z * 2.3f + Y * 1.1f) + 0.55f * FMath::Sin(Z * 7.9f + X * 5.3f + 1.f);
		const float Wy = 1.5f * FMath::Sin(Z * 1.9f - X * 1.3f + 2.f) + 0.55f * FMath::Sin(Z * 9.1f - Y * 4.7f);
		return FMath::Sin(X * 1.9f + Wx) + FMath::Sin(Y * 2.1f + Wy) + 0.35f * FMath::Sin(Z * 5.f + X * 3.f - Y * 2.f);
	}
	/** Fissures interrompues : la pierre reste lisible entre deux veines. */
	float Presence(const FVector& P)
	{
		return FMath::Sin(static_cast<float>(P.X) * 0.017f + 1.f) + FMath::Sin(static_cast<float>(P.Y) * 0.015f + static_cast<float>(P.Z) * 0.006f)
			+ FMath::Sin(static_cast<float>(P.Z) * 0.013f + static_cast<float>(P.X) * 0.008f);
	}
}

void FBSFanalModel::Build(const TArray<FBSPvpModelPart>& Parts, const FBSFanalLookConfig& InCfg)
{
	using namespace BSPvpFanalModelImpl;
	Cfg = InCfg;
	Pieces.Reset();
	Veins.Reset();
	const FVector S = Cfg.LookScale;
	for (FVector& P : Pivot) { P = FVector(0, 0, 0); }
	Pivot[static_cast<int32>(EBSFanalGroup::Head)] = FVector(0, 0, Cfg.LanternFloorM * 100.0 * S.Z);
	const auto Add = [&](EBSFanalGroup Group, const FBSPvpModelPart& Part)
	{
		FBSFanalPiece* Into = nullptr;
		for (FBSFanalPiece& P : Pieces) { if (P.Group == Group && P.Material == Part.Material) { Into = &P; } }
		if (Into == nullptr)
		{
			Into = &Pieces.AddDefaulted_GetRef();
			Into->Group = Group;
			Into->Material = Part.Material;
		}
		const FVector& Center = Pivot[static_cast<int32>(Group)];
		const FBSPvpFrame Node = FBSPvpFrame::Upright(Part.At, Part.YawDeg);
		const int32 Base = Into->Points.Num();
		for (int32 I = 0; I < Part.Points.Num(); ++I)
		{
			FVector L = Part.Points[I];
			// le cône plein de la flèche a gardé dans le fichier la hauteur du sol, 9,68 m sous sa place
			if (Group == EBSFanalGroup::Spire && L.Z < -500.0) { L.Z += Part.At.Z; }
			const FVector P = Node.P(L.X, L.Y, L.Z);
			const FVector& N = Part.Normals[I];
			const FVector T = Node.X * N.X + Node.Y * N.Y + Node.Z * N.Z;
			Into->Points.Add(FVector(P.X * S.X, P.Y * S.Y, P.Z * S.Z) - Center);
			Into->Normals.Add(FVector(T.X / S.X, T.Y / S.Y, T.Z / S.Z).GetSafeNormal());
			Into->UVs.Add(Part.UVs[I]);
		}
		for (const int32 T : Part.Triangles) { Into->Triangles.Add(Base + T); }
	};
	for (const FBSPvpModelPart& Part : Parts)
	{
		if (Part.Material == TEXT("verre")) { continue; }
		const EBSFanalGroup Group = GroupOf(Part.Node);
		if (Group != EBSFanalGroup::Base && Group != EBSFanalGroup::Head && Group != EBSFanalGroup::Cradle)
		{
			Pivot[static_cast<int32>(Group)] = FVector(Part.At.X * S.X, Part.At.Y * S.Y, Part.At.Z * S.Z);
		}
		Add(Group, Part);
		if (Group == EBSFanalGroup::Shaft) { Add(EBSFanalGroup::Stump, BSPvpModel::Broken(Part, RuinM * 100.f, ToothCm)); }
	}
	TraceVeins();
}

void FBSFanalModel::TraceVeins()
{
	using namespace BSPvpFanalModelImpl;
	constexpr double Step = 26.0;
	for (const FBSFanalPiece& P : Pieces)
	{
		if ((P.Group != EBSFanalGroup::Base && P.Group != EBSFanalGroup::Shaft) || P.Material != TEXT("pierre")) { continue; }
		for (int32 T = 0; T + 2 < P.Triangles.Num(); T += 3)
		{
			const FVector A = P.Points[P.Triangles[T]], B = P.Points[P.Triangles[T + 1]], C = P.Points[P.Triangles[T + 2]];
			const FVector Cross = FVector::CrossProduct(B - A, C - A);
			// petites moulures et faces tournées vers l'intérieur : sans veine
			if (Cross.Size() < 120.0) { continue; }
			const FVector N = Cross.GetSafeNormal(), Mid = (A + B + C) / 3.0;
			const FVector From(P.Group == EBSFanalGroup::Base ? Mid.X * 0.86 : 0.0, P.Group == EBSFanalGroup::Base ? Mid.Y * 0.86 : 0.0, Mid.Z);
			if (N.Z < -0.3 || N.Z > 0.75 || FVector::DotProduct(N, Mid - From) < 0.0) { continue; }
			const double Long = FMath::Max((B - A).Size(), FMath::Max((C - A).Size(), (C - B).Size()));
			const int32 Cut = FMath::Clamp(FMath::CeilToInt(static_cast<float>(Long / Step)), 1, 40);
			const auto At = [&](int32 U, int32 V) { return A + (B - A) * (static_cast<double>(U) / Cut) + (C - A) * (static_cast<double>(V) / Cut); };
			const auto Cell = [&](const FVector& Q0, const FVector& Q1, const FVector& Q2)
			{
				const FVector* Q[3] = {&Q0, &Q1, &Q2};
				const float F[3] = {Crack(Q0), Crack(Q1), Crack(Q2)};
				FVector Hit[2];
				int32 Hits = 0;
				for (int32 K = 0; K < 3 && Hits < 2; ++K)
				{
					const int32 J = (K + 1) % 3;
					if ((F[K] < 0.f) != (F[J] < 0.f)) { Hit[Hits++] = *Q[K] + (*Q[J] - *Q[K]) * (F[K] / (F[K] - F[J])); }
				}
				if (Hits < 2) { return; }
				const float Here = Presence(Hit[0]);
				if (Here < -0.35f || (Hit[1] - Hit[0]).Size() < 1.5) { return; }
				FBSPvpVein& Vein = Veins.AddDefaulted_GetRef();
				Vein.A = Hit[0] + N * 1.5;
				Vein.B = Hit[1] + N * 1.5;
				Vein.Normal = N;
				Vein.Width = 1.3f + 2.6f * FMath::Clamp((Here + 0.35f) * 0.7f, 0.f, 1.f);
				Vein.bShaft = P.Group == EBSFanalGroup::Shaft;
			};
			for (int32 U = 0; U < Cut; ++U)
			{
				for (int32 V = 0; U + V < Cut; ++V)
				{
					Cell(At(U, V), At(U + 1, V), At(U, V + 1));
					if (U + V + 1 < Cut) { Cell(At(U + 1, V), At(U + 1, V + 1), At(U, V + 1)); }
				}
			}
		}
	}
}

bool FBSFanalModel::IsShown(EBSFanalGroup Group, const FBSFanalPose& Pose) const
{
	const bool bDown = Pose.Collapse > 0.05f;
	return Group == EBSFanalGroup::Shaft ? !bDown : (Group == EBSFanalGroup::Stump ? bDown : true);
}

FBSPvpFrame FBSFanalModel::Place(EBSFanalGroup Group, const FBSFanalPose& Pose) const
{
	using namespace BSPvpFanalModelImpl;
	const FVector S = Cfg.LookScale;
	const float Dead = Pose.Collapse;
	FBSPvpFrame F;
	F.At = Pivot[static_cast<int32>(Group)];
	if (Group == EBSFanalGroup::Cradle)
	{
		F.At = FVector(0, 0, Pose.FlameY * 100.0 * S.Z);
	}
	else if (Group == EBSFanalGroup::Head)
	{
		F.At.Z -= Cfg.CollapseHeadDropM * 100.0 * S.Z * Dead;
		F = Spin(F, FVector(-1.0, 0.35, 0.0).GetSafeNormal(), -Cfg.CollapseHeadTiltDeg * Dead);
	}
	else if (Group == EBSFanalGroup::Spire)
	{
		F = Spin(F, FVector(-0.35, 1.0, 0.0).GetSafeNormal(), -Pose.SpireLeanDeg);
		if (Dead > 0.f)
		{
			// `collapse_spire_rest` : couchée à 5 m, à 12°, relevée de 8° (demi-angle du cône), un peu enfoncée
			const FVector Out = BSVfxMath::Yaw(FVector(0, 1, 0), -12.f);
			const FVector Side = FVector::CrossProduct(FVector(0, 0, 1), Out);
			const float K = Ease(Dead * 1.25f - 0.1f);
			const FVector Rest = Out * 500.0 + FVector(0, 0, 105.0);
			F = Spin(F, Side, 82.f * K);
			const FVector Start = F.At;
			F.At = Start + (Rest - Start) * K + FVector(0, 0, 160.0 * K * (1.f - K));
		}
	}
	else if (Group >= EBSFanalGroup::Pinnacle0 && Group <= EBSFanalGroup::Pinnacle2)
	{
		const int32 I = static_cast<int32>(Group) - static_cast<int32>(EBSFanalGroup::Pinnacle0);
		const float T = Pose.Pinnacle[I];
		if (T > 0.f)
		{
			const FVector Out = BSVfxMath::Flat(F.At), Side = FVector::CrossProduct(FVector(0, 0, 1), Out);
			const float K = Ease(T);
			F = Spin(Spin(F, Side, Cfg.PinnacleDeg * Ease(T * 2.f)), Out, 23.f * K);
			F.At = F.At + Out * (110.0 * K) + Side * (20.0 * K);
			// posé sur les dalles à la fin, jamais en l'air
			F.At.Z += (36.0 - F.At.Z) * K * K;
		}
	}
	return F;
}

void FBSFanalModel::Rubble(FBSVfxMesh& Solid, const FBSPvpFrame& F, const FBSFanalPose& Pose) const
{
	using namespace BSPvpFanalModelImpl;
	const float K = Ease(Pose.Collapse * 1.6f - 0.6f);
	if (K <= 0.01f) { return; }
	for (int32 I = 0; I < 16; ++I)
	{
		const double Half = Rocks[I][2] * 50.0 * K;
		const FBSPvpFrame R = F.Moved(-Rocks[I][1] * 100.0, Rocks[I][0] * 100.0, Half * 0.55).Turned(2, 47.f * I).Turned(0, 24.f * BSVfxMath::Hash(I, 5) - 12.f)
			.Turned(1, 26.f * BSVfxMath::Hash(I, 6) - 13.f);
		const float Tone = 0.8f + 0.4f * BSVfxMath::Hash(I, 7);
		BSPvpShapes::Box(Solid, R, FVector(0, 0, 0), FVector(Half, Half * 0.78, Half * 0.62), FLinearColor(0.16f * Tone, 0.15f * Tone, 0.14f * Tone));
	}
}
