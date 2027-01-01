#include "BSCourMesh.h"

#include <algorithm>
#include <cmath>

namespace BSCourMesh
{
	FVector CourCross(const FVector& A, const FVector& B)
	{
		return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
	}

	double CourHash(double Key)
	{
		const double S = std::sin(Key * 127.1 + 311.7) * 43758.5453;
		return S - std::floor(S);
	}

	FCourFrame FCourFrame::Moved(double Lx, double Ly, double Lz) const
	{
		FCourFrame F = *this;
		F.O = At(Lx, Ly, Lz);
		return F;
	}

	FCourFrame FCourFrame::Turned(double Yaw) const
	{
		FCourFrame F = *this;
		F.X = X * std::cos(Yaw) - Z * std::sin(Yaw);
		F.Z = X * std::sin(Yaw) + Z * std::cos(Yaw);
		return F;
	}

	FCourFrame FCourFrame::Pitched(double Pitch) const
	{
		FCourFrame F = *this;
		F.Y = Y * std::cos(Pitch) + Z * std::sin(Pitch);
		F.Z = Z * std::cos(Pitch) - Y * std::sin(Pitch);
		return F;
	}

	FCourFrame FCourFrame::Rolled(double Roll) const
	{
		FCourFrame F = *this;
		F.X = X * std::cos(Roll) + Y * std::sin(Roll);
		F.Y = Y * std::cos(Roll) - X * std::sin(Roll);
		return F;
	}

	FCourFrame FCourFrame::Euler(const FVector& Origin, const FVector& Degrees)
	{
		FCourFrame F;
		F.O = Origin;
		return F.Turned(CourRad(Degrees.Y)).Pitched(CourRad(Degrees.X)).Rolled(CourRad(Degrees.Z));
	}

	FVector2D CourArchPoint(double T, double R, double Shift)
	{
		if (Shift <= 0.0)
		{
			return FVector2D(std::cos(CourPi * T) * R, std::sin(CourPi * T) * R);
		}
		const double Big = R + Shift;
		const double Top = std::acos(Shift / Big);
		if (T <= 0.5)
		{
			const double A = CourMix(0.0, Top, T * 2.0);
			return FVector2D(-Shift + std::cos(A) * Big, std::sin(A) * Big);
		}
		const double B = CourMix(Top, 0.0, (T - 0.5) * 2.0);
		return FVector2D(Shift - std::cos(B) * Big, std::sin(B) * Big);
	}

	void FCourBuilder::Vertex(FBSCourSection& S, const FVector& P, const FVector& N, double Shade)
	{
		// les matières projettent en coordonnées du monde : pas d'UV à la pose, la tangente ne sert qu'au moteur
		const FVector Un = BSRadomeSpace::DirToUnreal(N);
		const FVector Ref = std::fabs(Un.Z) < 0.9 ? FVector(0, 0, 1) : FVector(1, 0, 0);
		S.Vertices.Add(BSRadomeSpace::ToUnreal(P));
		S.Normals.Add(Un);
		S.Tangents.Add(CourCross(Ref, Un).GetSafeNormal());
		S.UV1.Add(FVector2D(0, 0));
		S.Colors.Add(FLinearColor(static_cast<float>(std::clamp(Shade, 0.0, 1.0)), static_cast<float>(std::clamp(Open, 0.0, 1.0)), 0.f, 0.f));
	}

	void FCourBuilder::Tri(EMat Mat, FVector A, FVector B, FVector C, const FVector& Outward, double Shade,
		const FVector* Na, const FVector* Nb, const FVector* Nc)
	{
		FVector N = CourCross(B - A, C - A);
		const double Size = std::sqrt(N.SizeSquared());
		if (Size < 1.0e-7)
		{
			return;
		}
		N = N * (1.0 / Size); // GetSafeNormal d'Unreal rend zéro sous 1 cm² (mètres) : la face serait noire
		if (FVector::DotProduct(N, Outward) < 0.0)
		{
			std::swap(B, C);
			std::swap(Nb, Nc);
			N = -N;
		}
		FBSCourSection& S = Block->Sections[static_cast<int32>(Mat)];
		const int32 First = S.Vertices.Num();
		Vertex(S, A, Na ? *Na : N, Shade);
		Vertex(S, B, Nb ? *Nb : N, Shade);
		Vertex(S, C, Nc ? *Nc : N, Shade);
		// Le passage Godot → Unreal est un miroir : (A, B, C) direct dans Godot est l'ordre des faces visibles d'Unreal
		S.Triangles.Add(First);
		S.Triangles.Add(First + 1);
		S.Triangles.Add(First + 2);
	}

	void FCourBuilder::Quad(EMat Mat, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outward, double Shade)
	{
		Tri(Mat, A, B, C, Outward, Shade);
		Tri(Mat, A, C, D, Outward, Shade);
	}

	void FCourBuilder::QuadN(EMat Mat, const FVector (&P)[4], const FVector (&N)[4], double Shade)
	{
		const FVector Out = N[0] + N[1] + N[2] + N[3];
		Tri(Mat, P[0], P[1], P[2], Out, Shade, &N[0], &N[1], &N[2]);
		Tri(Mat, P[0], P[2], P[3], Out, Shade, &N[0], &N[2], &N[3]);
	}

	void FCourBuilder::Box(EMat Mat, const FCourFrame& F, const FVector& C, const FVector& Size, double Shade)
	{
		const FVector H = Size * 0.5;
		auto P = [&](double Sx, double Sy, double Sz) { return F.At(C.X + Sx * H.X, C.Y + Sy * H.Y, C.Z + Sz * H.Z); };
		for (const double S : {-1.0, 1.0})
		{
			Quad(Mat, P(S, -1, -1), P(S, 1, -1), P(S, 1, 1), P(S, -1, 1), F.X * S, Shade);
			Quad(Mat, P(-1, S, -1), P(1, S, -1), P(1, S, 1), P(-1, S, 1), F.Y * S, Shade);
			Quad(Mat, P(-1, -1, S), P(1, -1, S), P(1, 1, S), P(-1, 1, S), F.Z * S, Shade);
		}
	}

	void FCourBuilder::Stone(EMat Mat, const FCourFrame& F, const FVector& C, const FVector& Size, double Bevel, double Shade)
	{
		const double H[3] = {Size.X * 0.5, Size.Y * 0.5, Size.Z * 0.5};
		const double B = std::min(Bevel, 0.4 * std::min({H[0], H[1], H[2]}) * 2.0 * 0.5);
		const FVector Ax[3] = {F.X, F.Y, F.Z};
		// coin (Sx, Sy, Sz) porté par la face d'axe K : en retrait sur les deux autres axes
		auto P = [&](const double (&S)[3], int32 K)
		{
			double L[3];
			for (int32 i = 0; i < 3; ++i)
			{
				L[i] = S[i] * (i == K ? H[i] : H[i] - B);
			}
			return F.At(C.X + L[0], C.Y + L[1], C.Z + L[2]);
		};
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 U = (K + 1) % 3, V = (K + 2) % 3;
			for (const double S : {-1.0, 1.0})
			{
				FVector Q[4];
				const double Cu[4] = {-1, 1, 1, -1}, Cv[4] = {-1, -1, 1, 1};
				for (int32 i = 0; i < 4; ++i)
				{
					double Sg[3];
					Sg[K] = S;
					Sg[U] = Cu[i];
					Sg[V] = Cv[i];
					Q[i] = P(Sg, K);
				}
				Quad(Mat, Q[0], Q[1], Q[2], Q[3], Ax[K] * S, Shade);
				// arête entre la face K et la face U, le long de V
				for (const double T : {-1.0, 1.0})
				{
					double S0[3], S1[3];
					S0[K] = S1[K] = S;
					S0[U] = S1[U] = T;
					S0[V] = -1.0;
					S1[V] = 1.0;
					const FVector Nk = Ax[K] * S, Nu = Ax[U] * T;
					const FVector E[4] = {P(S0, K), P(S1, K), P(S1, U), P(S0, U)};
					const FVector En[4] = {Nk, Nk, Nu, Nu};
					QuadN(Mat, E, En, Shade);
				}
			}
		}
		for (int32 i = 0; i < 8; ++i)
		{
			const double S[3] = {i & 1 ? 1.0 : -1.0, i & 2 ? 1.0 : -1.0, i & 4 ? 1.0 : -1.0};
			const FVector N0 = Ax[0] * S[0], N1 = Ax[1] * S[1], N2 = Ax[2] * S[2];
			Tri(Mat, P(S, 0), P(S, 1), P(S, 2), N0 + N1 + N2, Shade, &N0, &N1, &N2);
		}
	}

	void FCourBuilder::Prism(EMat Mat, const TArray<FVector2D>& Outline, double Y0, double Y1, double Bevel, double Shade)
	{
		const int32 N = Outline.Num();
		FVector2D C(0, 0);
		for (const FVector2D& P : Outline)
		{
			C = C + P;
		}
		C = C / static_cast<double>(N);
		// contour rentré de Bevel vers le centre (contours convexes réguliers ou rectangles)
		std::vector<FVector2D> In(static_cast<size_t>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D P = Outline[i];
			const FVector2D D0 = (P - Outline[(i + N - 1) % N]).GetSafeNormal(), D1 = (Outline[(i + 1) % N] - P).GetSafeNormal();
			FVector2D N0(D0.Y, -D0.X), N1(D1.Y, -D1.X);
			if (N0.X * (P.X - C.X) + N0.Y * (P.Y - C.Y) < 0.0)
			{
				N0 = N0 * -1.0;
				N1 = N1 * -1.0;
			}
			const FVector2D M = (N0 + N1).GetSafeNormal();
			const double Cos = std::max(0.3, M.X * N0.X + M.Y * N0.Y);
			In[static_cast<size_t>(i)] = P - M * (Bevel / Cos);
		}
		const FVector Up(0, 1, 0);
		for (int32 i = 0; i < N; ++i)
		{
			const int32 j = (i + 1) % N;
			const FVector2D A = Outline[i], B = Outline[j], Ai = In[static_cast<size_t>(i)], Bi = In[static_cast<size_t>(j)];
			const FVector2D Mid = (A + B) * 0.5 - C;
			const FVector2D D = (B - A).GetSafeNormal();
			FVector Out(D.Y, 0, -D.X);
			if (Out.X * Mid.X + Out.Z * Mid.Y < 0.0)
			{
				Out = -Out;
			}
			Quad(Mat, FVector(A.X, Y0, A.Y), FVector(B.X, Y0, B.Y), FVector(B.X, Y1 - Bevel, B.Y), FVector(A.X, Y1 - Bevel, A.Y), Out, Shade);
			if (Bevel > 0.0)
			{
				const FVector E[4] = {FVector(A.X, Y1 - Bevel, A.Y), FVector(B.X, Y1 - Bevel, B.Y), FVector(Bi.X, Y1, Bi.Y), FVector(Ai.X, Y1, Ai.Y)};
				const FVector En[4] = {Out, Out, Up, Up};
				QuadN(Mat, E, En, Shade);
			}
			Tri(Mat, FVector(C.X, Y1, C.Y), FVector(Ai.X, Y1, Ai.Y), FVector(Bi.X, Y1, Bi.Y), Up, Shade);
		}
	}

	void FCourBuilder::Lathe(EMat Mat, const FCourFrame& F, const std::vector<std::pair<double, double>>& Profile, int32 Sides,
		bool bSmooth, double Shade, double Jitter, double PhaseTurns)
	{
		const size_t Rows = Profile.size();
		if (Rows < 2)
		{
			return;
		}
		// normale du profil par segment, puis par sommet (moyenne si lissé et si l'angle reste doux)
		std::vector<std::pair<double, double>> Seg(Rows - 1);
		std::vector<double> Span(Rows - 1);
		for (size_t i = 0; i + 1 < Rows; ++i)
		{
			const double Dr = Profile[i + 1].first - Profile[i].first, Dy = Profile[i + 1].second - Profile[i].second;
			const double Len = std::max(1.0e-9, std::hypot(Dr, Dy));
			Seg[i] = {Dy / Len, -Dr / Len};
			Span[i] = Len;
		}
		auto RowNormal = [&](size_t Segment, size_t Row)
		{
			const auto Own = Seg[Segment];
			if (!bSmooth)
			{
				return Own;
			}
			const size_t Other = Row == Segment ? (Segment == 0 ? Segment : Segment - 1) : std::min(Segment + 1, Rows - 2);
			const auto Near = Seg[Other];
			// un long fût garde sa normale au ras d'une moulure, sinon il paraît bombé sur toute sa hauteur
			if (Own.first * Near.first + Own.second * Near.second < 0.5 || Span[Segment] > 3.0 * Span[Other])
			{
				return Own;   // arête vive
			}
			const double L = std::hypot(Own.first + Near.first, Own.second + Near.second);
			return std::pair<double, double>((Own.first + Near.first) / L, (Own.second + Near.second) / L);
		};
		auto Radius = [&](size_t Row, int32 k)
		{
			const double R = Profile[Row].first;
			if (Jitter <= 0.0)
			{
				return R;
			}
			auto Bump = [&](int32 Lobe) { return CourHash(static_cast<double>(Row) * 7.31 + Lobe * 3.77 + F.O.X + F.O.Z) * 2.0 - 1.0; };
			if (!bSmooth)
			{
				return R * (1.0 + Jitter * Bump(k % Sides));
			}
			// roche lissée : bosses larges, une tous les quatre pans, plus un grain
			const int32 Lobes = std::max(5, Sides / 4);
			const double At = static_cast<double>(k % Sides) * Lobes / Sides, T = At - std::floor(At), S = T * T * (3.0 - 2.0 * T);
			const int32 L0 = static_cast<int32>(At);
			return R * (1.0 + Jitter * (0.85 * CourMix(Bump(L0), Bump((L0 + 1) % Lobes), S) + 0.3 * (CourHash(static_cast<double>(Row) * 2.9 + (k % Sides) * 1.71 + F.O.X) - 0.5)));
		};
		auto At = [&](size_t Row, int32 k)
		{
			const double A = CourTau * (k + PhaseTurns) / Sides;
			return F.O + F.Y * Profile[Row].second + (F.X * std::cos(A) + F.Z * std::sin(A)) * Radius(Row, k);
		};
		// normale d'un sommet bosselé : tangentes vers ses quatre voisins, tournée comme le profil
		auto Bumped = [&](size_t Row, int32 k)
		{
			const FVector Around = At(Row, k + 1) - At(Row, k + Sides - 1);
			const FVector Along = At(std::min(Row + 1, Rows - 1), k) - At(Row == 0 ? 0 : Row - 1, k);
			const double A = CourTau * (k + PhaseTurns) / Sides;
			const auto Side = Seg[std::min(Row, Rows - 2)];
			const FVector Out = (F.X * std::cos(A) + F.Z * std::sin(A)) * Side.first + F.Y * Side.second;
			FVector N = CourCross(Around, Along);
			if (N.SizeSquared() < 1.0e-12)
			{
				return Out;   // pointe : les voisins se confondent
			}
			N = N.GetSafeNormal();
			return FVector::DotProduct(N, Out) < 0.0 ? N * -1.0 : N;
		};
		for (size_t i = 0; i + 1 < Rows; ++i)
		{
			const auto Na = RowNormal(i, i), Nb = RowNormal(i, i + 1);
			for (int32 k = 0; k < Sides; ++k)
			{
				const double A0 = CourTau * (k + PhaseTurns) / Sides, A1 = CourTau * (k + 1 + PhaseTurns) / Sides;
				const FVector D0 = F.X * std::cos(A0) + F.Z * std::sin(A0), D1 = F.X * std::cos(A1) + F.Z * std::sin(A1);
				const FVector B0 = F.O + F.Y * Profile[i].second, B1 = F.O + F.Y * Profile[i + 1].second;
				const FVector P[4] = {B0 + D0 * Radius(i, k), B0 + D1 * Radius(i, k + 1), B1 + D1 * Radius(i + 1, k + 1), B1 + D0 * Radius(i + 1, k)};
				if (Jitter > 0.0 && bSmooth)
				{
					const FVector N[4] = {Bumped(i, k), Bumped(i, k + 1), Bumped(i + 1, k + 1), Bumped(i + 1, k)};
					QuadN(Mat, P, N, Shade);
					continue;
				}
				if (Jitter > 0.0 || Sides < 6)
				{
					const FVector Out = (D0 + D1) * Seg[i].first + F.Y * Seg[i].second * 2.0;
					Tri(Mat, P[0], P[1], P[2], Out, Shade);
					Tri(Mat, P[0], P[2], P[3], Out, Shade);
					continue;
				}
				const FVector N[4] = {(D0 * Na.first + F.Y * Na.second).GetSafeNormal(), (D1 * Na.first + F.Y * Na.second).GetSafeNormal(),
					(D1 * Nb.first + F.Y * Nb.second).GetSafeNormal(), (D0 * Nb.first + F.Y * Nb.second).GetSafeNormal()};
				QuadN(Mat, P, N, Shade);
			}
		}
	}

	void FCourBuilder::Sweep(EMat Mat, const std::vector<FVector>& Path, double Radius, int32 Sides, bool bClosed, double Shade)
	{
		const size_t N = Path.size();
		if (N < 2)
		{
			return;
		}
		std::vector<FVector> U(N), V(N);
		FVector Prev(0, 0, 0);
		for (size_t i = 0; i < N; ++i)
		{
			const FVector A = i > 0 ? Path[i - 1] : (bClosed ? Path[N - 1] : Path[0]);
			const FVector B = i + 1 < N ? Path[i + 1] : (bClosed ? Path[0] : Path[N - 1]);
			const FVector T = (B - A).GetSafeNormal();
			if (i == 0)
			{
				Prev = std::fabs(T.Y) < 0.9 ? FVector(0, 1, 0) : FVector(1, 0, 0);
			}
			// repère transporté le long du chemin : pas de vrille
			U[i] = (Prev - T * FVector::DotProduct(Prev, T)).GetSafeNormal();
			V[i] = CourCross(T, U[i]);
			Prev = U[i];
		}
		const size_t Last = bClosed ? N : N - 1;
		for (size_t i = 0; i < Last; ++i)
		{
			const size_t j = (i + 1) % N;
			for (int32 k = 0; k < Sides; ++k)
			{
				const double A0 = CourTau * k / Sides, A1 = CourTau * (k + 1) / Sides;
				const FVector N00 = U[i] * std::cos(A0) + V[i] * std::sin(A0), N01 = U[i] * std::cos(A1) + V[i] * std::sin(A1);
				const FVector N10 = U[j] * std::cos(A0) + V[j] * std::sin(A0), N11 = U[j] * std::cos(A1) + V[j] * std::sin(A1);
				const FVector P[4] = {Path[i] + N00 * Radius, Path[i] + N01 * Radius, Path[j] + N11 * Radius, Path[j] + N10 * Radius};
				const FVector Nn[4] = {N00, N01, N11, N10};
				QuadN(Mat, P, Nn, Shade);
			}
		}
	}

	void FCourBuilder::Arch(EMat Mat, const FCourFrame& F, double Rin, double Rout, double Depth, int32 Count, double Pointed, int32 Broken)
	{
		const double Shift = Pointed * Rin;
		const double Z = Depth * 0.5, B = std::min(0.035, (Rout - Rin) * 0.2);
		constexpr double Joint = 0.012;   // demi-joint, m
		const int32 Gap0 = (Count - Broken) / 2;
		auto P = [&](const FVector2D& Q, double Lz) { return F.At(Q.X, Q.Y, Lz); };
		for (int32 k = 0; k < Count; ++k)
		{
			if (Broken > 0 && k >= Gap0 && k < Gap0 + Broken)
			{
				continue;
			}
			const bool bKey = Broken == 0 && (Count % 2 == 1) && k == Count / 2;
			const double Shade = 0.32 + 0.4 * CourHash(k * 1.7 + F.O.X * 0.37 + F.O.Z * 0.71);
			const double Out = Rout + (bKey ? 0.1 : 0.0) + 0.02 * CourHash(k * 3.1 + F.O.X);
			const double Zk = Z + (bKey ? 0.05 : 0.0);
			const double Mid = (Rin + Rout) * 0.5 * CourPi;
			const double T0 = static_cast<double>(k) / Count + Joint / Mid, T1 = static_cast<double>(k + 1) / Count - Joint / Mid;
			const double Tb0 = T0 + B / Mid, Tb1 = T1 - B / Mid;
			const FVector2D I0 = CourArchPoint(T0, Rin, Shift), I1 = CourArchPoint(T1, Rin, Shift);
			const FVector2D O0 = CourArchPoint(T0, Out, Shift), O1 = CourArchPoint(T1, Out, Shift);
			const FVector2D Bi0 = CourArchPoint(Tb0, Rin + B, Shift), Bi1 = CourArchPoint(Tb1, Rin + B, Shift);
			const FVector2D Bo0 = CourArchPoint(Tb0, Out - B, Shift), Bo1 = CourArchPoint(Tb1, Out - B, Shift);
			const FVector2D Cm = (I0 + I1 + O0 + O1) * 0.25;
			const FVector C = P(Cm, 0);
			for (const double S : {-1.0, 1.0})
			{
				const FVector Fz = F.Z * S;
				const double Zf = S * Zk, Zb = S * (Zk - B);
				Quad(Mat, P(Bi0, Zf), P(Bo0, Zf), P(Bo1, Zf), P(Bi1, Zf), Fz, Shade);
				const FVector2D Ring[4] = {I0, O0, O1, I1}, Inner[4] = {Bi0, Bo0, Bo1, Bi1};
				for (int32 e = 0; e < 4; ++e)
				{
					const int32 n = (e + 1) % 4;
					const FVector Side = (P(Ring[e], 0) + P(Ring[n], 0)) * 0.5 - C;
					const FVector Sn = Side.GetSafeNormal();
					const FVector E[4] = {P(Ring[e], Zb), P(Ring[n], Zb), P(Inner[n], Zf), P(Inner[e], Zf)};
					const FVector En[4] = {Sn, Sn, Fz, Fz};
					QuadN(Mat, E, En, Shade);
				}
			}
			const double Zb = Zk - B;
			Quad(Mat, P(O0, -Zb), P(O1, -Zb), P(O1, Zb), P(O0, Zb), P((O0 + O1) * 0.5, 0) - C, Shade);
			Quad(Mat, P(I0, -Zb), P(I1, -Zb), P(I1, Zb), P(I0, Zb), P((I0 + I1) * 0.5, 0) - C, Shade * 0.9);
			// joints : visibles au creux et aux bouts d'un arc rompu
			Quad(Mat, P(I0, -Zb), P(O0, -Zb), P(O0, Zb), P(I0, Zb), P((I0 + O0) * 0.5, 0) - C, Shade * 0.6);
			Quad(Mat, P(I1, -Zb), P(O1, -Zb), P(O1, Zb), P(I1, Zb), P((I1 + O1) * 0.5, 0) - C, Shade * 0.6);
		}
	}

	void FCourBuilder::ArchWall(EMat Mat, const FCourFrame& F, double Rout, double Pointed, double HalfW, double Top, double Depth, double Shade)
	{
		constexpr int32 Segments = 20;
		std::vector<FVector2D> Curve;
		Curve.push_back(FVector2D(HalfW, 0));
		for (int32 k = 0; k <= Segments; ++k)
		{
			const FVector2D Q = CourArchPoint(static_cast<double>(k) / Segments, Rout, Pointed);
			Curve.push_back(FVector2D(std::clamp(Q.X, -HalfW, HalfW), std::min(Q.Y, Top)));
		}
		Curve.push_back(FVector2D(-HalfW, 0));
		for (const double S : {-1.0, 1.0})
		{
			const double Z = S * Depth * 0.5;
			for (size_t i = 0; i + 1 < Curve.size(); ++i)
			{
				Quad(Mat, F.At(Curve[i].X, Curve[i].Y, Z), F.At(Curve[i + 1].X, Curve[i + 1].Y, Z), F.At(Curve[i + 1].X, Top, Z), F.At(Curve[i].X, Top, Z), F.Z * S, Shade);
			}
		}
	}

	void FCourBuilder::ArchRoll(EMat Mat, const FCourFrame& F, double R, double Shift, double Z, double Radius, int32 Segments)
	{
		std::vector<FVector> Path;
		for (int32 k = 0; k <= Segments; ++k)
		{
			const FVector2D Q = CourArchPoint(static_cast<double>(k) / Segments, R, Shift);
			Path.push_back(F.At(Q.X, Q.Y, Z));
		}
		Sweep(Mat, Path, Radius, 6);
	}

	void FCourBuilder::Cloth(EMat Mat, const FCourFrame& F, const std::function<FVector(double, double)>& Shape, int32 Cols, int32 Rows, double Shade,
		const std::function<double(double, double)>& Soft, double Motif)
	{
		auto At = [&](double U, double V) { const FVector L = Shape(U, V); return F.At(L.X, L.Y, L.Z); };
		auto Normal = [&](double U, double V)
		{
			constexpr double E = 0.01;
			const FVector Du = At(std::min(U + E, 1.0), V) - At(std::max(U - E, 0.0), V);
			const FVector Dv = At(U, std::min(V + E, 1.0)) - At(U, std::max(V - E, 0.0));
			return CourCross(Dv, Du).GetSafeNormal();
		};
		for (int32 r = 0; r < Rows; ++r)
		{
			for (int32 c = 0; c < Cols; ++c)
			{
				const double U0 = static_cast<double>(c) / Cols, U1 = static_cast<double>(c + 1) / Cols;
				const double V0 = static_cast<double>(r) / Rows, V1 = static_cast<double>(r + 1) / Rows;
				const FVector P[4] = {At(U0, V0), At(U0, V1), At(U1, V1), At(U1, V0)};
				const FVector N[4] = {Normal(U0, V0), Normal(U0, V1), Normal(U1, V1), Normal(U1, V0)};
				FBSCourSection& S = Block->Sections[static_cast<int32>(Mat)];
				const int32 First = S.Vertices.Num();
				QuadN(Mat, P, N, Shade);
				const double Us[4] = {U0, U0, U1, U1}, Vs[4] = {V0, V1, V1, V0};
				for (int32 i = First; i < S.Vertices.Num(); ++i)
				{
					for (int32 q = 0; q < 4; ++q)
					{
						if ((S.Vertices[i] - BSRadomeSpace::ToUnreal(P[q])).SizeSquared() < 1.0e-12)
						{
							S.UV1[i] = FVector2D(Us[q] * 2.0 - 1.0, Vs[q]);
							S.Colors[i].B = Soft ? static_cast<float>(std::clamp(Soft(Us[q], Vs[q]), 0.0, 1.0)) : 0.f;
							S.Colors[i].A = static_cast<float>(Motif);
							break;
						}
					}
				}
			}
		}
	}

	void FCourBuilder::Spire(EMat Mat, const FCourFrame& F, double Radius, double Height, int32 Sides, int32 Crockets, double Shade)
	{
		const double Half = CourPi / Sides;
		auto Corner = [&](int32 k, double T)
		{
			const double A = CourTau * k / Sides + Half, R = Radius * (1.0 - T);
			return F.At(std::cos(A) * R, Height * T, std::sin(A) * R);
		};
		for (int32 k = 0; k < Sides; ++k)
		{
			const double A = CourTau * (k + 0.5) / Sides + Half;
			const FVector Out = F.X * std::cos(A) + F.Z * std::sin(A) + F.Y * (Radius / Height);
			Tri(Mat, Corner(k, 0), Corner(k + 1, 0), Corner(k, 1.0), Out, Shade + 0.12 * (CourHash(k + F.O.X) - 0.5));
			for (int32 c = 0; c < Crockets; ++c)
			{
				const double T = (c + 0.6) / (Crockets + 0.5);
				const FVector P = Corner(k, T);
				const double W = Radius * 0.14 * (1.15 - T);
				FCourFrame G = F.Turned(-(CourTau * k / Sides + Half)).Rolled(0.6);
				G.O = P;
				Box(Mat, G, FVector(W * 0.6, 0, 0), FVector(W * 1.8, W * 0.9, W * 0.9), Shade + 0.1);
			}
		}
		if (Crockets > 0)
		{
			const FCourFrame Tip = F.Moved(0, Height, 0);
			const double W = Radius * 0.16;
			Lathe(Mat, Tip, {{0.02, -W * 2.0}, {W * 0.7, -W * 0.9}, {W * 0.5, -W * 0.4}, {W, 0.0}, {W * 0.5, W * 0.7}, {0.0, W * 1.6}}, 6, true, Shade);
		}
	}

	void FCourBuilder::Ball(EMat Mat, const FCourFrame& F, const FVector& C, double Radius, int32 Sides, double Shade)
	{
		std::vector<std::pair<double, double>> Profile;
		const int32 Rows = Sides / 2;
		for (int32 i = 0; i <= Rows; ++i)
		{
			const double A = CourPi * (static_cast<double>(i) / Rows - 0.5);
			Profile.push_back({std::max(0.0, std::cos(A)) * Radius, std::sin(A) * Radius});
		}
		Lathe(Mat, F.Moved(C.X, C.Y, C.Z), Profile, Sides, true, Shade);
	}

	void FCourBuilder::Sprite(EMat Mat, const FVector& Center, double Phase, double SizeScale)
	{
		FBSCourSection& S = Block->Sections[static_cast<int32>(Mat)];
		const int32 First = S.Vertices.Num();
		const FVector2D Corners[4] = {FVector2D(-1, -1), FVector2D(1, -1), FVector2D(1, 1), FVector2D(-1, 1)};
		for (const FVector2D& Q : Corners)
		{
			// la section garde un millimètre d'écart entre les coins : triangles non nuls, boîte englobante juste
			S.Vertices.Add(BSRadomeSpace::ToUnreal(Center) + FVector(0, Q.X * 0.1, Q.Y * 0.1));
			S.Normals.Add(FVector(0, 0, 1));
			S.Tangents.Add(FVector(0, 1, 0));
			S.UV1.Add(Q);
			S.Colors.Add(FLinearColor(1.f, 1.f, static_cast<float>(Phase), static_cast<float>(SizeScale)));
		}
		for (const int32 i : {0, 1, 2, 0, 2, 3})
		{
			S.Triangles.Add(First + i);
		}
	}

	void FCourBuilder::Light(EBSCourLight Kind, const FVector& P, TArray<FBSCourLight>& Out) const
	{
		FBSCourLight L;
		L.Kind = Kind;
		L.Location = BSRadomeSpace::ToUnreal(P);
		Out.Add(L);
	}
}
