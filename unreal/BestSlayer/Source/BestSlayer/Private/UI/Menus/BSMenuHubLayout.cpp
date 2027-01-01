#include "UI/Menus/BSMenuHubLayout.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuHearth.h"

namespace BSMenuHubLayoutDetail
{
	using EMat = EBSMenuHubMat;

	constexpr float Pi = 3.14159265f;
	constexpr float SideIn = 16.2f;
	constexpr float SouthIn = 11.6f;
	constexpr float Bay = 4.5f;
	constexpr float ColH = 5.2f;
	constexpr float Gf = 0.4f;
	constexpr float Terrace = 2.f;
	constexpr float StairTop = -14.2f;
	constexpr float PortalZ = -19.f;
	constexpr float PortalR = 3.5f;
	constexpr float PortalK = PortalR / 5.4f;
	/** Lumières chaudes au plus : elles se recouvrent, et chacune coûte à l'image. */
	constexpr int32 MaxWarm = 21;

	/** Repère local : origine et axes (rotations d'Euler de Godot, ordre YXZ). */
	struct FFrame
	{
		FVector O = FVector(0, 0, 0);
		FVector X = FVector(1, 0, 0);
		FVector Y = FVector(0, 1, 0);
		FVector Z = FVector(0, 0, 1);
		FVector At(float Px, float Py, float Pz) const { return O + X * Px + Y * Py + Z * Pz; }
		FVector At(const FVector& P) const { return O + X * P.X + Y * P.Y + Z * P.Z; }
		FVector Turn(const FVector& P) const { return X * P.X + Y * P.Y + Z * P.Z; }
		FFrame Child(const FVector& Pos, float Rx = 0.f, float Ry = 0.f, float Rz = 0.f) const
		{
			const float Cx = FMath::Cos(Rx), Sx = FMath::Sin(Rx), Cy = FMath::Cos(Ry), Sy = FMath::Sin(Ry), Cz = FMath::Cos(Rz), Sz = FMath::Sin(Rz);
			FFrame F;
			F.O = At(Pos);
			F.X = Turn(FVector(Cy * Cz + Sy * Sx * Sz, Cx * Sz, -Sy * Cz + Cy * Sx * Sz));
			F.Y = Turn(FVector(-Cy * Sz + Sy * Sx * Cz, Cx * Cz, Sy * Sz + Cy * Sx * Cz));
			F.Z = Turn(FVector(Sy * Cx, -Sx, Cy * Cx));
			return F;
		}
	};

	/** Hasard stable de 0 à 1 : le hub est le même à chaque visite. */
	float Roll(float Key)
	{
		const float S = FMath::Sin(Key * 12.9898f + 4.137f) * 437.585f;
		return S - static_cast<float>(FMath::FloorToInt(S));
	}

	/** Construit les faces ; chaque méthode reprend une pièce du kit de Godot. */
	class FKit
	{
	public:
		explicit FKit(TArray<FBSMenuHubFace>& InFaces) : Faces(InFaces) {}
		TArray<FBSMenuHubLight> Lights;
		TArray<FBSMenuHubLight> Moons;
		TArray<FBSMenuHubBlock> Blocks;
		TArray<FBSMenuHubFire> Fires;
		TArray<FVector> Wicks;
		TArray<FBSMenuHubProp> Props;
		/** Décalage de texture donné aux prochaines faces (FBSMenuHubFace::Seed). */
		float Seed = 0.f;

		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, EMat M)
		{
			FBSMenuHubFace F;
			F.A = A;
			F.B = B;
			F.C = C;
			F.D = D;
			F.Mat = M;
			F.Seed = Seed;
			Faces.Add(F);
		}

		void Box(const FFrame& F, const FVector& Size, const FVector& Center, EMat M, float Rx = 0.f, float Ry = 0.f, float Rz = 0.f)
		{
			const FFrame L = F.Child(Center, Rx, Ry, Rz);
			const FVector H = Size * 0.5;
			auto P = [&](double Px, double Py, double Pz) { return L.At(FVector(Px * H.X, Py * H.Y, Pz * H.Z)); };
			Quad(P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), M);
			Quad(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1), M);
			Quad(P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1), M);
			Quad(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1), M);
			Quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1), M);
			Quad(P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1), M);
		}

		/** Tronc de cône d'axe Y local, base en Base ; couvercles si le rayon n'est pas nul. */
		void Cone(const FFrame& F, const FVector& Base, float R0, float R1, float H, int32 N, EMat M, float Turn = 0.f)
		{
			auto P = [&](int32 I, float R, float Y)
			{
				const float A = Turn + 2.f * Pi * static_cast<float>(I) / static_cast<float>(N);
				return F.At(Base + FVector(FMath::Sin(A) * R, Y, FMath::Cos(A) * R));
			};
			const FVector Lo = F.At(Base);
			const FVector Hi = F.At(Base + FVector(0, H, 0));
			for (int32 I = 0; I < N; ++I)
			{
				Quad(P(I, R0, 0.f), P(I + 1, R0, 0.f), P(I + 1, R1, H), P(I, R1, H), M);
				if (R1 > 0.f)
				{
					Quad(Hi, P(I, R1, H), P(I + 1, R1, H), P(I + 1, R1, H), M);
				}
				if (R0 > 0.f)
				{
					Quad(Lo, P(I + 1, R0, 0.f), P(I, R0, 0.f), P(I, R0, 0.f), M);
				}
			}
		}

		/** Disque épais d'axe Z (Pitch 90° de Godot) : cibles, meule. */
		/** Profil tourné (rayon, hauteur), aplati en profondeur ; Keel tire une arête vers l'avant (+x), comme un plastron. */
		void Turned(const FFrame& F, const FVector& Base, const TArray<FVector2D>& Profile, float Depth, float Keel, EMat M)
		{
			constexpr int32 N = 28;
			auto P = [&](int32 I, const FVector2D& At)
			{
				const float T = 2.f * Pi * static_cast<float>(I % N) / static_cast<float>(N);
				const float Front = FMath::Max(0.f, FMath::Cos(T));
				const float R = static_cast<float>(At.X);
				return F.At(Base + FVector(FMath::Cos(T) * R * Depth * (1.f + Keel * Front * Front * Front * Front), At.Y, FMath::Sin(T) * R));
			};
			for (int32 Row = 0; Row + 1 < Profile.Num(); ++Row)
			{
				for (int32 I = 0; I < N; ++I)
				{
					const FVector A = P(I, Profile[Row]);
					const FVector B = P(I + 1, Profile[Row]);
					const FVector C = P(I + 1, Profile[Row + 1]);
					const FVector D = P(I, Profile[Row + 1]);
					if (Profile[Row + 1].X <= 0.001) { Quad(B, A, D, D, M); }
					else { Quad(B, A, D, C, M); }
				}
			}
		}

		void Disc(const FFrame& F, const FVector& Center, float R, float H, int32 N, EMat M, float Rx, float Rz = 0.f)
		{
			const FFrame L = F.Child(Center, Rx, 0.f, Rz);
			Cone(L, FVector(0, -H * 0.5f, 0), R, R, H, N, M);
		}

		/** Point d'un arc brisé pour T de 0 (droite) à 1 (gauche) : deux arcs de centres décalés de Shift, en pointe à x = 0. */
		static FVector ArchPoint(float T, float R, float Shift)
		{
			const bool bRight = T < 0.5f;
			const float U = bRight ? T * 2.f : (1.f - T) * 2.f;
			const float Rr = R + Shift;
			const float Top = FMath::Acos(FMath::Clamp(Shift / Rr, 0.f, 1.f));
			const float X = -Shift + FMath::Cos(U * Top) * Rr;
			return FVector(bRight ? X : -X, FMath::Sin(U * Top) * Rr, 0);
		}

		/** Mur plein au-dessus d'un arc : de son extrados jusqu'à H, sur la largeur W d'une travée. */
		void Spandrel(const FFrame& F, const FVector& At, float R, float W, float H, float Depth, int32 N, float Shift, EMat M)
		{
			const FFrame L = F.Child(At);
			for (const float Z : {-Depth * 0.5f, Depth * 0.5f})
			{
				auto Face = [&](float Xa, float Ya, float Xb, float Yb)
				{
					// Xa à droite de Xb ; la face regarde vers le signe de Z
					if (Z > 0.f)
					{
						Quad(L.At(Xb, Yb, Z), L.At(Xa, Ya, Z), L.At(Xa, H, Z), L.At(Xb, H, Z), M);
					}
					else
					{
						Quad(L.At(Xa, Ya, Z), L.At(Xb, Yb, Z), L.At(Xb, H, Z), L.At(Xa, H, Z), M);
					}
				};
				Face(W * 0.5f, 0.f, R, 0.f);
				Face(-R, 0.f, -W * 0.5f, 0.f);
				for (int32 I = 0; I < N; ++I)
				{
					const FVector A = ArchPoint(static_cast<float>(I) / static_cast<float>(N), R, Shift);
					const FVector B = ArchPoint(static_cast<float>(I + 1) / static_cast<float>(N), R, Shift);
					Face(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(B.X), static_cast<float>(B.Y));
				}
			}
		}

		/** Arc brisé dans le plan XY, d'épaisseur Depth selon z (ArenaMesh.arch). */
		void Arch(const FFrame& F, const FVector& At, float In, float Out, float Depth, int32 N, float Pointed, EMat M)
		{
			const FFrame L = F.Child(At);
			const float Shift = Pointed * In;
			auto P = [&](int32 K, float R, float Z)
			{
				const FVector V = ArchPoint(static_cast<float>(K) / static_cast<float>(N), R, Shift);
				return L.At(V + FVector(0, 0, Z));
			};
			const float Z0 = -Depth * 0.5f;
			const float Z1 = Depth * 0.5f;
			for (int32 K = 0; K < N; ++K)
			{
				Quad(P(K, Out, Z1), P(K + 1, Out, Z1), P(K + 1, In, Z1), P(K, In, Z1), M);
				Quad(P(K + 1, Out, Z0), P(K, Out, Z0), P(K, In, Z0), P(K + 1, In, Z0), M);
				Quad(P(K, Out, Z0), P(K + 1, Out, Z0), P(K + 1, Out, Z1), P(K, Out, Z1), M);
				Quad(P(K + 1, In, Z0), P(K, In, Z0), P(K, In, Z1), P(K + 1, In, Z1), M);
			}
		}

		/** Portion d'anneau dressé dans le plan XY (angles comptés comme dans hub_decor.gd : (cos a, −sin a)). */
		void Ring(const FFrame& F, float R, float W, float H, float A0, float A1, int32 N, EMat M)
		{
			auto P = [&](float A, float Radius, float Z) { return F.At(FMath::Cos(A) * Radius, -FMath::Sin(A) * Radius, Z); };
			const float In = R - W * 0.5f;
			const float Out = R + W * 0.5f;
			const float Z0 = -H * 0.5f;
			const float Z1 = H * 0.5f;
			for (int32 I = 0; I < N; ++I)
			{
				const float A = A0 + (A1 - A0) * static_cast<float>(I) / static_cast<float>(N);
				const float B = A0 + (A1 - A0) * static_cast<float>(I + 1) / static_cast<float>(N);
				Quad(P(B, Out, Z1), P(A, Out, Z1), P(A, In, Z1), P(B, In, Z1), M);
				Quad(P(A, Out, Z0), P(B, Out, Z0), P(B, In, Z0), P(A, In, Z0), M);
				Quad(P(A, Out, Z1), P(B, Out, Z1), P(B, Out, Z0), P(A, Out, Z0), M);
				Quad(P(B, In, Z1), P(A, In, Z1), P(A, In, Z0), P(B, In, Z0), M);
			}
			Quad(P(A0, In, Z1), P(A0, Out, Z1), P(A0, Out, Z0), P(A0, In, Z0), M);
			Quad(P(A1, Out, Z1), P(A1, In, Z1), P(A1, In, Z0), P(A1, Out, Z0), M);
		}

		/** Toile à deux faces : Shape(u, v) → point local. */
		template <typename TShape>
		void Cloth(const FFrame& F, const FVector& At, int32 Cols, int32 Rows, EMat M, TShape Shape)
		{
			auto P = [&](int32 I, int32 J)
			{ return F.At(At + Shape(static_cast<float>(I) / static_cast<float>(Cols), static_cast<float>(J) / static_cast<float>(Rows))); };
			for (int32 I = 0; I < Cols; ++I)
			{
				for (int32 J = 0; J < Rows; ++J)
				{
					Quad(P(I, J), P(I + 1, J), P(I + 1, J + 1), P(I, J + 1), M);
					Quad(P(I, J), P(I, J + 1), P(I + 1, J + 1), P(I + 1, J), M);
				}
			}
		}

		/** Île rocheuse : couronne irrégulière qui se resserre en trois paliers, plus quelques pointes pendantes. */
		void Crag(const FVector& Top, float R, int32 Salt, EMat M)
		{
			constexpr int32 N = 11;
			constexpr int32 Levels = 5;
			constexpr float Down[Levels] = {0.f, 0.14f, 0.5f, 0.95f, 1.5f};
			constexpr float Wide[Levels] = {1.f, 1.04f, 0.7f, 0.36f, 0.05f};
			auto Rough = [Salt](int32 I, int32 J)
			{
				const float X = FMath::Sin(static_cast<float>(I % N) * 12.99f + static_cast<float>(J + Salt * 7) * 78.23f) * 43758.55f;
				return X - static_cast<float>(FMath::FloorToInt(X));
			};
			auto Point = [&](int32 I, int32 J)
			{
				const float A = 6.2831853f * static_cast<float>(I) / static_cast<float>(N);
				const float Rad = R * Wide[J] * (0.82f + 0.36f * Rough(I, J));
				const float Drop = J == 0 ? 0.f : R * Down[J] * (0.8f + 0.4f * Rough(I, J + 40));
				return Top + FVector(FMath::Cos(A) * Rad, -Drop, -FMath::Sin(A) * Rad);
			};
			for (int32 I = 0; I < N; ++I)
			{
				Quad(Top, Point(I, 0), Point(I + 1, 0), Point(I + 1, 0), M);
				for (int32 J = 0; J + 1 < Levels; ++J) { Quad(Point(I, J + 1), Point(I + 1, J + 1), Point(I + 1, J), Point(I, J), M); }
			}
			for (int32 I = 0; I < 5; ++I)
			{
				const float A = 1.3f * static_cast<float>(I) + static_cast<float>(Salt);
				const float Off = R * (0.25f + 0.4f * Rough(I, 91));
				const float Long = R * (0.5f + 0.7f * Rough(I, 92));
				Cone(FFrame(), Top + FVector(FMath::Cos(A) * Off, -R * 0.45f - Long, FMath::Sin(A) * Off), R * 0.01f, R * 0.16f, Long, 5, M, A);
			}
		}

		void Pinnacle(const FFrame& F, const FVector& Base, float R, float H, EMat M = EMat::Pale) { Cone(F, Base, R, 0.f, H, 4, M, Pi * 0.25f); }

		void Column(const FFrame& F, const FVector& Foot, float H, float W)
		{
			const EMat M = EMat::Pale;
			Box(F, {W * 1.35f, 0.5f, W * 1.35f}, Foot + FVector(0, 0.25f, 0), M);
			Box(F, {W * 1.15f, 0.25f, W * 1.15f}, Foot + FVector(0, 0.62f, 0), M);
			Box(F, {W * 0.8f, H - 1.3f, W * 0.8f}, Foot + FVector(0, H * 0.5f, 0), M);
			for (int32 I = 0; I < 4; ++I)
			{
				const float Sx = I % 2 == 0 ? -1.f : 1.f;
				const float Sz = I < 2 ? -1.f : 1.f;
				Cone(F, Foot + FVector(Sx * W * 0.42f, 0.7f, Sz * W * 0.42f), W * 0.16f, W * 0.14f, H - 1.4f, 8, M);
			}
			Box(F, {W * 1.2f, 0.3f, W * 1.2f}, Foot + FVector(0, H - 0.55f, 0), M);
			Box(F, {W * 1.4f, 0.35f, W * 1.4f}, Foot + FVector(0, H - 0.18f, 0), M);
		}

		void Balustrade(const FFrame& F, const FVector& A, const FVector& B, float H)
		{
			const FVector D = B - A;
			const float Len = FMath::Sqrt(static_cast<float>(FVector::DotProduct(D, D)));
			const FVector X = D / Len;
			const FVector Up(0, 1, 0);
			// La main courante suit la pente ; les balustres restent verticaux
			const FVector Side(-X.Z, 0, X.X);
			FFrame L;
			L.O = F.At((A + B) * 0.5);
			L.X = F.Turn(X);
			L.Y = F.Turn(Up);
			L.Z = F.Turn(Side);
			Box(L, {Len, 0.18f, 0.5f}, {0, 0.09f, 0}, EMat::Pale);
			Box(L, {Len, 0.14f, 0.42f}, {0, H - 0.07f, 0}, EMat::Pale);
			const int32 N = FMath::Max(FMath::FloorToInt(Len / 0.42f), 1);
			for (int32 I = 0; I < N; ++I)
			{
				const float Px = -Len * 0.5f + (static_cast<float>(I) + 0.5f) * Len / static_cast<float>(N);
				if (I % 8 == 0 || I == N - 1)
				{
					Box(L, {0.36f, H - 0.14f, 0.4f}, {Px, (H - 0.14f) * 0.5f, 0}, EMat::Pale);
					continue;
				}
				// Balustre tourné : plinthe, panse, col, bague
				Box(L, {0.22f, 0.06f, 0.22f}, {Px, 0.21f, 0}, EMat::Pale);
				Cone(L, {Px, 0.24f, 0}, 0.075f, 0.125f, 0.13f, 12, EMat::Pale);
				Cone(L, {Px, 0.37f, 0}, 0.125f, 0.105f, 0.1f, 12, EMat::Pale);
				Cone(L, {Px, 0.47f, 0}, 0.105f, 0.055f, H - 0.7f, 12, EMat::Pale);
				Cone(L, {Px, H - 0.23f, 0}, 0.09f, 0.1f, 0.09f, 12, EMat::Pale);
			}
		}

		void Banner(const FFrame& F, const FVector& Top, float W, float Drop)
		{
			Cloth(F, Top, 6, 8, EMat::Cloth, [W, Drop](float U, float V)
				{
					// Bas en pointe effrangée, plis qui s'ouvrent vers le bas
					const float Point = (1.f - FMath::Abs(U * 2.f - 1.f)) * 0.16f;
					return FVector((U - 0.5f) * W * (1.f - 0.06f * V), -V * Drop * (0.88f + Point), FMath::Sin(U * Pi * 3.f) * 0.07f * (0.4f + V) - 0.03f);
				});
			Box(F, {W + 0.4f, 0.1f, 0.1f}, Top + FVector(0, 0.05f, -0.02f), EMat::Iron);
			// Filet de bronze, seul ornement de la toile
			Box(F, {W * 0.62f, 0.05f, 0.02f}, Top + FVector(0, -0.55f, -0.13f), EMat::Bronze);
		}

		void Swag(const FFrame& F, const FVector& Center, float Span, float Sag)
		{
			Cloth(F, Center, 14, 3, EMat::Cloth, [Span, Sag](float U, float V)
				{
					const float C = 1.f - (U * 2.f - 1.f) * (U * 2.f - 1.f);
					return FVector((U - 0.5f) * Span, -C * Sag * (0.55f + 0.45f * V) - V * 0.35f, FMath::Sin(U * Pi * 5.f + V) * 0.05f - 0.1f * V);
				});
		}

		/**
		 * Pose un meuble modelé. Draw en dessine la version simple, gardée à part : elle ne sert que si le modèle manque.
		 * F place le meuble ; sa face regarde l'axe z de F tourné de Yaw degrés.
		 */
		template <typename TDraw>
		void Prop(const TCHAR* Model, const FFrame& F, const FVector& At, float Yaw, TDraw Draw, float Lean = 0.f)
		{
			FBSMenuHubProp P;
			P.Model = Model;
			P.At = F.At(At);
			P.Yaw = Yaw + FMath::Atan2(static_cast<float>(F.Z.X), static_cast<float>(F.Z.Z)) * 180.f / Pi;
			P.Lean = Lean;
			FKit Simple(P.Spare);
			Draw(Simple);
			Props.Add(P);
		}

		void Warm(const FVector& P, float Energy, float Range, bool bShadow = false)
		{
			if (Lights.Num() < MaxWarm)
			{
				FBSMenuHubLight L;
				L.At = P;
				L.R = 1.f;
				L.G = 0.82f; // bougie, pas sodium : plus orange, l'acier passait pour de l'or et le bois pour du saumon
				L.B = 0.64f;
				L.Energy = 0.82f * Energy; // plus claire que l'ancienne teinte orange : même force à l'œil
				L.Range = Range;
				L.bFlicker = true;
				L.bShadow = bShadow;
				Lights.Add(L);
			}
		}

		/** Appoint froid et large : la lune entre dans la galerie et détache la station du fond, sans vaciller ni toucher au compte des flammes. */
		void Moon(const FVector& P, float Energy, float Range)
		{
			FBSMenuHubLight L;
			L.At = P;
			L.R = 0.6f;
			L.G = 0.76f;
			L.B = 1.f;
			L.Energy = Energy;
			L.Range = Range;
			Moons.Add(L);
		}

		void Candelabra(const FFrame& F, const FVector& Foot, bool bLit)
		{
			Prop(TEXT("hub_candelabre"), F, Foot, 0.f, [&F, &Foot](FKit& B)
				{
					B.Cone(F, Foot, 0.06f, 0.045f, 2.f, 6, EMat::Iron);
					B.Box(F, {0.6f, 0.08f, 0.6f}, Foot + FVector(0, 0.04f, 0), EMat::Iron);
					B.Box(F, {1.1f, 0.05f, 0.08f}, Foot + FVector(0, 1.85f, 0), EMat::Iron);
					for (int32 K = -2; K <= 2; ++K)
					{
						const float X = static_cast<float>(K) * 0.26f;
						const float Y = 1.89f - static_cast<float>(FMath::Abs(K)) * 0.04f;
						B.Cone(F, Foot + FVector(X, Y, 0), 0.03f, 0.03f, 0.23f, 6, EMat::Straw);
					}
				});
			for (int32 K = -2; K <= 2; ++K)
			{
				Wicks.Add(F.At(Foot + FVector(static_cast<float>(K) * 0.26f, 2.125f - static_cast<float>(FMath::Abs(K)) * 0.04f, 0)));
			}
			if (bLit)
			{
				Warm(F.At(Foot + FVector(0, 2.3f, -0.6f)), 1.6f, 7.f);
			}
		}

		/** Cage de fer pendue par Top ; bougie dedans, lumière sous le plateau. */
		void Cage(const FFrame& F, const FVector& Top)
		{
			Box(F, {0.32f, 0.05f, 0.32f}, Top + FVector(0, -0.12f, 0), EMat::Iron);
			Pinnacle(F, Top + FVector(0, -0.1f, 0), 0.2f, 0.1f, EMat::Iron);
			for (int32 I = 0; I < 4; ++I)
			{
				Box(F, {0.02f, 0.32f, 0.02f}, Top + FVector(I % 2 == 0 ? -0.12f : 0.12f, -0.29f, I < 2 ? -0.12f : 0.12f), EMat::Iron);
			}
			Box(F, {0.3f, 0.04f, 0.3f}, Top + FVector(0, -0.45f, 0), EMat::Iron);
			Cone(F, Top + FVector(0, -0.43f, 0), 0.032f, 0.032f, 0.15f, 6, EMat::Straw);
		}

		void Lantern(const FFrame& F, const FVector& Top, bool bShadow = false)
		{
			Prop(TEXT("hub_lanterne"), F, Top, 0.f, [&F, &Top](FKit& B) { B.Cage(F, Top); });
			Wicks.Add(F.At(Top + FVector(0, -0.275f, 0)));
			Warm(F.At(Top + FVector(0, -0.76f, 0)), 1.5f, 6.5f, bShadow);
		}

		/** Potence : la lanterne pend à 1,95 m au-dessus de Foot, le fût est 20 cm derrière (côté −z de F tourné de Yaw). */
		void LanternPost(const FFrame& F, const FVector& Foot, float Yaw = 0.f)
		{
			Block(Foot + FVector(0, 1.f, 0), {0.3f, 2.f, 0.3f});
			Prop(TEXT("hub_lanterne_pied"), F, Foot, Yaw, [&F, &Foot](FKit& B)
				{
					B.Box(F, {0.3f, 0.1f, 0.3f}, Foot + FVector(0, 0.05f, 0), EMat::Iron);
					B.Box(F, {0.05f, 1.5f, 0.05f}, Foot + FVector(0, 0.75f, 0), EMat::Iron);
					B.Cage(F, Foot + FVector(0, 1.955f, 0));
				});
			Wicks.Add(F.At(Foot + FVector(0, 1.68f, 0)));
			Warm(F.At(Foot + FVector(0, 1.34f, 0)), 1.5f, 6.5f);
		}

		void Block(const FVector& Center, const FVector& Size, bool bWall = false)
		{
			FBSMenuHubBlock B;
			B.Center = Center;
			B.Size = Size;
			B.bWall = bWall;
			Blocks.Add(B);
		}

	private:
		TArray<FBSMenuHubFace>& Faces;
	};

	// --------------------------------------------------------------------------------------------- Galeries

	void Arcade(FKit& K, const FFrame& G, float Front, int32 Bays, int32 Phase)
	{
		const float Len = static_cast<float>(Bays) * Bay;
		const float Half = Len * 0.5f;
		const float Depth = 5.5f;
		const float R = (Bay - 1.1f) * 0.5f;
		const float Spring = Gf + ColH;
		// L'arc brisé monte plus haut que son rayon : le mur commence à sa clé
		const float Upper = Spring + R + 1.7f;
		K.Box(G, {Len + 3.f, Gf, Depth + 1.f}, {0, Gf * 0.5f, Front + Depth * 0.5f}, EMat::Mid);
		K.Box(G, {Len + 3.f, Upper + 6.f, 1.f}, {0, (Upper + 6.f) * 0.5f, Front + Depth + 0.5f}, EMat::Dark);
		for (int32 I = 0; I <= Bays; ++I)
		{
			const float X = -Half + static_cast<float>(I) * Bay;
			K.Column(G, {X, Gf, Front + 0.5f}, ColH, 1.1f);
			K.Column(G, {X, Gf, Front + Depth - 0.8f}, ColH, 0.8f);
			K.Column(G, {X, Upper + 0.22f, Front + 1.4f}, 3.8f, 0.8f);
			K.Pinnacle(G, {X, Upper + 8.2f, Front + 1.4f}, 0.45f, 2.f);
		}
		for (int32 I = 0; I < Bays; ++I)
		{
			const float X = -Half + (static_cast<float>(I) + 0.5f) * Bay;
			K.Arch(G, {X, Spring, Front + 0.5f}, R, R + 0.45f, 1.2f, 14, 0.15f, EMat::Pale);
			K.Arch(G, {X, Spring - 0.8f, Front + Depth - 0.05f}, R + 0.2f, R + 0.55f, 0.35f, 12, 0.18f, EMat::Dark);
			K.Arch(G, {X, Upper + 4.f, Front + 1.4f}, R - 0.3f, R + 0.1f, 0.8f, 12, 0.22f, EMat::Pale);
			K.Spandrel(G, {X, Spring, Front + 0.6f}, R + 0.44f, Bay, Upper - Spring, 1.f, 14, 0.15f * R, EMat::Pale);
			const int32 Motif = (I + Phase) % 3;
			if (Motif == 0)
			{
				K.Banner(G, {X, Upper - 0.5f, Front - 0.12f}, 1.8f, 4.2f);
			}
			else if (Motif == 1)
			{
				K.Swag(G, {X, Spring + 0.2f, Front - 0.05f}, Bay - 0.8f, 1.2f);
			}
			if (I % 2 == Phase % 2)
			{
				K.Candelabra(G, {X, Gf, Front + Depth - 1.8f}, I % 4 == Phase % 4);
			}
		}
		K.Box(G, {Len + 2.f, 0.45f, 2.2f}, {0, Upper, Front + 0.6f}, EMat::Pale);
		K.Balustrade(G, {-Half - 0.8f, Upper + 0.22f, Front}, {Half + 0.8f, Upper + 0.22f, Front}, 0.95f);
		K.Box(G, {Len + 2.f, 1.2f, 1.3f}, {0, Upper + 7.6f, Front + 1.4f}, EMat::Pale);
		for (const float S : {-1.f, 1.f})
		{
			K.Column(G, {S * (Half + 1.6f), 0, Front + 1.f}, Upper + 1.f, 2.f);
			K.Pinnacle(G, {S * (Half + 1.6f), Upper + 1.f, Front + 1.f}, 1.f, 4.f);
		}
	}

	// -------------------------------------------------------------------------------- Terrasse et portail

	void TerraceAndStairs(FKit& K, const FFrame& W)
	{
		const float StairW = 10.6f;
		const float Front = -BSMenuHubLayout::HalfZ - 0.7f;
		K.Box(W, {StairW, Terrace, 16.f}, {0, Terrace * 0.5f, StairTop - 8.f}, EMat::Mid);
		for (const float S : {-1.f, 1.f})
		{
			const float Wing = 22.f;
			const float Cx = S * (StairW * 0.5f + Wing * 0.5f);
			K.Box(W, {Wing, Terrace, 16.f + (Front - StairTop)}, {Cx, Terrace * 0.5f, (Front + StairTop - 16.f) * 0.5f}, EMat::Mid);
			K.Box(W, {Wing, Terrace - 0.2f, 0.3f}, {Cx, (Terrace - 0.2f) * 0.5f, Front + 0.1f}, EMat::Dark);
			K.Box(W, {Wing, 0.22f, 0.7f}, {Cx, Terrace - 0.05f, Front}, EMat::Pale);
			K.Balustrade(W, {S * (StairW * 0.5f + 0.4f), Terrace, Front - 0.3f}, {S * 19.f, Terrace, Front - 0.3f}, 0.95f);
			K.Balustrade(W, {S * (StairW * 0.5f + 0.2f), 0, Front + 0.2f}, {S * (StairW * 0.5f + 0.2f), Terrace, StairTop}, 0.95f);
			const FVector Base(S * 10.5f, Terrace, -17.f);
			for (const float J : {-1.f, 1.f})
			{
				K.Column(W, Base + FVector(J * 2.4f, 0, 0), 7.5f, 1.3f);
				K.Pinnacle(W, Base + FVector(J * 2.4f, 7.5f, 0), 0.5f, 2.4f);
			}
			K.Arch(W, Base + FVector(0, 7.5f, 0), 1.8f, 2.5f, 1.4f, 14, 0.2f, EMat::Pale);
			K.Swag(W, Base + FVector(0, 7.2f, 0.75f), 3.8f, 1.1f);
			K.Banner(W, Base + FVector(S * -2.4f, 7.f, 0.8f), 1.4f, 4.f);
			K.Candelabra(W, Base + FVector(S * -4.6f, 0, 1.6f), true);
			K.LanternPost(W, {S * (StairW * 0.5f + 0.6f), 0, Front + 0.9f});
		}
		const int32 Steps = 8;
		const float Tread = (Front - StairTop) / static_cast<float>(Steps);
		for (int32 I = 0; I < Steps; ++I)
		{
			const float H = Terrace * static_cast<float>(I + 1) / static_cast<float>(Steps);
			const float Z = Front - (static_cast<float>(I) + 0.5f) * Tread;
			K.Box(W, {StairW, H - 0.03f, Tread - 0.03f}, {0, (H - 0.03f) * 0.5f, Z - 0.015f}, EMat::Void);   // fond des joints
			float X = -StairW * 0.5f;
			for (int32 N = 0; X < StairW * 0.5f - 0.05f; ++N)   // blocs taillés, un peu affaissés ; le nez manque aux plus abîmés
			{
				const float Key = static_cast<float>(I) * 19.7f + static_cast<float>(N) * 2.3f + 5.f;
				float Len = 1.1f + 1.3f * Roll(Key);
				Len = StairW * 0.5f - X - Len < 0.6f ? StairW * 0.5f - X : Len;
				const float Mid = X + Len * 0.5f, Sink = 0.018f * Roll(Key * 1.7f) * Roll(Key * 1.7f), Back = 0.012f * Roll(Key * 2.9f);
				const EMat M = Roll(Key * 3.7f) < 0.3f ? EMat::DallePale : EMat::Dalle;
				K.Seed = 0.01f + 11.9f * Roll(Key * 4.9f);
				K.Box(W, {Len - 0.012f, H - Sink, Tread - Back}, {Mid, (H - Sink) * 0.5f, Z - Back * 0.5f}, M);
				// Nez de marche : l'ombre sous le bord dessine l'escalier de loin
				float From = X + 0.006f;
				const float To = X + Len - 0.006f, Bite = Roll(Key * 6.1f) < 0.4f ? 0.12f + 0.3f * Roll(Key * 6.7f) : 0.f;
				if (Bite > 0.f)   // éclat : le nez s'arrête, puis reprend
				{
					const float At = From + (To - From - Bite) * Roll(Key * 7.9f);
					if (At - From > 0.08f)
					{
						K.Box(W, {At - From, 0.05f, 0.1f}, {(At + From) * 0.5f, H - Sink - 0.02f, Z + Tread * 0.5f + 0.03f - Back}, M, 0.f, 0.f, 0.f);
					}
					From = At + Bite;
				}
				if (To - From > 0.08f)
				{
					K.Box(W, {To - From, 0.05f, 0.1f}, {(To + From) * 0.5f, H - Sink - 0.02f, Z + Tread * 0.5f + 0.03f - Back}, M);
				}
				K.Seed = 0.f;
				X += Len;
			}
		}
	}

	/** Tirage fixe entre 0 et 1 : le décor est le même à chaque partie. */
	float Chance(int32 I, int32 Salt)
	{
		const float X = FMath::Sin(static_cast<float>(I) * 12.9898f + static_cast<float>(Salt) * 78.233f) * 43758.547f;
		return X - static_cast<float>(FMath::FloorToInt(X));
	}

	void Portal(FKit& K, const FFrame& W, FBSMenuHubDecor& Out)
	{
		const FVector Centre(0, Terrace + PortalR + 0.9f, PortalZ);
		Out.PortalCenter = Centre;
		Out.PortalRadius = PortalR - 0.66f * PortalK;
		const FFrame Root = W.Child(Centre);
		K.Box(Root, {3.6f, 1.f, 2.4f}, {0, -PortalR - 0.4f, 0}, EMat::Pale);
		K.Box(Root, {4.6f, 0.4f, 3.2f}, {0, -PortalR - 0.75f, 0}, EMat::Mid);
		const float D = Pi / 180.f;
		for (const float S : {-1.f, 1.f})
		{
			const float A0 = S < 0.f ? 108.f * D : -65.f * D;
			const float A1 = S < 0.f ? 245.f * D : 72.f * D;
			const FFrame Piece = Root.Child({0.6f * S, -0.3f, 0}, 0.f, 0.f, -6.f * D * S);
			const float TopEnd = S < 0.f ? A1 : A0;
			const int32 N = 11;
			const float Step = (A1 - A0) / static_cast<float>(N);
			for (int32 I = 0; I < N; ++I)
			{
				const float B0 = A0 + static_cast<float>(I) * Step + 0.012f;
				const float B1 = A0 + static_cast<float>(I + 1) * Step - 0.012f;
				const float Loose = FMath::Clamp(3.f - FMath::Abs((B0 + B1) * 0.5f - TopEnd) / Step, 0.f, 3.f);
				K.Ring(Piece, PortalR + Loose * 0.14f * PortalK, (1.25f - Loose * 0.08f) * PortalK, (1.5f - Loose * 0.15f) * PortalK, B0, B1, 4, EMat::Pale);
			}
			K.Ring(Piece, PortalR - 0.55f * PortalK, 0.1f, 0.7f * PortalK, A0, A1, 40, EMat::Bronze);
			K.Ring(Piece, PortalR - 0.66f * PortalK, 0.06f, 0.24f * PortalK, A0 + 0.04f, A1 - 0.04f, 40, EMat::Cold);
			for (int32 I = 0; I < 3; ++I)
			{
				const float F = static_cast<float>(I);
				const float A = TopEnd + (0.12f + 0.1f * F) * (S < 0.f ? 1.f : -1.f);
				const float R = PortalR + (0.3f + 0.2f * F) * PortalK;
				const float Size = (0.7f - 0.16f * F) * PortalK;
				K.Box(Piece, {Size, Size, Size}, {FMath::Cos(A) * R, -FMath::Sin(A) * R, 0}, EMat::Pale, 0.3f * F + 0.2f, 0.5f * F, 0.25f);
			}
		}
		// La Porte donne sur une autre nuit : un fond noir semé d'astres, que le voile lumineux recouvre
		// Un seul ovale lisse : les deux moitiés d'anneau se sont écartées en se brisant, il remplit tout l'espace entre elles
		constexpr int32 Around = 64;
		const FVector Heart(0, -0.3f, -0.42f);
		Out.PortalMouth = Centre + FVector(0, Heart.Y, -0.3);
		Out.PortalHalfTall = PortalR - 0.5f * PortalK;
		Out.PortalHalfWide = Out.PortalHalfTall + 0.6f;
		auto Rim = [&](int32 I)
		{
			const float A = Pi * 2.f * static_cast<float>(I) / static_cast<float>(Around);
			const float R = PortalR - 0.5f * PortalK;
			return Root.At(Heart + FVector(FMath::Cos(A) * (R + 0.6f), FMath::Sin(A) * R, 0));
		};
		for (int32 I = 0; I < Around; ++I)
		{
			const FVector Last = Rim(I + 1);
			K.Quad(Root.At(Heart), Rim(I), Last, Last, EMat::Void);
			K.Quad(Root.At(Heart), Last, Rim(I), Rim(I), EMat::Void);
		}
		// Par la brèche du haut, la nuit s'échappe : ses astres montent et rapetissent
		for (int32 I = 0; I < 26; ++I)
		{
			const float Up = Chance(I, 31);
			const float Size = 0.035f + 0.06f * (1.f - Up) * Chance(I, 32);
			const float Spread = 0.9f + 1.1f * Up;
			K.Box(Root, {Size, Size, 0.02f}, {(Chance(I, 33) + Chance(I, 34) - 1.f) * Spread + 0.5f * Up, PortalR * (0.86f + 0.75f * Up), -0.3f}, EMat::Cold, 0.f, 0.f, Pi * 0.25f);
		}
		for (int32 I = 0; I < 110; ++I)
		{
			// Semis inégal comme un vrai ciel : beaucoup de poussières, quelques astres, une traînée plus dense en travers
			const float F = Chance(I, 1);
			const bool bBand = I % 5 < 2;
			const float Along = (Chance(I, 2) * 2.f - 1.f) * Out.PortalRadius * 0.9f;
			const float Across = (Chance(I, 3) + Chance(I, 4) - 1.f) * 0.55f;
			const float A = Chance(I, 2) * Pi * 2.f;
			const float R = Out.PortalRadius * 0.92f * FMath::Sqrt(F);
			const FVector P = bBand ? FVector(Along * 0.8f - Across * 0.6f, Along * 0.6f + Across * 0.8f, 0) : FVector(FMath::Cos(A) * R * 1.12f, FMath::Sin(A) * R, 0);
			const float Size = I % 17 == 0 ? 0.13f : 0.022f + 0.04f * Chance(I, 5) * Chance(I, 6);
			K.Box(Root, {Size, Size, 0.02f}, P + FVector(0, -0.25f, -0.37f), EMat::Cold, 0.f, 0.f, Pi * 0.25f);
		}
		FBSMenuHubLight L;
		L.At = Centre + FVector(0, -PortalR * 0.4f, 2.f);
		L.R = 0.45f;
		L.G = 0.85f;
		L.B = 1.f;
		L.Energy = 1.4f;
		L.Range = 10.f;
		K.Lights.Add(L);
	}

	// ------------------------------------------------------------------------------- Allée centrale

	/** Filet de bronze incrusté, posé par barres : jeu entre les barres, quelques-unes tordues ou arrachées (il reste leur gorge noire). */
	void Filet(FKit& K, const FFrame& W, float X, float Wide)
	{
		float Z = -7.6f;
		for (int32 I = 0; Z < 5.75f; ++I)
		{
			const float Key = X * 3.7f + static_cast<float>(I);
			const float Len = FMath::Min(0.5f + 1.1f * Roll(Key), 5.8f - Z);
			const float Mid = Z + Len * 0.5f;
			K.Box(W, {Wide + 0.018f, 0.003f, Len}, {X, 0.0015f, Mid}, EMat::Void);
			if (Roll(Key * 1.9f + 3.f) > 0.34f)
			{
				const bool bBent = Roll(Key * 2.7f + 1.f) < 0.3f;
				K.Box(W, {Wide, 0.012f, Len - 0.014f - 0.05f * Roll(Key * 5.1f)}, {X + (bBent ? 0.012f : 0.f), 0.005f + (bBent ? 0.008f : 0.f), Mid}, EMat::Bronze,
					bBent ? 0.014f : 0.f, bBent ? 0.02f : 0.f);
			}
			Z += Len;
		}
	}

	/** Pavés déchaussés et éclats, de part et d'autre de l'allée et au pied des marches ; rien ne dépasse de 7 cm. */
	void Broken(FKit& K, const FFrame& W)
	{
		const FVector Spots[] = {{5.9f, 0, 4.6f}, {5.2f, 0, 1.6f}, {-5.7f, 0, 2.9f}, {-5.4f, 0, 6.4f}, {6.4f, 0, -2.9f}, {-5.6f, 0, -3.2f}, {3.5f, 0, -7.9f}, {-2.6f, 0, -8.1f}, {8.6f, 0, 6.2f}, {-8.4f, 0, 5.2f}};
		int32 S = 0;
		for (const FVector& C : Spots)
		{
			const float Base = static_cast<float>(++S) * 17.3f;
			for (int32 I = 0; I < 6; ++I)   // pavés sortis de leur lit
			{
				const float Key = Base + static_cast<float>(I), A = 2.f * Pi * Roll(Key), D = 0.2f + 0.65f * Roll(Key + 0.5f), Size = 0.16f + 0.14f * Roll(Key * 1.7f);
				K.Box(W, {Size * 1.3f, 0.09f, Size}, C + FVector(FMath::Cos(A) * D, -0.012f + 0.02f * Roll(Key * 2.3f), FMath::Sin(A) * D), I % 2 == 0 ? EMat::DallePale : EMat::Dalle,
					0.22f * (Roll(Key * 3.1f) - 0.5f), 2.f * Pi * Roll(Key * 4.3f), 0.22f * (Roll(Key * 5.9f) - 0.5f));
			}
			for (int32 I = 0; I < 22; ++I)   // éclats
			{
				const float Key = Base * 1.3f + static_cast<float>(I) * 1.1f, A = 2.f * Pi * Roll(Key), U = Roll(Key + 0.5f), D = 0.15f + 1.5f * U * U, Size = 0.025f + 0.06f * Roll(Key * 1.7f) * (1.f - 0.5f * U);
				K.Box(W, {Size * 1.5f, Size * 0.7f, Size}, C + FVector(FMath::Cos(A) * D, Size * 0.2f, FMath::Sin(A) * D), I % 3 == 0 ? EMat::DallePale : EMat::DalleSombre,
					0.9f * (Roll(Key * 3.1f) - 0.5f), 2.f * Pi * Roll(Key * 4.3f), 0.9f * (Roll(Key * 5.9f) - 0.5f));
			}
		}
	}

	/** Dalle : contour convexe (sens trigonométrique vu de dessus), dessus incliné, arête abattue, chant jusqu'au lit. */
	void Slab(FKit& K, const FFrame& W, const TArray<FVector2D>& Ring, float Top, const FVector2D& Lean, EMat M)
	{
		const int32 N = Ring.Num();
		FVector2D Mid(0, 0);
		for (const FVector2D& P : Ring) { Mid = Mid + P * (1.0 / static_cast<double>(N)); }
		auto At = [&](int32 I, float In, float Down)
		{
			const FVector2D P = Ring[I % N], D = P - Mid;
			const FVector2D Q = P - D * (In / FMath::Max(D.Size(), 0.05));
			return W.At(FVector(Q.X, FMath::Min(Top + (Q.X - Mid.X) * Lean.X + (Q.Y - Mid.Y) * Lean.Y, 0.012) - Down, Q.Y));
		};
		constexpr float In = 0.020f, Chamfer = 0.011f;
		for (int32 I = 0; I < N; ++I)
		{
			K.Quad(At(I, 0.f, Chamfer), At(I + 1, 0.f, Chamfer), At(I + 1, In, 0.f), At(I, In, 0.f), M);
			K.Quad(At(I, 0.f, 0.09f), At(I + 1, 0.f, 0.09f), At(I + 1, 0.f, Chamfer), At(I, 0.f, Chamfer), M);
		}
		for (int32 I = 1; I + 1 < N; I += 2)
		{
			K.Quad(At(0, In, 0.f), At(I, In, 0.f), At(I + 1, In, 0.f), At(FMath::Min(I + 2, N - 1), In, 0.f), M);
		}
	}

	/** Dalle entière, écornée ou éclatée selon Harm (0 à 1). X0..Z1 en mètres ; joint compris. */
	void Flag(FKit& K, const FFrame& W, float X0, float Z0, float X1, float Z1, float Key, float Harm)
	{
		const float G = 0.008f + 0.008f * Roll(Key * 1.3f), Tone = Roll(Key * 2.1f);
		const EMat M = Tone < 0.27f ? EMat::DallePale : (Tone < 0.72f ? EMat::Dalle : EMat::DalleSombre);
		auto Jit = [Key](int32 I) { return 0.016f * (Roll(Key * 3.3f + static_cast<float>(I)) - 0.5f); };
		// sens trigonométrique vu de dessus (x à droite, z vers le bas)
		TArray<FVector2D> C = {{X0 + G + Jit(0), Z1 - G + Jit(1)}, {X1 - G + Jit(2), Z1 - G + Jit(3)}, {X1 - G + Jit(4), Z0 + G + Jit(5)}, {X0 + G + Jit(6), Z0 + G + Jit(7)}};
		K.Seed = 0.01f + 11.9f * Roll(Key * 4.7f);
		const float Low = Roll(Key * 5.3f), Fate = Roll(Key * 6.1f);
		const float Top = -0.001f - 0.013f * Low * Low * Low;
		const FVector2D Lean(0.008f * (Roll(Key * 7.7f) - 0.5f), 0.008f * (Roll(Key * 8.3f) - 0.5f));
		if (Fate < Harm * 0.5f && X1 - X0 > 0.6f && Z1 - Z0 > 0.6f)
		{
			const EMat Torn = Tone < 0.5f ? EMat::Dalle : EMat::DalleSombre;   // jamais la pierre claire : brisée, elle attirait l'œil au sol
			// éclatée : quatre morceaux affaissés, parfois un de parti sur ses gravats
			const FVector2D Heart(X0 + (X1 - X0) * (0.34f + 0.32f * Roll(Key * 9.1f)), Z0 + (Z1 - Z0) * (0.34f + 0.32f * Roll(Key * 9.7f)));
			FVector2D Side[4];
			for (int32 I = 0; I < 4; ++I) { Side[I] = C[I] + (C[(I + 1) % 4] - C[I]) * (0.28f + 0.44f * Roll(Key * 10.3f + static_cast<float>(I))); }
			const int32 Gone = Roll(Key * 11.9f) < 0.55f ? static_cast<int32>(Roll(Key * 12.7f) * 3.99f) : -1;
			for (int32 I = 0; I < 4; ++I)
			{
				const TArray<FVector2D> Bit = {C[I], Side[I], Heart, Side[(I + 3) % 4]};
				const FVector2D Mid = (Bit[0] + Bit[1] + Bit[2] + Bit[3]) * 0.25;
				const float P = Key * 13.1f + static_cast<float>(I) * 3.7f;
				if (I == Gone)
				{
					for (int32 J = 0; J < 16; ++J)
					{
						const float Q = P + static_cast<float>(J) * 1.9f, Size = 0.03f + 0.07f * Roll(Q) * Roll(Q);
						const FVector2D Spot = Mid + (Bit[J % 4] - Mid) * (0.85f * Roll(Q * 1.7f));
						K.Box(W, {Size * 1.5f, Size * 0.8f, Size}, {Spot.X, -0.048f + Size * 0.3f, Spot.Y}, J % 4 == 0 ? EMat::DallePale : Torn, 0.8f * (Roll(Q * 2.3f) - 0.5f), 2.f * Pi * Roll(Q * 3.1f), 0.8f * (Roll(Q * 4.1f) - 0.5f));
					}
					continue;
				}
				TArray<FVector2D> Loose;
				for (const FVector2D& V : Bit) { Loose.Add(Mid + (V - Mid) * 0.982); }
				Slab(K, W, Loose, -0.003f - 0.022f * Roll(P), FVector2D(0.05f * (Roll(P * 1.3f) - 0.5f), 0.05f * (Roll(P * 1.7f) - 0.5f)), Torn);
			}
		}
		else if (Fate < Harm * 1.5f)
		{
			// écornée : un angle cassé, l'éclat est resté à côté
			const int32 I = static_cast<int32>(Roll(Key * 14.3f) * 3.99f);
			const FVector2D Old = C[I], To = C[(I + 1) % 4] - Old, From = C[(I + 3) % 4] - Old;
			const FVector2D A = Old + From * ((0.08f + 0.16f * Roll(Key * 15.1f)) / FMath::Max(From.Size(), 0.1)), B = Old + To * ((0.08f + 0.16f * Roll(Key * 15.7f)) / FMath::Max(To.Size(), 0.1));
			TArray<FVector2D> Cut;
			for (int32 J = 0; J < 4; ++J)
			{
				if (J == I) { Cut.Add(A); Cut.Add(B); }
				else { Cut.Add(C[J]); }
			}
			Slab(K, W, Cut, Top, Lean, M);
			for (int32 J = 0; J < 3; ++J)
			{
				const float Q = Key * 16.3f + static_cast<float>(J), Size = 0.03f + 0.05f * Roll(Q);
				const FVector2D Spot = Old + (To * Roll(Q * 1.9f) + From * Roll(Q * 2.7f)) * 0.07;
				K.Box(W, {Size * 1.5f, Size * 0.6f, Size}, {Spot.X, -0.040f + Size * 0.3f, Spot.Y}, EMat::DalleSombre, 0.5f * (Roll(Q * 2.3f) - 0.5f), 2.f * Pi * Roll(Q * 3.1f), 0.f);
			}
		}
		else
		{
			Slab(K, W, C, Top, Lean, M);
		}
		K.Seed = 0.f;
	}

	/** Dallage du parvis, pierre à pierre : grandes dalles saines dans l'allée, appareil plus petit et plus cassé sur les côtés. */
	void Paving(FKit& K, const FFrame& W)
	{
		const float North = -BSMenuHubLayout::HalfZ - 0.72f, South = SouthIn + 0.1f, East = SideIn + 0.1f;
		const FVector2D Wounds[] = {{5.9, 4.6}, {5.4, 1.6}, {-5.9, 2.9}, {-5.6, 6.6}, {6.6, -2.9}, {-5.8, -2.6}, {4.6, -8.6}, {-5.0, -9.2}, {8.8, 6.4}, {-8.6, 5.2}, {13.5, 1.5}, {-13.5, 9.0}};
		auto Harm = [&Wounds](float X, float Z)
		{
			float Out = 0.10f;
			for (const FVector2D& P : Wounds) { Out = FMath::Max(Out, 1.0f - 0.55f * static_cast<float>((FVector2D(X, Z) - P).Size())); }
			return Out;
		};
		// bandes en x : côté ouest, bordure des filets, allée, bordure, côté est
		const float Bands[][2] = {{-East, -3.24f}, {-3.24f, -2.80f}, {-2.80f, 2.80f}, {2.80f, 3.24f}, {3.24f, East}};
		for (int32 B = 0; B < 5; ++B)
		{
			const bool bAisle = B == 2, bEdge = B == 1 || B == 3;
			float Z = North;
			for (int32 Row = 0; Z < South - 0.05f; ++Row)
			{
				const float Key = static_cast<float>(B) * 311.f + static_cast<float>(Row) * 23.9f + 1.7f;
				float Deep = bAisle ? 1.15f + 0.45f * Roll(Key) : (bEdge ? 0.9f + 0.7f * Roll(Key) : 0.72f + 0.38f * Roll(Key));
				Deep = South - Z - Deep < 0.5f ? South - Z : Deep;
				float X = Bands[B][0];
				const float End = Bands[B][1];
				for (int32 N = 0; X < End - 0.02f; ++N)
				{
					const float Q = Key + static_cast<float>(N) * 3.1f;
					float Long = bEdge ? End - X : (bAisle ? 1.35f + 0.95f * Roll(Q * 1.1f) : 0.75f + 0.95f * Roll(Q * 1.1f));
					Long = End - X - Long < 0.55f ? End - X : Long;
					const float Hurt = bAisle ? 0.07f : (bEdge ? 0.05f : Harm(X + Long * 0.5f, Z + Deep * 0.5f));
					if (!bAisle && !bEdge && Long < 1.25f && Deep > 1.0f && Roll(Q * 1.9f) < 0.5f)   // deux petites l'une derrière l'autre
					{
						Flag(K, W, X, Z, X + Long, Z + Deep * 0.5f, Q * 1.37f, Hurt);
						Flag(K, W, X, Z + Deep * 0.5f, X + Long, Z + Deep, Q * 1.71f, Hurt);
					}
					else
					{
						Flag(K, W, X, Z, X + Long, Z + Deep, Q * 1.37f, Hurt);
					}
					X += Long;
				}
				Z += Deep;
			}
		}
		// pied des murs et des marches : gravats tombés, en tas inégaux, trois tailles
		for (int32 I = 0; I < 34; ++I)
		{
			const float Key = 901.f + static_cast<float>(I) * 5.3f, Big = Roll(Key), T = Roll(Key * 1.9f) - 0.5f;
			const int32 Wall = I % 4;
			if (Wall == 3 && FMath::Abs(T) * 2.f * SideIn < 5.9f) { continue; }   // rien devant les marches
			for (int32 J = 0; J < 8 + static_cast<int32>(26.f * Big); ++J)
			{
				const float Q = Key * 1.3f + static_cast<float>(J) * 2.3f, U = Roll(Q), Out = 0.06f + (0.35f + 0.5f * Big) * U * U, Along = (0.5f + 0.8f * Big) * (Roll(Q * 1.7f) + Roll(Q * 2.9f) - 1.f);
				const float Pick = Roll(Q * 3.7f), Size = Pick < 0.65f ? 0.02f + 0.02f * U : (Pick < 0.93f ? 0.05f + 0.03f * U : 0.09f + 0.03f * U);
				const FVector P = Wall == 0 ? FVector(-SideIn + Out, 0, T * 18.f + Along) : Wall == 1 ? FVector(SideIn - Out, 0, T * 18.f + Along) : Wall == 2 ? FVector(T * 2.f * SideIn + Along, 0, SouthIn - Out)
					: FVector(T * 2.f * SideIn + Along, 0, North + Out);
				K.Seed = 0.01f + 11.9f * Pick;
				K.Box(W, {Size * 1.5f, Size * 0.75f, Size}, P + FVector(0, Size * 0.22f, 0), J % 3 == 0 ? EMat::DallePale : EMat::DalleSombre, 0.9f * (Roll(Q * 4.3f) - 0.5f), 2.f * Pi * Roll(Q * 5.1f), 0.9f * (Roll(Q * 6.7f) - 0.5f));
			}
		}
		K.Seed = 0.f;
	}

	void Avenue(FKit& K, const FFrame& W)
	{
		// Trois paires de vasques et deux filets de bronze : du départ, l'œil suit l'allée jusqu'à la Porte
		for (const float S : {-1.f, 1.f})
		{
			Filet(K, W, S * 2.9f, 0.09f);
			Filet(K, W, S * 3.12f, 0.05f);
			for (const float Z : {-5.2f, -0.6f, 4.f})
			{
				const FVector Foot(S * 4.f, 0, Z);
				K.Block(Foot + FVector(0, 0.6f, 0), {0.8f, 1.2f, 0.8f});
				K.Prop(TEXT("hub_vasque"), W, Foot, S * 90.f + Z * 7.f, [&](FKit& Q)
					{
						Q.Box(W, {0.8f, 0.16f, 0.8f}, Foot + FVector(0, 0.08f, 0), EMat::Mid);
						Q.Cone(W, Foot + FVector(0, 0.16f, 0), 0.3f, 0.2f, 0.52f, 32, EMat::Pale);
						Q.Cone(W, Foot + FVector(0, 0.68f, 0), 0.2f, 0.27f, 0.12f, 32, EMat::Pale);
						Q.Cone(W, Foot + FVector(0, 0.8f, 0), 0.16f, 0.46f, 0.26f, 32, EMat::Bronze);
						Q.Cone(W, Foot + FVector(0, 1.06f, 0), 0.49f, 0.49f, 0.05f, 32, EMat::Bronze);
						Q.Cone(W, Foot + FVector(0, 1.1f, 0), 0.4f, 0.3f, 0.06f, 32, EMat::Iron);
					});
				K.Fires.Add({Foot + FVector(0, 1.11f, 0), 0.3f, 0.72f});
			}
			// Deux lumières pour six vasques : une par côté, entre les deux premières
			K.Warm({S * 3.8f, 2.1f, 1.7f}, 6.f, 8.f);
		}
	}

	// ------------------------------------------------------------------------------- Coin d'entraînement

	void Training(FKit& K, const FFrame& W)
	{
		// Natte de paille bordée de bronze sous le mannequin : l'onde rouge de l'exercice s'y lit, sur un tapis rouge elle se perdait
		K.Box(W, {5.2f, 0.03f, 6.4f}, {-10.4f, 0.015f, -5.6f}, EMat::Straw);
		for (const float S : {-1.f, 1.f})
		{
			K.Box(W, {0.06f, 0.012f, 6.f}, {-10.4f + S * 2.4f, 0.034f, -5.6f}, EMat::Bronze);
			K.Box(W, {4.86f, 0.012f, 0.06f}, {-10.4f, 0.034f, -5.6f + S * 3.f}, EMat::Bronze);
		}
		for (int32 I = 0; I < 150; ++I)   // brins échappés : la natte s'effiloche sur la pierre
		{
			const float Key = static_cast<float>(I) * 1.37f, T = Roll(Key) - 0.5f, Out = 0.10f * Roll(Key * 1.9f) * (I % 6 == 0 ? 6.f : 1.f);
			const bool bSide = I % 2 == 0;
			const float Sg = I % 4 < 2 ? 1.f : -1.f;
			const FVector At = bSide ? FVector(-10.4f + Sg * (2.6f + Out), 0.008f, -5.6f + T * 6.4f) : FVector(-10.4f + T * 5.2f, 0.008f, -5.6f + Sg * (3.2f + Out));
			K.Box(W, {0.012f, 0.007f, 0.14f + 0.2f * Roll(Key * 2.9f)}, At, EMat::Straw, 0.f, (bSide ? Pi * 0.5f : 0.f) + 1.5f * (Roll(Key * 4.1f) - 0.5f));
		}
		K.Cloth(W, {-16.4f, 3.9f, -6.4f}, 8, 5, EMat::Cloth, [](float U, float V)
			{ return FVector(V * 4.2f, -V * 1.1f - FMath::Sin(U * Pi * 2.f) * FMath::Sin(U * Pi * 2.f) * 0.12f - FMath::Sin(V * Pi) * 0.25f, (0.5f - U) * 7.8f); });
		// Lambrequin en pointes sur le bord avant
		K.Cloth(W, {-12.2f, 2.8f, -6.4f}, 24, 1, EMat::Cloth, [](float U, float V)
			{ return FVector(0.02f, -V * (0.24f + 0.2f * FMath::Abs(FMath::Sin(U * Pi * 6.f))), (0.5f - U) * 7.8f); });
		for (const float Z : {-10.f, -6.4f, -2.8f})
		{
			K.Cone(W, {-12.2f, 0, Z}, 0.09f, 0.07f, 2.85f, 16, EMat::Wood);
			K.Block({-12.2f, 1.425f, Z}, {0.22f, 2.85f, 0.22f});
		}
		K.Box(W, {0.12f, 0.12f, 7.6f}, {-12.2f, 2.8f, -6.4f}, EMat::Wood);
		for (const float Z : {-9.f, -7.4f})
		{
			const FVector P(-14.f, 0, Z);
			K.Block(P + FVector(0, 1.f, 0), {0.6f, 2.f, 0.6f});
			K.Prop(TEXT("hub_quintaine"), W, P, 90.f + (Z > -8.f ? 9.f : -6.f), [&W, &P](FKit& Q)
				{
					Q.Box(W, {0.7f, 0.12f, 0.7f}, P + FVector(0, 0.06f, 0), EMat::Wood);
					Q.Box(W, {0.12f, 1.5f, 0.12f}, P + FVector(0, 0.8f, 0), EMat::Wood);
					Q.Box(W, {0.12f, 0.12f, 1.2f}, P + FVector(0, 1.35f, 0), EMat::Wood);
					Q.Cone(W, P + FVector(0, 0.92f, 0), 0.2f, 0.27f, 0.66f, 8, EMat::Straw);
					Q.Cone(W, P + FVector(0, 1.62f, 0), 0.16f, 0.17f, 0.36f, 8, EMat::Straw);
					Q.Cone(W, P + FVector(0, 1.08f, 0), 0.235f, 0.245f, 0.06f, 8, EMat::Iron);
				});
		}
		const FVector Targets[] = {FVector(-14.2f, 0, -3.6f), FVector(-13.4f, 0, -1.9f)};
		for (const FVector& P : Targets)
		{
			K.Block(P + FVector(-0.2f, 0.9f, 0), {0.9f, 1.8f, 1.1f});
			K.Prop(TEXT("hub_cible"), W, P, 90.f, [&W, &P](FKit& Q)
				{
					for (const float Dz : {-0.35f, 0.35f})
					{
						Q.Box(W, {0.08f, 1.7f, 0.08f}, P + FVector(-0.15f, 0.8f, Dz), EMat::Wood, 0.f, 0.f, -0.18f);
					}
					Q.Box(W, {0.08f, 1.6f, 0.08f}, P + FVector(-0.55f, 0.75f, 0), EMat::Wood, 0.f, 0.f, 0.35f);
					const float Radii[] = {0.55f, 0.42f, 0.3f, 0.14f};
					for (int32 I = 0; I < 4; ++I)
					{
						Q.Disc(W, P + FVector(-0.05f, 1.15f, 0), Radii[I], 0.12f + 0.01f * static_cast<float>(I), 16, I % 2 == 0 ? EMat::Straw : EMat::Iron, 0.f, Pi * 0.5f - 0.18f);
					}
				});
		}
		// Râtelier d'armes
		const FVector Rack(-14.7f, 0, -5.2f);
		K.Block(Rack + FVector(0, 1.f, 0), {0.6f, 2.f, 2.3f});
		K.Prop(TEXT("hub_lances"), W, Rack, 90.f, [&](FKit& Q)
		{
			Q.Box(W, {0.5f, 0.1f, 2.2f}, Rack + FVector(0, 0.3f, 0), EMat::Wood);
			Q.Box(W, {0.5f, 0.1f, 2.2f}, Rack + FVector(0, 1.5f, 0), EMat::Wood);
			for (const float Dz : {-1.f, 1.f})
			{
				Q.Box(W, {0.12f, 1.7f, 0.12f}, Rack + FVector(0, 0.85f, Dz), EMat::Wood);
			}
			for (int32 I = 0; I < 5; ++I)
			{
				const float Z = -0.8f + static_cast<float>(I) * 0.4f;
				Q.Box(W, {0.05f, 2.4f, 0.05f}, Rack + FVector(0.15f, 1.2f, Z), EMat::Wood, 0.f, 0.f, 0.12f);
				Q.Cone(W, Rack + FVector(0, 2.38f, Z), 0.06f, 0.f, I % 2 == 0 ? 0.3f : 0.5f, 4, EMat::Iron);
			}
		});
		// Lutrin du guide de combat : pupitre incliné, livre ouvert, bougie
		const FVector Desk(-13.3f, 0, -8.3f);
		K.Block(Desk + FVector(0, 0.6f, 0), {0.8f, 1.2f, 0.8f});
		K.Prop(TEXT("hub_lutrin"), W, Desk, 90.f, [&](FKit& Q)
		{
			Q.Box(W, {0.6f, 0.1f, 0.6f}, Desk + FVector(0, 0.05f, 0), EMat::Wood);
			Q.Box(W, {0.14f, 1.1f, 0.14f}, Desk + FVector(0, 0.6f, 0), EMat::Wood);
			Q.Box(W, {0.6f, 0.06f, 0.8f}, Desk + FVector(0.05f, 1.18f, 0), EMat::Wood, 0.f, 0.f, -0.35f);
			for (const float Dz : {-0.18f, 0.18f})
			{
				Q.Box(W, {0.42f, 0.02f, 0.34f}, Desk + FVector(0.06f, 1.23f, Dz), EMat::Straw, Dz > 0.f ? 0.08f : -0.08f, 0.f, -0.35f);
			}
			// Tablette du bougeoir, à plat au bout du pupitre
			Q.Box(W, {0.24f, 0.03f, 0.24f}, Desk + FVector(-0.14f, 1.2f, 0.48f), EMat::Wood);
		});
		const FVector Reading = Desk + FVector(-0.14f, 1.215f, 0.48f);
		K.Prop(TEXT("hub_bougie"), W, Reading, 20.f, [&](FKit& Q) { Q.Cone(W, Reading, 0.035f, 0.035f, 0.23f, 6, EMat::Straw); });
		K.Wicks.Add(Reading + FVector(0, 0.24f, 0));
		// Les deux lanternes de l'auvent pendent à une potence, dégagées de leur poteau, côté natte
		for (const float Z : {-10.f, -2.8f})
		{
			K.Box(W, {0.5f, 0.05f, 0.05f}, {-11.93f, 2.46f, Z}, EMat::Iron);
			K.Box(W, {0.44f, 0.035f, 0.035f}, {-12.f, 2.31f, Z}, EMat::Iron, 0.f, 0.f, 0.72f);
			K.Box(W, {0.03f, 0.42f, 0.1f}, {-12.12f, 2.33f, Z}, EMat::Iron);
			K.Cone(W, {-11.70f, 2.482f, Z}, 0.022f, 0.006f, 0.05f, 10, EMat::Iron);
			K.Lantern(W, {-11.76f, 2.44f, Z}, Z > -5.f);
		}
	}

	// --------------------------------------------------------------------------------- Meubles des stations

	void Furniture(FKit& K, const FFrame& W)
	{
		// Vestiaire : armoire à deux battants et support d'armure
		const FVector A(-14.1f, 0, 3.f);
		K.Block(A + FVector(0, 1.4f, 0), {1.f, 2.8f, 2.f});
		K.Prop(TEXT("hub_armoire"), W, A, 90.f, [&](FKit& Q)
		{
			Q.Box(W, {1.f, 2.7f, 1.9f}, A + FVector(0, 1.35f, 0), EMat::Wood);
			Q.Box(W, {1.15f, 0.18f, 2.1f}, A + FVector(0, 2.78f, 0), EMat::Wood);
			Q.Box(W, {1.1f, 0.16f, 2.02f}, A + FVector(0, 0.08f, 0), EMat::Wood);
			// Corniche de bronze et fleurons d'angle, comme les pinacles de la galerie
			Q.Box(W, {1.18f, 0.04f, 2.13f}, A + FVector(0, 2.68f, 0), EMat::Bronze);
			for (const float S : {-1.f, 1.f})
			{
				Q.Cone(W, A + FVector(0.46f, 2.87f, S * 0.93f), 0.09f, 0.05f, 0.12f, 8, EMat::Wood);
				Q.Cone(W, A + FVector(0.46f, 2.99f, S * 0.93f), 0.075f, 0.f, 0.24f, 8, EMat::Bronze);
			}
			for (const float S : {-1.f, 1.f})
			{
				const float Dz = S * 0.47f;
				Q.Box(W, {0.05f, 2.3f, 0.86f}, A + FVector(0.52f, 1.4f, Dz), EMat::Wood);
				Q.Box(W, {0.04f, 0.9f, 0.58f}, A + FVector(0.55f, 1.95f, Dz), EMat::Wood);
				Q.Box(W, {0.04f, 0.9f, 0.58f}, A + FVector(0.55f, 0.85f, Dz), EMat::Wood);
				for (const float Y : {0.6f, 2.1f})
				{
					Q.Box(W, {0.06f, 0.08f, 0.18f}, A + FVector(0.56f, Y, Dz + S * 0.36f), EMat::Iron);
				}
				Q.Box(W, {0.05f, 0.24f, 0.04f}, A + FVector(0.57f, 1.4f, S * 0.1f), EMat::Bronze);
				// Panneaux en retrait bordés de bronze, pentures de fer sur toute la largeur du battant
				for (const float Y : {0.85f, 1.95f})
				{
					Q.Box(W, {0.02f, 0.78f, 0.46f}, A + FVector(0.572f, Y, Dz), EMat::Iron);
					for (const float Side : {-1.f, 1.f})
					{
						Q.Box(W, {0.03f, 0.82f, 0.025f}, A + FVector(0.58f, Y, Dz + Side * 0.235f), EMat::Bronze);
						Q.Box(W, {0.03f, 0.025f, 0.495f}, A + FVector(0.58f, Y + Side * 0.4f, Dz), EMat::Bronze);
					}
					Q.Box(W, {0.02f, 0.2f, 0.2f}, A + FVector(0.578f, Y, Dz), EMat::Bronze, Pi * 0.25f);
				}
				Q.Box(W, {0.03f, 0.05f, 0.8f}, A + FVector(0.575f, 1.4f, Dz + S * 0.04f), EMat::Iron);
			}
		});
		const FVector Stand = A + FVector(0.9f, 0, 1.9f);
		K.Block(Stand + FVector(0, 0.9f, 0), {0.6f, 1.8f, 0.6f});
		K.Prop(TEXT("hub_armure"), W, Stand, 90.f, [&](FKit& Q)
			{
				Q.Box(W, {0.6f, 0.1f, 0.6f}, Stand + FVector(0, 0.05f, 0), EMat::Wood);
				Q.Box(W, {0.1f, 1.f, 0.1f}, Stand + FVector(0, 0.55f, 0), EMat::Wood);
				// Harnois de fer liseré de bronze, tourné vers le parvis : braconnière, plastron à arête, gorgerin, épaulières, heaume à cimier
				Q.Turned(W, Stand, {{0.33, 0.62}, {0.335, 0.66}, {0.29, 0.76}, {0.235, 0.88}}, 0.78f, 0.f, EMat::Iron);
				Q.Turned(W, Stand, {{0.345, 0.61}, {0.35, 0.625}, {0.345, 0.65}, {0.33, 0.66}}, 0.78f, 0.f, EMat::Bronze);
				Q.Turned(W, Stand, {{0.31, 0.74}, {0.315, 0.755}, {0.295, 0.78}}, 0.8f, 0.f, EMat::Bronze);
				Q.Turned(W, Stand, {{0.225, 0.87}, {0.245, 0.9}, {0.285, 1.0}, {0.32, 1.1}, {0.33, 1.2}, {0.315, 1.29}, {0.27, 1.37}, {0.2, 1.43}, {0.14, 1.46}}, 0.72f, 0.2f, EMat::Iron);
				Q.Turned(W, Stand, {{0.235, 0.86}, {0.25, 0.875}, {0.255, 0.905}, {0.24, 0.92}}, 0.78f, 0.1f, EMat::Bronze);
				Q.Turned(W, Stand, {{0.17, 1.42}, {0.16, 1.45}, {0.135, 1.49}, {0.14, 1.55}}, 0.9f, 0.f, EMat::Bronze);
				for (const float S : {-1.f, 1.f})
				{
					const FFrame Arm = W.Child(Stand + FVector(0, 1.3f, S * 0.33f), S * 0.32f);
					for (int32 I = 2; I >= 0; --I)
					{
						const double F = static_cast<double>(I);
						const double R = 0.165 - 0.018 * F;
						const double Y = -0.08 * F;
						Q.Turned(Arm, {0, 0, 0}, {{R, Y - 0.06}, {R * 0.98, Y - 0.01}, {R * 0.86, Y + 0.05}, {R * 0.6, Y + 0.095}, {R * 0.28, Y + 0.118}, {0.0, Y + 0.122}}, 0.95f, 0.f, EMat::Iron);
						Q.Turned(Arm, {0, 0, 0}, {{R * 1.02, Y - 0.07}, {R * 1.05, Y - 0.055}, {R * 1.0, Y - 0.035}}, 0.95f, 0.f, EMat::Bronze);
					}
					Q.Turned(W, Stand + FVector(0.02f, 0, S * 0.43f), {{0.045, 0.6}, {0.075, 0.66}, {0.07, 0.8}, {0.06, 0.9}, {0.075, 0.95}, {0.085, 1.1}}, 1.f, 0.f, EMat::Iron);
					Q.Turned(W, Stand + FVector(0.02f, 0, S * 0.43f), {{0.072, 0.86}, {0.09, 0.9}, {0.09, 0.93}, {0.074, 0.97}}, 1.f, 0.3f, EMat::Bronze);
				}
				Q.Turned(W, Stand, {{0.125, 1.53}, {0.14, 1.58}, {0.15, 1.67}, {0.15, 1.75}, {0.135, 1.82}, {0.1, 1.88}, {0.05, 1.915}, {0.0, 1.92}}, 1.1f, 0.12f, EMat::Iron);
				Q.Turned(W, Stand, {{0.153, 1.735}, {0.16, 1.745}, {0.16, 1.765}, {0.15, 1.775}}, 1.1f, 0.12f, EMat::Bronze);
				// Fente des yeux et nasal
				Q.Box(W, {0.03f, 0.022f, 0.19f}, Stand + FVector(0.165f, 1.7f, 0), EMat::Void);
				Q.Box(W, {0.03f, 0.2f, 0.028f}, Stand + FVector(0.18f, 1.65f, 0), EMat::Bronze);
				for (int32 I = 0; I < 5; ++I)
				{
					const float F = static_cast<float>(I);
					Q.Box(W, {0.14f, 0.26f - 0.03f * F, 0.035f}, Stand + FVector(0.1f - 0.1f * F, 1.94f - 0.035f * F * F, 0), EMat::Cloth, 0.f, 0.f, 0.22f * F);
				}
			});
		// Rondache appuyée contre l'armoire
		const FVector Shield = A + FVector(0.76f, 0.6f, -0.62f);
		K.Prop(TEXT("hub_bouclier"), W, Shield, 90.f, [&](FKit& Q)
			{
				Q.Disc(W, Shield, 0.56f, 0.06f, 20, EMat::Wood, 0.f, -Pi * 0.5f + 0.2f);
				Q.Disc(W, Shield + FVector(0.05f, 0.01f, 0), 0.17f, 0.1f, 12, EMat::Bronze, 0.f, -Pi * 0.5f + 0.2f);
				Q.Disc(W, Shield + FVector(-0.02f, 0, 0), 0.61f, 0.04f, 20, EMat::Iron, 0.f, -Pi * 0.5f + 0.2f);
			}, 11.f);
		K.Block(Shield, {0.4f, 1.2f, 1.1f});
		// Une lanterne éclaire l'armoire : sans elle la station disparaît dans la galerie
		K.LanternPost(W, A + FVector(0.7f, 0, -1.7f), 90.f);
		K.Warm(A + FVector(2.4f, 2.6f, 1.6f), 4.5f, 9.f, true);
		K.Moon(A + FVector(5.f, 5.2f, -1.5f), 6.f, 20.f);

		// Stèle des records : ardoise gravée de lignes de bronze
		const FVector R(14.1f, 0, 3.f);
		K.Block(R + FVector(0, 1.5f, 0), {0.9f, 3.f, 2.4f});
		K.Prop(TEXT("hub_stele"), W, R, -90.f, [&](FKit& Q)
			{
				Q.Box(W, {0.9f, 0.4f, 2.4f}, R + FVector(0, 0.2f, 0), EMat::Mid);
				Q.Box(W, {0.45f, 2.6f, 2.f}, R + FVector(0, 1.7f, 0), EMat::Pale);
				Q.Box(W, {0.06f, 2.1f, 1.6f}, R + FVector(-0.24f, 1.7f, 0), EMat::Iron);
				// Astre à huit branches, puis les noms : un rang puis sa ligne, la première plus haute que les autres
				for (int32 I = 0; I < 4; ++I)
				{
					const float Turn = Pi * 0.25f * static_cast<float>(I);
					const float Ray = I % 2 == 0 ? 0.62f : 0.4f;
					Q.Box(W, {0.03f, Ray, 0.055f}, R + FVector(-0.285f, 2.36f, 0), EMat::Bronze, Turn);
				}
				Q.Disc(W, R + FVector(-0.29f, 2.36f, 0), 0.12f, 0.06f, 12, EMat::Cold, 0.f, Pi * 0.5f);
				for (int32 I = 0; I < 6; ++I)
				{
					const float F = static_cast<float>(I);
					const float High = I == 0 ? 0.11f : 0.06f;
					const float Y = 1.86f - F * 0.2f;
					const float Long = I == 0 ? 0.98f : 0.86f - 0.14f * static_cast<float>((I * 2) % 3);
					Q.Box(W, {0.025f, High, High}, R + FVector(-0.28f, Y, -0.62f), EMat::Bronze, Pi * 0.25f);
					Q.Box(W, {0.02f, High * 0.6f, Long}, R + FVector(-0.28f, Y, -0.48f + Long * 0.5f), EMat::Bronze);
				}
				for (const float S : {-1.f, 1.f})
				{
					Q.Cone(W, R + FVector(-0.24f, 0.4f, S * 0.92f), 0.1f, 0.08f, 2.5f, 8, EMat::Pale);
					Q.Cone(W, R + FVector(-0.24f, 2.9f, S * 0.92f), 0.08f, 0.14f, 0.14f, 8, EMat::Bronze);
					Q.Cone(W, R + FVector(-0.24f, 0.4f, S * 0.92f), 0.15f, 0.1f, 0.12f, 8, EMat::Bronze);
				}
				Q.Pinnacle(W, R + FVector(0, 3.f, 0), 0.6f, 1.f);
			});
		const FFrame East = W.Child(R, 0.f, Pi * 0.5f, 0.f);
		for (const float S : {-1.f, 1.f})
		{
			const FVector Foot(S * 1.75f, 0, 0.1f);
			K.Candelabra(East, Foot, S > 0.f);
			K.Block(East.At(Foot + FVector(0, 1.f, 0)), {0.45f, 2.f, 0.45f});
		}
		// La stèle se lit de loin : une flamme la prend de face, l'autre côté de l'établi sort de la nuit
		K.Warm(R + FVector(-2.2f, 2.9f, 0), 6.f, 11.f);
		K.Moon(R + FVector(-5.f, 5.2f, 2.f), 6.f, 20.f);

		// Établi : enclume, marteau, coffret, meule
		const FVector B(13.9f, 0, -6.f);
		K.Block(B + FVector(0, 0.5f, 0), {1.2f, 1.f, 2.6f});
		K.Block(B + FVector(0.3f, 0.6f, -2.f), {0.7f, 1.2f, 0.5f});
		K.Prop(TEXT("hub_etabli"), W, B, -90.f, [&](FKit& Q)
			{
				Q.Box(W, {1.1f, 0.12f, 2.5f}, B + FVector(0, 0.95f, 0), EMat::Wood);
				for (int32 I = 0; I < 4; ++I)
				{
					Q.Box(W, {0.1f, 0.9f, 0.1f}, B + FVector(I % 2 == 0 ? -0.45f : 0.45f, 0.45f, I < 2 ? -1.1f : 1.1f), EMat::Wood);
				}
				Q.Box(W, {0.9f, 0.08f, 2.3f}, B + FVector(0, 0.25f, 0), EMat::Wood);
				Q.Box(W, {0.05f, 0.05f, 0.5f}, B + FVector(-0.2f, 1.04f, 0.3f), EMat::Wood, 0.f, 0.4f, 0.f);
				Q.Box(W, {0.12f, 0.1f, 0.2f}, B + FVector(-0.1f, 1.06f, 0.53f), EMat::Iron);
				Q.Box(W, {0.5f, 0.3f, 0.45f}, B + FVector(0.1f, 1.16f, 0.8f), EMat::Wood);
				Q.Box(W, {0.52f, 0.04f, 0.47f}, B + FVector(0.1f, 1.24f, 0.8f), EMat::Iron);
				Q.Disc(W, B + FVector(0.3f, 0.75f, -2.f), 0.42f, 0.14f, 16, EMat::Mid, Pi * 0.5f);
				Q.Box(W, {0.6f, 0.5f, 0.3f}, B + FVector(0.3f, 0.25f, -2.f), EMat::Wood);
			});
		const FVector Taper = B + FVector(-0.33f, 1.012f, 1.08f);
		K.Prop(TEXT("hub_bougie"), W, Taper, -60.f, [&](FKit& Q) { Q.Cone(W, Taper, 0.035f, 0.035f, 0.23f, 6, EMat::Straw); });
		K.Wicks.Add(Taper + FVector(0, 0.24f, 0));
		// Enclume sur son billot, devant l'établi : la silhouette qui dit « forge » de loin. La barre posée dessus sort du feu
		const FVector Anvil = B + FVector(-1.15f, 0, 1.75f);
		K.Block(Anvil + FVector(0, 0.55f, 0), {0.7f, 1.1f, 1.1f});
		K.Prop(TEXT("hub_enclume"), W, Anvil, -68.f, [&](FKit& Q)
			{
				Q.Cone(W, Anvil, 0.36f, 0.31f, 0.58f, 12, EMat::Wood);
				Q.Cone(W, Anvil + FVector(0, 0.14f, 0), 0.36f, 0.35f, 0.07f, 12, EMat::Iron);
				Q.Cone(W, Anvil + FVector(0, 0.58f, 0), 0.27f, 0.15f, 0.16f, 4, EMat::Iron, Pi * 0.25f);
				Q.Cone(W, Anvil + FVector(0, 0.74f, 0), 0.15f, 0.25f, 0.1f, 4, EMat::Iron, Pi * 0.25f);
				Q.Box(W, {0.3f, 0.17f, 0.66f}, Anvil + FVector(0, 0.92f, 0), EMat::Iron);
				Q.Cone(W.Child(Anvil + FVector(0, 0.94f, 0.33f), Pi * 0.5f), {0, 0, 0}, 0.1f, 0.f, 0.42f, 10, EMat::Iron);
				Q.Box(W, {0.07f, 0.03f, 0.62f}, Anvil + FVector(0.02f, 1.02f, -0.12f), EMat::Flame, 0.f, 0.35f);
			});
		// Râtelier de lames au mur
		const FVector Rack = B + FVector(0.78f, 0, 0);
		K.Prop(TEXT("hub_ratelier"), W, Rack, -90.f, [&](FKit& Q)
			{
				for (const float S : {-1.f, 1.f})
				{
					Q.Box(W, {0.1f, 2.5f, 0.1f}, Rack + FVector(0, 1.25f, S * 1.25f), EMat::Wood);
				}
				// Fond de planches : le fer sombre des lames s'y découpe
				Q.Box(W, {0.05f, 1.2f, 2.4f}, Rack + FVector(0.05f, 1.72f, 0), EMat::Wood);
				Q.Box(W, {0.12f, 0.12f, 2.7f}, Rack + FVector(0, 2.35f, 0), EMat::Wood);
				Q.Box(W, {0.12f, 0.1f, 2.6f}, Rack + FVector(0, 1.5f, 0), EMat::Wood);
				for (int32 I = 0; I < 5; ++I)
				{
					const float Dz = -0.96f + 0.48f * static_cast<float>(I);
					const float Long = I % 2 == 0 ? 0.92f : 0.74f;
					Q.Box(W, {0.03f, Long, 0.1f + 0.03f * static_cast<float>(I % 3)}, Rack + FVector(-0.1f, 2.1f - Long * 0.5f, Dz), I == 2 ? EMat::Bronze : EMat::Iron);
					Q.Box(W, {0.07f, 0.05f, 0.3f}, Rack + FVector(-0.1f, 2.12f, Dz), EMat::Bronze);
					Q.Box(W, {0.05f, 0.2f, 0.05f}, Rack + FVector(-0.1f, 2.24f, Dz), EMat::Wood);
				}
			});
		K.LanternPost(W, B + FVector(0.6f, 0, 1.9f), -90.f);
		K.Warm(B + FVector(-1.f, 2.6f, -1.2f), 3.5f, 10.f, true);
		K.Moon(B + FVector(-5.f, 5.2f, -1.5f), 6.f, 20.f);
		// Foyer de forge adossé au mur de la terrasse : il remplit l'angle et nomme l'établi de loin
		const FVector H(10.9f, 0, -9.15f);
		K.Block(H + FVector(0, 1.6f, 0), {2.5f, 3.2f, 1.5f});
		K.Box(W, {2.4f, 0.86f, 1.4f}, H + FVector(0, 0.43f, 0), EMat::Dark);
		K.Box(W, {2.56f, 0.14f, 1.52f}, H + FVector(0, 0.9f, 0.02f), EMat::Pale);
		K.Box(W, {2.4f, 1.1f, 0.22f}, H + FVector(0, 1.5f, -0.6f), EMat::Dark);
		for (const float S : {-1.f, 1.f})
		{
			K.Box(W, {0.3f, 1.12f, 1.f}, H + FVector(S * 1.03f, 1.52f, -0.15f), EMat::Pale);
		}
		K.Box(W, {2.6f, 0.2f, 1.5f}, H + FVector(0, 2.16f, 0), EMat::Iron);
		K.Cone(W, H + FVector(0, 2.26f, -0.05f), 1.45f, 0.55f, 1.15f, 4, EMat::Dark, Pi * 0.25f);
		K.Cone(W, H + FVector(0, 3.4f, -0.05f), 0.55f, 0.5f, 1.7f, 4, EMat::Pale, Pi * 0.25f);
		K.Box(W, {1.02f, 0.14f, 1.02f}, H + FVector(0, 5.1f, -0.05f), EMat::Mid);
		const FVector Grate = H + FVector(0, 0.97f, 0.06f);
		K.Prop(TEXT("hub_foyer"), W, Grate, 0.f, [&](FKit& Q) { Q.Box(W, {1.5f, 0.1f, 0.9f}, Grate + FVector(0, 0.05f, 0), EMat::Iron); });
		// Pointe de la flamme à 1 m du lit au plus : elle meurt sous le linteau de la hotte, jamais tranchée par lui
		K.Fires.Add({Grate + FVector(0, 0.1f, -0.02f), 0.42f, 0.58f, 0.55f});
		K.Warm(H + FVector(0, 1.7f, 1.3f), 4.5f, 8.f);
		// Bac de trempe cerclé, charbon et lingots : l'outillage du forgeron au pied du feu
		const FVector Tub = H + FVector(-1.95f, 0, 0.35f);
		K.Block(Tub + FVector(0, 0.4f, 0), {0.9f, 0.8f, 0.9f});
		K.Prop(TEXT("hub_trempe"), W, Tub, 0.f, [&](FKit& Q)
			{
				Q.Cone(W, Tub, 0.36f, 0.44f, 0.72f, 12, EMat::Wood);
				for (const float Y : {0.12f, 0.52f})
				{
					Q.Cone(W, Tub + FVector(0, Y, 0), 0.39f + 0.1f * Y, 0.4f + 0.1f * Y, 0.06f, 12, EMat::Iron);
				}
				Q.Cone(W, Tub + FVector(0, 0.66f, 0), 0.4f, 0.4f, 0.08f, 12, EMat::Slate);
				Q.Box(W, {0.05f, 1.1f, 0.05f}, Tub + FVector(0.18f, 0.9f, 0.05f), EMat::Iron, 0.f, 0.f, 0.3f);
			});
		const FVector Coal = H + FVector(1.75f, 0, 0.3f);
		K.Block(Coal + FVector(0, 0.3f, 0), {0.9f, 0.6f, 0.9f});
		K.Prop(TEXT("hub_charbon"), W, Coal, 0.f, [&](FKit& Q)
			{
				for (int32 I = 0; I < 14; ++I)
				{
					const float Rank = Chance(I, 7);
					const float Turn = 2.4f * static_cast<float>(I);
					const float Far = 0.36f * FMath::Sqrt(Rank);
					const float Lump = 0.16f + 0.12f * Chance(I, 8);
					Q.Box(W, {Lump, Lump, Lump}, Coal + FVector(FMath::Cos(Turn) * Far, 0.34f - 0.7f * Far, FMath::Sin(Turn) * Far), EMat::Iron, Turn, 0.6f * Rank, 0.4f);
				}
			});
	}

	// ------------------------------------------------------------------------------------------- Lointain

	void Tower(FKit& K, const FFrame& W, const FVector& P, float S)
	{
		const FFrame T = W.Child(P);
		const float H = 22.f * S;
		K.Box(T, {7.f, H, 7.f}, {0, H * 0.5f, 0}, EMat::Mid);
		for (int32 I = 0; I < 4; ++I)
		{
			const float X = I % 2 == 0 ? -3.6f : 3.6f;
			const float Z = I < 2 ? -3.6f : 3.6f;
			K.Box(T, {1.6f, H * 0.8f, 1.6f}, {X, H * 0.4f, Z}, EMat::Mid);
			K.Pinnacle(T, {X, H * 0.8f, Z}, 0.9f, 4.f, EMat::Mid);
			const float A = static_cast<float>(I) * Pi * 0.5f;
			const FFrame Win = T.Child({FMath::Sin(A) * 3.52f, H * 0.72f, FMath::Cos(A) * 3.52f}, 0.f, A, 0.f);
			K.Arch(Win, {0, 0, 0}, 0.9f, 1.25f, 0.3f, 10, 0.3f, EMat::Dark);
			K.Box(Win, {1.8f, 2.4f, 0.12f}, {0, -1.1f, 0}, EMat::Dark);
		}
		K.Box(T, {7.8f, 0.8f, 7.8f}, {0, H + 0.4f, 0}, EMat::Mid);
		K.Pinnacle(T, {0, H + 0.8f, 0}, 3.6f, 12.f * S, EMat::Mid);
	}

	void FarSkyline(FKit& K, const FFrame& W)
	{
		// Chaîne de flèches et de courtines derrière les galeries, noyée dans la brume
		for (int32 I = 0; I < 14; ++I)
		{
			const float A = -Pi * 0.92f + static_cast<float>(I) * (Pi * 1.84f / 13.f);
			const float D = 150.f + static_cast<float>((I * 37) % 40);
			const FVector P(FMath::Cos(A) * D, -22.f, FMath::Sin(A) * D);
			if (P.Z > 40.0)
			{
				continue;
			}
			const float H = 30.f + static_cast<float>((I * 13) % 18);
			K.Box(W, {9.f, H, 9.f}, P + FVector(0, H * 0.5f, 0), EMat::Far);
			K.Box(W, {22.f, H * 0.55f, 6.f}, P + FVector(10.f, H * 0.27f, 2.f), EMat::Far);
			K.Pinnacle(W, P + FVector(0, H, 0), 6.f, 16.f, EMat::Far);
		}
		// Îles flottantes chargées de tours
		const FVector Spots[] = {FVector(-70, 4, -95), FVector(58, 10, -110), FVector(-30, -8, -140), FVector(95, -2, -60), FVector(-105, 6, -40), FVector(20, 18, -170)};
		int32 I = 0;
		for (const FVector& S : Spots)
		{
			const float R = 9.f + static_cast<float>((I * 5) % 7);
			// Bloc arraché à la terre : dessus plat, flancs cassés, racines de roche sous lui
			K.Crag(S, R, I, EMat::Far);
			K.Cone(W, S + FVector(0, -0.02f * R, 0), R * 0.82f, R * 0.8f, R * 0.16f, 9, EMat::Far, 0.3f * static_cast<float>(I));
			const int32 Towers = 1 + I % 3;
			for (int32 J = 0; J < Towers; ++J)
			{
				const FVector Off((static_cast<float>(J) - static_cast<float>(Towers) * 0.5f) * R * 0.5f, 0, static_cast<float>(J % 2) * R * 0.3f);
				const float Th = R * (1.2f + 0.5f * static_cast<float>((I + J) % 3));
				K.Box(W, {R * 0.32f, Th, R * 0.32f}, S + Off + FVector(0, Th * 0.5f, 0), EMat::Far);
				K.Pinnacle(W, S + Off + FVector(0, Th, 0), R * 0.26f, R * 0.9f, EMat::Far);
			}
			++I;
		}
	}
}

FBSMenuHubDecor BSMenuHubLayout::Build()
{
	using namespace BSMenuHubLayoutDetail;
	using BSMenuHubLayoutDetail::FFrame; // le FFrame global d'UE (UObject/Stack.h) rend le nom ambigu
	FBSMenuHubDecor Out;
	FKit K(Out.Faces);
	const FFrame W;
	K.Box(W, {90.f, 1.f, 76.f}, {0, -0.55f, -8.f}, EMat::Floor);   // lit du dallage, visible au fond des joints
	Paving(K, W);
	// Les lumières chaudes sont comptées : stations et terrasse d'abord, galeries ensuite
	Portal(K, W, Out);
	TerraceAndStairs(K, W);
	Avenue(K, W);
	Broken(K, W);
	Training(K, W);
	Furniture(K, W);
	for (const float S : {-1.f, 1.f})
	{
		FFrame G;
		G.X = FVector(0, 0, -S);
		G.Z = FVector(S, 0, 0);
		Arcade(K, G, SideIn, 4, S > 0.f ? 2 : 1);
		Tower(K, W, {S * 27.f, 0, -30.f}, 0.8f);
	}
	Arcade(K, W, SouthIn, 7, 0);
	FarSkyline(K, W);
	// L'arcade sud jette son ombre sur l'arrivée : la lune qui passe ses arches rend le sol et le dos du héros
	K.Moon({-2.5f, 6.f, HalfZ - 3.f}, 3.2f, 16.f);
	// Aire de jeu fermée : murs invisibles au nu du décor
	const float H = 4.f;
	for (const float S : {-1.f, 1.f})
	{
		K.Block({0, H * 0.5f, S * (HalfZ + 0.5f)}, {HalfX * 2.f + 1.f, H, 1.f}, true);
		K.Block({S * (HalfX + 0.5f), H * 0.5f, 0}, {1.f, H, HalfZ * 2.f}, true);
	}
	Out.Lights = K.Lights;
	for (const FBSMenuHubLight& Moon : K.Moons)
	{
		Out.Lights.Add(Moon);
	}
	Out.Blocks = K.Blocks;
	Out.Fires = K.Fires;
	Out.Wicks = K.Wicks;
	Out.Props = K.Props;
	return Out;
}

void BSMenuHubLayout::BuildFires(const TArray<FBSMenuHubFire>& Fires, float Clock, TArray<FBSMenuHubFace>& Faces)
{
	using namespace BSMenuHubLayoutDetail;
	using BSMenuHubLayoutDetail::FFrame; // le FFrame global d'UE (UObject/Stack.h) rend le nom ambigu
	constexpr int32 Sides = 6;
	constexpr int32 Rings = 6;
	// Silhouette d'une langue : pied étroit, ventre bas, longue pointe effilée
	constexpr float Shape[Rings] = {0.55f, 1.f, 0.82f, 0.5f, 0.22f, 0.f};
	constexpr float Rise[Rings] = {0.f, 0.16f, 0.36f, 0.58f, 0.8f, 1.f};
	// Langues minces et nombreuses : additives, elles s'empilent du rouge orangé du bord au jaune du cœur
	constexpr int32 AllTongues = 10;
	constexpr int32 Cores = 7; // premières langues du cœur clair
	FKit K(Faces);
	const FFrame W;
	for (int32 N = 0; N < Fires.Num(); ++N)
	{
		const FBSMenuHubFire& Fire = Fires[N];
		const int32 Tongues = Fire.R < 0.1f ? 1 : AllTongues; // une bougie n'a qu'une flamme
		for (int32 T = 0; T < Tongues; ++T)
		{
			const int32 Seed = N * 16 + T;
			const bool bCore = T >= Cores;
			const float Phase = Chance(Seed, 11) * Pi * 2.f;
			const float Speed = 5.f + 4.f * Chance(Seed, 12);
			const float Turn = 2.51f * static_cast<float>(T) + Phase * 0.2f;
			const float Off = T == 0 ? 0.08f : (bCore ? 0.22f : 0.55f);
			const float Tall = T == 0 ? 1.f : (bCore ? 0.3f + 0.22f * Chance(Seed, 13) : 0.42f + 0.42f * Chance(Seed, 13));
			const float High = Fire.H * Tall * (1.f + 0.16f * FMath::Sin(Clock * Speed + Phase) + 0.08f * FMath::Sin(Clock * Speed * 2.3f + Phase * 3.f));
			const float Wide = Fire.R * (T == 0 ? 0.46f : (bCore ? 0.24f : 0.2f + 0.16f * Chance(Seed, 14)));
			auto Point = [&](int32 Ring, int32 Side)
			{
				const float Up = Rise[Ring];
				const float Sway = Fire.H * 0.2f * Up * Up;
				const float Angle = Pi * 2.f * static_cast<float>(Side) / static_cast<float>(Sides) + Turn;
				const float Rad = Wide * Shape[Ring];
				const float Lean = Off * Fire.R * (1.f - 0.65f * Up);
				return Fire.At + FVector(FMath::Cos(Turn) * Lean + FMath::Cos(Angle) * Rad + Sway * FMath::Sin(Clock * 4.7f + Phase - Up * 3.f), High * Up,
					FMath::Sin(Turn) * Lean - FMath::Sin(Angle) * Rad + Sway * 0.7f * FMath::Sin(Clock * 3.9f + Phase * 1.7f - Up * 2.6f));
			};
			for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
			{
				for (int32 Side = 0; Side < Sides; ++Side)
				{
					const FVector Tip = Point(Ring + 1, Side + 1);
					K.Quad(Point(Ring, Side), Point(Ring, Side + 1), Tip, Ring + 2 == Rings ? Tip : Point(Ring + 1, Side), bCore ? EMat::Core : EMat::Flame);
				}
			}
		}
		// Braises : elles montent en dérivant, puis s'éteignent en rétrécissant
		for (int32 I = 0; I < 9; ++I)
		{
			const int32 Seed = N * 32 + I;
			const float Life = 1.6f + 1.2f * Chance(Seed, 21);
			const float Age = Clock / Life + Chance(Seed, 22);
			const float Part = Age - static_cast<float>(FMath::FloorToInt(Age));
			const float Side = Chance(Seed, 23) * Pi * 2.f;
			const float Drift = Fire.R * (0.4f + 1.1f * Part);
			const float Size = 0.006f + 0.02f * (1.f - Part);
			const FVector At = Fire.At + FVector(FMath::Cos(Side) * Drift + 0.09f * FMath::Sin(Clock * 3.1f + Side * 5.f) * Part, Fire.H * (0.35f + 2.3f * Part), FMath::Sin(Side) * Drift);
			K.Box(W, {Size, Size, Size}, At, EMat::Core, Side, Part * 4.f, 0.7f);
		}
	}
}

void BSMenuHubLayout::BuildTongues(const TArray<FBSMenuHubFire>& Fires, const TArray<FVector>& Wicks, float Clock, TArray<FBSMenuHubTongue>& Out)
{
	using namespace BSMenuHubLayoutDetail;
	using ESheet = FBSMenuHubTongue::ESheet;
	auto Wrap = [](float V) { return V - 64.f * static_cast<float>(FMath::FloorToInt(V / 64.f)); };
	int32 Source = 0;
	FVector Hue(1.0, 0.27, 0.035);
	auto Put = [&Out, &Source, &Hue](ESheet Sheet, const FVector& Foot, float High, float Wide, float Frame, float Energy, float Alpha)
	{
		FBSMenuHubTongue T;
		T.Sheet = Sheet;
		T.Source = Source;
		T.Tint = Hue;
		T.Foot = Foot;
		T.High = High;
		T.Wide = Wide;
		T.Frame = Frame;
		T.Energy = Energy;
		T.Alpha = Alpha;
		Out.Add(T);
	};
	for (int32 N = 0; N < Fires.Num(); ++N)
	{
		const FBSMenuHubFire& Fire = Fires[N];
		Source = N;
		Hue = Fire.bTint ? Fire.Tint : FVector(1.0, 0.27, 0.035);
		// Le bas de la planche s'efface sur un dixième : le pied descend d'autant, sous les charbons, et la flamme en sort
		// Deux nappes décalées en profondeur et dans le temps : le feu a de l'épaisseur quand on tourne autour
		for (int32 I = 0; I < 2; ++I)
		{
			const float Tall = Fire.H * (I == 0 ? 1.4f : 1.65f) * (1.f + 0.05f * FMath::Sin(Clock * 3.1f + 2.f * static_cast<float>(N + I)));
			const FVector Foot = Fire.At + FVector(0.18f * Fire.R, 0, 0.24f * Fire.R) * (I == 0 ? 1.f : -1.f) - FVector(0, Tall * 0.13f, 0);
			Put(Fire.bTint ? ESheet::Hue : ESheet::Fire, Foot, Tall, Fire.R * (I == 0 ? 2.7f : 2.3f), Wrap(Clock * (25.f + 5.f * Chance(N, 32 + I)) + 64.f * Chance(N, 34 + I) + 31.f * static_cast<float>(I)),
				I == 0 ? 1.f : 0.7f, 1.f);
		}
		// Étincelles : la gerbe naît dans le feu et reste sur lui
		const float Spray = Fire.H * 2.3f * Fire.Spark;
		Put(ESheet::Embers, Fire.At + FVector(0, Fire.H * 0.15f, 0), Spray, Spray * 0.5f, Wrap(Clock * 24.f + 64.f * Chance(N, 37)), 2.4f, 1.f);
	}
	for (int32 N = 0; N < Wicks.Num(); ++N)
	{
		Source = Fires.Num() + N;
		Hue = FVector(1.0, 0.27, 0.035);
		const float Breath = 1.f + 0.07f * FMath::Sin(Clock * (2.3f + 1.7f * Chance(N, 38)) + 6.f * Chance(N, 39));
		const FVector Foot = Wicks[N] - FVector(0, 0.012f, 0);
		Put(ESheet::Candle, Foot, 0.17f * Breath, 0.2f, Wrap(Clock * (15.f + 6.f * Chance(N, 40)) + 64.f * Chance(N, 41)), 4.f, 1.f);
	}
}

TArray<int32> BSMenuHubLayout::GroupFlames(const TArray<FBSMenuHubFire>& Fires, const TArray<FVector>& Wicks)
{
	constexpr double Reach = 1.0; // un chandelier tient dedans
	TArray<int32> Out;
	for (int32 I = 0; I < Fires.Num(); ++I) { Out.Add(I); }
	TArray<FVector> Heads;
	for (const FVector& Wick : Wicks)
	{
		int32 Near = 0;
		for (; Near < Heads.Num(); ++Near)
		{
			const FVector D = Wick - Heads[Near];
			if (D.X * D.X + D.Y * D.Y + D.Z * D.Z < Reach * Reach) { break; }
		}
		if (Near == Heads.Num()) { Heads.Add(Wick); }
		Out.Add(Fires.Num() + Near);
	}
	return Out;
}

void BSMenuHubLayout::SortTongues(TArray<FBSMenuHubTongue>& Tongues, const FVector& Eye)
{
	auto Away = [&Eye](const FBSMenuHubTongue& T)
	{
		const double X = T.Foot.X - Eye.X;
		const double Z = T.Foot.Z - Eye.Z;
		return X * X + Z * Z;
	};
	// Insertion : une cinquantaine de flammes, presque dans l'ordre, et stable
	for (int32 I = 1; I < Tongues.Num(); ++I)
	{
		const FBSMenuHubTongue Moving = Tongues[I];
		int32 Slot = I;
		for (; Slot > 0 && Away(Tongues[Slot - 1]) < Away(Moving); --Slot)
		{
			Tongues[Slot] = Tongues[Slot - 1];
		}
		Tongues[Slot] = Moving;
	}
}

uint32 BSMenuHubLayout::Stamp(const TArray<FBSMenuHubFace>& Faces)
{
	uint32 Hash = 2166136261u;
	auto Mix = [&Hash](int32 V)
	{
		Hash = (Hash ^ static_cast<uint32>(V)) * 16777619u;
	};
	for (const FBSMenuHubFace& F : Faces)
	{
		Mix(static_cast<int32>(F.Mat));
		for (const FVector& P : {F.A, F.B, F.C, F.D})
		{
			Mix(FMath::RoundToInt(static_cast<float>(P.X) * 1000.f));
			Mix(FMath::RoundToInt(static_cast<float>(P.Y) * 1000.f));
			Mix(FMath::RoundToInt(static_cast<float>(P.Z) * 1000.f));
		}
	}
	return Hash;
}

FBSMenuHubTotals BSMenuHubLayout::Totals(const TArray<FBSMenuHubFace>& Faces)
{
	FBSMenuHubTotals Out;
	int32 Turn = 0;
	for (const FBSMenuHubFace& F : Faces)
	{
		const int32 Weight = 1 + (Turn++ % 7); // deux faces échangées ne se compensent pas
		Out.Mats += Weight * static_cast<int32>(F.Mat);
		for (const FVector& P : {F.A, F.B, F.C, F.D})
		{
			Out.X += static_cast<double>(P.X) * Weight;
			Out.Y += static_cast<double>(P.Y) * Weight;
			Out.Z += static_cast<double>(P.Z) * Weight;
		}
	}
	return Out;
}

void BSMenuHubLayout::BuildDummy(TArray<FBSMenuHubFace>& Body, TArray<FBSMenuHubFace>& Target)
{
	using namespace BSMenuHubLayoutDetail;
	using BSMenuHubLayoutDetail::FFrame; // le FFrame global d'UE (UObject/Stack.h) rend le nom ambigu
	const FFrame W;
	FKit B(Body);
	FKit T(Target);
	const float Q = Pi * 0.5f;
	B.Cone(W, {0, 0, 0}, 0.53f, 0.5f, 0.16f, 12, EMat::Iron);
	B.Cone(W, {0, 0.1f, 0}, 0.11f, 0.11f, 1.35f, 10, EMat::Wood);
	B.Cone(W, {0, 1.57f, 0}, 0.16f, 0.2f, 0.3f, 10, EMat::Straw);
	B.Cone(W, {0, 1.87f, 0}, 0.2f, 0.12f, 0.08f, 10, EMat::Straw);
	B.Box(W, {1.35f, 0.11f, 0.11f}, {0, 1.42f, 0}, EMat::Wood);
	B.Disc(W, {0, 1.12f, 0}, 0.49f, 0.2f, 20, EMat::Straw, Q);
	B.Disc(W, {0, 1.12f, 0.12f}, 0.38f, 0.05f, 20, EMat::Iron, Q);
	T.Disc(W, {0, 1.12f, 0.15f}, 0.29f, 0.04f, 20, EMat::Straw, Q);
	B.Disc(W, {0, 1.12f, 0.18f}, 0.13f, 0.04f, 16, EMat::Iron, Q);
	T.Disc(W, {0, 1.12f, -0.15f}, 0.29f, 0.04f, 20, EMat::Straw, Q);
}

// ---------------------------------------------------------------------------------------------- Parvis du Foyer

namespace BSMenuHubLayoutDetail
{
	constexpr float PlinthTop = 0.94f;

	FVector ToLinear(const FBSMenuColor& C)
	{
		return FVector(FMath::Pow(C.R, 2.2f), FMath::Pow(C.G, 2.2f), FMath::Pow(C.B, 2.2f));
	}
	/** Couleur d'une flamme vue dans l'air : un feu teinté garde du jaune et du blanc, il ne prend jamais la couleur pure d'un néon. */
	FVector BurnTint(const FBSMenuColor& C)
	{
		constexpr double Air = 0.18;
		const FVector Pure = ToLinear(C);
		const double Top = FMath::Max(Pure.X, FMath::Max(Pure.Y, Pure.Z));
		FVector Out = Pure * (1.0 - Air) + FVector(1.0, 0.6, 0.28) * (Top * Air);
		// Un feu où le vert dépasse le reste vire au néon et prend toute la cour : il s'éteint d'autant et tire vers le cuivre
		const double Neon = FMath::Max(0.0, Out.Y - FMath::Max(Out.X, Out.Z));
		const double Grey = (Out.X + Out.Y + Out.Z) / 3.0;
		Out = (Out + (FVector(Grey, Grey, Grey) - Out) * FMath::Min(1.6 * Neon, 0.5)) * (1.0 - FMath::Min(2.0 * Neon, 0.5));
		// Le vert paraît bien plus clair que le rouge ou le violet à force égale : aucune vasque ne domine les autres
		const double Seen = 0.2126 * Out.X + 0.7152 * Out.Y + 0.0722 * Out.Z;
		return Out * FMath::Min(1.0, FMath::Sqrt(0.32 / FMath::Max(Seen, 0.01)));
	}


	/** Lumière la plus proche de P : celle que la vasque ou la forge a reçue dans le plan. */
	FBSMenuHubLight* LightNear(TArray<FBSMenuHubLight>& Lights, const FVector& P)
	{
		FBSMenuHubLight* Best = nullptr;
		double Reach = 1.0;
		for (FBSMenuHubLight& L : Lights)
		{
			const FVector D = L.At - P;
			const double Far = FVector::DotProduct(D, D);
			if (Far < Reach) { Reach = Far; Best = &L; }
		}
		return Best;
	}

	/** Socle : dalle, dé de pierre chanfreiné, tablette de bronze. */
	void Plinth(FKit& K, const FFrame& W, const FVector& Foot)
	{
		K.Box(W, {0.86f, 0.12f, 0.86f}, Foot + FVector(0, 0.06f, 0), EMat::Mid);
		K.Cone(W, Foot + FVector(0, 0.12f, 0), 0.54f, 0.44f, 0.1f, 4, EMat::Pale, Pi * 0.25f);
		K.Box(W, {0.56f, 0.56f, 0.56f}, Foot + FVector(0, 0.5f, 0), EMat::Pale);
		K.Cone(W, Foot + FVector(0, 0.78f, 0), 0.42f, 0.53f, 0.08f, 4, EMat::Pale, Pi * 0.25f);
		K.Box(W, {0.78f, 0.08f, 0.78f}, Foot + FVector(0, 0.9f, 0), EMat::Dark);
		for (const float S : {-1.f, 1.f})
		{
			K.Box(W, {0.02f, 0.2f, 0.36f}, Foot + FVector(S * 0.285f, 0.52f, 0), EMat::Bronze);
		}
	}

	/** Tuyau brisé et volant tordu : une branche a cédé, la jante est ouverte. */
	void BentValve(FKit& K, const FFrame& P)
	{
		K.Cone(P, {0, 0, 0}, 0.17f, 0.14f, 0.05f, 16, EMat::Iron);
		K.Cone(P, {0, 0.05f, 0}, 0.075f, 0.075f, 0.2f, 14, EMat::Iron);
		K.Cone(P, {0, 0.25f, 0}, 0.11f, 0.11f, 0.05f, 6, EMat::Bronze);
		const FFrame Stem = P.Child({0, 0.28f, 0}, 0.5f, 0.35f, -0.2f);
		K.Cone(Stem, {0, 0, 0}, 0.035f, 0.03f, 0.24f, 10, EMat::Bronze);
		const FFrame Wheel = Stem.Child({0, 0.22f, 0}, Pi * 0.5f);
		K.Ring(Wheel, 0.27f, 0.05f, 0.05f, 0.25f, Pi * 2.f - 0.45f, 30, EMat::Iron);
		K.Cone(Wheel.Child({0, 0, 0}, Pi * 0.5f), {0, -0.04f, 0}, 0.07f, 0.06f, 0.08f, 12, EMat::Bronze);
		for (const float A : {0.7f, 1.96f, 3.2f, 4.5f})
		{
			K.Box(Wheel, {0.23f, 0.035f, 0.03f}, {FMath::Cos(A) * 0.15f, FMath::Sin(A) * 0.15f, 0}, EMat::Iron, 0.f, 0.f, A);
		}
		// Le bout de jante arraché pend encore
		K.Box(Wheel, {0.13f, 0.045f, 0.045f}, {0.27f, -0.07f, 0.06f}, EMat::Iron, 0.4f, 0.3f, 1.1f);
	}

	/** Dent de broyeur : une griffe d'acier de cinq tronçons, sa tige filetée arrachée. */
	void MillTooth(FKit& K, const FFrame& P)
	{
		K.Box(P, {0.34f, 0.07f, 0.28f}, {0, 0.035f, 0}, EMat::Dark);
		FFrame At = P.Child({-0.09f, 0.07f, 0}, 0.f, 0.35f, 0.12f);
		float Wide = 0.19f;
		for (int32 I = 0; I < 6; ++I)
		{
			const float High = 0.125f;
			const float Next = I == 5 ? 0.012f : Wide - 0.032f;
			K.Cone(At, {0, 0, 0}, Wide, Next, High, 4, I == 5 ? EMat::Pale : EMat::Iron, Pi * 0.25f);
			K.Box(At, {Wide * 0.5f, High * 0.8f, 0.012f}, {0, High * 0.5f, Wide * 0.68f}, EMat::Pale, -0.18f);
			At = At.Child({0, High - 0.012f, 0}, 0.f, 0.f, -0.21f);
			Wide = Next;
		}
		for (int32 I = 0; I < 3; ++I) { K.Cone(P, {0.13f, 0.07f + 0.035f * static_cast<float>(I), 0.08f}, 0.045f, 0.052f, 0.03f, 6, EMat::Bronze, 0.3f * static_cast<float>(I)); }
	}

	/** Cloche de reprise sur sa potence, fendue d'un trait sombre. */
	void ShiftBell(FKit& K, const FFrame& P)
	{
		for (const float S : {-1.f, 1.f})
		{
			K.Box(P, {0.05f, 0.62f, 0.05f}, {S * 0.29f, 0.31f, 0}, EMat::Wood);
			K.Box(P, {0.06f, 0.05f, 0.34f}, {S * 0.29f, 0.025f, 0}, EMat::Wood);
			K.Box(P, {0.04f, 0.26f, 0.035f}, {S * 0.29f, 0.12f, 0.08f}, EMat::Iron, -0.6f);
		}
		K.Box(P, {0.68f, 0.06f, 0.07f}, {0, 0.62f, 0}, EMat::Wood);
		K.Box(P, {0.05f, 0.08f, 0.05f}, {0, 0.57f, 0}, EMat::Iron);
		const TArray<FVector2D> Bell = {{0.235, 0.0}, {0.225, 0.03}, {0.185, 0.08}, {0.155, 0.16}, {0.14, 0.26}, {0.115, 0.32}, {0.06, 0.36}, {0.0, 0.37}};
		K.Turned(P, {0, 0.16f, 0}, Bell, 1.f, 0.f, EMat::Bronze);
		K.Cone(P, {0, 0.155f, 0}, 0.215f, 0.215f, 0.012f, 20, EMat::Void);
		K.Cone(P, {0, 0.09f, 0}, 0.03f, 0.045f, 0.07f, 10, EMat::Iron);
		K.Box(P, {0.012f, 0.17f, 0.012f}, {0.05f, 0.265f, 0.172f}, EMat::Void, -0.16f, 0.f, 0.22f);
	}

	/** Anneau de cadran : deux cercles gradués qui tiennent sur la tranche, un éclat de nuit au milieu. */
	void DialRing(FKit& K, const FFrame& P)
	{
		K.Cone(P, {0, 0, 0}, 0.16f, 0.09f, 0.08f, 8, EMat::Dark);
		const FFrame Big = P.Child({0, 0.42f, 0}, 0.f, 0.45f, 0.12f);
		K.Ring(Big, 0.33f, 0.045f, 0.06f, 0.f, Pi * 2.f, 44, EMat::Bronze);
		for (int32 I = 0; I < 12; ++I)
		{
			const float A = Pi * static_cast<float>(I) / 6.f;
			K.Box(Big, {I % 3 == 0 ? 0.09f : 0.045f, 0.014f, 0.075f}, {FMath::Cos(A) * 0.3f, FMath::Sin(A) * 0.3f, 0}, I % 3 == 0 ? EMat::Pale : EMat::Iron, 0.f, 0.f, A);
		}
		const FFrame Small = Big.Child({0, 0, 0}, 0.9f, 0.5f, 0.f);
		K.Ring(Small, 0.23f, 0.025f, 0.035f, 0.f, Pi * 2.f, 36, EMat::Iron);
		K.Box(Small, {0.06f, 0.06f, 0.06f}, {0, 0, 0}, EMat::Cold, 0.6f, 0.4f, 0.8f);
	}
}

FVector BSMenuHubLayout::BasinAt(int32 Work)
{
	// Du départ vers la Porte, un ouvrage à gauche, un à droite ; la Couronne et le Miroir noir gardent l'escalier
	return FVector(Work % 2 == 0 ? -4.0 : 4.0, 0, 4.0 - 4.6 * static_cast<double>(Work / 2));
}

FVector BSMenuHubLayout::PlinthAt(int32 Trophy)
{
	return FVector(Trophy % 2 == 0 ? -4.0 : 4.0, 0, 1.7 - 4.6 * static_cast<double>(Trophy / 2));
}

int32 BSMenuHubLayout::BasinOf(const FBSMenuHubFire& Fire)
{
	for (int32 I = 0; I < NumBasins; ++I)
	{
		const FVector D = Fire.At - BasinAt(I);
		if (D.X * D.X + D.Z * D.Z < 0.25) { return I; }
	}
	return -1;
}

float BSMenuHubLayout::FlareScale(float Age)
{
	if (Age <= 0.f || Age >= FlareS) { return 1.f; }
	const float Up = FMath::Clamp(Age / 0.22f, 0.f, 1.f);
	const float Down = 1.f - Age / FlareS;
	return 1.f + 1.3f * Up * Down * Down * Down;
}

void BSMenuHubLayout::Dress(FBSMenuHubDecor& Plan, const FBSMenuHearth& State)
{
	using namespace BSMenuHubLayoutDetail;
	using BSMenuHubLayoutDetail::FFrame; // le FFrame global d'UE (UObject/Stack.h) rend le nom ambigu
	if (!State.bOn)
	{
		return;
	}
	auto Mixed = [](float Way, float Hue, float K) { return Way + (Hue - Way) * K; };
	int32 Lit = 0;
	int32 All = 0;
	FVector SideTint[2] = {FVector(0, 0, 0), FVector(0, 0, 0)};
	float SideFire[2] = {0.f, 0.f};
	TArray<FBSMenuHubFire> Burning;
	for (FBSMenuHubFire Fire : Plan.Fires)
	{
		const int32 Work = BasinOf(Fire);
		if (Work < 0)
		{
			// Forge : la couleur de ce qui a fini la dernière partie
			Fire.bTint = true;
			Fire.Tint = BurnTint(State.Flame);
			Burning.Add(Fire);
			continue;
		}
		if (!State.Works.IsValidIndex(Work)) { continue; }
		const FBSMenuHearthWork& W = State.Works[Work];
		const int32 Steps = W.Pieces.Num();
		const float Grown = Steps <= 0 ? 0.f : FMath::Clamp((static_cast<float>(W.Lit) + (W.Cost > 0 ? static_cast<float>(W.Have) / static_cast<float>(W.Cost) : 0.f)) / static_cast<float>(Steps), 0.f, 1.f);
		Lit += W.Lit;
		All += Steps;
		if (Grown <= 0.f) { continue; } // rien reçu : la vasque est froide
		const float Force = FMath::Sqrt(Grown);
		Fire.bTint = true;
		Fire.Tint = BurnTint(W.Color);
		Fire.R = 0.17f + 0.15f * Force;
		Fire.H = 0.3f + 0.62f * Force;
		Fire.Spark = 0.45f + 0.55f * Force;
		Burning.Add(Fire);
		const int32 Side = Work % 2;
		SideTint[Side] += FVector(W.Color.R, W.Color.G, W.Color.B) * Force;
		SideFire[Side] += Force;
	}
	Plan.Fires = Burning;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FBSMenuHubLight* Lamp = LightNear(Plan.Lights, FVector(Side == 0 ? -3.8 : 3.8, 2.1, 1.7));
		if (Lamp == nullptr) { continue; }
		// Côté froid : juste de quoi lire le sol, d'un blanc de lune. La lumière se teinte sans aplatir la pierre
		const float Share = FMath::Clamp(SideFire[Side] / 2.f, 0.f, 1.f);
		const FVector Hue = SideFire[Side] > 0.f ? SideTint[Side] * (1.0 / static_cast<double>(SideFire[Side])) : FVector(0.6, 0.76, 1.0);
		const float K = SideFire[Side] > 0.f ? 0.45f : 1.f;
		Lamp->R = Mixed(1.f, static_cast<float>(Hue.X), K);
		Lamp->G = Mixed(0.82f, static_cast<float>(Hue.Y), K);
		Lamp->B = Mixed(0.64f, static_cast<float>(Hue.Z), K);
		Lamp->Energy *= 0.34f + 0.86f * Share;
		Lamp->bFlicker = SideFire[Side] > 0.f;
	}
	if (FBSMenuHubLight* Forge = LightNear(Plan.Lights, FVector(10.9, 1.7, -7.85)))
	{
		Forge->R = Mixed(1.f, State.Flame.R, 0.6f);
		Forge->G = Mixed(0.82f, State.Flame.G, 0.6f);
		Forge->B = Mixed(0.64f, State.Flame.B, 0.6f);
	}
	// Une bougie sur trois au premier soir, toutes quand le Foyer est plein
	const float Candles = 0.34f + 0.66f * (All > 0 ? static_cast<float>(Lit) / static_cast<float>(All) : 0.f);
	TArray<FVector> Alight;
	for (int32 I = 0; I < Plan.Wicks.Num(); ++I)
	{
		if (I % 7 == 0 || Chance(I, 61) < Candles) { Alight.Add(Plan.Wicks[I]); }
	}
	Plan.Wicks = Alight;
	const FFrame W;
	FKit K(Plan.Trophies);
	for (int32 I = 0; I < FMath::Min(NumPlinths, State.Trophies.Num()); ++I)
	{
		const FVector Foot = PlinthAt(I);
		Plinth(K, W, Foot);
		K.Block(Foot + FVector(0, 0.8f, 0), {0.8f, 1.6f, 0.8f});
		if (!State.Trophies[I].bOwned) { continue; }
		// Tournée vers celui qui remonte l'allée
		const FFrame Top = W.Child(Foot + FVector(0, PlinthTop, 0), 0.f, Foot.X < 0.0 ? 0.35f : -0.35f);
		switch (I)
		{
		case 0: BentValve(K, Top); break;
		case 1: MillTooth(K, Top); break;
		case 2: ShiftBell(K, Top); break;
		default: DialRing(K, Top); break;
		}
	}
	for (const FBSMenuHubBlock& Block : K.Blocks) { Plan.Blocks.Add(Block); }
}

int32 BSMenuHubLayout::SightAt(float X, float Z)
{
	int32 Best = -1;
	double Reach = 1.55 * 1.55;
	for (int32 I = 0; I < NumBasins + NumPlinths; ++I)
	{
		const FVector At = I < NumBasins ? BasinAt(I) : PlinthAt(I - NumBasins);
		const double Far = (At.X - X) * (At.X - X) + (At.Z - Z) * (At.Z - Z);
		if (Far < Reach) { Reach = Far; Best = I; }
	}
	return Best;
}

FBSMenuColor BSMenuHubLayout::SightTint(int32 Sight, const FBSMenuHearth& State)
{
	return Sight >= 0 && Sight < NumBasins && State.Works.IsValidIndex(Sight) ? State.Works[Sight].Color : FBSMenuColor::Hex(0xC9A25E);
}

FString BSMenuHubLayout::SightText(int32 Sight, const FBSMenuHearth& State)
{
	if (!State.bOn || Sight < 0) { return FString(); }
	if (Sight < NumBasins)
	{
		if (!State.Works.IsValidIndex(Sight)) { return FString(); }
		const FBSMenuHearthWork& W = State.Works[Sight];
		const FString Head = W.Name + FString(TEXT(" · "));
		if (W.Lit == 0 && W.Have == 0) { return Head + BS_TR("couve encore.") + FString(TEXT(" ")) + W.How; }
		return Head + (W.Lit == W.Pieces.Num() ? BS_SAY("%d sur %d. Il ne s'éteindra plus.", W.Lit, W.Pieces.Num()) : BS_SAY("%d sur %d. %s", W.Lit, W.Pieces.Num(), W.How));
	}
	const int32 Trophy = Sight - NumBasins;
	if (!State.Trophies.IsValidIndex(Trophy)) { return FString(); }
	const FBSMenuTrophy& T = State.Trophies[Trophy];
	return T.bOwned ? T.Object + FString(TEXT(" · ")) + T.Text : BS_SAY("Socle vide · %s n'a encore rien laissé ici.", T.Name);
}
