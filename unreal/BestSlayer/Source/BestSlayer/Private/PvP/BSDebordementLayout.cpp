#include "PvP/BSDebordementLayout.h"

#include "Arena/BSArenaLayout.h"
#include "PvP/BSPvpConfig.h"

namespace BSDebordementLayoutImpl
{
	constexpr double Rad = PI / 180.0;

	/** Lecture de clés à points sous un préfixe, avec défauts. */
	struct FKeys
	{
		const IBSPvpNumbers& Src;
		FString Prefix;

		float F(const TCHAR* Key, float Default) const
		{
			double V = Default;
			return Src.Number(Prefix + Key, V) ? static_cast<float>(V) : Default;
		}
		FString S(const TCHAR* Key, const TCHAR* Default) const
		{
			FString V;
			return Src.Text(Prefix + Key, V) ? V : FString(Default);
		}
		FKeys At(const FString& Child) const { return FKeys{Src, Prefix + Child + TEXT(".")}; }
		TArray<FString> Kids(const TCHAR* Key) const { return Src.Children(Prefix + Key); }
	};

	/** Point local (x, z) tourné de YawDeg autour de y, sens de Godot. */
	FVector2D Spin(double X, double Z, double YawDeg)
	{
		const double C = FMath::Cos(YawDeg * Rad), S = FMath::Sin(YawDeg * Rad);
		return FVector2D(X * C + Z * S, -X * S + Z * C);
	}

	/** Assemble des pièces dans un repère posé au sol et tourné. */
	struct FFrame
	{
		FBSDebordementLayout& Out;
		FVector2D At;
		float YawDeg = 0.f;
		int32 Gate = -1;

		FVector World(const FVector& L) const
		{
			const FVector2D P = Spin(L.X, L.Z, YawDeg);
			return FVector(At.X + P.X, L.Y, At.Y + P.Y);
		}
		FBSPvpPart& Add(FBSPvpPart::EShape Shape, EBSPvpMat Mat, const FVector& Center, const FVector& Size) const
		{
			FBSPvpPart& P = Out.Parts.AddDefaulted_GetRef();
			P.Shape = Shape;
			P.Mat = Mat;
			P.Center = World(Center);
			P.Size = Size;
			P.YawDeg = YawDeg;
			P.Gate = Gate;
			return P;
		}
		void Box(EBSPvpMat Mat, const FVector& Size, const FVector& Center) const { Add(FBSPvpPart::EShape::Box, Mat, Center, Size); }
		/** Pointe à 4 pans. */
		void Spike(EBSPvpMat Mat, const FVector& Base, float Radius, float Height) const
		{
			Add(FBSPvpPart::EShape::Prism, Mat, Base, FVector(Radius, Height, 0.0));
		}
		FBSPvpCollider& Solid(const FVector& Size, const FVector& Center) const
		{
			FBSPvpCollider& C = Out.Colliders.AddDefaulted_GetRef();
			C.Center = World(Center);
			C.Size = Size;
			C.YawDeg = YawDeg;
			return C;
		}
	};

	float Wrap(float A)
	{
		while (A > PI) { A -= 2.f * PI; }
		while (A < -PI) { A += 2.f * PI; }
		return A;
	}

	struct FBuilder
	{
		FBSDebordementLayout& Out;
		FKeys L;
		float Thick = 0.5f;
		float ColH = 6.f;
		float VisH = 1.4f;

		void Wall(const FVector2D& A, const FVector2D& B, bool bHeavy) const
		{
			const FVector2D D = B - A;
			const float Length = static_cast<float>(D.Size());
			if (Length < 0.05f) { return; }
			const FFrame F{Out, FVector2D((A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5), static_cast<float>(FMath::Atan2(-D.Y, D.X) / Rad)};
			F.Solid(FVector(Length, ColH, Thick), FVector(0.0, ColH * 0.5, 0.0));
			const float BaseH = bHeavy ? 0.85f : 0.45f;
			F.Box(bHeavy ? EBSPvpMat::Pierre : EBSPvpMat::Plaque, FVector(Length + (bHeavy ? 0.12f : 0.f), BaseH, Thick * (bHeavy ? 1.6f : 1.f)), FVector(0.0, BaseH * 0.5, 0.0));
			if (bHeavy)
			{
				F.Box(EBSPvpMat::Plaque, FVector(Length + 0.2, 0.14, Thick * 1.9), FVector(0.0, BaseH + 0.07, 0.0));
				F.Box(EBSPvpMat::Pierre, FVector(Length + 0.14, 0.2, Thick * 2.0), FVector(0.0, 0.1, 0.0));
				return;
			}
			F.Box(EBSPvpMat::Fer, FVector(Length, 0.09, 0.12), FVector(0.0, VisH * 0.62, 0.0));
			F.Box(EBSPvpMat::Fer, FVector(Length, 0.09, 0.12), FVector(0.0, VisH, 0.0));
			const int32 Posts = FMath::Max(1, static_cast<int32>(Length / 1.1f));
			for (int32 i = 0; i <= Posts; ++i)
			{
				const float X = -Length * 0.5f + Length * static_cast<float>(i) / static_cast<float>(Posts);
				F.Box(EBSPvpMat::Fer, FVector(0.07, VisH - 0.45, 0.07), FVector(X, 0.45 + (VisH - 0.45) * 0.5, 0.0));
			}
		}

		void Gate(const FVector2D& Center, float Width) const
		{
			const int32 Index = Out.Gates.Num();
			const float GateH = VisH + 1.1f;
			const float PostH = VisH + 1.6f;
			FBSPvpGate& G = Out.Gates.AddDefaulted_GetRef();
			G.Center = Center;
			G.Width = Width;
			G.LampY = PostH - 0.2f;
			G.Drop = GateH + 0.2f;
			const FFrame F{Out, Center, 90.f};
			F.Solid(FVector(Width, ColH, Thick), FVector(0.0, ColH * 0.5, 0.0)).Barrier = Index;
			// Herse : barreaux, pointes, deux traverses et le filet lumineux du pied
			const FFrame Grate{Out, Center, 90.f, Index};
			const int32 Bars = FMath::Max(3, static_cast<int32>(Width / 0.34f));
			for (int32 i = 0; i <= Bars; ++i)
			{
				const float X = -Width * 0.5f + 0.12f + (Width - 0.24f) * static_cast<float>(i) / static_cast<float>(Bars);
				Grate.Box(EBSPvpMat::Fer, FVector(0.12, GateH, 0.12), FVector(X, GateH * 0.5, 0.0));
				Grate.Spike(EBSPvpMat::Fer, FVector(X, GateH, 0.0), 0.1f, 0.3f);
			}
			Grate.Box(EBSPvpMat::Fer, FVector(Width - 0.1, 0.16, 0.18), FVector(0.0, GateH * 0.3, 0.0));
			Grate.Box(EBSPvpMat::Fer, FVector(Width - 0.1, 0.16, 0.18), FVector(0.0, GateH * 0.78, 0.0));
			Grate.Box(EBSPvpMat::Filet, FVector(Width - 0.2, 0.05, 0.2), FVector(0.0, 0.06, 0.0));
			// Montants et linteau
			for (const float Side : {-1.f, 1.f})
			{
				const float X = Side * (Width * 0.5f + 0.28f);
				F.Box(EBSPvpMat::Plaque, FVector(0.75, 0.4, 0.95), FVector(X, 0.2, 0.0));
				F.Box(EBSPvpMat::Pierre, FVector(0.48, PostH, 0.7), FVector(X, PostH * 0.5, 0.0));
				F.Box(EBSPvpMat::Plaque, FVector(0.66, 0.26, 0.86), FVector(X, PostH + 0.13, 0.0));
				for (const float Face : {-1.f, 1.f})
				{
					F.Box(EBSPvpMat::Filet, FVector(0.05, PostH - 1.2, 0.02), FVector(X - Side * 0.12, 0.45 + (PostH - 1.2) * 0.5, Face * 0.36));
				}
			}
			F.Box(EBSPvpMat::Fer, FVector(Width + 1.1, 0.3, 0.55), FVector(0.0, PostH + 0.1, 0.0));
			if (FMath::Abs(static_cast<float>(Center.X)) >= 0.01f) { return; }
			// Bannières du linteau : chaque face annonce la moitié d'en face
			const float Size = L.F(TEXT("emblem.gate_size"), 0.9f);
			const float PanelH = Size * Out.Look.BannerAspect * 0.6f;
			F.Box(EBSPvpMat::Fer, FVector(Size * 1.2, PanelH, 0.14), FVector(0.0, PostH + 0.25 + PanelH * 0.5, 0.0));
			for (int32 t = 0; t < 2; ++t)
			{
				const EBSPvpTeam Team = t == 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu;
				const float Side = BSDebordementRules::Side(Team);
				Banner(FVector(Center.X + 0.12 * Side, PostH + 0.25 + PanelH, Center.Y), FVector2D(Side, 0.0), BSDebordementRules::Other(Team), Size);
			}
		}

		void Banner(const FVector& Top, const FVector2D& Normal, EBSPvpTeam Team, float Width) const
		{
			FBSPvpBanner& B = Out.Banners.AddDefaulted_GetRef();
			B.Top = Top;
			B.Normal = Normal;
			B.Team = Team;
			B.Width = Width;
		}

		/** Pile de pierre coiffée de fer, à un joint du parapet de la fosse. */
		void Pier(const FVector2D& At, float Angle) const
		{
			const float W = L.F(TEXT("pit_pier.0"), 0.7f), H = L.F(TEXT("pit_pier.1"), 1.3f), D = L.F(TEXT("pit_pier.2"), 0.95f);
			const FFrame F{Out, At, static_cast<float>(-Angle / Rad)};
			F.Box(EBSPvpMat::Pierre, FVector(D, H, W), FVector(0.0, H * 0.5, 0.0));
			F.Box(EBSPvpMat::Plaque, FVector(D + 0.14, 0.12, W + 0.14), FVector(0.0, H + 0.06, 0.0));
			F.Spike(EBSPvpMat::Plaque, FVector(0.0, H + 0.12, 0.0), W * 0.62f, 0.3f);
		}

		void Pit(float Radius) const
		{
			const int32 N = FMath::Max(8, static_cast<int32>(L.F(TEXT("ring_segments"), 28.f)));
			const int32 Every = FMath::Max(1, static_cast<int32>(L.F(TEXT("pit_pier_every"), 3.f)));
			const float OpenHalf = FMath::Asin(FMath::Clamp(Out.Paths.PitGapWidth * 0.5f / Radius, 0.f, 1.f));
			float Span = 0.f;
			for (int32 i = 0; i < N; ++i)
			{
				const float A0 = 2.f * PI * static_cast<float>(i) / static_cast<float>(N);
				const float A1 = 2.f * PI * static_cast<float>(i + 1) / static_cast<float>(N);
				const float Mid = (A0 + A1) * 0.5f;
				const float ToBlue = FMath::Abs(Wrap(Mid)), ToRed = FMath::Abs(Wrap(Mid - PI));
				if (ToBlue <= OpenHalf || ToRed <= OpenHalf)
				{
					Span = FMath::Max(Span, FMath::Min(ToBlue, ToRed) + PI / static_cast<float>(N));
					continue;
				}
				const FVector2D P0(FMath::Cos(A0) * Radius, FMath::Sin(A0) * Radius);
				Wall(P0, FVector2D(FMath::Cos(A1) * Radius, FMath::Sin(A1) * Radius), true);
				if (i % Every == 0) { Pier(P0, A0); }
			}
			for (const float Side : {-1.f, 1.f})
			{
				Gate(FVector2D(Radius * FMath::Cos(Span) * Side, 0.0), 2.f * Radius * FMath::Sin(Span) + 0.3f);
			}
			for (int32 k = 0; k < 4; ++k)
			{
				const float A = 2.f * PI * (static_cast<float>(k) + 0.5f) / 4.f;
				const FVector2D At(FMath::Cos(A) * (Radius + 1.4f), FMath::Sin(A) * (Radius + 1.4f));
				Out.PitFires.Add(At);
				const FFrame F{Out, At, 45.f};
				FBSPvpCollider& C = F.Solid(FVector(1.5, 2.0, 1.5), FVector(0.0, 1.0, 0.0));
				C.Radius = 0.75f;
				// Brasero : pied à trois ressauts, vasque de fer, lit de braises
				F.Box(EBSPvpMat::Pierre, FVector(1.15, 0.22, 1.15), FVector(0.0, 0.11, 0.0));
				F.Add(FBSPvpPart::EShape::Prism, EBSPvpMat::Pierre, FVector(0.0, 0.22, 0.0), FVector(0.36, 0.5, 0.28)).Sides = 8;
				F.Add(FBSPvpPart::EShape::Prism, EBSPvpMat::Fer, FVector(0.0, 0.7, 0.0), FVector(0.34, 0.36, 0.68)).Sides = 10;
				F.Add(FBSPvpPart::EShape::Prism, EBSPvpMat::Plaque, FVector(0.0, 1.06, 0.0), FVector(0.74, 0.08, 0.74)).Sides = 10;
				F.Add(FBSPvpPart::EShape::Prism, EBSPvpMat::Braise, FVector(0.0, 1.08, 0.0), FVector(0.6, 0.1, 0.42)).Sides = 7;
			}
		}

		void Fanal(EBSPvpTeam Team, const FBSDebordementConfig& Deb) const
		{
			const FVector2D At = BSDebordementRules::FanalPos(Team, Deb);
			const float Side = BSDebordementRules::Side(Team);
			const float Yaw = -90.f * Side;
			const int32 Index = Team == EBSPvpTeam::Rouge ? 0 : 1;
			const float H = L.F(TEXT("fanal_height"), 4.1f);
			{
				FBSPvpCollider& C = FFrame{Out, At, 0.f}.Solid(FVector(Deb.FanalRadius * 2.f, H, Deb.FanalRadius * 2.f), FVector(0.0, H * 0.5, 0.0));
				C.Radius = Deb.FanalRadius;
				C.Fanal = Index;
			}
			const FKeys St = L.At(TEXT("fanal_stirrups"));
			const FVector Size(St.F(TEXT("size.0"), 1.2f), St.F(TEXT("size.1"), 5.f), St.F(TEXT("size.2"), 0.7f));
			for (const FString& K : St.Kids(TEXT("angles_deg")))
			{
				const FFrame F{Out, At, St.At(TEXT("angles_deg")).F(*K, 0.f) + Yaw};
				F.Solid(Size, FVector(St.F(TEXT("radius"), 3.6f), Size.Y * 0.5, 0.0)).Fanal = Index;
			}
			// Étendards de part et d'autre
			const FKeys E = L.At(TEXT("emblem"));
			const float Mast = E.F(TEXT("mast_height"), 5.4f), Cloth = E.F(TEXT("size"), 1.5f);
			for (const float Z : {-1.f, 1.f})
			{
				const FFrame F{Out, FVector2D(At.X + Side * E.F(TEXT("behind_m"), 2.4f), Z * E.F(TEXT("aside_m"), 5.6f)), 0.f};
				F.Solid(FVector(0.44, Mast, 0.44), FVector(0.0, Mast * 0.5, 0.0)).Radius = 0.22f;
				F.Box(EBSPvpMat::Pierre, FVector(0.7, 0.3, 0.7), FVector(0.0, 0.15, 0.0));
				F.Box(EBSPvpMat::Fer, FVector(0.16, Mast, 0.16), FVector(0.0, Mast * 0.5, 0.0));
				F.Box(EBSPvpMat::Fer, FVector(0.1, 0.1, Cloth * 1.25), FVector(0.0, Mast - 0.1, 0.0));
				F.Spike(EBSPvpMat::Fer, FVector(0.0, Mast, 0.0), 0.14f, 0.5f);
				Banner(FVector(F.At.X - Side * 0.12, Mast - 0.16, F.At.Y), FVector2D(-Side, 0.0), Team, Cloth);
			}
			// Bannières de la tour, sur les étriers qui regardent le centre
			const FKeys Tower = E.At(TEXT("tower"));
			for (const FString& K : Tower.Kids(TEXT("angles_deg")))
			{
				const double A = Tower.At(TEXT("angles_deg")).F(*K, 0.f) * Rad;
				const double R = Tower.F(TEXT("radius"), 4.f);
				const FVector2D P = Spin(FMath::Cos(A) * R, -FMath::Sin(A) * R + Tower.F(TEXT("out_m"), 0.6f), Yaw);
				Banner(FVector(At.X + P.X, Tower.F(TEXT("top_m"), 5.6f), At.Y + P.Y), FVector2D(-Side, 0.0), Team, Tower.F(TEXT("size"), 1.2f));
			}
		}

		void CentreLine(float Radius) const
		{
			const FKeys C = L.At(TEXT("centre_line"));
			const float W = C.F(TEXT("width_m"), 0.f), H = C.F(TEXT("height_m"), 0.02f), Off = C.F(TEXT("offset_m"), 1.1f);
			if (W <= 0.f) { return; }
			const float Start = FMath::Sqrt(FMath::Max(Radius * Radius - Off * Off, 0.f)) + 0.6f;
			const float Length = Out.Half - Start;
			const FFrame F{Out, FVector2D::ZeroVector, 0.f};
			for (const float X : {-1.f, 1.f})
			{
				for (const float Z : {-1.f, 1.f})
				{
					F.Box(EBSPvpMat::Plaque, FVector(W, H, Length), FVector(X * Off, H * 0.5, Z * (Start + Length * 0.5)));
				}
			}
		}

		/** Contreforts à deux ressauts devant chaque pilier de la Fonderie, corbeaux sous la corniche, bannières. */
		void Ramparts(int32 Bays) const
		{
			const FKeys R = L.At(TEXT("ramparts"));
			// `fonderie_decor.gd` : face des piliers à 1,6 − 1,8 / 2 m du muret, haut du mur à 12,5 m
			constexpr double Face = 0.7;
			constexpr double WallTop = 12.5;
			const double Slope = R.F(TEXT("weathering_m"), 0.7f);
			const double LowW = R.F(TEXT("tier_low.0"), 2.f), Y0 = R.F(TEXT("tier_low.1"), 4.2f), Z0 = R.F(TEXT("tier_low.2"), 0.02f);
			const double HighW = R.F(TEXT("tier_high.0"), 1.7f), Y1 = R.F(TEXT("tier_high.1"), 8.6f), Z1 = R.F(TEXT("tier_high.2"), 0.32f);
			const FVector Corbel(R.F(TEXT("corbel.0"), 0.34f), R.F(TEXT("corbel.1"), 0.5f), R.F(TEXT("corbel.2"), 0.4f));
			const int32 Corbels = FMath::Max(1, static_cast<int32>(Out.Half * 2.f / FMath::Max(R.F(TEXT("corbel_every_m"), 1.1f), 0.3f)));
			const double Bay = Out.Half * 2.0 / FMath::Max(Bays, 1);
			for (int32 s = 0; s < 4; ++s)
			{
				const float Yaw = 90.f * static_cast<float>(s);
				const FFrame F{Out, Spin(0.0, Out.Half, Yaw), Yaw};
				for (int32 i = 1; i < Bays; ++i)
				{
					const double X = -Out.Half + Bay * i;
					F.Add(FBSPvpPart::EShape::Extrude, EBSPvpMat::Pierre, FVector(X, 0.0, 0.0), FVector(LowW, 0.0, 0.0)).Profile =
						{FVector2D(Z0, 0.0), FVector2D(Z0, Y0), FVector2D(Z1, Y0 + Slope), FVector2D(Face, Y0 + Slope), FVector2D(Face, 0.0)};
					F.Add(FBSPvpPart::EShape::Extrude, EBSPvpMat::Pierre, FVector(X, 0.0, 0.0), FVector(HighW, 0.0, 0.0)).Profile =
						{FVector2D(Z1, Y0 + Slope), FVector2D(Z1, Y1), FVector2D(Face, Y1 + Slope * 1.4), FVector2D(Face, Y0 + Slope)};
					const FVector Top = F.World(FVector(X, Y1 - R.F(TEXT("banner_drop_m"), 0.25f), Z1 - R.F(TEXT("banner_gap_m"), 0.05f)));
					if (FMath::Abs(Top.X) > 1.5)
					{
						const FVector2D In = Spin(0.0, -1.0, Yaw);
						Banner(Top, In, Top.X < 0.0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu, R.F(TEXT("banner_size"), 1.3f));
					}
				}
				for (int32 k = 0; k <= Corbels; ++k)
				{
					F.Box(EBSPvpMat::Pierre, Corbel, FVector(-Out.Half + k * (Out.Half * 2.0 / Corbels), WallTop - 0.35 - Corbel.Y * 0.5, Face - Corbel.Z * 0.5));
				}
			}
		}

		static double Hash(int32 A, int32 B)
		{
			const double V = FMath::Sin(A * 12.9898 + B * 78.233) * 43758.5453;
			const double Part = V - static_cast<double>(static_cast<int64>(V));
			return Part < 0.0 ? Part + 1.0 : Part;
		}

		/** Voies de wagonnets et tas d'éclats, en miroir ; rien ne dépasse 0,25 m, aucune collision. */
		void Yard(const FKeys& Y) const
		{
			const float Gauge = Y.F(TEXT("gauge_m"), 1.f), Step = FMath::Max(Y.F(TEXT("sleeper_step_m"), 0.85f), 0.3f);
			const int32 Curve = FMath::Max(1, static_cast<int32>(Y.F(TEXT("curve_steps"), 6.f)));
			const FKeys Tracks = Y.At(TEXT("tracks"));
			for (const FString& Id : Y.Kids(TEXT("tracks")))
			{
				for (const float Mirror : {1.f, -1.f})
				{
					TArray<FVector2D> Ctrl;
					for (const FString& P : Tracks.Src.Children(Tracks.Prefix + Id))
					{
						const FKeys Pt = Tracks.At(Id).At(P);
						Ctrl.Add(FVector2D(Pt.F(TEXT("0"), 0.f) * Mirror, Pt.F(TEXT("1"), 0.f)));
					}
					Track(Smooth(Ctrl, Curve), Gauge, Step);
				}
			}
			const FKeys Piles = Y.At(TEXT("piles"));
			int32 Seed = 0;
			for (const FString& Id : Y.Kids(TEXT("piles")))
			{
				for (const float Mirror : {1.f, -1.f})
				{
					const FKeys P = Piles.At(Id);
					Pile(FVector2D(P.F(TEXT("0"), 0.f) * Mirror, P.F(TEXT("1"), 0.f)), P.F(TEXT("2"), 0.7f), ++Seed);
				}
			}
		}

		static FVector2D Mix(const FVector2D& A, const FVector2D& B, double T) { return FVector2D(A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T); }

		/** Chaque angle devient un arc de Bézier : pas de cassure de rail. */
		static TArray<FVector2D> Smooth(const TArray<FVector2D>& Ctrl, int32 Steps)
		{
			TArray<FVector2D> Pts;
			if (Ctrl.Num() < 2) { return Pts; }
			Pts.Add(Ctrl[0]);
			for (int32 i = 1; i < Ctrl.Num() - 1; ++i)
			{
				const FVector2D A = Mix(Ctrl[i], Ctrl[i - 1], 0.5), B = Mix(Ctrl[i], Ctrl[i + 1], 0.5);
				for (int32 k = 0; k <= Steps; ++k)
				{
					const double T = static_cast<double>(k) / Steps;
					Pts.Add(Mix(Mix(A, Ctrl[i], T), Mix(Ctrl[i], B, T), T));
				}
			}
			Pts.Add(Ctrl.Last());
			return Pts;
		}

		void Track(const TArray<FVector2D>& Pts, float Gauge, float Step) const
		{
			double Carry = 0.0;
			for (int32 i = 0; i + 1 < Pts.Num(); ++i)
			{
				const FVector2D D = Pts[i + 1] - Pts[i];
				const double Len = D.Size();
				if (Len < 0.01) { continue; }
				const float Yaw = static_cast<float>(FMath::Atan2(D.X, D.Y) / Rad);
				const FFrame F{Out, Mix(Pts[i], Pts[i + 1], 0.5), Yaw};
				for (const double S : {-0.5, 0.5})
				{
					F.Box(EBSPvpMat::Fer, FVector(0.16, 0.024, Len + 0.04), FVector(Gauge * S, 0.012, 0.0));
					F.Box(EBSPvpMat::Fer, FVector(0.04, 0.06, Len + 0.04), FVector(Gauge * S, 0.05, 0.0));
					F.Box(EBSPvpMat::Fer, FVector(0.075, 0.03, Len + 0.04), FVector(Gauge * S, 0.09, 0.0));
				}
				double X = Carry;
				for (; X < Len; X += Step)
				{
					FFrame{Out, Mix(Pts[i], Pts[i + 1], X / Len), Yaw}.Box(EBSPvpMat::Plaque, FVector(Gauge + 0.55, 0.05, 0.22), FVector(0.0, 0.01, 0.0));
				}
				Carry = X - Len;
			}
		}

		void Pile(const FVector2D& At, float Radius, int32 Seed) const
		{
			const int32 Count = 4 + static_cast<int32>(Hash(Seed, 0) * 5.0);
			for (int32 k = 0; k < Count; ++k)
			{
				const double A = Hash(Seed, k * 3 + 1) * 2.0 * PI, Dist = Radius * FMath::Sqrt(Hash(Seed, k * 3 + 2));
				const double Sz = 0.1 + 0.22 * Hash(Seed, k * 3 + 3);
				const FFrame F{Out, FVector2D(At.X + FMath::Cos(A) * Dist, At.Y + FMath::Sin(A) * Dist), static_cast<float>(Hash(Seed, k + 70) * 360.0)};
				F.Add(FBSPvpPart::EShape::Prism, EBSPvpMat::Pierre, FVector(0.0, -0.02, 0.0),
					FVector(Sz, Sz * (0.4 + 0.35 * Hash(Seed, k + 40)), Sz * (0.35 + 0.3 * Hash(Seed, k + 60)))).Sides = 5 + static_cast<int32>(Hash(Seed, k + 50) * 3.0);
			}
		}
	};

	/** Distance signée d'un point au bord d'une collision, au sol. */
	float ToCollider(const FVector2D& P, const FBSPvpCollider& C)
	{
		const double Dx = P.X - C.Center.X, Dz = P.Y - C.Center.Z;
		if (C.Radius > 0.f) { return static_cast<float>(FMath::Sqrt(Dx * Dx + Dz * Dz)) - C.Radius; }
		const FVector2D Q = Spin(Dx, Dz, -C.YawDeg);
		const double Ox = FMath::Abs(Q.X) - C.Size.X * 0.5, Oz = FMath::Abs(Q.Y) - C.Size.Z * 0.5;
		const double Px = Ox > 0.0 ? Ox : 0.0, Pz = Oz > 0.0 ? Oz : 0.0;
		return static_cast<float>(FMath::Sqrt(Px * Px + Pz * Pz) + (Ox > Oz ? (Ox < 0.0 ? Ox : 0.0) : (Oz < 0.0 ? Oz : 0.0)));
	}
}

FBSDebordementLayout FBSDebordementLayout::Build(const IBSPvpNumbers& Arena, const FBSDebordementConfig& Deb, int32 BayCount)
{
	using namespace BSDebordementLayoutImpl;
	FBSDebordementLayout Out;
	const FKeys Root{Arena, FString()};
	const FKeys L = Root.At(TEXT("layout"));
	Out.Half = Root.F(TEXT("half"), 40.f);
	Out.WallHeight = Root.F(TEXT("wall.height"), 6.f);
	Out.WallThickness = Root.F(TEXT("wall.thickness"), 4.f);

	FBSPvpArenaLook& K = Out.Look;
	K.BreachColor = L.S(TEXT("breach_color"), TEXT("#9DB2C6"));
	K.GlowClosed = L.F(TEXT("breach_glow.closed"), K.GlowClosed);
	K.GlowOpen = L.F(TEXT("breach_glow.open"), K.GlowOpen);
	K.GlowWarn = L.F(TEXT("breach_glow.warn"), K.GlowWarn);
	K.LightClosed = L.F(TEXT("breach_glow.light_closed"), K.LightClosed);
	K.LightOpen = L.F(TEXT("breach_glow.light_open"), K.LightOpen);
	K.CurtainAlpha = L.F(TEXT("curtain_alpha"), K.CurtainAlpha);
	K.BannerAspect = L.F(TEXT("emblem.banner_aspect"), K.BannerAspect);
	K.ChargeSize = L.F(TEXT("emblem.charge_size"), K.ChargeSize);
	K.ClothAlly = L.S(TEXT("emblem.cloth.ally"), TEXT("#3A5068"));
	K.ClothEnemy = L.S(TEXT("emblem.cloth.enemy"), TEXT("#7E5E48"));
	K.ChargeAlly = L.S(TEXT("emblem.charge.ally"), TEXT("#D6DEE6"));
	K.ChargeEnemy = L.S(TEXT("emblem.charge.enemy"), TEXT("#B0AAA2"));
	K.MatTint[0] = L.S(TEXT("materials.plaque.tint"), TEXT("#57585A"));
	K.MatTint[1] = L.S(TEXT("materials.fer.tint"), TEXT("#6A6E75"));
	K.MatTint[2] = L.S(TEXT("materials.pierre.tint"), TEXT("#4E5157"));
	K.PitFireColor = L.S(TEXT("pit_fire.flame_colors.0"), TEXT("#E8782A"));
	K.PitFireEnergy = L.F(TEXT("pit_fire.flame_energy"), 1.f);
	const FKeys Tame = Root.At(TEXT("decor_tame"));
	K.AlcoveColor = Tame.S(TEXT("alcove_color"), TEXT("#6F7F99"));
	K.AlcoveMult = Tame.F(TEXT("alcove_mult"), 1.f);
	K.ForgeMult = Tame.F(TEXT("forge_mult"), 1.f);
	K.ForgeColdM = Tame.F(TEXT("forge_cold_m"), 0.f);
	K.SteamClearM = Tame.F(TEXT("steam_clear_m"), 0.f);
	K.DoorColor = Tame.S(TEXT("door_color"), TEXT("#6A5A4A"));
	K.DoorMult = Tame.F(TEXT("door_mult"), 1.f);

	FBSPvpPaths& Ways = Out.Paths;
	Ways.PitRadius = L.F(TEXT("pit_radius"), 11.f);
	Ways.GapWidth = L.F(TEXT("gap_width"), 4.f);
	Ways.PitGapWidth = L.F(TEXT("pit_gap_width"), 4.f);
	for (const FString& Id : L.Kids(TEXT("gaps_z"))) { Ways.GapsZ.Add(L.At(TEXT("gaps_z")).F(*Id, 0.f)); }
	auto Round = [&Ways](const FVector2D& C, float R, bool bPit = false)
	{
		FBSPvpObstacle& O = Ways.Obstacles.AddDefaulted_GetRef();
		O.C = C;
		O.R = R;
		O.bPit = bPit;
	};
	for (const FString& Id : Root.Kids(TEXT("plinths")))
	{
		const FKeys P = Root.At(TEXT("plinths")).At(Id);
		FPlinth& Row = Out.Plinths.AddDefaulted_GetRef();
		Row.At = FVector2D(P.F(TEXT("pos.0"), 0.f), P.F(TEXT("pos.1"), 0.f));
		Row.Radius = P.F(TEXT("radius"), 1.f);
		Row.Height = P.F(TEXT("height"), 0.6f);
		Round(Row.At, Row.Radius);
	}
	for (const FString& Id : Root.Kids(TEXT("islands.items")))
	{
		const FKeys P = Root.At(TEXT("islands.items")).At(Id);
		FIsland& Row = Out.Islands.AddDefaulted_GetRef();
		Row.Kind = P.S(TEXT("kind"), TEXT("caisses"));
		Row.At = FVector2D(P.F(TEXT("pos.0"), 0.f), P.F(TEXT("pos.1"), 0.f));
		Row.YawDeg = P.F(TEXT("rot_deg"), 0.f);
		Row.Size = FVector(P.F(TEXT("size.0"), 1.f), P.F(TEXT("size.1"), 1.f), P.F(TEXT("size.2"), 1.f));
		Round(Row.At, static_cast<float>(Row.Size.X > Row.Size.Z ? Row.Size.X : Row.Size.Z) * 0.5f);
	}
	const float FanalR = FMath::Max(Deb.FanalRadius, L.F(TEXT("fanal_stirrups.radius"), 0.f) + L.F(TEXT("fanal_stirrups.size.0"), 0.f) * 0.5f);
	Round(BSDebordementRules::FanalPos(EBSPvpTeam::Rouge, Deb), FanalR);
	Round(BSDebordementRules::FanalPos(EBSPvpTeam::Bleu, Deb), FanalR);
	Round(FVector2D::ZeroVector, Ways.PitRadius, true);

	const FBuilder B{Out, L, L.F(TEXT("wall_thickness"), 0.5f), L.F(TEXT("collision_height"), 6.f), L.F(TEXT("visible_height"), 1.4f)};
	// Mur droit en x = 0, de la fosse au muret, coupé aux Brèches
	for (const float Dir : {1.f, -1.f})
	{
		TArray<float> Stops;
		for (const float Z : Ways.GapsZ)
		{
			if (Z * Dir > 0.f) { Stops.Add(Z); }
		}
		Stops.Sort([](float X, float Y) { return FMath::Abs(X) < FMath::Abs(Y); });
		float From = Ways.PitRadius * Dir;
		for (const float Z : Stops)
		{
			B.Wall(FVector2D(0.0, From), FVector2D(0.0, Z - Dir * Ways.GapWidth * 0.5f), false);
			B.Gate(FVector2D(0.0, Z), Ways.GapWidth);
			From = Z + Dir * Ways.GapWidth * 0.5f;
		}
		B.Wall(FVector2D(0.0, From), FVector2D(0.0, (Out.Half + 1.f) * Dir), false);
	}
	B.Pit(Ways.PitRadius);
	B.Fanal(EBSPvpTeam::Rouge, Deb);
	B.Fanal(EBSPvpTeam::Bleu, Deb);
	B.CentreLine(Ways.PitRadius);
	B.Ramparts(BayCount);
	B.Yard(Root.At(TEXT("yard")));
	return Out;
}

bool FBSDebordementLayout::IsNearFanal(const FVector& AtCm, float RadiusM) const
{
	for (const FBSPvpCollider& C : Colliders)
	{
		const FVector Off = AtCm - BSArenaSpace::ToUnreal(C.Center);
		if (C.Fanal >= 0 && C.Radius > 0.f && FVector2D(Off.X, Off.Y).Size() < RadiusM * 100.f) { return true; }
	}
	return false;
}

bool FBSDebordementLayout::Quiets(const FString& Module, const FVector& AtCm) const
{
	if (Module == TEXT("vapeur")) { return IsNearFanal(AtCm, Look.SteamClearM); }
	return (Module == TEXT("flamme") || Module == TEXT("escarbilles")) && IsNearFanal(AtCm, Look.ForgeColdM);
}

float FBSDebordementLayout::Clearance(const FVector2D& P, bool bOpen) const
{
	using namespace BSDebordementLayoutImpl;
	const double Edge = Half - (FMath::Abs(P.X) > FMath::Abs(P.Y) ? FMath::Abs(P.X) : FMath::Abs(P.Y));
	float Best = static_cast<float>(Edge);
	for (const FBSPvpCollider& C : Colliders)
	{
		if (C.Barrier < 0 || !bOpen) { Best = FMath::Min(Best, ToCollider(P, C)); }
	}
	for (const FPlinth& Row : Plinths)
	{
		Best = FMath::Min(Best, static_cast<float>((P - Row.At).Size()) - Row.Radius);
	}
	for (const FIsland& Row : Islands)
	{
		FBSPvpCollider C;
		C.Center = FVector(Row.At.X, 0.0, Row.At.Y);
		C.Size = Row.Size;
		C.YawDeg = Row.YawDeg;
		Best = FMath::Min(Best, ToCollider(P, C));
	}
	return Best;
}

bool FBSDebordementLayout::IsReachable(const FVector2D& From, const FVector2D& To, float Radius, bool bOpen) const
{
	constexpr double Cell = 0.25;
	const int32 N = static_cast<int32>(Half * 2.0 / Cell) + 1;
	auto Index = [this, N](const FVector2D& P)
	{
		const int32 X = FMath::Clamp(static_cast<int32>((P.X + Half) / Cell + 0.5), 0, N - 1);
		const int32 Y = FMath::Clamp(static_cast<int32>((P.Y + Half) / Cell + 0.5), 0, N - 1);
		return Y * N + X;
	};
	TArray<uint8> Seen;
	for (int32 i = 0; i < N * N; ++i) { Seen.Add(0); }
	TArray<int32> Queue;
	const int32 Goal = Index(To);
	Queue.Add(Index(From));
	Seen[Queue[0]] = 1;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 Cur = Queue[Head];
		if (Cur == Goal) { return true; }
		const int32 X = Cur % N, Y = Cur / N;
		for (int32 d = 0; d < 4; ++d)
		{
			const int32 Nx = X + (d == 0 ? 1 : (d == 1 ? -1 : 0)), Ny = Y + (d == 2 ? 1 : (d == 3 ? -1 : 0));
			if (Nx < 0 || Ny < 0 || Nx >= N || Ny >= N || Seen[Ny * N + Nx]) { continue; }
			Seen[Ny * N + Nx] = 1;
			if (Clearance(FVector2D(Nx * Cell - Half, Ny * Cell - Half), bOpen) >= Radius) { Queue.Add(Ny * N + Nx); }
		}
	}
	return false;
}

TArray<FVector2D> BSPvpEmblem::ShapePoints(bool bAlly)
{
	if (bAlly)
	{
		return {FVector2D(-0.42, 0.44), FVector2D(0.42, 0.44), FVector2D(0.42, 0.0), FVector2D(0.28, -0.28),
			FVector2D(0.0, -0.48), FVector2D(-0.28, -0.28), FVector2D(-0.42, 0.0)};
	}
	return {FVector2D(0.0, 0.5), FVector2D(0.5, 0.0), FVector2D(0.0, -0.5), FVector2D(-0.5, 0.0)};
}

void FBSPvpGateAnimator::Tick(float Dt)
{
	const float Goal = bOpen ? 1.f : 0.f;
	K = Goal > K ? FMath::Min(Goal, K + Dt * 1.1f) : FMath::Max(Goal, K - Dt * 1.1f);
	Pulse = bWarn ? Pulse + Dt * 6.f : 0.f;
}

float FBSPvpGateAnimator::Drop() const { return FMath::Pow(K, 2.2f); }

float FBSPvpGateAnimator::Glow(const FBSPvpArenaLook& Look) const
{
	if (bWarn) { return FMath::Lerp(Look.GlowClosed, Look.GlowWarn, 0.5f + 0.5f * FMath::Sin(Pulse)); }
	return bOpen ? Look.GlowOpen : Look.GlowClosed;
}

float FBSPvpGateAnimator::Light(const FBSPvpArenaLook& Look) const
{
	return FMath::Lerp(Look.LightClosed, Look.LightOpen, K) * (bWarn ? 1.5f : 1.f);
}

float FBSPvpGateAnimator::Curtain(const FBSPvpArenaLook& Look) const
{
	if (bOpen) { return 0.f; }
	return Look.CurtainAlpha * (bWarn ? 1.5f + 0.5f * FMath::Sin(Pulse) : 1.f);
}
