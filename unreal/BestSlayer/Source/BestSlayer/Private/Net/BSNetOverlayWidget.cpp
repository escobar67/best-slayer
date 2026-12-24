#include "Net/BSNetOverlayWidget.h"

#include "../UI/BSHudPaint.h"
#include "../UI/Menus/BSMenuSlateCanvas.h"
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
#include "Match/BSMatchHud.h"
#include "Match/BSMatchPlay.h"
#include "Net/BSNetGuestHud.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetSubsystem.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "UI/Menus/BSMenuTransit.h"
#include "UI/Menus/BSMenuWidget.h"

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
	Lines.RemoveAll([](const FLine& Line) { return Line.AgeS >= BSNetOverlayImpl::LineLifeS; });
	const UBSNetSubsystem* N = Net.Get();
	Marks.Reset();
	if (N && IsPlaying())
	{
		const APlayerController* PC = GetOwningPlayer();
		if (PC && UBSInputBinder::WasJustPressed(*PC, TEXT("team_signal"))) { SendSignal(MyGeometry); }
		PlaceMarks();
	}
	const FVector2f Screen(MyGeometry.GetLocalSize());
	Glide.Update(Marks, Drawing, Eye, Screen.X / FMath::Max(Screen.Y, 1.f) * IBSMenuCanvas::Height, InDeltaTime);
}

// --- Signaux d'équipe ----------------------------------------------------------------------------------------------------

bool UBSNetOverlayWidget::Project(const FVector& World, const FVector2f& Screen, FVector2f& OutSpot, FVector2D& OutWay) const
{
	const APlayerController* PC = GetOwningPlayer();
	OutWay = FVector2D(0.0, 0.0);
	if (!PC || !PC->PlayerCameraManager) { return false; }
	const FVector Seen = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation());
	const float TanHalf = BSNetOverlayImpl::TanHalf(*PC->PlayerCameraManager);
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
		bSent = N->SendTeamSignal(EBSNetSignal::Rally, bGround ? FVector(Hit.ImpactPoint) : BSNetPlay::GroundOnPlane(From, Way, FloorZ, RangeCm), nullptr);
	}
	if (bSent && !T.Sound.IsEmpty()) { UBSAudioSubsystem::Cue(this, T.Sound, FVector::ZeroVector, FString(), false, false); }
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
	if (const ABSMatchHud* Host = Cast<ABSMatchHud>(PC->GetHUD())) { Host->ReadTop(Eye.bBanner, Eye.HudScale); }
	else if (const ABSNetGuestHud* Guest = Cast<ABSNetGuestHud>(PC->GetHUD())) { Guest->ReadTop(Eye.bBanner, Eye.HudScale); }
	const FBSNetSignalTuning& T = N->GetSignalTuning();
	const double Now = FPlatformTime::Seconds();
	for (const FBSNetShownSignal& Shown : N->GetSignals())
	{
		FBSRunHudSignalMark M;
		M.Kind = Shown.Signal.Kind == EBSNetSignal::Enemy ? EBSRunHudSignal::Enemy : Shown.Signal.Kind == EBSNetSignal::Object ? EBSRunHudSignal::Object : EBSRunHudSignal::Rally;
		M.Slot = Shown.Signal.Slot;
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
	if (Marks.Num() > 0)
	{
		FBSMenuSlateCanvas Canvas(OutDrawElements, Layer, AllottedGeometry, Pictures);
		Glide.Paint(Canvas, Marks, Drawing, BSNetOverlayImpl::Tones().Menu, Eye, 1.f, bReduceMotion);
		Layer = Canvas.LastLayer() + 1;
	}
	PaintPing(AllottedGeometry, OutDrawElements, Layer, S);
	PaintLines(AllottedGeometry, OutDrawElements, Layer + 1, S);
	return Layer + 3;
}
