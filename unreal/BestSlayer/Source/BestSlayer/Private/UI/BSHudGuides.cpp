#include "BSHudGuides.h"
#include "Core/BSLangue.h"

#include "Camera/PlayerCameraManager.h"
#include "Core/BSProfileSubsystem.h"
#include "CoreGlobals.h"
#include "Enemies/BSBestiaryLines.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Match/BSMatchPlay.h"
#include "Match/BSMatchRules.h"

namespace BSHudGuidesImpl
{
	/** Cadre où un lieu compte comme visible (part de l'image). */
	constexpr float Safe = 0.86f;
	/** Largeur de la leçon du K.O. (px à 1080p). */
	constexpr float LessonPx = 860.f;

	/** Voile d'encre fondu aux deux bouts, comme sous les bandeaux : un conseil se lit devant un ennemi rouge ou le couchant. */
	void InkVeil(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, float Width, float High, float S, float Alpha)
	{
		const float Wide = Width + 160.f * S;
		const FLinearColor Ink = BSHudPaint::WithAlpha(BSHudPaint::Palette::Ink, 0.7f * Alpha);
		const FLinearColor Clear = BSHudPaint::WithAlpha(BSHudPaint::Palette::Ink, 0.f);
		BSHudPaint::Gradient(Out, Layer, Geo, FVector2f(Geo.GetLocalSize().X * 0.5f - Wide * 0.5f, Top - 5.f * S), FVector2f(Wide, High + 10.f * S), true,
			{{0.f, Clear}, {0.2f, Ink}, {0.8f, Ink}, {1.f, Clear}});
	}
	/** Le nom flotte au-dessus du lieu (cm), jamais sur la ligne de vague (px). */
	constexpr float NameUpCm = 250.f;
	constexpr float NameTopPx = 285.f;
	/** Air entre une annonce et le nom d'un lieu (px de référence). */
	constexpr float NameAirPx = 64.f;
	/** Série : montrée à partir de ce compte. */
	constexpr int32 StreakShown = 5;

	FText Label(const FString& Words) { return FText::FromString(Words); }

	/** Porte hors de l'image (hud_gates.gd) : pastille à l'arche et chevron vers elle, une autre forme que les flèches de danger. */
	void PaintGate(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const APlayerController& PC, const FBSMatchGuide& G, const BSHudGuides::FStyle& Look, bool bFirst, TArray<FVector2D>& Placed)
	{
		using namespace BSHudPaint;
		const FVector2f Screen(Geo.GetLocalSize());
		const FVector To = G.At - PC.PlayerCameraManager->GetCameraLocation();
		const FVector Flat = FRotator(0.f, PC.PlayerCameraManager->GetCameraRotation().Yaw, 0.f).UnrotateVector(To);
		FVector2D Way;
		const FVector2D Share = BSMatchPlay::GateEdge(Flat.X, Flat.Y, Screen.X / FMath::Max(Screen.Y, 1.f), Way);
		const FVector2f Dir(static_cast<float>(Way.X), static_cast<float>(Way.Y));
		const FVector2f Side(-Dir.Y, Dir.X);
		// 1,5 battement par seconde pendant l'annonce, fixe une fois ouverte
		const float Pulse = G.bAnnounced && !Look.bReduceMotion ? 0.5f + 0.5f * FMath::Sin(Look.Clock * 2.f * PI * 1.5f) : 0.f;
		// La plus proche domine, les autres restent en retrait : trois repères égaux n'en montraient aucun
		const float U = Look.S * (bFirst ? 1.5f : 1.05f);
		const float R = 28.f * U * (1.f + 0.08f * Pulse);
		// Rayon le plus large du battement et sa pointe : le repère ne tremble pas au bord du fil
		const FVector2D Rest(Share.X * Screen.X, Share.Y * Screen.Y);
		const FVector2D Clear = BSMatchPlay::AboveFeed(Rest, 44.0 * U, Look.FeedMin, Look.FeedMax);
		const FVector2D Spot = BSMatchPlay::ApartFrom(Rest + (Clear - Rest) * static_cast<double>(Look.FeedK), 34.0 * U, Placed, 60.0 * U);
		Placed.Add(Spot);
		const FVector2f At(static_cast<float>(Spot.X), static_cast<float>(Spot.Y));
		const FLinearColor Tone = WithAlpha(G.Color, (G.bAnnounced ? 0.75f + 0.25f * Pulse : 0.7f) * (bFirst ? 1.f : 0.7f) * Look.Alpha);
		TArray<FVector2f> Disc;
		TArray<FVector2f> Ring;
		TArray<FVector2f> Rim;
		constexpr int32 Parts = 40;
		for (int32 I = 0; I <= Parts; ++I)
		{
			const float T = 2.f * PI * static_cast<float>(I) / static_cast<float>(Parts);
			const FVector2f Round(FMath::Cos(T), FMath::Sin(T));
			if (I < Parts) { Disc.Add(At + Round * R); }
			Ring.Add(At + Round * R);
			Rim.Add(At + Round * (R + 2.5f * U));
		}
		TArray<FLinearColor> Shade;
		Shade.Init(WithAlpha(Palette::Ink, 0.62f * Look.Alpha), Disc.Num());
		ConvexFill(Out, Layer, Geo, Disc, Shade);
		Lines(Out, Layer, Geo, Rim, FMath::Max(U, 1.f), WithAlpha(FLinearColor::White, 0.3f * Look.Alpha));
		Lines(Out, Layer + 1, Geo, Ring, 2.f * U, Tone);
		const float W = 28.f * U * 0.42f;
		const float H = 28.f * U * 0.5f;
		const FVector2f Base = At + FVector2f(0.f, H * 0.85f);
		TArray<FVector2f> Arch = {Base + FVector2f(-W, 0.f), Base + FVector2f(-W, -H)};
		for (int32 I = 1; I < 12; ++I)
		{
			const float T = PI + PI * static_cast<float>(I) / 12.f;
			Arch.Add(Base + FVector2f(FMath::Cos(T) * W, FMath::Sin(T) * W - H));
		}
		Arch.Add(Base + FVector2f(W, -H));
		Arch.Add(Base + FVector2f(W, 0.f));
		Lines(Out, Layer + 1, Geo, Arch, 3.f * U, Tone);
		const FVector2f Tip = At + Dir * 44.f * U;
		const TArray<FVector2f> Head = {Tip - Dir * 11.5f * U + Side * 9.5f * U, Tip, Tip - Dir * 11.5f * U - Side * 9.5f * U};
		Lines(Out, Layer, Geo, Head, 8.f * U, WithAlpha(Palette::Ink, 0.62f * Look.Alpha));
		Lines(Out, Layer + 1, Geo, Head, 4.f * U, Tone);
	}

	/** Ce que la dernière image a fléché ; un seul joueur par poste. */
	struct FDrawn
	{
		TWeakObjectPtr<const APlayerController> PC;
		TArray<FVector2D> Ways;
		uint64 Frame = 0;
	};
	FDrawn& Drawn()
	{
		static FDrawn Last;
		return Last;
	}
	FDrawn& Dangers()
	{
		static FDrawn Last;
		return Last;
	}
	TArray<FVector2D> Read(const FDrawn& Last, const APlayerController* PC)
	{
		return Last.PC.Get() == PC && Last.Frame + 1 >= GFrameCounter ? Last.Ways : TArray<FVector2D>();
	}
}

TArray<FVector2D> BSHudGuides::EdgeWays(const APlayerController* PC)
{
	return BSHudGuidesImpl::Read(BSHudGuidesImpl::Drawn(), PC);
}

void BSHudGuides::NoteThreats(const APlayerController* PC, const TArray<FVector2D>& Spots)
{
	BSHudGuidesImpl::FDrawn& Now = BSHudGuidesImpl::Dangers();
	Now.PC = PC;
	Now.Frame = GFrameCounter;
	Now.Ways = Spots;
}

TArray<FVector2D> BSHudGuides::ThreatSpots(const APlayerController* PC)
{
	return BSHudGuidesImpl::Read(BSHudGuidesImpl::Dangers(), PC);
}

bool BSHudGuides::AimAt(const APlayerController* PC, const FVector& World, float Aspect, float Safe, FVector2D& OutWay, FVector2f* OutSpot)
{
	OutWay = FVector2D(0.0, 0.0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Local = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation());
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	OutWay = BSMatchPlay::EdgeWay(Local, TanHalf, Aspect, Safe);
	if (OutWay.SizeSquared() > 0.5)
	{
		return true;
	}
	if (OutSpot)
	{
		const float Deep = static_cast<float>(FMath::Max(Local.X, 1.0)) * TanHalf;
		*OutSpot = FVector2f(0.5f + 0.5f * static_cast<float>(Local.Y) / Deep, 0.5f - 0.5f * static_cast<float>(Local.Z) * Aspect / Deep);
	}
	return false;
}

int32 BSHudGuides::Paint(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const APlayerController* PC, const TArray<FBSMatchGuide>& Guides, const FStyle& Look)
{
	using namespace BSHudPaint;
	using namespace BSHudGuidesImpl;
	const float A = 0.9f * Look.Alpha;
	const float S = Look.S;
	if (!PC || !PC->PlayerCameraManager || A <= 0.01f || Guides.Num() == 0)
	{
		return Layer;
	}
	FDrawn& Seen = Drawn();
	Seen.PC = PC;
	Seen.Frame = GFrameCounter;
	Seen.Ways.Reset();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Aspect = Screen.X / FMath::Max(Screen.Y, 1.f);
	const APawn* Pawn = PC->GetPawn();
	const FVector From = Pawn ? Pawn->GetActorLocation() : PC->PlayerCameraManager->GetCameraLocation();
	const FSlateFontInfo F = Readable(Look.Number, 18.f, S, Look.BasePx);
	const FSlateFontInfo TitleF = Readable(Look.Title, 26.f, S, Look.BasePx);
	TArray<FVector2D> Gates; // portes derrière le héros : l'une au-dessus de l'autre, jamais empilées
	const FBSMatchGuide* First = nullptr;
	for (const FBSMatchGuide& G : Guides)
	{
		if (G.bGate && (!First || FVector::Dist2D(From, G.At) < FVector::Dist2D(From, First->At))) { First = &G; }
	}
	for (const FBSMatchGuide& G : Guides)
	{
		FVector2D Way;
		if (G.bGate)
		{
			if (AimAt(PC, G.At, Aspect, 1.f, Way)) { PaintGate(Geo, Out, Layer, *PC, G, Look, &G == First, Gates); }
			continue;
		}
		if (!AimAt(PC, G.At, Aspect, Safe, Way))
		{
			// À l'écran : son nom au-dessus de lui, jamais caché par le décor
			FVector2f Spot;
			FVector2D Unused;
			if (!G.Title.IsEmpty() && !AimAt(PC, G.At + FVector(0.f, 0.f, NameUpCm), Aspect, 1.f, Unused, &Spot))
			{
				const FText Name = Label(BSLangue::ShowKept(G.Title));
				const FVector2f Size = Measure(Name, TitleF);
				const FVector2f At(Spot.X * Screen.X, FMath::Max(Spot.Y * Screen.Y, NameTopPx * S));
				bool bUnder = false;
				for (const FVector4f& R : Look.Shut)
				{
					// Juste sous une annonce, les deux textes se lisaient comme une seule phrase
					bUnder |= At.X + Size.X * 0.5f > R.X && At.X - Size.X * 0.5f < R.X + R.Z && At.Y + Size.Y > R.Y && At.Y < R.Y + R.W + NameAirPx * S;
				}
				if (!bUnder) { TextCentered(Out, Layer + 1, Geo, At.X, At.Y, Name, TitleF, WithAlpha(G.Color, A), 2.f * S); }
			}
			continue;
		}
		Seen.Ways.Add(Way);
		const FVector2f Dir(static_cast<float>(Way.X), static_cast<float>(Way.Y));
		const FVector2f Side(-Dir.Y, Dir.X);
		// Sur un cadre qui laisse libres la vie, les capacités et la ligne de vague
		const float Reach = FMath::Min(Screen.X * 0.42f / FMath::Max(FMath::Abs(Dir.X), 0.001f), Screen.Y * 0.3f / FMath::Max(FMath::Abs(Dir.Y), 0.001f));
		const FVector2f At = Screen * 0.5f + Dir * Reach;
		const float Beat = Look.bReduceMotion ? 0.f : 3.f * FMath::Sin(Look.Clock * 4.f);
		const FVector2f Tip = At + Dir * (17.f + Beat) * S;
		const FVector2f Tail = At - Dir * (7.f - Beat) * S;
		const TArray<FVector2f> Head = {Tip, Tail + Side * 15.f * S, At + Dir * Beat * S, Tail - Side * 15.f * S};
		// Pointe creuse : deux moitiés convexes, liseré d'encre dessous
		TArray<FVector2f> Rim = Head;
		Rim.Add(Head[0]);
		Lines(Out, Layer, Geo, Rim, 5.f * S, WithAlpha(Palette::Ink, 0.75f * A));
		const FLinearColor Tone = WithAlpha(G.Color, A);
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[1], Head[2]}, {Tone, Tone, Tone});
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[2], Head[3]}, {Tone, Tone, Tone});
		const FText Far = Label(FString::Printf(TEXT("%d m"), FMath::RoundToInt(static_cast<float>(FVector::Dist2D(From, G.At)) / 100.f)));
		const FVector2f Size = Measure(Far, F);
		const FVector2f Spot = At - Dir * (30.f * S + FMath::Abs(Dir.X) * Size.X * 0.5f);
		TextCentered(Out, Layer + 1, Geo, Spot.X, Spot.Y - Size.Y * 0.5f, Far, F, WithAlpha(Palette::Ivory, A));
	}
	return Layer + 2;
}

void BSHudGuides::PaintLesson(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& Line, const FStyle& Look)
{
	if (Line.IsEmpty()) { return; }
	const float Width = FMath::Min(BSHudGuidesImpl::LessonPx * Look.S, static_cast<float>(Geo.GetLocalSize().X) * 0.86f);
	const FSlateFontInfo F = BSHudPaint::Readable(Look.Body, 21.f, Look.S, Look.BasePx);
	const int32 Rows = FMath::Clamp(BSHudPaint::WrapLines(Line, F, Width).Num(), 1, 3);
	BSHudGuidesImpl::InkVeil(Geo, Out, Layer, Top, Width, BSHudPaint::LineHeight(F, 1.3f) * static_cast<float>(Rows), Look.S, Look.Alpha);
	BSHudPaint::WrappedCentered(Out, Layer + 1, Geo, Geo.GetLocalSize().X * 0.5f, Top, Width, Line, F,
		BSHudPaint::WithAlpha(BSHudPaint::Palette::Ivory, 0.95f * Look.Alpha), 1.3f, 3);
}

float BSHudGuides::PaintComing(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& NewIds, float Alpha, const FStyle& Look)
{
	using namespace BSHudPaint;
	if (NewIds.IsEmpty()) { return 0.f; }
	const UBSProfileSubsystem* Kept = UBSProfileSubsystem::Get();
	FString Rule;
	const FString Line = BSBestiaryLines::Coming(NewIds, Kept ? FString(UTF8_TO_TCHAR(Kept->GetStore().LastFoe().c_str())) : FString(), Rule);
	if (Line.IsEmpty()) { return 0.f; }
	const float Cx = Geo.GetLocalSize().X * 0.5f;
	TextCentered(Out, Layer, Geo, Cx, Top, BSHudGuidesImpl::Label(Line), Readable(Look.Body, 21.f, Look.S, Look.BasePx), WithAlpha(Palette::Ivory, 0.95f * Alpha), 2.f * Look.S);
	if (Rule.IsEmpty()) { return 32.f * Look.S; }
	// Gris sur un ciel de crépuscule, la règle ne se lisait pas : ivoire, sur un voile d'encre
	const FText Words = BSHudGuidesImpl::Label(Rule);
	const FSlateFontInfo RuleF = Readable(Look.Body, 19.f, Look.S, Look.BasePx);
	// En très gros texte ou en 4:3, deux lignes plutôt qu'une phrase hors de l'écran
	const float Room = static_cast<float>(Geo.GetLocalSize().X) * 0.86f;
	const int32 Rows = FMath::Clamp(WrapLines(Rule, RuleF, Room).Num(), 1, 2);
	const float High = LineHeight(RuleF, 1.3f) * static_cast<float>(Rows);
	BSHudGuidesImpl::InkVeil(Geo, Out, Layer, Top + 34.f * Look.S, FMath::Min(Room, Measure(Words, RuleF).X), High, Look.S, Alpha);
	WrappedCentered(Out, Layer + 1, Geo, Cx, Top + 34.f * Look.S, Room, Rule, RuleF, WithAlpha(Palette::Ivory, 0.9f * Alpha), 1.3f, 2);
	return High + 40.f * Look.S;
}

float BSHudGuides::PaintEvent(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& Line, bool bUrgent, const FStyle& Look)
{
	using namespace BSHudPaint;
	// Dix dernières secondes en blanc qui bat, sauf mouvements réduits
	const float Beat = bUrgent && !Look.bReduceMotion ? 0.65f + 0.35f * FMath::Abs(FMath::Sin(Look.Clock * PI)) : 1.f;
	TextCentered(Out, Layer, Geo, Geo.GetLocalSize().X * 0.5f, Top, BSHudGuidesImpl::Label(Line), Readable(Look.Body, 21.f, Look.S, Look.BasePx),
		WithAlpha(bUrgent ? FLinearColor::White : Palette::Steel, Beat * Look.Alpha), 2.f * Look.S);
	return 32.f * Look.S;
}

void BSHudGuides::PaintTopShade(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Alpha)
{
	const auto Ink = [Alpha](float A) { return BSHudPaint::WithAlpha(BSHudPaint::Palette::Ink, A * Alpha); };
	const FVector2f Screen(Geo.GetLocalSize());
	BSHudPaint::Gradient(Out, Layer, Geo, FVector2f(0.f, 0.f), FVector2f(Screen.X, 200.f * S), false, {{0.f, Ink(0.62f)}, {0.5f, Ink(0.42f)}, {1.f, Ink(0.f)}});
	// Plus dense derrière la ligne de vague, fondu sur les côtés
	const float Wide = 760.f * S;
	BSHudPaint::Gradient(Out, Layer, Geo, FVector2f(Screen.X * 0.5f - Wide * 0.5f, 0.f), FVector2f(Wide, 100.f * S), true, {{0.f, Ink(0.f)}, {0.3f, Ink(0.3f)}, {0.7f, Ink(0.3f)}, {1.f, Ink(0.f)}});
}

void BSHudGuides::PaintStreak(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, int32 Streak, float Left, const FStyle& Look)
{
	using namespace BSHudPaint;
	using namespace BSHudGuidesImpl;
	if (Streak < StreakShown)
	{
		return;
	}
	const float S = Look.S;
	const float A = Look.Alpha;
	const float Right = Geo.GetLocalSize().X - 40.f * S;
	// Ivoire : l'or reste aux récompenses. Dessous, le bonus et le temps qui reste pour la prolonger
	const FText Words = Label(BS_LIVE("Série %d", Streak));
	const FSlateFontInfo StreakF = Readable(Look.Title, 28.f, S, Look.BasePx);
	Text(Out, Layer, Geo, FVector2f(Right - Measure(Words, StreakF).X, 60.f * S), Words, StreakF, WithAlpha(Palette::Ivory, A));
	const float Wide = 130.f * S;
	const float Full = Wide * FMath::Clamp(Left, 0.f, 1.f);
	Box(Out, Layer, Geo, FVector2f(Right - Wide, 100.f * S), FVector2f(Wide, 4.f * S), WithAlpha(Palette::Ink, 0.78f * A));
	Box(Out, Layer + 1, Geo, FVector2f(Right - Full, 100.f * S), FVector2f(Full, 4.f * S), WithAlpha(Palette::Ivory, A));
	const int32 Bonus = FMath::RoundToInt(BSMatchRules::StreakDamageBonus(Streak) * 100.f);
	if (Bonus > 0)
	{
		const FText More = Label(BS_LIVE("+%d %% de dégâts", Bonus));
		const FSlateFontInfo MoreF = Readable(Look.Body, 18.f, S, Look.BasePx);
		Text(Out, Layer, Geo, FVector2f(Right - Measure(More, MoreF).X, 108.f * S), More, MoreF, WithAlpha(Palette::Ivory, A));
	}
}
