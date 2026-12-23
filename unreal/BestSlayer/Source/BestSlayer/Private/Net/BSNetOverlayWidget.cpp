#include "Net/BSNetOverlayWidget.h"

#include "../UI/BSHudPaint.h"
#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossBase.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/SlateWrapperTypes.h"
#include "Core/BSInputBinder.h"
#include "Core/BSSettingsSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSMatchPlay.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetSubsystem.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"

namespace BSNetOverlayImpl
{
	/** Durée d'une phrase, assez longue pour être lue en plein combat. */
	constexpr float LineLifeS = 4.f;
	constexpr int32 LinesMax = 3;
	/** Au-delà, la liaison gêne le jeu : le joueur doit savoir que ce n'est pas lui. */
	constexpr double PingShownMs = 120.0;
	constexpr double PingBadMs = 200.0;
	/** Signaux pensés pour une image de 720 px de haut. */
	constexpr float SignalBase = 720.f;

	FText Label(const FString& Text) { return FText::FromString(Text); }

	/** Contour fermé puis plein d'un polygone, éventuellement creux : découpé en triangles autour de son point rentrant. */
	void Shape(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points, float Rim, const FLinearColor& Tone, const FLinearColor& Dark)
	{
		TArray<FVector2f> Loop = Points;
		Loop.Add(Points[0]);
		BSHudPaint::Lines(Out, Layer, Geo, Loop, Rim, Dark);
		TArray<FLinearColor> Colors;
		TArray<uint32> Order;
		for (int32 I = 0; I < Points.Num(); ++I)
		{
			Colors.Add(Tone);
			if (I >= 2) { Order.Add(0u); Order.Add(static_cast<uint32>(I - 1)); Order.Add(static_cast<uint32>(I)); }
		}
		BSHudPaint::Mesh(Out, Layer + 1, Geo, Points, Colors, Order);
	}
}

void UBSNetOverlayWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	TitleFont = BSHudPaint::GameFont(TEXT("Cormorant-SemiBold.ttf"), 40.f, TEXT("Bold"));
	BodyFont = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), 20.f);
	NumberFont = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 20.f, TEXT("Bold"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSNetOverlayWidget::Setup(UBSNetSubsystem* InNet, bool bMatch)
{
	Net = InNet;
	bInMatch = bMatch;
	bReduceMotion = BSMenuDataLoader::LoadSettings().bReduceMotion;
}

FLinearColor UBSNetOverlayWidget::SlotColor(int32 PlayerSlot)
{
	static TArray<FLinearColor> Known;
	if (Known.Num() == 0)
	{
		FBSFlatJson Waves;
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, Errors);
		for (int32 I = 0; I < 4; ++I)
		{
			const FString Hex = Waves.TextOr(FBSFlatJson::Key(TEXT("revive.marker_colors"), I), FString(TEXT("#eeeae0")));
			Known.Add(FLinearColor(FColor::FromHex(Hex)));
		}
	}
	return PlayerSlot > 0 ? Known[(PlayerSlot - 1) % Known.Num()] : BSHudPaint::Palette::Ivory;
}

void UBSNetOverlayWidget::Say(const FString& Line, int32 FromSlot)
{
	if (Line.IsEmpty()) { return; }
	if (Lines.Num() >= BSNetOverlayImpl::LinesMax) { Lines.RemoveAt(0); }
	FLine Fresh;
	Fresh.Text = Line;
	Fresh.Slot = FromSlot;
	Lines.Add(Fresh);
}

bool UBSNetOverlayWidget::IsPlaying() const
{
	const UWorld* World = GetWorld();
	const UBSMenuSubsystem* Menus = World ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	return bInMatch && World && !World->IsPaused() && !(Menus && Menus->IsMenuOpen()) && !UBSMenuTransit::IsHiding(World) && !UBSMenuTransit::IsLeaving(World);
}

void UBSNetOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Clock += InDeltaTime;
	for (FLine& Line : Lines) { Line.AgeS += InDeltaTime; }
	Lines.RemoveAll([](const FLine& Line) { return Line.AgeS >= BSNetOverlayImpl::LineLifeS; });
	const UBSNetSubsystem* N = Net.Get();
	LostK = FMath::FInterpConstantTo(LostK, N && N->GetReconnectSeconds() >= 0.0 ? 1.f : 0.f, InDeltaTime, 5.f);
	Marks.Reset();
	if (!N || !IsPlaying()) { return; }
	const APlayerController* PC = GetOwningPlayer();
	if (PC && UBSInputBinder::WasJustPressed(*PC, TEXT("team_signal"))) { SendSignal(MyGeometry); }
	PlaceMarks();
}

// --- Signaux d'équipe ----------------------------------------------------------------------------------------------------

bool UBSNetOverlayWidget::Project(const FVector& World, const FVector2f& Screen, FVector2f& OutSpot, FVector2D& OutWay) const
{
	const APlayerController* PC = GetOwningPlayer();
	OutWay = FVector2D(0.0, 0.0);
	if (!PC || !PC->PlayerCameraManager) { return false; }
	const FVector Seen = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation());
	const float TanHalf = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f));
	const float Aspect = Screen.X / FMath::Max(Screen.Y, 1.f);
	OutWay = BSMatchPlay::EdgeWay(Seen, TanHalf, Aspect, 0.94f);
	if (OutWay.SizeSquared() > 0.5) { return false; }
	const float Deep = static_cast<float>(FMath::Max(Seen.X, 1.0)) * TanHalf;
	OutSpot = FVector2f((0.5f + 0.5f * static_cast<float>(Seen.Y) / Deep) * Screen.X, (0.5f - 0.5f * static_cast<float>(Seen.Z) * Aspect / Deep) * Screen.Y);
	return true;
}

void UBSNetOverlayWidget::SendSignal(const FGeometry& Geo)
{
	UBSNetSubsystem* N = Net.Get();
	const APlayerController* PC = GetOwningPlayer();
	UWorld* World = GetWorld();
	if (!N || !PC || !PC->PlayerCameraManager || !World) { return; }
	const FVector2f Screen(Geo.GetLocalSize());
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Way = PC->PlayerCameraManager->GetCameraRotation().Vector();
	TArray<FBSNetSignalTarget> Targets;
	TArray<AActor*> Actors;
	const auto Offer = [&](AActor* Actor, EBSNetSignal Kind)
	{
		FVector2f Spot;
		FVector2D Edge;
		const FVector At = Actor->GetActorLocation();
		if (!Project(At, Screen, Spot, Edge)) { return; }
		FBSNetSignalTarget T;
		T.Kind = Kind;
		T.Screen = FVector2D(static_cast<double>(Spot.X), static_cast<double>(Spot.Y));
		T.DistM = FVector::Dist(From, At) / 100.0;
		Targets.Add(T);
		Actors.Add(Actor);
	};
	for (TActorIterator<ABSEnemyBase> It(World); It; ++It)
	{
		if (!It->IsDead() && N->IsShared(*It)) { Offer(*It, EBSNetSignal::Enemy); }
	}
	for (TActorIterator<ABSBossBase> It(World); It; ++It)
	{
		if (!It->IsDead() && N->IsShared(*It)) { Offer(*It, EBSNetSignal::Enemy); }
	}
	for (AActor* Thing : N->SignalObjects()) { Offer(Thing, EBSNetSignal::Object); }

	const FBSNetSignalTuning& T = N->GetSignalTuning();
	const FVector2D Middle(static_cast<double>(Screen.X) * 0.5, static_cast<double>(Screen.Y) * 0.5);
	const int32 Picked = BSNetPlay::PickSignal(Middle, static_cast<double>(Screen.Y / BSNetOverlayImpl::SignalBase), Targets, T);
	bool bSent = false;
	if (Picked >= 0)
	{
		bSent = N->SendTeamSignal(Targets[Picked].Kind, Actors[Picked]->GetActorLocation(), Actors[Picked]);
	}
	else
	{
		// Rien sous le viseur : ralliement au sol, à l'endroit regardé
		const ACharacter* Hero = Cast<ACharacter>(PC->GetPawn());
		const double FloorZ = Hero ? Hero->GetActorLocation().Z - Hero->GetSimpleCollisionHalfHeight() : 0.0;
		const double RangeCm = static_cast<double>(T.MaxRangeM) * 100.0;
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		FCollisionQueryParams Skip;
		if (Hero) { Skip.AddIgnoredActor(Hero); }
		FHitResult Hit;
		const bool bGround = World->LineTraceSingleByObjectType(Hit, From, From + Way * RangeCm, Solid, Skip);
		bSent = N->SendTeamSignal(EBSNetSignal::Rally, bGround ? Hit.ImpactPoint : BSNetPlay::GroundOnPlane(From, Way, FloorZ, RangeCm), nullptr);
	}
	if (bSent && !T.Sound.IsEmpty()) { UBSAudioSubsystem::Cue(this, T.Sound, FVector::ZeroVector, FString(), false, false); }
}

void UBSNetOverlayWidget::PlaceMarks()
{
	const UBSNetSubsystem* N = Net.Get();
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	const FBSNetSignalTuning& T = N->GetSignalTuning();
	const double Now = FPlatformTime::Seconds();
	for (const FBSNetShownSignal& Shown : N->GetSignals())
	{
		FMark M;
		M.Kind = Shown.Signal.Kind;
		M.Slot = Shown.Signal.Slot;
		M.AgeS = static_cast<float>(Now - Shown.AtS);
		if (M.AgeS >= T.LifetimeS) { continue; }
		M.Feet = BSNetSpace::ToCm(Shown.Signal.Pos);
		float HighM = T.RallyHeightM;
		if (Shown.Signal.Ref != 0)
		{
			// La cible bouge, meurt ou se ramasse : le signal la suit, puis part avec elle
			const AActor* Target = N->ActorOf(Shown.Signal.Ref);
			const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Target);
			const ABSBossBase* Big = Cast<ABSBossBase>(Target);
			if (!Target || (Foe && Foe->IsDead()) || (Big && Big->IsDead())) { continue; }
			const double Half = Target->GetSimpleCollisionHalfHeight();
			M.Feet = Target->GetActorLocation() - FVector(0.0, 0.0, Half);
			HighM = Big ? T.BossHeightM : Foe ? static_cast<float>(2.0 * Half / 100.0) + T.AboveBarM : T.ObjectHeightM;
		}
		M.Anchor = M.Feet + FVector(0.0, 0.0, static_cast<double>(HighM) * 100.0);
		M.DistM = Me ? static_cast<float>(FVector::Dist(Me->GetActorLocation(), M.Feet) / 100.0) : 0.f;
		Marks.Add(M);
	}
}

void UBSNetOverlayWidget::PaintGlyph(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, EBSNetSignal Kind, const FVector2f& At, float R, float U, const FLinearColor& Tone, const FLinearColor& Dark) const
{
	using namespace BSNetOverlayImpl;
	const float Rim = 5.f * U;
	const auto P = [&At, R](float X, float Y) { return At + FVector2f(X * R, Y * R); };
	switch (Kind)
	{
	case EBSNetSignal::Enemy:
		// Croc : pointe vers la cible, côtés inégaux ; l'éventail part du creux pour rester juste
		Shape(Out, Layer, Geo, {P(-0.15f, -0.35f), P(0.85f, -0.95f), P(0.f, 1.25f), P(-1.f, -0.75f)}, Rim, Tone, Dark);
		break;
	case EBSNetSignal::Object:
		Shape(Out, Layer, Geo, {P(0.f, -1.15f), P(1.f, 0.f), P(0.f, 1.15f), P(-1.f, 0.f)}, Rim, Tone, Dark);
		BSHudPaint::ConvexFill(Out, Layer + 2, Geo, {P(0.f, -0.48f), P(0.42f, 0.f), P(0.f, 0.48f), P(-0.42f, 0.f)}, {Dark, Dark, Dark, Dark});
		break;
	default:
		BSHudPaint::Lines(Out, Layer, Geo, {P(-0.55f, -1.1f), P(-0.55f, 1.25f)}, 6.5f * U, Dark);
		Shape(Out, Layer, Geo, {P(-0.55f, -1.1f), P(1.05f, -0.55f), P(-0.55f, 0.05f)}, Rim, Tone, Dark);
		BSHudPaint::Lines(Out, Layer + 1, Geo, {P(-0.55f, -1.1f), P(-0.55f, 1.25f)}, 3.f * U, Tone);
		break;
	}
}

void UBSNetOverlayWidget::PaintMark(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FMark& Mark) const
{
	using namespace BSHudPaint;
	const UBSNetSubsystem* N = Net.Get();
	const FBSNetSignalTuning& T = N->GetSignalTuning();
	const FVector2f Screen(Geo.GetLocalSize());
	const float U = Screen.Y / BSNetOverlayImpl::SignalBase;
	const float A = T.AlphaAt(Mark.AgeS);
	const FLinearColor Tone = WithAlpha(SlotColor(Mark.Slot), A);
	const FLinearColor Dark(0.04f, 0.04f, 0.06f, 0.9f * A);
	const FLinearColor Shade(0.04f, 0.04f, 0.06f, 0.42f * A);
	const FSlateFontInfo F = Sized(NumberFont, FMath::Max(T.DistanceFontPx * U, 18.f * Scale1080(Geo)));
	const FString Who = FString::Printf(TEXT("J%d"), Mark.Slot);
	const FText Words = BSNetOverlayImpl::Label(Mark.DistM >= T.ShowDistanceFromM ? Who + FString::Printf(TEXT(" · %d m"), FMath::RoundToInt(Mark.DistM)) : Who);
	FVector2f At;
	FVector2D Way;
	if (Project(Mark.Anchor, Screen, At, Way))
	{
		const float R = T.GlyphPx * U * (bReduceMotion ? 1.f : T.PopAt(Mark.AgeS));
		FVector2f Foot;
		FVector2D Unused;
		const bool bFoot = Project(Mark.Feet, Screen, Foot, Unused);
		if (Mark.Kind == EBSNetSignal::Enemy && bFoot)
		{
			// Quatre équerres autour du corps : l'ennemi reste visible dedans
			const float High = FMath::Max(Foot.Y - At.Y - 1.6f * R, 12.f * U);
			const float Wide = High * T.BracketAspect;
			const float Arm = 0.3f * FMath::Min(High, Wide);
			for (const float X : {-1.f, 1.f})
			{
				for (const float Y : {0.f, 1.f})
				{
					const FVector2f Tip(Foot.X + X * Wide * 0.5f, Foot.Y - Y * High);
					const float Up = Y > 0.5f ? 1.f : -1.f;
					const TArray<FVector2f> Corner = {Tip + FVector2f(0.f, Up * Arm), Tip, Tip - FVector2f(X * Arm, 0.f)};
					BSHudPaint::Lines(Out, Layer, Geo, Corner, 6.5f * U, Dark);
					BSHudPaint::Lines(Out, Layer + 1, Geo, Corner, 3.f * U, Tone);
				}
			}
		}
		if (Mark.Kind == EBSNetSignal::Rally && bFoot)
		{
			BSHudPaint::Lines(Out, Layer, Geo, {Foot, At}, 6.f * U, Dark);
			BSHudPaint::Lines(Out, Layer + 1, Geo, {Foot, At}, 3.f * U, Tone);
		}
		Diamond(Out, Layer, Geo, At, 1.9f * R, 0.f, Shade);
		PaintGlyph(Geo, Out, Layer + 1, Mark.Kind, At, R, U, Tone, Dark);
		const FVector2f Size = Measure(Words, F);
		Text(Out, Layer + 4, Geo, At + FVector2f(1.7f * R, -0.5f * Size.Y), Words, F, Tone, 2.f * U);
		return;
	}
	// Hors de l'image : pastille au bord, chevron vers la cible
	const FVector2f Dir(static_cast<float>(Way.X), static_cast<float>(Way.Y));
	const FVector2f Side(-Dir.Y, Dir.X);
	const float Ring = T.EdgeRadiusPx * U;
	const float Inset = T.EdgeInsetPx * U + Ring;
	const float Reach = FMath::Min((Screen.X * 0.5f - Inset) / FMath::Max(FMath::Abs(Dir.X), 0.001f), (Screen.Y * 0.5f - Inset) / FMath::Max(FMath::Abs(Dir.Y), 0.001f));
	const FVector2f Spot = Screen * 0.5f + Dir * Reach;
	TArray<FVector2f> Disc;
	TArray<FLinearColor> Fill;
	constexpr int32 Sides = 24;
	for (int32 I = 0; I < Sides; ++I)
	{
		const float Turn = 2.f * PI * static_cast<float>(I) / static_cast<float>(Sides);
		Disc.Add(Spot + FVector2f(FMath::Cos(Turn), FMath::Sin(Turn)) * Ring);
		Fill.Add(FLinearColor(0.04f, 0.04f, 0.06f, 0.55f * A));
	}
	ConvexFill(Out, Layer, Geo, Disc, Fill);
	Disc.Add(FVector2f(Disc[0]));
	BSHudPaint::Lines(Out, Layer + 1, Geo, Disc, 3.f * U, Tone);
	const FVector2f Point = Spot + Dir * (Ring + 9.f * U);
	ConvexFill(Out, Layer + 1, Geo, {Point, Spot + Dir * (Ring + 1.f * U) + Side * 7.f * U, Spot + Dir * (Ring + 1.f * U) - Side * 7.f * U}, {Tone, Tone, Tone});
	PaintGlyph(Geo, Out, Layer + 1, Mark.Kind, Spot, 0.55f * Ring, U, Tone, Dark);
	const FVector2f Size = Measure(Words, F);
	const FVector2f Below = Spot - Dir * (Ring + 6.f * U + FMath::Abs(Dir.X) * Size.X * 0.5f + FMath::Abs(Dir.Y) * Size.Y * 0.5f);
	Text(Out, Layer + 4, Geo, Below - Size * 0.5f, Words, F, Tone, 2.f * U);
}

// --- Liaison -------------------------------------------------------------------------------------------------------------

void UBSNetOverlayWidget::PaintLines(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const FVector2f Screen(Geo.GetLocalSize());
	const FSlateFontInfo F = Sized(BodyFont, 22.f * S);
	// À gauche, sous la liste de l'équipe : le centre reste au combat
	float Y = Screen.Y * (bInMatch ? 0.56f : 0.86f);
	const float X = 40.f * S;
	for (const FLine& Line : Lines)
	{
		const float A = FMath::Clamp(Line.AgeS / 0.2f, 0.f, 1.f) * FMath::Clamp((BSNetOverlayImpl::LineLifeS - Line.AgeS) / 0.5f, 0.f, 1.f);
		const float Slide = bReduceMotion ? 0.f : (1.f - FMath::Clamp(Line.AgeS / 0.2f, 0.f, 1.f)) * -24.f * S;
		for (const FString& Part : WrapLines(Line.Text, F, 620.f * S))
		{
			const FVector2f Size = Measure(BSNetOverlayImpl::Label(Part), F);
			Gradient(Out, Layer, Geo, FVector2f(X + Slide, Y), FVector2f(Size.X + 80.f * S, Size.Y + 10.f * S), true,
				{{0.f, WithAlpha(Palette::Ink, 0.86f * A)}, {0.7f, WithAlpha(Palette::Ink, 0.7f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
			Box(Out, Layer + 1, Geo, FVector2f(X + Slide, Y), FVector2f(4.f * S, Size.Y + 10.f * S), WithAlpha(SlotColor(Line.Slot), A));
			Text(Out, Layer + 1, Geo, FVector2f(X + Slide + 16.f * S, Y + 5.f * S), BSNetOverlayImpl::Label(Part), F, WithAlpha(Palette::Ivory, A), 2.f * S);
			Y += Size.Y + 10.f * S;
		}
		Y += 6.f * S;
	}
}

void UBSNetOverlayWidget::PaintReconnect(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	UBSNetSubsystem* N = Net.Get();
	const FVector2f Screen(Geo.GetLocalSize());
	const float Cx = Screen.X * 0.5f;
	const float Y = Screen.Y * 0.36f;
	// Le monde ne répond plus : assombri, pour que personne ne croie se battre encore
	Box(Out, Layer, Geo, FVector2f(0.f, 0.f), Screen, WithAlpha(Palette::Ink, 0.55f * LostK));
	const FLinearColor Clear = WithAlpha(Palette::Ink, 0.f);
	const FLinearColor Ink = WithAlpha(Palette::Ink, 0.92f * LostK);
	Gradient(Out, Layer + 1, Geo, FVector2f(0.f, Y), FVector2f(Screen.X, 190.f * S), true, {{0.f, Clear}, {0.25f, Ink}, {0.75f, Ink}, {1.f, Clear}});
	FString Lost = N->GetTexts().Get(TEXT("net.reconnect.lost"));
	Lost.ReplaceInline(TEXT("{seconds}"), *FString::FromInt(FMath::CeilToInt(static_cast<float>(FMath::Max(N->GetReconnectSeconds(), 0.0)))));
	TextCentered(Out, Layer + 2, Geo, Cx, Y + 26.f * S, BSNetOverlayImpl::Label(Lost), Sized(TitleFont, 40.f * S), WithAlpha(Palette::Ivory, LostK), 3.f * S);
	TextCentered(Out, Layer + 2, Geo, Cx, Y + 132.f * S, BSNetOverlayImpl::Label(N->GetTexts().Get(TEXT("net.reconnect.quit"))), Sized(BodyFont, 20.f * S), WithAlpha(Palette::TextDim, LostK), 2.f * S);
	// Trois losanges qui s'allument tour à tour : la recherche continue
	for (int32 I = 0; I < 3; ++I)
	{
		const float Beat = bReduceMotion ? 0.7f : 0.25f + 0.75f * FMath::Square(FMath::Max(0.f, FMath::Sin(Clock * 4.f - static_cast<float>(I) * 0.9f)));
		Diamond(Out, Layer + 2, Geo, FVector2f(Cx + static_cast<float>(I - 1) * 34.f * S, Y + 106.f * S), 7.f * S, 0.f, WithAlpha(Palette::Steel, Beat * LostK));
	}
}

void UBSNetOverlayWidget::PaintLobby(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	UBSNetSubsystem* N = Net.Get();
	const FBSNetLobby* Lobby = N->GetLobby();
	if (!Lobby) { return; }
	const FBSMenuTexts& Texts = N->GetTexts();
	const FVector2f Screen(Geo.GetLocalSize());
	const FSlateFontInfo LineF = Sized(BodyFont, 20.f * S);
	const float W = 460.f * S;
	const float Row = 36.f * S;
	const float X = Screen.X - W - 40.f * S;
	float Y = 40.f * S;
	TArray<FString> Foot = WrapLines(N->DescribeOptions(Lobby->Options), LineF, W - 48.f * S);
	if (!N->GetStatus().IsEmpty()) { Foot.Append(WrapLines(N->GetStatus(), LineF, W - 48.f * S)); }
	if (N->IsHost())
	{
		FString All;
		for (const FString& Address : N->GetShareAddresses()) { All += (All.IsEmpty() ? FString() : FString(TEXT(", "))) + Address; }
		FString Share = Texts.Get(All.IsEmpty() ? TEXT("net.lobby.share_none") : TEXT("net.lobby.share"));
		Share.ReplaceInline(TEXT("{addresses}"), *All);
		Foot.Append(WrapLines(Share, LineF, W - 48.f * S));
		if (N->GetNat() != EBSNetNat::None) { Foot.Append(WrapLines(Texts.Get(BSNetUpnp::TextKey(N->GetNat())), LineF, W - 48.f * S)); }
	}
	const float High = 74.f * S + Row * static_cast<float>(Lobby->Players.Num()) + 30.f * S * static_cast<float>(Foot.Num()) + 24.f * S;
	Glow(Out, Layer, Geo, FVector2f(X, Y), FVector2f(W, High), 26.f * S, WithAlpha(FLinearColor::Black, 0.5f));
	Box(Out, Layer + 1, Geo, FVector2f(X, Y), FVector2f(W, High), WithAlpha(Palette::Ink, 0.94f));
	Frame(Out, Layer + 2, Geo, FVector2f(X, Y), FVector2f(W, High), FMath::Max(1.f, S), WithAlpha(Palette::Steel, 0.35f));
	Text(Out, Layer + 3, Geo, FVector2f(X + 24.f * S, Y + 14.f * S), BSNetOverlayImpl::Label(Texts.Get(TEXT("net.notice_title"))), Sized(TitleFont, 30.f * S), Palette::Ivory, 2.f * S);
	const FText Count = BSNetOverlayImpl::Label(FString::Printf(TEXT("%d / %d"), Lobby->Players.Num(), Lobby->MaxPlayers));
	const FSlateFontInfo CountF = Sized(NumberFont, 22.f * S);
	Text(Out, Layer + 3, Geo, FVector2f(X + W - 24.f * S - Measure(Count, CountF).X, Y + 20.f * S), Count, CountF, Palette::TextDim, 2.f * S);
	Y += 70.f * S;
	for (const FBSNetPlayer& P : Lobby->Players)
	{
		const FString Hero = BSMatchPlay::HeroName(P.HeroId);
		const FString State = Texts.Get(P.Slot == 1 ? TEXT("net.lobby.state.host") : P.bReady ? TEXT("net.lobby.state.ready") : TEXT("net.lobby.state.waiting"));
		Diamond(Out, Layer + 3, Geo, FVector2f(X + 34.f * S, Y + 15.f * S), 7.f * S, P.Slot == 1 || P.bReady ? 0.f : 2.f * S, SlotColor(P.Slot));
		const FString Name = FString::Printf(TEXT("J%d · %s"), P.Slot, *Hero) + (P.Slot == N->GetMySlot() ? FString(TEXT(" (")) + Texts.Get(TEXT("net.lobby.you")) + TEXT(")") : FString());
		Text(Out, Layer + 3, Geo, FVector2f(X + 54.f * S, Y), BSNetOverlayImpl::Label(Name), CountF, Palette::Ivory, 2.f * S);
		const FVector2f Size = Measure(BSNetOverlayImpl::Label(State), LineF);
		Text(Out, Layer + 3, Geo, FVector2f(X + W - 24.f * S - Size.X, Y + 1.f * S), BSNetOverlayImpl::Label(State), LineF, P.Slot == 1 || P.bReady ? Palette::HpHigh : Palette::TextDim, 2.f * S);
		Y += Row;
	}
	Y += 8.f * S;
	for (const FString& Part : Foot)
	{
		Text(Out, Layer + 3, Geo, FVector2f(X + 24.f * S, Y), BSNetOverlayImpl::Label(Part), LineF, Palette::TextDim, 2.f * S);
		Y += 30.f * S;
	}
}

void UBSNetOverlayWidget::PaintPing(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const double Ms = Net->GetPingMs();
	if (Ms < BSNetOverlayImpl::PingShownMs) { return; }
	const FVector2f Screen(Geo.GetLocalSize());
	const FSlateFontInfo F = Sized(NumberFont, 18.f * S);
	const FText Words = BSNetOverlayImpl::Label(FString::Printf(TEXT("%d ms"), FMath::RoundToInt(static_cast<float>(Ms))));
	const FVector2f Size = Measure(Words, F);
	const bool bBad = Ms >= BSNetOverlayImpl::PingBadMs;
	const FVector2f At(Screen.X - 40.f * S - Size.X, 140.f * S);
	const FLinearColor Tone = bBad ? Palette::Copper : Palette::TextDim;
	// Barres de réception : une seule quand la liaison est mauvaise, lisible sans la couleur
	for (int32 I = 0; I < 3; ++I)
	{
		const float Tall = (6.f + 5.f * static_cast<float>(I)) * S;
		Box(Out, Layer, Geo, FVector2f(At.X - 34.f * S + static_cast<float>(I) * 8.f * S, At.Y + Size.Y - 4.f * S - Tall), FVector2f(5.f * S, Tall), WithAlpha(Tone, I < (bBad ? 1 : 2) ? 1.f : 0.25f));
	}
	Text(Out, Layer, Geo, At, Words, F, Tone, 2.f * S);
}

int32 UBSNetOverlayWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	if (!Net.IsValid()) { return Layer; }
	const float S = BSHudPaint::Scale1080(AllottedGeometry);
	for (const FMark& Mark : Marks)
	{
		PaintMark(AllottedGeometry, OutDrawElements, Layer, Mark);
		Layer += 6;
	}
	if (bInMatch) { PaintPing(AllottedGeometry, OutDrawElements, Layer, S); }
	else { PaintLobby(AllottedGeometry, OutDrawElements, Layer, S); }
	Layer += 4;
	PaintLines(AllottedGeometry, OutDrawElements, Layer, S);
	Layer += 2;
	if (LostK > 0.01f) { PaintReconnect(AllottedGeometry, OutDrawElements, Layer, S); }
	return Layer + 3;
}
