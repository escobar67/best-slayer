#include "Vfx/BSBuildForms.h"

#include "Items/BSItemEffects.h"
#include "Vfx/BSFormMatter.h"
#include "Vfx/BSVfxRecipes.h"

namespace BSBuildFormsDetail
{
	using BSFormMatter::FPen;
	using BSFormMatter::FShard;
	using BSFormMatter::FSlashPoint;
	using BSFormMatter::Roll;

	const FVector Sky(0, 0, 1);

	FVector Between(const FVector& A, const FVector& B, float T) { return A + (B - A) * static_cast<double>(T); }
	float Ease(float T) { const float K = 1.f - FMath::Clamp(T, 0.f, 1.f); return 1.f - K * K * K; }

	/** Repère d'un coup : l'axe, et son travers penché comme l'arc d'origine (FBSVfxSim::BuildBlade). */
	void SwingAxes(const FBSFormSwing& S, FVector& F, FVector& Lat)
	{
		F = S.Dir.IsNearlyZero() ? FVector(1, 0, 0) : S.Dir.GetSafeNormal();
		const FVector Lat0 = FVector::CrossProduct(FMath::Abs(F.Z) > 0.95 ? FVector(1, 0, 0) : Sky, F).GetSafeNormal();
		const FVector Up0 = FVector::CrossProduct(F, Lat0);
		const float Tilt = FMath::DegreesToRadians(S.TiltDeg);
		Lat = Lat0 * static_cast<double>(FMath::Cos(Tilt)) + Up0 * static_cast<double>(FMath::Sin(Tilt));
	}

	/** Point de l'arc d'un coup, T de 0 à 1. */
	FVector OnArc(const FBSFormSwing& S, const FVector& F, const FVector& Lat, float R, float Half, float T, FVector& OutDir)
	{
		const float A = FMath::DegreesToRadians(FMath::Lerp(-Half, Half, T)) * S.Side;
		OutDir = F * static_cast<double>(FMath::Cos(A)) + Lat * static_cast<double>(FMath::Sin(A));
		return S.Center + OutDir * static_cast<double>(R);
	}

	/** Présence d'une pièce qui naît à Born (0 à 1 de la vie du coup), puis s'éteint. */
	float Blink(float L, float Born, float Lasts)
	{
		const float K = (L - Born) / FMath::Max(Lasts, 0.01f);
		return K <= 0.f || K >= 1.f ? 0.f : FMath::Min(K / 0.15f, 1.f) * (1.f - K * K);
	}

	/** De combien écarter une pièce, sur le côté de l'écran, pour qu'elle laisse voir le corps debout en Body. Rien à faire si elle est derrière lui. */
	FVector Aside(const FVector& Eye, const FVector& Body, const FVector& Base, const FVector& X, float Length)
	{
		constexpr double Girth = 62.0;
		const FVector Gaze = BSVfxMath::Flat(Body - Eye);
		const FVector Right(-Gaze.Y, Gaze.X, 0.0);
		const double Depth = FVector::DotProduct(Body - Eye, Gaze);
		const FVector Mid = Base + X * static_cast<double>(Length * 0.5f) - Body;
		const double Way = FVector::DotProduct(Mid, Right) < 0.0 ? -1.0 : 1.0;
		double Push = 0.0;
		for (int32 I = 0; I <= 6; ++I)
		{
			const FVector P = Base + X * static_cast<double>(Length * static_cast<float>(I) / 6.f) - Eye;
			const double Near = FVector::DotProduct(P, Gaze);
			if (Near <= 1.0 || Near > Depth + 20.0) { continue; }
			Push = FMath::Max(Push, Girth * FMath::Min(Near / FMath::Max(Depth, 1.0), 1.0) - FVector::DotProduct(P, Right) * Way);
		}
		return Right * (Way * Push);
	}

	/** Pièce plate face à l'œil, d'axe X depuis Base. */
	FShard Facing(const FPen& Pen, const FVector& Base, const FVector& X)
	{
		FShard P;
		P.Base = Base;
		P.X = X;
		P.Y = FVector::CrossProduct(X, (Base + X * 60.0 - Pen.Eye).GetSafeNormal()).GetSafeNormal();
		P.Z = FVector::CrossProduct(X, P.Y);
		return P;
	}

	/**
	 * Croissant d'un tranchant, tourné vers l'œil : vu de derrière le héros, un arc à plat ne serait qu'un trait. Lift : décalage vers le haut ;
	 * WideCm : voile derrière le fil, au milieu de l'arc.
	 */
	template <typename FShow>
	void Crescent(const FPen& Pen, const FBSFormSwing& S, const FVector& F, const FVector& Lat, float R, float HalfDeg, float WideCm, float Lift, float Energy, int32 Seed, FShow Show)
	{
		constexpr int32 N = 30;
		TArray<FSlashPoint> Path;
		FVector P[N + 1];
		FVector Unused;
		for (int32 I = 0; I <= N; ++I) { P[I] = OnArc(S, F, Lat, R, HalfDeg, static_cast<float>(I) / N, Unused) + Sky * static_cast<double>(Lift); }
		for (int32 I = 0; I <= N; ++I)
		{
			const float T = static_cast<float>(I) / N;
			const FVector Along = (P[FMath::Min(I + 1, N)] - P[FMath::Max(I - 1, 0)]).GetSafeNormal();
			FVector Out = FVector::CrossProduct(Along, (P[I] - Pen.Eye).GetSafeNormal()).GetSafeNormal();
			if (Out.Z > 0.0) { Out = Out * -1.0; }
			FSlashPoint Q;
			Q.P = P[I];
			Q.Back = Out * static_cast<double>(FMath::Max(WideCm * FMath::Pow(FMath::Max(FMath::Sin(PI * T), 0.f), 0.8f), 0.3f));
			// Aux deux bouts le fil s'éteint : aucun trait ne se ferme
			Q.Show = Show(T) * FMath::Min(FMath::Min(T, 1.f - T) / 0.16f, 1.f);
			Path.Add(Q);
		}
		BSFormMatter::Slash(Pen, Path, Pen.C.Core, Pen.C.Body, 2.2f, Energy, Seed);
	}

	/** Lame de l'Aube : un seul grand arc plein, son écho réduit à un fil, et trois rais inégaux. Sous l'arc, on voit les ennemis. */
	void StrokeDawn(const FPen& Pen, const FBSFormSwing& S, float L, float Loud, int32 Seed)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		constexpr float Sweep = 0.34f;
		const float Head = FMath::Min(L / Sweep, 1.f) * 1.08f;
		const auto Show = [&](float T) { return (1.f - BSVfxMath::SmoothStep(Head - 0.06f, Head + 0.01f, T)) * BSVfxMath::SmoothStep(L * 1.3f - 0.5f, L * 1.3f - 0.12f, T) * (1.f - L * L); };
		const float Half = S.HalfDeg > 120.f ? 110.f : S.HalfDeg;
		const float Wide = (S.bFinisher ? 31.f : 28.f) * S.Weight;
		const float Energy = (S.bFinisher ? 2.7f : 2.4f) * Loud;
		Crescent(Pen, S, F, Lat, S.ReachCm, Half, Wide, 26.f, Energy, Seed, Show);
		Crescent(Pen, S, F, Lat, S.ReachCm * 0.86f, Half * 0.8f, 3.f, -24.f, Energy * 0.34f, Seed + 3, Show);
		constexpr int32 Rays = 3; // avec les deux du demi-soleil, cinq au plus sur le troisième coup
		for (int32 I = 0; I < Rays; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f + 0.5f * (Roll(Seed, I) - 0.5f)) / static_cast<float>(Rays);
			const float K = FMath::Min(Blink(L, T * Sweep, 0.5f), Show(T) * 1.4f);
			if (K <= 0.02f) { continue; }
			FVector D;
			const FVector Root = OnArc(S, F, Lat, S.ReachCm, Half, T, D) + Sky * 27.0;
			const FVector Aim = (Sky + Lat * static_cast<double>((T - 0.5f) * 1.5f * S.Side + 0.25f * (Roll(Seed, 20 + I) - 0.5f))).GetSafeNormal();
			const float Big = 0.35f + 0.65f * Roll(Seed, 10 + I);
			BSFormMatter::Ray(Pen, Root, Aim, (S.bFinisher ? 92.f : 58.f) * Big * S.Weight * Ease((L - T * Sweep) / 0.2f), 4.f + 5.f * Big, Energy * 0.6f * K);
		}
	}

	/** Reine des Braises : des lames de braise se rabattent comme une aile, inégales, et se consument ; le milieu reste vide, on y voit les ennemis. */
	void StrokeWings(const FPen& Pen, const FBSFormSwing& S, float L, float Loud, int32 Seed)
	{
		const FVector F = BSVfxMath::Flat(S.Dir);
		const FVector Right(-F.Y, F.X, 0.0);
		const float Beat = Ease(L / 0.5f);
		const int32 Plumes = S.bFinisher ? 5 : 4;
		for (const double Way : {-1.0, 1.0})
		{
			// Un coup simple n'abat que l'aile de sa main ; le final abat les deux
			if (!S.bFinisher && Way * static_cast<double>(S.Side) < 0.0) { continue; }
			for (int32 I = 0; I < Plumes; ++I)
			{
				const int32 Id = Seed * 17 + I + (Way < 0.0 ? 50 : 0);
				const float K = static_cast<float>(I) / static_cast<float>(Plumes - 1);
				const float Born = 0.05f * static_cast<float>(I) + 0.06f * Roll(Id, 1);
				if (L <= Born) { continue; }
				const float Lift = FMath::DegreesToRadians(FMath::Lerp(78.f, 34.f, K) - FMath::Lerp(58.f, 48.f, K) * Beat + 15.f * (Roll(Id, 2) - 0.5f));
				const FVector D = (Right * (Way * static_cast<double>(FMath::Cos(Lift))) + Sky * static_cast<double>(FMath::Sin(Lift)) + F * static_cast<double>(0.55f * Beat)).GetSafeNormal();
				FShard P = Facing(Pen, S.Center + D * static_cast<double>(74.f + 16.f * Roll(Id, 3)) + Sky * static_cast<double>(26.f - 22.f * K), D);
				P.Length = (S.bFinisher ? 122.f : 96.f) * (1.f - 0.3f * K) * (0.55f + 0.55f * Roll(Id, 4)) * (0.3f + 0.7f * Ease((L - Born) / 0.2f));
				P.Width = (S.bFinisher ? 15.f : 13.f) * (0.65f + 0.6f * Roll(Id, 5));
				P.Thick = P.Width * 0.5f;
				P.Bend = (14.f + 24.f * Roll(Id, 6)) * (P.Y.Z < 0.0 ? 1.f : -1.f);
				P.Root = 0.35f;
				P.Light = 1.2f * (0.5f + 0.5f * Loud);
				P.Burnt = BSVfxMath::SmoothStep(0.38f + 0.2f * Roll(Id, 7), 0.86f + 0.14f * Roll(Id, 8), L);
				P.Seed = Id;
				if (P.Burnt < 0.97f) { BSFormMatter::Ember(Pen, P); }
			}
		}
	}

	/** Pan de muraille debout, maçonné et crénelé. Up : part montée ; il redescend dans le sol. */
	void Wall(const FPen& Pen, const FVector& Foot, const FVector& Face, float Up, float WideCm, float HighCm, float Light, int32 Seed)
	{
		if (Up <= 0.02f) { return; }
		FShard B;
		B.Base = Foot - Sky * static_cast<double>(HighCm * 1.2f * (1.f - Up));
		B.X = Sky;
		B.Y = FVector(-Face.Y, Face.X, 0.0);
		B.Z = Face;
		B.Length = HighCm;
		B.Width = WideCm * (0.9f + 0.2f * Roll(Seed, 1));
		B.Thick = 26.f;
		B.Light = Light;
		B.Block = 1.2f; // un pan dressé vit un tiers de seconde : des blocs plus gros se lisent mieux, et coûtent moins
		B.Seed = Seed;
		BSFormMatter::Masonry(Pen, B, 1.f, FMath::Clamp(FMath::RoundToInt(WideCm / 26.f), 2, 6));
	}

	float RiseOf(float L, float Born, float Lasts)
	{
		const float K = (L - Born) / FMath::Max(Lasts, 0.01f);
		if (K <= 0.f || K >= 1.f) { return 0.f; }
		return Ease(K / 0.18f) * (1.f - BSVfxMath::SmoothStep(0.62f, 1.f, K));
	}

	/** Citadelle vivante : des pans de rempart se dressent sur l'arc du coup, bas au milieu, plus hauts sur les côtés. */
	void StrokeWall(const FPen& Pen, const FBSFormSwing& S, float L, float Loud, int32 Seed)
	{
		const FVector F = BSVfxMath::Flat(S.Dir);
		const int32 N = S.bFinisher ? 5 : 3;
		for (int32 I = 0; I < N; ++I)
		{
			const float T = (static_cast<float>(I) + 0.5f) / static_cast<float>(N);
			const float Order = S.bFinisher ? FMath::Abs(T - 0.5f) * 2.f : S.Side > 0.f ? T : 1.f - T;
			// Devant le héros, le mur s'arrête au genou : sa base dit la largeur frappée, et l'on voit les ennemis derrière
			const float Edge = FMath::Abs(T - 0.5f) * 2.f;
			const FVector D = BSVfxMath::Yaw(F, FMath::Lerp(-S.HalfDeg, S.HalfDeg, T));
			FVector Foot = S.Center + D * static_cast<double>(S.ReachCm);
			Foot.Z = static_cast<double>(S.FloorZ);
			const int32 Id = Seed * 11 + I;
			Wall(Pen, Foot, D * -1.0, RiseOf(L, Order * 0.2f, 0.8f), S.bFinisher ? 76.f : 64.f, FMath::Lerp(40.f, S.bFinisher ? 88.f : 60.f, Edge * Edge) * (0.85f + 0.3f * Roll(Id, 2)), Loud, Id);
		}
	}

	/** Spectre de Demain : l'aiguille d'un cadran balaie le coup ; une seconde, plus courte, la suit en retard. Quelques graduations restent. */
	void StrokeHands(const FPen& Pen, const FBSFormSwing& S, float L, float Loud, int32 Seed)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		const float Half = FMath::Min(S.HalfDeg, 100.f);
		for (int32 Which = 0; Which < 2; ++Which)
		{
			const float Born = 0.3f * static_cast<float>(Which);
			const float K = (L - Born) / 0.42f;
			if (K <= 0.f || K >= 1.6f) { continue; }
			const float T = Ease(K), Gone = BSVfxMath::SmoothStep(0.95f, 1.6f, K);
			const float Reach = S.ReachCm * (Which == 0 ? 1.06f : 0.74f);
			FVector D;
			OnArc(S, F, Lat, 1.f, Half, T, D);
			// Le moyeu naît hors du corps, et l'aiguille s'écarte s'il le faut : elle ne passe jamais entre l'héroïne et l'œil
			constexpr float Hub = 78.f;
			const float Long = (Reach - Hub) * (1.f - 0.25f * Gone);
			const FVector Root = S.Center + D * static_cast<double>(Hub);
			FShard P = Facing(Pen, Root + Aside(Pen.Eye, S.Center, Root - D * static_cast<double>(Long * 0.25f), D, Long * 1.25f), D);
			P.Length = Long;
			P.Width = (Which == 0 ? 32.f : 34.f) * (1.f - Gone);
			P.Thick = 9.f;
			P.Light = 1.05f * Loud;
			P.Seed = Seed + Which;
			if (P.Width > 1.5f) { BSFormMatter::Hand(Pen, P); }
			// Sa pointe file un trait fin, son corps n'en laisse aucun
			const auto Show = [&](float V) { return BSVfxMath::SmoothStep(T - 0.55f, T - 0.05f, V) * (V <= T ? 1.f : 0.f) * (1.f - Gone); };
			Crescent(Pen, S, F, Lat, Reach, Half, 22.f, 0.f, 2.3f * Loud * (Which == 0 ? 1.f : 0.6f), Seed + Which * 2, Show);
		}
		const int32 Ticks = S.bFinisher ? 9 : 7;
		for (int32 I = 0; I < Ticks; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Ticks - 1);
			const bool bHour = I % 3 == 0;
			const float K = Blink(L, T * 0.24f, 0.55f + 0.2f * Roll(Seed, I));
			FVector D;
			const FVector At = OnArc(S, F, Lat, S.ReachCm * 1.04f + (bHour ? 34.f : 17.f), Half, T, D);
			BSFormMatter::Ray(Pen, At, D * -1.0, bHour ? 34.f : 17.f, bHour ? 3.4f : 2.2f, (bHour ? 2.4f : 1.4f) * K * Loud);
		}
	}

	/** Arcaniste : des cristaux inégaux poussent le long du coup, puis rentrent ; un fil mince les relie. */
	void StrokeFacets(const FPen& Pen, const FBSFormSwing& S, float L, float Loud, int32 Seed)
	{
		FVector F, Lat;
		SwingAxes(S, F, Lat);
		const float Half = FMath::Min(S.HalfDeg, 100.f);
		const int32 Count = S.bFinisher ? 6 : 4;
		const auto Show = [&](float T) { return BSVfxMath::SmoothStep(T * 0.3f - 0.03f, T * 0.3f + 0.05f, L) * (1.f - BSVfxMath::SmoothStep(0.3f + 0.3f * T, 0.65f + 0.3f * T, L)); };
		Crescent(Pen, S, F, Lat, S.ReachCm, Half, 24.f, 0.f, 1.4f * Loud, Seed, Show);
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 Id = Seed * 13 + I;
			const float T = (static_cast<float>(I) + 0.5f + 0.4f * (Roll(Id, 1) - 0.5f)) / static_cast<float>(Count);
			const float Born = 0.3f * T;
			const float Grown = Ease((L - Born) / 0.16f) * (1.f - BSVfxMath::SmoothStep(0.5f + 0.25f * T, 0.72f + 0.28f * T, L));
			if (L <= Born || Grown <= 0.03f) { continue; }
			FVector D;
			const FVector At = OnArc(S, F, Lat, S.ReachCm, Half, T, D);
			FShard P = Facing(Pen, At, (Sky + Lat * static_cast<double>((T - 0.5f) * 1.2f * S.Side + 0.35f * (Roll(Id, 2) - 0.5f)) + D * 0.25).GetSafeNormal());
			P.Length = (S.bFinisher ? 104.f : 78.f) * (0.45f + 0.65f * Roll(Id, 3)) * Grown;
			P.Width = P.Length * (0.2f + 0.07f * Roll(Id, 4)) * FMath::Min(Grown * 1.5f, 1.f);
			P.Base = At - P.X * static_cast<double>(P.Length * 0.4f);
			P.Light = 1.5f * Loud;
			P.Seed = Id;
			BSFormMatter::Crystal(Pen, P);
		}
	}

	EBSFormMatter MatterOf(const FString& Text, bool& bKnown)
	{
		bKnown = true;
		if (Text == TEXT("steel")) { return EBSFormMatter::Steel; }
		if (Text == TEXT("ember")) { return EBSFormMatter::Ember; }
		if (Text == TEXT("stone")) { return EBSFormMatter::Stone; }
		if (Text == TEXT("hand")) { return EBSFormMatter::Hand; }
		if (Text == TEXT("crystal")) { return EBSFormMatter::Crystal; }
		bKnown = false;
		return EBSFormMatter::Steel;
	}

	EBSFormAnchor AnchorOf(const FString& Text, bool& bKnown)
	{
		bKnown = true;
		if (Text == TEXT("weapon")) { return EBSFormAnchor::Weapon; }
		if (Text == TEXT("crown")) { return EBSFormAnchor::Crown; }
		if (Text == TEXT("walls")) { return EBSFormAnchor::Walls; }
		if (Text == TEXT("heels")) { return EBSFormAnchor::Heels; }
		if (Text == TEXT("shoulder")) { return EBSFormAnchor::Shoulder; }
		bKnown = false;
		return EBSFormAnchor::Weapon;
	}

	float HueOf(const FLinearColor& C, float& OutSat)
	{
		const float Max = FMath::Max(C.R, FMath::Max(C.G, C.B)), Min = FMath::Min(C.R, FMath::Min(C.G, C.B));
		const float D = Max - Min;
		OutSat = Max > 1e-5f ? D / Max : 0.f;
		if (D < 1e-5f) { return 0.f; }
		const float H = Max == C.R ? (C.G - C.B) / D : Max == C.G ? 2.f + (C.B - C.R) / D : 4.f + (C.R - C.G) / D;
		return BSVfxMath::Wrap(H * 60.f, 360.f);
	}
}

bool FBSFormBook::Load(const FBSFlatJson& Json, TArray<FString>& OutErrors)
{
	using namespace BSBuildFormsDetail;
	const int32 Before = OutErrors.Num();
	Forms.Reset();
	const FString File = TEXT("formes_armes.json > ");
	const int32 Count = Json.ArrayNum(TEXT("forms"));
	for (int32 I = 0; I < Count; ++I)
	{
		const FString Root = FBSFlatJson::Key(FString(TEXT("forms")), I) + TEXT(".");
		const auto N = [&](const TCHAR* Key, float Or) { return Json.NumberOr(Root + Key, Or); };
		FBSFormDef D;
		D.Id = Json.TextOr(Root + TEXT("id"), FString());
		bool bKnown = false;
		D.Anchor = AnchorOf(Json.TextOr(Root + TEXT("anchor"), FString()), bKnown);
		if (D.Id.IsEmpty() || !bKnown) { OutErrors.Add(File + Root + TEXT("id, anchor : absent ou inconnu")); }
		D.bHeroTint = Json.BoolOr(Root + TEXT("hero_tint"), true);
		D.Color = Json.TextOr(Root + TEXT("color"), D.Color);
		D.Tint = N(TEXT("tint"), D.Tint);
		D.Steel = N(TEXT("steel"), D.Steel);
		D.OpenS = FMath::Max(N(TEXT("open_s"), D.OpenS), 0.05f);
		D.Stroke = Json.TextOr(Root + TEXT("stroke"), FString());
		D.bReplaces = Json.BoolOr(Root + TEXT("replaces"), false);
		D.StrokeS = FMath::Max(N(TEXT("stroke_s"), D.StrokeS), 0.05f);
		D.Gesture = Json.TextOr(Root + TEXT("gesture"), FString());
		D.Flight = Json.TextOr(Root + TEXT("flight"), FString());
		D.FlightS = FMath::Max(N(TEXT("flight_s"), D.FlightS), 0.05f);
		const int32 Num = Json.ArrayNum(Root + TEXT("pieces"));
		for (int32 K = 0; K < Num; ++K)
		{
			const FString Piece = FBSFlatJson::Key(Root + TEXT("pieces"), K) + TEXT(".");
			const auto P = [&](const TCHAR* Key, float Or) { return Json.NumberOr(Piece + Key, Or); };
			const auto V = [&](const TCHAR* Key)
			{
				const TArray<float> Xyz = Json.Numbers(Piece + Key);
				return Xyz.Num() == 3 ? FVector(Xyz[0], Xyz[1], Xyz[2]) : FVector::ZeroVector;
			};
			FBSFormPiece S;
			S.At = V(TEXT("at"));
			S.Step = V(TEXT("step"));
			S.Angle = P(TEXT("angle"), 0.f);
			S.Tilt = P(TEXT("tilt"), 0.f);
			S.Length = P(TEXT("length"), 0.f);
			S.Width = P(TEXT("width"), S.Width);
			S.Thick = P(TEXT("thick"), S.Thick);
			S.Bend = P(TEXT("bend"), 0.f);
			S.Root = P(TEXT("root"), S.Root);
			S.Tip = P(TEXT("tip"), S.Tip);
			S.bMirror = Json.BoolOr(Piece + TEXT("mirror"), false);
			S.Count = FMath::Clamp(Json.IntOr(Piece + TEXT("count"), 1), 1, 12);
			S.Fan = P(TEXT("fan"), 0.f);
			S.Grow = P(TEXT("grow"), 1.f);
			S.Delay = FMath::Clamp(P(TEXT("delay"), 0.f), 0.f, 0.9f);
			S.Light = P(TEXT("light"), S.Light);
			S.Core = P(TEXT("core"), 0.f);
			S.Merlons = FMath::Clamp(Json.IntOr(Piece + TEXT("merlons"), 0), 0, 6);
			bool bMade = false;
			S.Matter = MatterOf(Json.TextOr(Piece + TEXT("matter"), FString()), bMade);
			if (!bMade) { OutErrors.Add(File + Piece + TEXT("matter : absent ou inconnu")); }
			S.Drift = P(TEXT("drift"), 0.f);
			if (S.Length <= 0.f) { OutErrors.Add(File + Piece + TEXT("length : doit être positif")); }
			D.Pieces.Add(S);
		}
		if (Num == 0) { OutErrors.Add(File + Root + TEXT("pieces : liste vide")); }
		Forms.Add(D);
	}
	if (Count == 0) { OutErrors.Add(File + TEXT("forms : liste absente")); }
	return OutErrors.Num() == Before;
}

const FBSFormDef* FBSFormBook::Find(const FString& Id) const
{
	for (const FBSFormDef& D : Forms)
	{
		if (D.Id == Id) { return &D; }
	}
	return nullptr;
}

FString BSBuildForms::FormOf(const FString& SourceId)
{
	const FString Prefix = TEXT("transfo:");
	return SourceId.StartsWith(Prefix) ? SourceId.Mid(Prefix.Len(), SourceId.Len() - Prefix.Len()) : FString();
}

bool BSBuildForms::IsRiftViolet(const FLinearColor& C)
{
	float Sat = 0.f;
	const float Hue = BSBuildFormsDetail::HueOf(C, Sat);
	return Sat > 0.3f && Hue > 245.f && Hue < 312.f;
}

FBSFormPalette BSBuildForms::PaletteOf(const FBSFormDef& Def, const FBSVfxConfig& Cfg, const FString& HeroId, const FLinearColor& Own)
{
	const FBSVfxRamp& Ramp = HeroId == TEXT("severe") ? Cfg.SevereRamp : HeroId == TEXT("breche") ? Cfg.BrecheRamp : HeroId == TEXT("demain_9") ? Cfg.DemainRamp : Cfg.FantassinRamp;
	const FLinearColor White(1.f, 1.f, 1.f), Black(0.f, 0.f, 0.f);
	FBSFormPalette P;
	P.Body = Def.bHeroTint ? Ramp.Body : Own;
	P.Core = Def.bHeroTint ? Ramp.Core : BSVfxMath::Mix(Own, White, 0.7f);
	if (IsRiftViolet(P.Body)) { P.Body = IsRiftViolet(P.Core) ? Cfg.Metal : P.Core; }
	if (IsRiftViolet(P.Core)) { P.Core = BSVfxMath::Mix(P.Body, White, 0.7f); }
	P.Deep = BSVfxMath::Mix(P.Body, Black, 0.62f);
	P.Matter = BSVfxMath::Mix(FLinearColor(Def.Steel, Def.Steel * 1.02f, Def.Steel * 1.06f), P.Body, Def.Tint);
	P.Matter.A = 1.f;
	return P;
}

void BSBuildForms::Forge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const TArray<FBSFormHold>& Holds, const FBSFormPalette& Colors)
{
	for (const FBSFormHold& H : Holds)
	{
		FBSVfxEmit E;
		E.Count = FMath::Max(22 / FMath::Max(Holds.Num(), 1), 8);
		E.Speed = 1.1f;
		E.Size = 0.9f;
		E.Life = 1.1f;
		E.Radius = 16.f;
		Sim.Burst(Cfg.Bursts.Sparks, E, H.At + H.Along * 50.0, (H.Along + FVector(0, 0, 0.6)).GetSafeNormal(), BSVfxMath::Mix(Colors.Body, Colors.Core, 0.5f));
		E.Count = 6;
		E.DelayS = 0.22f;
		Sim.Burst(Cfg.Bursts.Embers, E, H.At + H.Along * 90.0, FVector(0, 0, 1), Colors.Body);
	}
	if (Holds.Num() == 0) { return; }
	FBSVfxLight L;
	L.At = Holds[0].At + Holds[0].Along * 60.0;
	L.Color = Colors.Body;
	L.Energy = 3.2f;
	L.RangeCm = 520.f;
	L.Rise = 0.18f;
	L.Life = 0.75f;
	Sim.Add(L);
}

void BSBuildForms::Trail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FBSFormPalette& Colors)
{
	const FVector Way = To - From;
	const FVector D = BSVfxMath::Flat(Way);
	for (int32 I = 0; I < 3; ++I)
	{
		FBSVfxEmit E;
		E.Count = 5;
		E.Speed = 0.7f;
		E.Size = 0.8f;
		E.Life = 0.8f;
		E.Radius = 30.f;
		E.DelayS = 0.07f * static_cast<float>(I);
		Sim.Burst(Cfg.Bursts.Sparks, E, From + Way * (0.25 + 0.3 * I), (D * 0.5 + FVector(0, 0, 1)).GetSafeNormal(), BSVfxMath::Mix(Colors.Body, Colors.Core, 0.4f));
	}
	FBSVfxLight L;
	L.At = From + Way * 0.4 + FVector(0, 0, 60);
	L.Color = Colors.Body;
	L.Energy = 2.6f;
	L.RangeCm = 420.f;
	L.Life = 0.3f;
	Sim.Add(L);
}

bool FBSFormShow::Wear(const FBSFormDef& Def, const FBSFormPalette& Colors)
{
	for (FWorn& W : Worn)
	{
		if (W.Def.Id == Def.Id)
		{
			W.Colors = Colors; // couleurs relues : le mode daltonien a pu changer
			return false;
		}
	}
	FWorn W;
	W.Def = Def;
	W.Colors = Colors;
	Worn.Add(W);
	return true;
}

float FBSFormShow::Opened(int32 I) const
{
	return FMath::Clamp(Worn[I].Age / Worn[I].Def.OpenS, 0.f, 1.f);
}

int32 FBSFormShow::Speaker() const
{
	// L'éveil parle d'abord ; les facettes d'une famille ne se dessinent que sans lui
	int32 Best = -1;
	for (int32 I = 0; I < Worn.Num(); ++I)
	{
		if (!Worn[I].Def.Stroke.IsEmpty() && (Best == -1 || (Worn[I].Def.bReplaces && !Worn[Best].Def.bReplaces) || (Worn[I].Def.bHeroTint && !Worn[Best].Def.bHeroTint))) { Best = I; }
	}
	return Best;
}

bool FBSFormShow::Replaces() const
{
	const int32 Best = Speaker();
	return Best != -1 && Worn[Best].Def.bReplaces;
}

bool FBSFormShow::Swing(const FBSFormSwing& S)
{
	const int32 Best = Speaker();
	if (Best == -1) { return false; }
	FStroke K;
	K.Form = Best;
	K.S = S;
	K.Life = Worn[Best].Def.StrokeS * (S.bFinisher ? 1.2f : 1.f);
	K.Seed = ++Serial;
	if (Strokes.Num() >= MaxStrokes) { Strokes.RemoveAt(0); }
	Strokes.Add(K);
	return Worn[Best].Def.bReplaces;
}

bool FBSFormShow::Cue(const FBSItemCue& Cue, FVector& OutFrom, FVector& OutTo, int32& OutForm)
{
	for (int32 I = 0; I < Worn.Num(); ++I)
	{
		if (Worn[I].Def.Gesture.IsEmpty() || !(Worn[I].Def.Gesture == Cue.Effect)) { continue; }
		OutForm = I;
		OutFrom = Cue.From * 100.0;
		OutTo = Cue.To * 100.0;
		if (Cue.Shape == EBSItemCue::Ready) { return true; } // l'arme elle-même annonce le geste
		FFlight F;
		F.Form = I;
		F.From = OutFrom;
		F.To = OutTo;
		F.Radius = Cue.Radius * 100.f;
		F.Life = Worn[I].Def.FlightS;
		F.Seed = ++Serial;
		if (Flights.Num() >= MaxFlights) { Flights.RemoveAt(0); }
		Flights.Add(F);
		if (Worn[I].Def.Anchor == EBSFormAnchor::Shoulder) { Regrow = 0.f; }
		return true;
	}
	return false;
}

void FBSFormShow::Tick(float Dt)
{
	Clock += Dt;
	Regrow += Dt;
	for (FWorn& W : Worn) { W.Age += Dt; }
	for (int32 I = Strokes.Num() - 1; I >= 0; --I)
	{
		Strokes[I].Age += Dt;
		if (Strokes[I].Age >= Strokes[I].Life) { Strokes.RemoveAt(I); }
	}
	for (int32 I = Flights.Num() - 1; I >= 0; --I)
	{
		Flights[I].Age += Dt;
		if (Flights[I].Age >= Flights[I].Life) { Flights.RemoveAt(I); }
	}
}

void FBSFormShow::Draw(const FBSFormView& View, FBSVfxMesh& Glow, FBSVfxMesh& Solid, FBSVfxMesh* Veil) const
{
	using namespace BSBuildFormsDetail;
	const FVector& Eye = View.Eye;
	const auto PenOf = [&](const FWorn& W, const FVector& At)
	{
		FPen Pen{Glow, Solid, Eye, View.EnergyRef, W.Colors};
		Pen.Clock = Clock;
		Pen.Veil = Veil;
		Pen.Density = FMath::Clamp(View.Density, 0.f, 1.f);
		Pen.Near = View.Sim ? View.Sim->EyeFade(At, Eye, 0.f, false) : 1.f;
		return Pen;
	};
	for (int32 Index = 0; View.bBody && Index < Worn.Num(); ++Index)
	{
		const FWorn& W = Worn[Index];
		const float Open = Opened(Index);
		for (int32 HoldAt = 0; HoldAt < W.Holds.Num(); ++HoldAt)
		{
			const FBSFormHold& H = W.Holds[HoldAt];
			const FPen Pen = PenOf(W, H.At);
			const FVector X = H.Along.GetSafeNormal();
			FVector Y = H.bFaceEye ? FVector::CrossProduct((Eye - H.At).GetSafeNormal(), X).GetSafeNormal() : (H.Side - X * FVector::DotProduct(H.Side, X)).GetSafeNormal();
			if (Y.IsNearlyZero())
			{
				FVector Unused;
				BSVfxMath::Basis(X, Y, Unused);
			}
			// Deux talons en miroir : la grande aiguille est en haut des deux côtés
			if (W.Def.Anchor == EBSFormAnchor::Heels && FVector::DotProduct(Y, H.Side) < 0.0) { Y = Y * -1.0; }
			// Le premier rempart est à gauche : sa tour se range dehors, comme celle de droite
			if (W.Def.Anchor == EBSFormAnchor::Walls && HoldAt == 0) { Y = Y * -1.0; }
			const FVector Z = FVector::CrossProduct(X, Y);
			for (int32 PieceAt = 0; PieceAt < W.Def.Pieces.Num(); ++PieceAt)
			{
				const FBSFormPiece& P = W.Def.Pieces[PieceAt];
				for (int32 K = 0; K < P.Count; ++K)
				{
					// Chaque pièce sort à son tour, dépasse un peu sa taille, puis se pose
					const float Local = FMath::Clamp((Open - P.Delay) / FMath::Max(1.f - P.Delay - 0.25f, 0.2f), 0.f, 1.f);
					const float Pop = Local <= 0.f ? 0.f : Ease(Local) + 0.22f * FMath::Sin(PI * Local) * (1.f - Local);
					const float Back = W.Def.Anchor == EBSFormAnchor::Shoulder ? Ease((Regrow - 0.25f - 0.12f * static_cast<float>(K)) / 0.5f) : 1.f;
					if (Pop <= 0.01f || Back <= 0.01f) { continue; }
					for (int32 Way = 0; Way < (P.bMirror ? 2 : 1); ++Way)
					{
						const double M = Way == 0 ? 1.0 : -1.0;
						const double Float = static_cast<double>(P.Drift * FMath::Sin(Clock * 2.1f + 1.7f * static_cast<float>(K) + 0.9f * static_cast<float>(PieceAt) + static_cast<float>(HoldAt)));
						const float A = FMath::DegreesToRadians(P.Angle + P.Fan * static_cast<float>(K));
						const float Tl = FMath::DegreesToRadians(P.Tilt);
						const FVector At = P.At + P.Step * static_cast<double>(K);
						FShard S;
						S.Base = H.At + (X * (At.X + Float) + Y * (At.Y * M) + Z * At.Z) * static_cast<double>(H.Scale);
						S.X = (X * static_cast<double>(FMath::Cos(A) * FMath::Cos(Tl)) + Y * (M * static_cast<double>(FMath::Sin(A) * FMath::Cos(Tl))) + Z * static_cast<double>(FMath::Sin(Tl))).GetSafeNormal();
						S.Y = (Y * (M * static_cast<double>(FMath::Cos(A))) - X * static_cast<double>(FMath::Sin(A))).GetSafeNormal();
						S.Z = FVector::CrossProduct(S.X, S.Y);
						const float Size = FMath::Pow(P.Grow, static_cast<float>(K)) * H.Scale;
						const bool bWall = P.Matter == EBSFormMatter::Stone;
						const float Grown = bWall ? 1.f : Pop;
						S.Length = P.Length * Size * Grown * Back;
						S.Width = P.Width * FMath::Min(Size, 1.15f) * FMath::Min(0.4f + 0.6f * Grown, 1.1f);
						S.Thick = P.Thick;
						S.Bend = P.Bend * Size * Grown;
						S.Root = P.Root;
						S.Tip = P.Tip;
						S.Light = P.Light;
						S.Core = P.Core;
						S.Forge = 1.f - BSVfxMath::SmoothStep(0.45f, 1.f, Open);
						S.Seed = 1 + PieceAt * 37 + K * 11 + Way * 5 + HoldAt * 101;
						switch (P.Matter)
						{
						case EBSFormMatter::Ember: BSFormMatter::Ember(Pen, S); break;
						case EBSFormMatter::Stone: BSFormMatter::Masonry(Pen, S, Local, P.Merlons); break;
						case EBSFormMatter::Hand: BSFormMatter::Hand(Pen, S); break;
						case EBSFormMatter::Crystal: BSFormMatter::Crystal(Pen, S); break;
						default: BSFormMatter::Steel(Pen, S); break;
						}
					}
				}
			}
		}
	}
	for (const FStroke& K : Strokes)
	{
		if (!Worn.IsValidIndex(K.Form)) { continue; }
		const FWorn& W = Worn[K.Form];
		const FPen Pen = PenOf(W, K.S.Center + BSVfxMath::Flat(K.S.Dir) * static_cast<double>(K.S.ReachCm * 0.5f));
		const float L = FMath::Clamp(K.Age / K.Life, 0.f, 1.f);
		const float Loud = 1.f - 0.5f * View.Calm * BSVfxMath::SmoothStep(0.15f, 0.45f, L);
		if (W.Def.Stroke == TEXT("aube")) { StrokeDawn(Pen, K.S, L, Loud, K.Seed); }
		else if (W.Def.Stroke == TEXT("ailes")) { StrokeWings(Pen, K.S, L, Loud, K.Seed); }
		else if (W.Def.Stroke == TEXT("muraille")) { StrokeWall(Pen, K.S, L, Loud, K.Seed); }
		else if (W.Def.Stroke == TEXT("aiguilles")) { StrokeHands(Pen, K.S, L, Loud, K.Seed); }
		else if (W.Def.Stroke == TEXT("prismes")) { StrokeFacets(Pen, K.S, L, Loud, K.Seed); }
	}
	for (const FFlight& Q : Flights)
	{
		if (!Worn.IsValidIndex(Q.Form)) { continue; }
		const FWorn& W = Worn[Q.Form];
		const float L = FMath::Clamp(Q.Age / Q.Life, 0.f, 1.f);
		const float Loud = 1.f - 0.4f * View.Calm;
		const FVector D = BSVfxMath::Flat(Q.To - Q.From);
		const FVector Side(-D.Y, D.X, 0.0);
		const FVector Now = Between(Q.From, Q.To, FMath::Pow(FMath::Clamp(L * 1.05f, 0.f, 1.f), 0.8f));
		if (W.Def.Flight == TEXT("soleil"))
		{
			// Un demi-soleil bas se lève derrière la cible : un fil fin, ouvert en haut, et rien devant les ennemis
			const float K = FMath::Min(L / 0.12f, 1.f) * (1.f - BSVfxMath::SmoothStep(0.75f, 1.f, L)) * Loud;
			const float R = Q.Radius * (0.9f + 0.6f * Ease(L / 0.4f));
			constexpr float Low = 0.62f;
			const FVector Far = Between(Now, Q.To, 0.6f);
			const FVector Heart(Far.X, Far.Y, Now.Z - 80.0);
			const FPen Pen = PenOf(W, Heart);
			for (const float Way : {-1.f, 1.f})
			{
				constexpr int32 N = 14;
				TArray<FSlashPoint> Path;
				for (int32 I = 0; I <= N; ++I)
				{
					const float T = static_cast<float>(I) / N;
					const float A = FMath::DegreesToRadians(Way * FMath::Lerp(90.f, 20.f, T));
					const FVector Dir = Sky * static_cast<double>(FMath::Cos(A) * Low) + Side * static_cast<double>(FMath::Sin(A));
					FSlashPoint P;
					P.P = Heart + Dir * static_cast<double>(R);
					P.Back = Dir * static_cast<double>(-R * 0.05f);
					P.Show = K * FMath::Min(FMath::Min(T / 0.2f, (1.f - T) / 0.45f), 1.f);
					Path.Add(P);
				}
				BSFormMatter::Slash(Pen, Path, Pen.C.Core, Pen.C.Body, 2.4f, 2.2f, Q.Seed + (Way > 0.f ? 1 : 0));
			}
			for (int32 I = 0; I < 2; ++I)
			{
				const float A = FMath::DegreesToRadians(-52.f + 104.f * static_cast<float>(I) + 18.f * (Roll(Q.Seed, I) - 0.5f));
				const FVector Way = Sky * static_cast<double>(FMath::Cos(A) * Low) + Side * static_cast<double>(FMath::Sin(A));
				const float Big = 0.25f + 0.75f * Roll(Q.Seed, 10 + I);
				BSFormMatter::Ray(Pen, Heart + Way * static_cast<double>(R * 1.05f), Way, R * 0.5f * Big, R * 0.04f * (0.6f + Big), 1.3f * K);
			}
		}
		else if (W.Def.Flight == TEXT("retour"))
		{
			// Les braises rentrent à la couronne : trois lames qui se croisent, la pointe vers la reine, leur feu derrière elles
			for (int32 I = 0; I < 3; ++I)
			{
				const float Late = 0.12f * static_cast<float>(I);
				const float T = FMath::Clamp((L - Late) / (1.f - 0.24f), 0.f, 1.f);
				if (T <= 0.f || T >= 1.f) { continue; }
				const auto Path = [&](float V) { return Between(Q.From, Q.To, V) + Side * static_cast<double>(FMath::Sin(PI * V) * Q.Radius * (static_cast<float>(I) - 1.f) * 1.5f) + Sky * static_cast<double>(FMath::Sin(PI * V) * 45.f); };
				const FVector Nose = Path(T), Tail = Path(FMath::Max(T - 0.16f, 0.f));
				const FVector X = (Nose - Tail).GetSafeNormal();
				if (X.IsNearlyZero()) { continue; }
				const FPen Pen = PenOf(W, Nose);
				FShard P = Facing(Pen, Nose - X * 96.0, X);
				P.Length = 110.f - 16.f * static_cast<float>(I);
				P.Width = 19.f - 2.f * static_cast<float>(I);
				P.Thick = 9.f;
				P.Root = 0.4f;
				P.Tip = 0.55f;
				P.Light = 1.25f * Loud;
				P.Burnt = BSVfxMath::SmoothStep(0.8f, 1.f, T);
				P.Seed = Q.Seed * 5 + I;
				BSFormMatter::Ember(Pen, P);
				const float Lit = FMath::Min((1.f - T) / 0.15f, 1.f) * Loud;
				BSFormMatter::Lick(Pen, P.Base + X * 30.0, X * -1.0, static_cast<float>((Nose - Tail).Size()) * 1.1f + 20.f, 24.f, 1.5f * Lit, static_cast<float>(I + 2));
			}
		}
		else if (W.Def.Flight == TEXT("muraille"))
		{
			// Le rempart marche : ses pans se dressent l'un derrière l'autre jusqu'au bout de la ligne
			const float Long = static_cast<float>((Q.To - Q.From).Size());
			const int32 N = FMath::Clamp(FMath::RoundToInt(Long / 115.f), 3, 7);
			for (int32 I = 0; I < N; ++I)
			{
				const float T = (static_cast<float>(I) + 0.6f) / static_cast<float>(N);
				const FVector Foot = Between(Q.From, Q.To, T) - Sky * 90.0; // le trait part à hauteur de poitrine (BSItemGesture > ChestLift)
				const int32 Id = Q.Seed * 11 + I;
				Wall(PenOf(W, Foot + Sky * 50.0), Foot, D * -1.0, RiseOf(L, 0.42f * T, 0.58f), Q.Radius * 1.75f, (34.f + 12.f * T) * (0.8f + 0.35f * Roll(Id, 2)), Loud, Id);
			}
		}
		else if (W.Def.Flight == TEXT("horloge"))
		{
			// Demain arrive : les deux aiguilles se referment sur la cible, comme une paire de ciseaux
			const float K = FMath::Min(L / 0.08f, 1.f) * (1.f - BSVfxMath::SmoothStep(0.55f, 1.f, L)) * Loud;
			const FVector Mid = Q.From + Sky * 95.0;
			const FPen Pen = PenOf(W, Mid);
			const FVector Gaze = (Mid - Eye).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(Sky, Gaze).GetSafeNormal();
			const FVector Rise = FVector::CrossProduct(Gaze, Across);
			const float Shut = 1.f - BSVfxMath::SmoothStep(0.72f, 1.f, L);
			for (int32 Which = 0; Which < 2; ++Which)
			{
				const float A = FMath::DegreesToRadians(FMath::Lerp(118.f, 14.f, Ease(L / 0.4f)) * (Which == 0 ? 1.f : -1.f) + 24.f);
				FShard P;
				P.X = Rise * static_cast<double>(FMath::Cos(A)) + Across * static_cast<double>(FMath::Sin(A));
				P.Y = Across * static_cast<double>(FMath::Cos(A)) - Rise * static_cast<double>(FMath::Sin(A));
				P.Z = Gaze * -1.0;
				P.Base = Mid + P.Z * static_cast<double>(4 * Which);
				P.Length = Q.Radius * (Which == 0 ? 1.45f : 0.95f);
				P.Width = (Which == 0 ? 38.f : 42.f) * Shut;
				P.Thick = 6.f;
				P.Light = 1.1f * Loud;
				P.Seed = Q.Seed + Which;
				if (P.Width > 1.5f) { BSFormMatter::Hand(Pen, P); }
			}
			for (int32 I = 0; I < 12; ++I)
			{
				const float A = FMath::DegreesToRadians(30.f * static_cast<float>(I));
				const FVector Way = Rise * static_cast<double>(FMath::Cos(A)) + Across * static_cast<double>(FMath::Sin(A));
				const bool bHour = I % 3 == 0;
				BSFormMatter::Ray(Pen, Mid + Way * static_cast<double>(Q.Radius * 1.12f), Way * -1.0, bHour ? 40.f : 20.f, bHour ? 4.4f : 2.6f, (bHour ? 2.6f : 1.5f) * (0.6f + 0.4f * Roll(Q.Seed, I)) * K);
			}
		}
		else if (W.Def.Flight == TEXT("lances"))
		{
			// Un des cristaux de l'épaule part comme une lance droite, sa traîne tendue derrière lui
			const float T = Ease(FMath::Min(L * 1.35f, 1.f));
			const float K = (1.f - BSVfxMath::SmoothStep(0.6f, 1.f, L)) * Loud;
			const FVector Tip = Between(Q.From, Q.To, T), X = (Q.To - Q.From).GetSafeNormal();
			const FPen Pen = PenOf(W, Tip);
			FShard P = Facing(Pen, Tip - X * 120.0, X);
			P.Length = 120.f;
			P.Width = 26.f * (1.f - BSVfxMath::SmoothStep(0.62f, 0.85f, L));
			P.Light = 1.7f * Loud;
			P.Seed = Q.Seed;
			if (P.Width > 1.f) { BSFormMatter::Crystal(Pen, P); }
			BSFormMatter::Lick(Pen, P.Base + X * 20.0, X * -1.0, FMath::Min(FMath::Max(static_cast<float>((Tip - Q.From).Size()) - 60.f, 1.f), 320.f), 15.f * (1.f - 0.5f * L), 2.2f * K, static_cast<float>(Q.Seed % 7 + 1));
		}
	}
}
