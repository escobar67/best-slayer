#include "Net/BSNetOverlayWidget.h"

#include "../UI/BSHudGuides.h"
#include "../UI/BSHudPaint.h"
#include "../UI/Menus/BSMenuSlateCanvas.h"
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
#include "Hero/Control/BSHeroViewComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlay.h"
#include "Net/BSNetGuestHud.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetPlates.h"
#include "Net/BSNetSubsystem.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UI/Menus/BSMenuWidget.h"
#include "Core/BSLangue.h"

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
	/** Nom d'un allié : au-dessus de sa tête (cm), plein jusqu'à PlateNearCm puis estompé jusqu'à PlateFarCm. */
	constexpr double PlateUpCm = 42.0;
	constexpr double PlateNearCm = 1800.0;
	constexpr double PlateFarCm = 4500.0;
	constexpr float PlateFarAlpha = 0.6f;
	/** Sous le viseur il s'efface : on vise un ennemi, pas un ami. Rayon en part de la hauteur d'image. */
	constexpr float PlateAimShare = 0.07f;
	constexpr float PlateAimAlpha = 0.45f;
	constexpr float PlateFadeRate = 6.f;
	/** Écart de hauteur (px à 1080p) avant que deux noms empilés échangent leur place, et vitesse du glissement. */
	constexpr float PlateKeepPx = 14.f;
	constexpr float PlateSlideRate = 12.f;
	/** Demi-largeur de la barre de boss et des annonces, marge du nom comprise (px à 1080p). */
	constexpr float TopHalfPx = 460.f;
	constexpr int32 SlotsMax = 4;
	/** Nom d'un allié à terre : au-dessus de sa stèle (cm depuis ses pieds), jamais effacé par la distance. */
	constexpr double TombNameCm = 245.0;
	constexpr float DownAlpha = 0.95f;
	/** Repères de bord : entre les dangers (plus près du centre) et les lieux (plus loin), en part de l'image. */
	constexpr float EdgeWide = 0.37f;
	constexpr float EdgeHigh = 0.26f;
	constexpr float EdgeGapDeg = 11.f;
	/** Nom et flèche ne se relaient qu'une fois ce seuil franchi : pas de clignotement au ras de l'image. */
	constexpr float EdgeLeaves = 0.96f;
	constexpr float EdgeReturns = 0.9f;
	constexpr float EdgeMateAlpha = 0.6f;
	/** Demi-taille d'une pointe de danger (px à 1080p), et vitesse à laquelle une flèche écartée glisse à sa place. */
	constexpr float ThreatPx = 28.f;
	constexpr float EdgeTurnRate = 14.f;

	FText Label(const FString& Text) { return FText::FromString(Text); }
	/** Nom d'un allié ; à terre, ce qu'il attend et à quelle distance. */
	FText PlateWords(const FString& Name, bool bDown, int32 FarM)
	{
		return Label(bDown ? BS_SAY("%s, à relever · %d m", Name, FarM) : Name);
	}

	/** S : taille du HUD choisie par le joueur comprise. */
	BSNetPlates::FEdgeFrame EdgeFrame(const FVector2f& Screen, float S)
	{
		BSNetPlates::FEdgeFrame Frame;
		Frame.Screen = FVector2D(Screen.X, Screen.Y);
		Frame.Wide = EdgeWide;
		Frame.High = EdgeHigh;
		Frame.Inset = 26.0 * S;
		return Frame;
	}

	float TanHalf(const APlayerCameraManager& Camera) { return FMath::Tan(FMath::DegreesToRadians(Camera.GetFOVAngle() * 0.5f)); }

	/** Couleurs des joueurs, les mêmes partout (arena_waves.json > revive.marker_colors). */
	struct FTones
	{
		TArray<FLinearColor> Hud;
		TArray<FBSMenuColor> Menu;
	};

	const FTones& Tones()
	{
		static FTones Known;
		if (Known.Hud.Num() == 0)
		{
			FBSFlatJson Waves;
			TArray<FString> Errors;
			BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, Errors);
			for (int32 I = 0; I < 4; ++I)
			{
				const FColor Tone = FColor::FromHex(Waves.TextOr(FBSFlatJson::Key(TEXT("revive.marker_colors"), I), FString(TEXT("#eeeae0"))));
				Known.Hud.Add(FLinearColor(Tone));
				Known.Menu.Add(FBSMenuColor::Hex((static_cast<uint32>(Tone.R) << 16) | (static_cast<uint32>(Tone.G) << 8) | static_cast<uint32>(Tone.B)));
			}
		}
		return Known;
	}
}

void UBSNetOverlayWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BodyFont = BSHudPaint::GameFont(TEXT("SourceSans3-Body.ttf"), 20.f);
	NumberFont = BSHudPaint::GameFont(TEXT("SourceSans3-Bold.ttf"), 20.f, TEXT("Bold"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBSNetOverlayWidget::Setup(UBSNetSubsystem* InNet)
{
	Net = InNet;
	bReduceMotion = BSMenuDataLoader::LoadSettings().bReduceMotion;
	FBSFlatJson Hud;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Hud, Errors)) { Drawing.Load(Hud); }
	Pictures = NewObject<UBSMenuTextures>(this);
}

FLinearColor UBSNetOverlayWidget::SlotColor(int32 PlayerSlot)
{
	const TArray<FLinearColor>& Known = BSNetOverlayImpl::Tones().Hud;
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
	return World && !World->IsPaused() && !(Menus && Menus->IsMenuOpen()) && !UBSMenuTransit::IsHiding(World) && !UBSMenuTransit::IsLeaving(World);
}

void UBSNetOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (FLine& Line : Lines) { Line.AgeS += InDeltaTime; }
	Clock += InDeltaTime;
	Lines.RemoveAll([](const FLine& Line) { return Line.AgeS >= BSNetOverlayImpl::LineLifeS; });
	const UBSNetSubsystem* N = Net.Get();
	Marks.Reset();
	const APlayerController* Viewer = GetOwningPlayer();
	const ABSMatchHud* HostHud = Viewer ? Cast<ABSMatchHud>(Viewer->GetHUD()) : nullptr;
	const ABSNetGuestHud* GuestHud = Viewer ? Cast<ABSNetGuestHud>(Viewer->GetHUD()) : nullptr;
	HudShown = HostHud ? HostHud->ReadAlpha() : GuestHud ? GuestHud->ReadAlpha() : 1.f;
	if (HostHud) { HostHud->ReadTop(Eye.bBanner, Eye.HudScale); }
	else if (GuestHud) { GuestHud->ReadTop(Eye.bBanner, Eye.HudScale); }
	if (N && IsPlaying())
	{
		const APlayerController* PC = GetOwningPlayer();
		PlacePlates(FVector2f(MyGeometry.GetLocalSize()), BSHudPaint::Scale1080(MyGeometry), InDeltaTime);
		if (PC && UBSInputBinder::WasJustPressed(*PC, TEXT("team_signal"))) { SendSignal(MyGeometry); }
		PlaceMarks();
	}
	else
	{
		Plates.Reset();
		Edges.Reset();
	}
	const FVector2f Screen(MyGeometry.GetLocalSize());
	Glide.Update(Marks, Drawing, Eye, Screen.X / FMath::Max(Screen.Y, 1.f) * IBSMenuCanvas::Height, InDeltaTime);
}

// --- Noms des alliés -----------------------------------------------------------------------------------------------------

void UBSNetOverlayWidget::PlacePlates(const FVector2f& Screen, float S, float Dt)
{
	using namespace BSNetOverlayImpl;
	const UBSNetSubsystem* N = Net.Get();
	const APlayerController* PC = GetOwningPlayer();
	const TArray<FPlate> Before = Plates;
	const TArray<FEdge> EdgesBefore = Edges;
	const FVector2f Aimed(BSNetPlay::Reticle(FVector2D(Screen), static_cast<double>(UBSHeroViewComponent::AimScreenDrop(PC))));
	Plates.Reset();
	Edges.Reset();
	if (!N || !PC || !PC->PlayerCameraManager) { return; }
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const APawn* Me = PC->GetPawn();
	const UBSMatchHeroRig* Mine = Me ? UBSMatchHeroRig::Of(Me) : nullptr;
	const bool bUp = Mine && !Mine->IsDead();
	for (int32 PlayerSlot = 1; PlayerSlot <= SlotsMax; ++PlayerSlot)
	{
		// Au Débordement, ni nom ni flèche sur un adversaire : on saurait où il est à travers les murs
		const ACharacter* Hero = PlayerSlot != N->GetMySlot() && N->IsMate(PlayerSlot) ? N->GetHeroOf(PlayerSlot) : nullptr;
		const UBSMatchHeroRig* Rig = Hero ? UBSMatchHeroRig::Of(Hero) : nullptr;
		const bool bDown = Rig && Rig->IsDead();
		if (!Rig || (Hero->IsHidden() && !bDown) || N->IsAway(PlayerSlot)) { continue; }
		FPlate P;
		FVector2D Edge;
		const double Half = Hero->GetSimpleCollisionHalfHeight();
		const FVector Head = Hero->GetActorLocation() + FVector(0.0, 0.0, bDown ? TombNameCm - Half : Half + PlateUpCm);
		P.bDown = bDown;
		P.FarM = Me ? FMath::RoundToInt(static_cast<float>(FVector::Dist2D(Me->GetActorLocation(), Hero->GetActorLocation()) / 100.0)) : 0;
		const FPlate* Old = Before.FindByPredicate([PlayerSlot](const FPlate& B) { return B.Slot == PlayerSlot; });
		const FEdge* Known = EdgesBefore.FindByPredicate([PlayerSlot](const FEdge& B) { return B.Slot == PlayerSlot; });
		const float Shown = Old ? Old->Alpha : Known ? Known->Alpha : 0.f; // le nom et la flèche se passent le relais sans trou
		if (!Project(bDown ? Hero->GetActorLocation() : Head, Screen, P.At, Edge, Known ? EdgeReturns : EdgeLeaves))
		{
			if (!bUp || Edge.SizeSquared() < 0.5) { continue; }
			FEdge Mark;
			Mark.Slot = PlayerSlot;
			Mark.Name = N->NameOf(PlayerSlot);
			Mark.Way = Edge;
			Mark.bDown = bDown;
			Mark.FarM = P.FarM;
			if (Known) { Mark.Words.Lift = Known->Words.Lift; }
			// Face à un boss, seul un allié à terre mérite un repère de plus
			const float WantMark = bDown ? DownAlpha : (Eye.bBossBar ? 0.f : EdgeMateAlpha);
			Mark.Alpha = FMath::FInterpConstantTo(Shown, WantMark, Dt, PlateFadeRate);
			if (bDown) { Edges.Insert(Mark, 0); }
			else { Edges.Add(Mark); }
			continue;
		}
		if (bDown && !Project(Head, Screen, P.At, Edge)) { P.At.Y = FMath::Max(P.At.Y - 60.f * S, 60.f * S); } // de tout près : le nom reste dans l'image
		// Sous la barre de boss et les annonces, jamais dessus
		if (FMath::Abs(P.At.X - Screen.X * 0.5f) < TopHalfPx * S * FMath::Clamp(Eye.HudScale, 0.5f, 1.5f)) { P.At.Y = FMath::Max(P.At.Y, BSRunHudSignals::TopTaken(Eye) * S + 34.f * S); }
		P.Slot = PlayerSlot;
		P.Name = N->NameOf(PlayerSlot);
		P.Health = Rig->GetMaxHealth() > 0.f ? FMath::Clamp(Rig->GetHealth() / Rig->GetMaxHealth(), 0.f, 1.f) : 1.f;
		const double Far = FVector::Dist(From, Head);
		float Want = FMath::Lerp(1.f, PlateFarAlpha, static_cast<float>(FMath::Clamp((Far - PlateNearCm) / (PlateFarCm - PlateNearCm), 0.0, 1.0)));
		if (bDown) { Want = DownAlpha; }
		if (!bDown && (P.At - Aimed).Size() < Screen.Y * PlateAimShare) // on court vers un allié à terre : son nom reste
		{ Want = FMath::Min(Want, PlateAimAlpha); }
		P.Lift = Old ? Old->Lift : 0.f;
		P.Alpha = FMath::FInterpConstantTo(Shown, Want, Dt, PlateFadeRate);
		Plates.Add(P);
	}
	const FSlateFontInfo F = PlateFont(S);
	// Les lieux déjà fléchés gardent leur place : les alliés se rangent autour, ceux à terre d'abord
	TArray<FVector2D> Ways = BSHudGuides::EdgeWays(PC);
	const int32 Places = Ways.Num();
	for (const FEdge& Mark : Edges) { Ways.Add(Mark.Way); }
	BSNetPlates::Fan(Ways, EdgeGapDeg, Places);
	const float HudS = S * FMath::Clamp(Eye.HudScale, 0.5f, 1.5f);
	TArray<FBSNetPlateBox> Labels;
	TArray<FVector2D> LabelWays;
	for (int32 I = 0; I < Edges.Num(); ++I)
	{
		FEdge& Mark = Edges[I];
		// Seul l'écart glisse : la direction, elle, suit la caméra sans retard
		const FVector2D Raw = Mark.Way;
		const FVector2D& Placed = Ways[Places + I];
		const float Turn = static_cast<float>(FMath::Atan2(Raw.X * Placed.Y - Raw.Y * Placed.X, Raw.X * Placed.X + Raw.Y * Placed.Y));
		const FEdge* Was = EdgesBefore.FindByPredicate([&Mark](const FEdge& B) { return B.Slot == Mark.Slot; });
		Mark.Turn = Was ? FMath::FInterpTo(Was->Turn, Turn, Dt, EdgeTurnRate) : Turn;
		const double C = FMath::Cos(static_cast<double>(Mark.Turn));
		const double Sn = FMath::Sin(static_cast<double>(Mark.Turn));
		Mark.Way = FVector2D(Raw.X * C - Raw.Y * Sn, Raw.X * Sn + Raw.Y * C);
		if (!Mark.bDown) { continue; }
		const FVector2f Size = BSHudPaint::Measure(PlateWords(Mark.Name, true, Mark.FarM), F);
		Mark.Words.W = Size.X + 12.f * HudS;
		Mark.Words.H = Size.Y;
		Labels.Add(Mark.Words);
		LabelWays.Add(Mark.Way);
	}
	BSNetPlates::EdgeLabels(Labels, LabelWays, EdgeFrame(Screen, HudS), PlateKeepPx * S, BSHudGuides::ThreatSpots(PC), ThreatPx * HudS);
	for (int32 I = 0; I < Labels.Num(); ++I) // ceux à terre sont les premiers
	{
		const FEdge* Known = EdgesBefore.FindByPredicate([this, I](const FEdge& B) { return B.Slot == Edges[I].Slot; });
		const float Drop = static_cast<float>(BSNetPlates::LabelTop(Labels[I], LabelWays[I]) - BSNetPlates::EdgeSpot(LabelWays[I], EdgeFrame(Screen, HudS)).Y);
		Edges[I].Words = Labels[I];
		Edges[I].DropPx = Known && Known->bDown ? FMath::FInterpTo(Known->DropPx, Drop, Dt, PlateSlideRate) : Drop;
	}
	// Mêlée, relève : un nom qui en toucherait un autre glisse juste au-dessus
	TArray<FBSNetPlateBox> Boxes;
	for (const FPlate& P : Plates)
	{
		const FVector2f Size = BSHudPaint::Measure(PlateWords(P.Name, P.bDown, P.FarM), F);
		FBSNetPlateBox Box;
		Box.X = P.At.X;
		Box.Y = P.At.Y;
		Box.W = Size.X + 12.f * S;
		Box.H = Size.Y + 10.f * S;
		Box.Lift = P.Lift;
		Boxes.Add(Box);
	}
	BSNetPlates::Stack(Boxes, PlateKeepPx * S);
	for (int32 I = 0; I < Plates.Num(); ++I)
	{
		const bool bFresh = Before.FindByPredicate([this, I](const FPlate& B) { return B.Slot == Plates[I].Slot; }) == nullptr;
		Plates[I].Lift = bFresh ? Boxes[I].Lift : FMath::FInterpTo(Plates[I].Lift, Boxes[I].Lift, Dt, PlateSlideRate);
	}
}

FSlateFontInfo UBSNetOverlayWidget::PlateFont(float S) const
{
	return BSHudPaint::Readable(NumberFont, 20.f, S * FMath::Clamp(Eye.HudScale, 0.5f, 1.5f), S); // taille du HUD choisie par le joueur
}

void UBSNetOverlayWidget::PaintPlates(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const FSlateFontInfo F = PlateFont(S);
	S *= FMath::Clamp(Eye.HudScale, 0.5f, 1.5f);
	for (const FPlate& P : Plates)
	{
		const float A = P.Alpha * HudShown;
		if (A <= 0.01f) { continue; }
		const FText Words = BSNetOverlayImpl::PlateWords(P.Name, P.bDown, P.FarM);
		const FVector2f Size = Measure(Words, F);
		const float Low = P.At.Y - P.Lift;
		const float Top = Low - Size.Y;
		// Voile fondu sur les côtés : lisible sur le sol clair de la Cour comme sur la nuit du Radôme
		const float Wide = Size.X + 44.f * S;
		Gradient(Out, Layer, Geo, FVector2f(P.At.X - Wide * 0.5f, Top), FVector2f(Wide, Size.Y), true,
			{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.25f, WithAlpha(Palette::Ink, 0.55f * A)}, {0.75f, WithAlpha(Palette::Ink, 0.55f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
		TextCentered(Out, Layer + 1, Geo, P.At.X, Top, Words, F, WithAlpha(SlotColor(P.Slot), A), 2.f * S);
		if (!P.bDown && P.Health < 0.995f)
		{
			const FVector2f Bar(64.f * S, 4.f * S);
			const FVector2f At(P.At.X - Bar.X * 0.5f, Low + 2.f * S);
			Box(Out, Layer, Geo, At - FVector2f(S, S), Bar + FVector2f(2.f * S, 2.f * S), WithAlpha(Palette::Ink, 0.85f * A));
			Box(Out, Layer + 1, Geo, At, FVector2f(Bar.X * P.Health, Bar.Y), WithAlpha(P.Health < 0.3f ? Palette::HpLow : (P.Health <= 0.6f ? Palette::HpMid : Palette::HpHigh), A));
		}
	}
}

void UBSNetOverlayWidget::PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	using namespace BSNetOverlayImpl;
	const FVector2f Screen(Geo.GetLocalSize());
	const FSlateFontInfo F = PlateFont(S);
	S *= FMath::Clamp(Eye.HudScale, 0.5f, 1.5f);
	for (const FEdge& Mark : Edges)
	{
		const float A = Mark.Alpha * HudShown;
		if (A <= 0.01f) { continue; }
		const FVector2f Dir(static_cast<float>(Mark.Way.X), static_cast<float>(Mark.Way.Y));
		const FVector2f Side(-Dir.Y, Dir.X);
		const FVector2f At(BSNetPlates::EdgeSpot(Mark.Way, EdgeFrame(Screen, S)));
		const FLinearColor Tone = WithAlpha(SlotColor(Mark.Slot), A);
		if (!Mark.bDown)
		{
			// Debout : un chevron ouvert, sans mot, à sa couleur
			const TArray<FVector2f> Bent = {At - Dir * 5.f * S + Side * 10.f * S, At + Dir * 5.f * S, At - Dir * 5.f * S - Side * 10.f * S};
			BSHudPaint::Lines(Out, Layer, Geo, Bent, 6.f * S, WithAlpha(Palette::Ink, 0.7f * A));
			BSHudPaint::Lines(Out, Layer + 1, Geo, Bent, 3.f * S, Tone);
			continue;
		}
		const float Beat = bReduceMotion ? 0.f : 4.f * FMath::Sin(Clock * 5.f);
		const FVector2f Tip = At + Dir * (20.f + Beat) * S;
		const FVector2f Tail = At - Dir * (8.f - Beat) * S;
		const TArray<FVector2f> Head = {Tip, Tail + Side * 17.f * S, At + Dir * Beat * S, Tail - Side * 17.f * S};
		TArray<FVector2f> Rim = Head;
		Rim.Add(Head[0]);
		BSHudPaint::Lines(Out, Layer, Geo, Rim, 5.f * S, WithAlpha(Palette::Ink, 0.8f * A));
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[1], Head[2]}, {Tone, Tone, Tone});
		ConvexFill(Out, Layer + 1, Geo, {Head[0], Head[2], Head[3]}, {Tone, Tone, Tone});
		// Son nom, à l'intérieur de l'image, sur un voile : lisible sur tous les sols
		const FText Words = PlateWords(Mark.Name, true, Mark.FarM);
		const FVector2f Size = Measure(Words, F);
		const float Top = At.Y + Mark.DropPx;
		const float Wide = Size.X + 44.f * S;
		Gradient(Out, Layer, Geo, FVector2f(Mark.Words.X - Wide * 0.5f, Top), FVector2f(Wide, Size.Y), true,
			{{0.f, WithAlpha(Palette::Ink, 0.f)}, {0.25f, WithAlpha(Palette::Ink, 0.55f * A)}, {0.75f, WithAlpha(Palette::Ink, 0.55f * A)}, {1.f, WithAlpha(Palette::Ink, 0.f)}});
		TextCentered(Out, Layer + 1, Geo, Mark.Words.X, Top, Words, F, Tone, 2.f * S);
	}
}

// --- Signaux d'équipe ----------------------------------------------------------------------------------------------------

bool UBSNetOverlayWidget::Project(const FVector& World, const FVector2f& Screen, FVector2f& OutSpot, FVector2D& OutWay, float Safe) const
{
	const APlayerController* PC = GetOwningPlayer();
	OutWay = FVector2D(0.0, 0.0);
	if (!PC || !PC->PlayerCameraManager) { return false; }
	const FVector Seen = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation());
	const float TanHalf = BSNetOverlayImpl::TanHalf(*PC->PlayerCameraManager);
	const float Aspect = Screen.X / FMath::Max(Screen.Y, 1.f);
	OutWay = BSMatchPlay::EdgeWay(Seen, TanHalf, Aspect, Safe);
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
	const FVector Way = UBSHeroViewComponent::AimAxis(*PC);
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
	const FVector2D Middle = BSNetPlay::Reticle(FVector2D(Screen), static_cast<double>(UBSHeroViewComponent::AimScreenDrop(PC)));
	const int32 Picked = BSNetPlay::PickSignal(Middle, static_cast<double>(Screen.Y / BSNetOverlayImpl::SignalBase), Targets, T);
	if (Picked >= 0)
	{
		N->SendTeamSignal(Targets[Picked].Kind, Actors[Picked]->GetActorLocation(), Actors[Picked]);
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
		N->SendTeamSignal(EBSNetSignal::Rally, bGround ? FVector(Hit.ImpactPoint) : BSNetPlay::GroundOnPlane(From, Way, FloorZ, RangeCm), nullptr);
	}
}

void UBSNetOverlayWidget::PlaceMarks()
{
	const UBSNetSubsystem* N = Net.Get();
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!PC || !PC->PlayerCameraManager) { return; }
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Look = PC->PlayerCameraManager->GetCameraRotation();
	Eye.TanHalf = BSNetOverlayImpl::TanHalf(*PC->PlayerCameraManager);
	Eye.PitchDeg = static_cast<float>(FRotator::NormalizeAxis(Look.Pitch));
	Eye.bBossBar = false;
	for (TActorIterator<ABSBossBase> It(GetWorld()); It && !Eye.bBossBar; ++It) { Eye.bBossBar = !It->IsDead(); }
	const FBSNetSignalTuning& T = N->GetSignalTuning();
	const double Now = FPlatformTime::Seconds();
	for (const FBSNetShownSignal& Shown : N->GetSignals())
	{
		FBSRunHudSignalMark M;
		M.Kind = Shown.Signal.Kind == EBSNetSignal::Enemy ? EBSRunHudSignal::Enemy : Shown.Signal.Kind == EBSNetSignal::Object ? EBSRunHudSignal::Object : EBSRunHudSignal::Rally;
		M.Slot = Shown.Signal.Slot;
		M.Name = N->ChosenNameOf(M.Slot);
		M.Id = Shown.Id;
		M.bMine = M.Slot == N->GetMySlot();
		M.AgeS = static_cast<float>(Now - Shown.AtS);
		if (M.AgeS >= T.LifetimeS) { continue; }
		FVector Feet = BSNetSpace::ToCm(Shown.Signal.Pos);
		float HighM = T.RallyHeightM;
		if (Shown.Signal.Ref != 0)
		{
			// La cible bouge, meurt ou se ramasse : le signal la suit, puis part avec elle
			const AActor* Target = N->ActorOf(Shown.Signal.Ref);
			const ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Target);
			const ABSBossBase* Big = Cast<ABSBossBase>(Target);
			if (!Target || (Foe && Foe->IsDead()) || (Big && Big->IsDead())) { continue; }
			const double Half = Target->GetSimpleCollisionHalfHeight();
			Feet = Target->GetActorLocation() - FVector(0.0, 0.0, Half);
			HighM = Big ? T.BossHeightM : Foe ? static_cast<float>(2.0 * Half / 100.0) + T.AboveBarM : T.ObjectHeightM;
		}
		M.Feet = Look.UnrotateVector(Feet - From);
		M.Anchor = Look.UnrotateVector(Feet + FVector(0.0, 0.0, static_cast<double>(HighM) * 100.0) - From);
		M.DistM = Me ? static_cast<float>(FVector::Dist(Me->GetActorLocation(), Feet) / 100.0) : 0.f;
		Marks.Add(M);
	}
}

// --- Liaison -------------------------------------------------------------------------------------------------------------

void UBSNetOverlayWidget::PaintLines(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const
{
	using namespace BSHudPaint;
	const FVector2f Screen(Geo.GetLocalSize());
	const FSlateFontInfo F = Sized(BodyFont, 22.f * S);
	// À gauche, sous la liste de l'équipe : le centre reste au combat
	float Y = Screen.Y * 0.56f;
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
	PaintPlates(AllottedGeometry, OutDrawElements, Layer, S);
	PaintEdges(AllottedGeometry, OutDrawElements, Layer, S);
	Layer += 2;
	if (Marks.Num() > 0)
	{
		FBSMenuSlateCanvas Canvas(OutDrawElements, Layer, AllottedGeometry, Pictures);
		Glide.Paint(Canvas, Marks, Drawing, BSNetOverlayImpl::Tones().Menu, Eye, HudShown, bReduceMotion);
		Layer = Canvas.LastLayer() + 1;
	}
	PaintPing(AllottedGeometry, OutDrawElements, Layer, S);
	PaintLines(AllottedGeometry, OutDrawElements, Layer + 1, S);
	return Layer + 3;
}
