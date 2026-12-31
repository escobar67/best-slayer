#include "Vfx/BSHubPortal.h"

#include "Vfx/BSAaaTear.h"

namespace BSHubPortal
{
	namespace
	{
		constexpr float FullTurn = 6.2831853f;
		constexpr float DeepCm = 900.f;
		constexpr int32 Around = 36;
		const FVector2D Crisp(0.0, -1.0);
		const FVector2D Solid(0.5, 10.5);

		/** Trait déchiré par le bruit de la matière : travers, long, graine. */
		FVector2D Torn(float Across, float Along, int32 Seed) { return FVector2D(Across, FMath::Clamp(Along, 0.f, 0.999f) + 10.f * static_cast<float>(1 + Seed % 8)); }

		/** Réglages de la déchirure tenue par l'anneau (clés de vfx.json > gate_tear), à la taille de l'ouverture. */
		FBSVfxSheet HeldTear(const FPortal& Portal)
		{
			FBSVfxSheet Sheet;
			const auto Set = [&Sheet](const TCHAR* Key, float Value) { Sheet.Json.AddNumber(Key, Value); };
			Set(TEXT("lift_m"), 0.f);
			Set(TEXT("height_m"), Portal.HalfTall * 0.0186f);
			Set(TEXT("half_width_m"), Portal.HalfWide * 0.0050f);
			Set(TEXT("zigzag_m"), Portal.HalfWide * 0.0013f);
			Set(TEXT("breath"), 0.12f);
			Set(TEXT("surge_wide"), 0.f);
			Set(TEXT("surge_s"), 0.45f);
			Set(TEXT("near_hide_m"), 0.f);
			Set(TEXT("near_full_m"), 0.5f);
			Set(TEXT("core_white"), 0.5f);
			Set(TEXT("smoke"), 0.f);
			Set(TEXT("storm"), 0.3f);
			Set(TEXT("edge_energy"), 1.7f);
			Set(TEXT("fringe_m"), 0.55f);
			Set(TEXT("arc_energy"), 3.4f);
			Set(TEXT("arc_width_cm"), 1.6f);
			Set(TEXT("arcs"), 6.f);
			Set(TEXT("shards"), 16.f);
			Set(TEXT("embers"), 14.f);
			return Sheet;
		}
	}

	FVector Seen(const FPortal& Portal, float Angle, float Radius, float DepthCm, const FVector& Camera)
	{
		const FVector Rim = Portal.Heart + Portal.Side * static_cast<double>(FMath::Cos(Angle) * Radius * Portal.HalfWide)
			+ FVector(0, 0, static_cast<double>(FMath::Sin(Angle) * Radius * Portal.HalfTall));
		const double Eye = FVector::DotProduct(Camera - Portal.Heart, Portal.Out);
		if (Eye <= 50.0)
		{
			return Rim;
		}
		// De biais, l'autre côté perd de la profondeur : il glisse, sans jamais passer derrière l'anneau
		const double X = FVector::DotProduct(Camera - Portal.Heart, Portal.Side) / static_cast<double>(FMath::Max(Portal.HalfWide, 1.f));
		const double Z = (Camera.Z - Portal.Heart.Z) / static_cast<double>(FMath::Max(Portal.HalfTall, 1.f));
		const double Aside = FMath::Sqrt(X * X + Z * Z);
		constexpr double Slide = 0.42;
		const double Room = Aside > Slide ? Slide * Eye / (Aside - Slide) : static_cast<double>(DeepCm);
		const double Depth = static_cast<double>(DepthCm) * FMath::Min(Room / static_cast<double>(DeepCm), 1.0);
		return Camera + (Rim - Portal.Out * Depth - Camera) * (Eye / (Eye + Depth));
	}

	void Draw(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FPortal& Portal, const FVector& Camera)
	{
		if (FVector::DotProduct(Camera - Portal.Heart, Portal.Out) <= 0.0)
		{
			return;
		}
		const float T = Portal.TimeS;
		const FLinearColor Body = Portal.Color;
		const FLinearColor Pale = BSVfxMath::Mix(Body, FLinearColor(1.f, 1.f, 1.f), 0.55f);
		const FLinearColor Night(Body.R * 0.03f, Body.G * 0.03f, Body.B * 0.045f);
		const auto Lit = [&Portal](const FLinearColor& C, float Energy) { return BSVfxMath::WithAlpha(C, FMath::Clamp(Energy / FMath::Max(Portal.EnergyRef, 0.1f), 0.f, 1.f)); };
		// Repère de l'ouverture : X et Z de −1 à 1, toujours dans l'anneau
		const auto Flat = [&Portal](float X, float Z) { return Portal.Heart + Portal.Side * static_cast<double>(X * Portal.HalfWide) + FVector(0, 0, static_cast<double>(Z * Portal.HalfTall)); };
		const auto Edge = [&Flat](float A, float R) { return Flat(FMath::Cos(A) * R, FMath::Sin(A) * R); };
		// La pierre du fond ferme la Porte : tout ce qui a du volume est rabattu dans le plan de l'ouverture, jamais sur l'anneau
		const auto InPlane = [&](const FBSVfxMesh& Loose, FBSVfxMesh& Into)
		{
			const int32 First = Into.Vertices.Num();
			for (int32 K = 0; K < Loose.Vertices.Num(); ++K)
			{
				const FVector D = Loose.Vertices[K] - Portal.Heart;
				const float X = static_cast<float>(FVector::DotProduct(D, Portal.Side)) / Portal.HalfWide, Z = static_cast<float>(D.Z) / Portal.HalfTall;
				const float Far = FMath::Sqrt(X * X + Z * Z), Hold = Far > 0.985f ? 0.985f / Far : 1.f;
				Into.Vertices.Add(Flat(X * Hold, Z * Hold));
				Into.Colors.Add(Loose.Colors[K]);
				Into.UVs.Add(Loose.UVs[K]);
			}
			for (const int32 K : Loose.Triangles) { Into.Triangles.Add(First + K); }
		};

		// 1. Le ciel d'orage de l'arène, presque noir : l'éclair doit rester la seule chose vive
		const FLinearColor Ink = BSVfxMath::WithAlpha(Night, 0.97f);
		for (int32 I = 0; I < Around; ++I)
		{
			const float A0 = FullTurn * static_cast<float>(I) / static_cast<float>(Around), A1 = FullTurn * static_cast<float>(I + 1) / static_cast<float>(Around);
			Dust.Tri(Portal.Heart, Edge(A0, 1.f), Edge(A1, 1.f), Ink, Ink, Ink, Solid, Solid, Solid);
		}
		// Coup de foudre lointain, de temps en temps : les nuées s'allument par derrière
		const float Bolt = T * 0.31f;
		const int32 Clap = FMath::FloorToInt(Bolt);
		const float Flash = Portal.bCalm ? 0.f : FMath::Exp(-(Bolt - static_cast<float>(Clap)) * 9.f) * FMath::Lerp(0.3f, 1.f, BSVfxMath::Hash(Clap, 81));
		const float FlashX = 1.3f * (BSVfxMath::Hash(Clap, 82) - 0.5f);
		constexpr int32 Clouds = 16;
		for (int32 C = 0; C < Clouds; ++C)
		{
			const float Depth = DeepCm * FMath::Lerp(0.35f, 1.f, BSVfxMath::Hash(C, 20));
			const FVector D = Seen(Portal, 0.f, 0.f, Depth, Camera) - Portal.Heart;
			const float Run = T * FMath::Lerp(0.02f, 0.05f, BSVfxMath::Hash(C, 21)) + BSVfxMath::Hash(C, 22);
			const float X = FMath::Lerp(-1.5f, 1.5f, Run - static_cast<float>(FMath::FloorToInt(Run))) + static_cast<float>(FVector::DotProduct(D, Portal.Side)) / Portal.HalfWide;
			const float Z = FMath::Lerp(-0.9f, 0.95f, (static_cast<float>(C) + BSVfxMath::Hash(C, 23)) / static_cast<float>(Clouds)) + static_cast<float>(D.Z) / Portal.HalfTall;
			const float Long = FMath::Lerp(0.45f, 0.85f, BSVfxMath::Hash(C, 24)), High = FMath::Lerp(0.12f, 0.26f, BSVfxMath::Hash(C, 25)), Slope = 0.5f * (BSVfxMath::Hash(C, 26) - 0.5f);
			constexpr int32 Steps = 8;
			for (int32 K = 0; K < Steps; ++K)
			{
				const float A = static_cast<float>(K) / static_cast<float>(Steps), B = static_cast<float>(K + 1) / static_cast<float>(Steps);
				const auto P = [&](float V, float W)
				{
					const float Px = FMath::Clamp(X + Long * (2.f * V - 1.f), -0.98f, 0.98f), Room = FMath::Sqrt(1.f - Px * Px) * 0.98f;
					return Flat(Px, FMath::Clamp(Z + Slope * (2.f * V - 1.f) + 0.06f * FMath::Sin(5.f * V + static_cast<float>(C)) + High * W, -Room, Room));
				};
				const auto Tone = [&](float V) { return Lit(Body, (0.012f + 0.2f * Flash * FMath::Exp(-FMath::Square((X - FlashX) * 1.6f))) * FMath::Sin(PI * V)); };
				Glow.Quad(P(A, -1.f), P(A, 1.f), P(B, 1.f), P(B, -1.f), Tone(A), Tone(A), Tone(B), Tone(B), Torn(-1.f, A, C), Torn(1.f, A, C), Torn(1.f, B, C), Torn(-1.f, B, C));
			}
		}

		// 2. La déchirure, tenue debout au milieu de l'anneau : la même que les portes des vagues, dans la teinte du parvis
		const FBSVfxSheet Held = HeldTear(Portal);
		BSAaaTear::FTear Tear;
		Tear.Foot = Flat(0.f, -0.93f);
		Tear.Toward = Portal.Out;
		Tear.Color = Body;
		Tear.TimeS = T + 1.f; // jamais le coup de l'annonce : elle est là depuis toujours
		Tear.Open = BSAaaTear::OpenAt(Held, T + 9.f);
		Tear.EnergyRef = Portal.EnergyRef;
		Tear.Seed = 4;
		Tear.bCalm = Portal.bCalm;
		{
			FBSVfxMesh LooseGlow, LooseDust;
			BSAaaTear::Draw(LooseGlow, LooseDust, Held, Tear, Camera);
			InPlane(LooseDust, Dust);
			InPlane(LooseGlow, Glow);
		}

		// 3. Les pierres la retiennent : de longs arcs sautent des claveaux jusqu'aux lèvres
		constexpr int32 Arcs = 3;
		for (int32 I = 0; I < Arcs; ++I)
		{
			const float Run = T * (Portal.bCalm ? 0.35f : 1.5f) * FMath::Lerp(0.7f, 1.3f, BSVfxMath::Hash(I, 51)) + BSVfxMath::Hash(I, 52);
			const int32 Life = FMath::FloorToInt(Run);
			const float U = Run - static_cast<float>(Life);
			const int32 Path = I * 101 + (Life % 89) * 7;
			// Un claveau de gauche, un de droite, à tour de rôle ; ni la clé ni le seuil, que la déchirure touche déjà
			const float Rise = FMath::Lerp(-0.95f, 0.95f, BSVfxMath::Hash(Path, 53));
			const float A = I % 2 == 0 ? Rise : PI - Rise;
			const float Power = 3.6f * (Portal.bCalm ? 0.5f * FMath::Sin(PI * U) : (1.f - U) * (1.f - U));
			const float Reach = FMath::Min(Portal.HalfWide, Portal.HalfTall);
			FBSVfxMesh Loose;
			BSAaaTear::Arc(Loose, Edge(A, 0.98f), Flat((I % 2 == 0 ? 0.36f : -0.36f) * FMath::Cos(0.9f * FMath::Sin(A)), FMath::Sin(A) * 0.7f + 0.3f * (BSVfxMath::Hash(Path, 54) - 0.5f)), Camera, Reach * 0.07f, Reach * 0.006f, Path,
				Lit(Pale, Power), Lit(Body, Power * 0.3f), true);
			InPlane(Loose, Glow);
		}

		// 4. Escarbilles qui viennent de l'arène vers le parvis : droit vers l'œil, elles grossissent
		constexpr int32 Motes = 20;
		const FVector Up(0, 0, 1);
		for (int32 I = 0; I < Motes; ++I)
		{
			const float Run = T * FMath::Lerp(0.07f, 0.16f, BSVfxMath::Hash(I, 32)) + BSVfxMath::Hash(I, 33);
			const float U = Run - static_cast<float>(FMath::FloorToInt(Run));
			const float A = FullTurn * BSVfxMath::Hash(I, 34), R = FMath::Lerp(0.1f, 0.94f, BSVfxMath::Hash(I, 35) * (0.3f + 0.7f * U));
			const FVector C = Seen(Portal, A, R, DeepCm * (1.f - U), Camera);
			const double Size = static_cast<double>(FMath::Lerp(1.2f, 3.6f, U * U) * FMath::Lerp(0.6f, 1.3f, BSVfxMath::Hash(I, 36)));
			const FLinearColor Shine = Lit(Pale, 1.8f * FMath::Clamp(U * 4.f, 0.f, 1.f) * FMath::Clamp((1.f - U) * 6.f, 0.f, 1.f));
			Glow.Quad(C - Portal.Side * Size, C + Up * Size, C + Portal.Side * Size, C - Up * Size, Shine, Shine, Shine, Shine, Crisp, Crisp, Crisp, Crisp);
		}

		// 5. La lueur que la pierre reçoit : un liseré qui meurt vers l'intérieur, inégal d'un claveau à l'autre
		for (int32 I = 0; I < Around; ++I)
		{
			const auto Wave = [&](int32 J) { return 0.12f + 0.88f * FMath::Square(0.5f + 0.5f * FMath::Sin(FullTurn * 3.f * static_cast<float>(J) / static_cast<float>(Around) - T * 0.7f)) * FMath::Lerp(0.3f, 0.7f, BSVfxMath::Hash(J % Around, 43)); };
			const float A0 = FullTurn * static_cast<float>(I) / static_cast<float>(Around), A1 = FullTurn * static_cast<float>(I + 1) / static_cast<float>(Around);
			const FLinearColor Gone = Lit(Body, 0.f);
			Glow.Quad(Edge(A0, 0.8f), Edge(A1, 0.8f), Edge(A1, 1.f), Edge(A0, 1.f), Gone, Gone, Lit(Body, 0.15f * Wave(I + 1)), Lit(Body, 0.15f * Wave(I)), Crisp, Crisp, Crisp, Crisp);
		}
	}
}
