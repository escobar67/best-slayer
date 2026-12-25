#include "UI/BSHudReading.h"
#include "Core/BSLangue.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSHeroReflexLink.h"
#include "Hero/Control/BSHeroLockComponent.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/Hud/BSLockMarkWidget.h"
#include "BSHudPaint.h"
#include "Menus/BSMenuSlateCanvas.h"

namespace BSHudReadingDetail
{
	const FBSAttackRunner* RunnerOf(const AActor& Hero)
	{
		if (const UBSSevereKitComponent* S = Hero.FindComponentByClass<UBSSevereKitComponent>()) { return &S->GetKit().GetRunner(); }
		if (const UBSDemain9KitComponent* D = Hero.FindComponentByClass<UBSDemain9KitComponent>()) { return &D->GetKit().GetRunner(); }
		if (const UBSBrecheComponent* B = Hero.FindComponentByClass<UBSBrecheComponent>()) { return &B->GetKit().GetRunner(); }
		const UBSHeroCombatComponent* F = Hero.FindComponentByClass<UBSHeroCombatComponent>();
		return F ? &F->GetCombat().GetRunner() : nullptr;
	}

	FBSMenuColor Shown(const FLinearColor& C)
	{
		const FColor S = C.ToFColorSRGB();
		return FBSMenuColor{static_cast<float>(S.R) / 255.f, static_cast<float>(S.G) / 255.f, static_cast<float>(S.B) / 255.f, 1.f};
	}
}

void FBSHudReading::Start(UObject& Owner)
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Json, Errors))
	{
		Calm.HoldS = Json.NumberOr(TEXT("comfort.hud_calm_hold_s"), Calm.HoldS);
		Calm.OutS = Json.NumberOr(TEXT("comfort.hud_calm_out_s"), Calm.OutS);
		Calm.InS = Json.NumberOr(TEXT("comfort.hud_calm_in_s"), Calm.InS);
		News.Tuning.ReadS = Json.NumberOr(TEXT("announce_queue.read_s"), News.Tuning.ReadS);
		News.Tuning.StaleS = Json.NumberOr(TEXT("announce_queue.stale_s"), News.Tuning.StaleS);
		News.Tuning.BusyS = Json.NumberOr(TEXT("announce_queue.busy_s"), News.Tuning.BusyS);
		News.Tuning.RestS = Json.NumberOr(TEXT("announce_queue.boss_rest_s"), News.Tuning.RestS);
		Captions.Load(Json);
	}
	UWorld* World = Owner.GetWorld();
	if (UBSAudioSubsystem* Audio = World ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr)
	{
		Audio->OnCueHeard.AddWeakLambda(&Owner, [this](const FString& Cue, const FVector& At, bool bPlace, const FString& Who)
		{
			if (bCaptions) { Captions.Hear(Cue, At, bPlace, Who); }
		});
	}
}

FBSRunHudBeat FBSHudReading::BeatOf(const AActor& Hero)
{
	FBSRunHudBeat Out;
	const FBSHeroReflex* Reflex = BSHeroReflexLink::Of(Hero);
	if (Reflex == nullptr || !Reflex->Config.HasRebound()) { return Out; }
	Out.From = Reflex->Config.ReboundFrom;
	Out.To = Reflex->Config.ReboundTo;
	Out.Heat = Reflex->GetHeat();
	Out.HeatMax = Reflex->Config.HeatMax;
	Out.Since = Reflex->TicksSinceStrike();
	const FBSAttackRunner* Runner = BSHudReadingDetail::RunnerOf(Hero);
	if (Out.Since < 0 && Runner != nullptr && Runner->Phase == FBSAttackRunner::EPhase::Windup)
	{
		Out.ToStrike = FMath::Max(Runner->TicksLeft() - Runner->Phases[1] - Runner->Phases[2], 0);
	}
	return Out;
}

bool FBSHudReading::Strikes(const ABSBossBase& Boss)
{
	return !Boss.IsDead() && (Boss.GetBossState() == EBSBossState::Windup || Boss.GetBossState() == EBSBossState::Active);
}

FBSLockSpot FBSHudReading::LockOf(const APlayerController* Player, const FVector2f& Size)
{
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	const UBSHeroLockComponent* Held = Pawn ? Pawn->FindComponentByClass<UBSHeroLockComponent>() : nullptr;
	if (!Held || !Held->IsLocked()) { return FBSLockSpot(); }
	FVector2f Seen = Size;
	if (Seen.Y < 1.f)
	{
		int32 Wide = 0;
		int32 Tall = 0;
		Player->GetViewportSize(Wide, Tall);
		Seen = FVector2f(static_cast<float>(Wide), static_cast<float>(Tall));
	}
	return UBSLockMarkWidget::Spot(*Held, *Player, Seen);
}

void FBSHudReading::Hear(const FBSBannerState& Banner)
{
	if (Banner.Kind == HeardKind && Banner.Wave == HeardWave) { return; }
	HeardKind = Banner.Kind;
	HeardWave = Banner.Wave;
	FBSRunHudNews New;
	New.Kind = EBSAnnounce::Wave;
	New.Color = FBSMenuColor{0.925f, 0.902f, 0.855f, 1.f};
	New.LifeS = 2.2f;
	switch (Banner.Kind)
	{
	case EBSBannerKind::WaveStart: New.Title = BS_SAY("VAGUE %d", Banner.Wave); break;
	case EBSBannerKind::LastWave:
		New.Title = BS_SAY("VAGUE %d", Banner.Wave);
		New.Sub = BS_TR("Dernière vague avant le boss !");
		break;
	case EBSBannerKind::BossPhase:
		New.Kind = EBSAnnounce::Phase;
		New.Title = BS_SAY("PHASE %s", FBSBossBarModel::Roman(Banner.Wave));
		// sans le nom du boss : il est écrit juste au-dessus, sur sa barre
		break;
	default: return; // l'arrivée d'un boss a sa carte-titre, la fin de partie son écran
	}
	News.Say(New);
}

void FBSHudReading::Say(const FString& Title, const FString& Sub, const FLinearColor& Color, float LifeS, EBSAnnounce Kind, bool bNamed)
{
	FBSRunHudNews New;
	New.Kind = Kind;
	const bool bAlone = Kind == EBSAnnounce::Line && bNamed && !Sub.IsEmpty();
	New.Title = bAlone ? Sub : Title;
	New.Sub = bAlone ? FString() : Sub;
	New.Color = BSHudReadingDetail::Shown(Color);
	New.LifeS = LifeS;
	News.Say(New);
}

void FBSHudReading::FNow::See(const ABSBossBase& Boss)
{
	if (Boss.IsDead()) { return; }
	bBoss = true;
	bStrike = bStrike || Strikes(Boss);
}

void FBSHudReading::Update(const FNow& Now, float Dt)
{
	Pulse = Now.Hero != nullptr ? BeatOf(*Now.Hero) : FBSRunHudBeat();
	Focus.Update(Pulse, Now.Ready, Dt);
	Calm.Update(Now.bBusy, Dt);
	News.Update(Now.bHush, Dt, Now.bDown, Now.bStrike, Now.bBoss);
	constexpr float StillShare = 0.25f;
	constexpr float StillInS = 0.12f;
	constexpr float StillOutS = 0.5f;
	Quiet = FMath::Clamp(Quiet + (Now.bStrike ? -Dt / StillInS : Dt / StillOutS), StillShare, 1.f);
	Captions.Update(Dt);
}

int32 FBSHudReading::PaintFocus(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, UBSMenuTextures* Pictures, const APlayerController* Player, const FVector2f& Mid,
	float Zoom, float Alpha, bool bReduceMotion, bool bPhotosensitive) const
{
	if (Alpha <= 0.01f) { return Layer; }
	const float Px = BSHudPaint::Scale1080(Geo);
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, Pictures);
	Focus.Paint(Canvas, Mid.X / Px, Mid.Y / Px, Zoom, Alpha, bReduceMotion, bPhotosensitive, LockOf(Player, FVector2f(Geo.GetLocalSize())));
	return Canvas.LastLayer();
}

int32 FBSHudReading::PaintNews(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float TopPx, bool bSlim, float Zoom, float Alpha, bool bReduceMotion) const
{
	Plates.Reset();
	if (bSlim && TopPx > 0.f)
	{
		const float Px = BSHudPaint::Scale1080(Geo);
		const FBSMenuRect Bar = FBSRunHudBoss().Bar(static_cast<float>(Geo.GetLocalSize().X) / Px, FMath::Max(Zoom, 0.1f));
		Plates.Add(FBSMenuRect{Bar.X, 0.f, Bar.W, TopPx / Px});
	}
	if (!News.IsShowing() || Alpha <= 0.01f) { return Layer; }
	const FBSComfort Comfort = BSComfort::Get();
	const float K = FMath::Max(Zoom, 0.1f);
	FBSMenuRect Plate;
	const float From = TopPx / BSHudPaint::Scale1080(Geo) / K;
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, nullptr);
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, Said, [&](IBSMenuCanvas& C)
	{
		FBSRunHudZoom High(C, K, 0.f, 0.f);
		BSRunHudAnnounce::Paint(High, News, From, bSlim, Alpha, bReduceMotion, &Plate);
	});
	if (Plate.W > 0.f) { Plates.Add(FBSMenuRect{Plate.X * K, Plate.Y * K, Plate.W * K, Plate.H * K}); }
	return Canvas.LastLayer();
}

int32 FBSHudReading::PaintCaptions(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const APlayerController* Player, const FBSRunHudGaugeLayout& Layout,
	float Zoom, float Alpha) const
{
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!bCaptions || !Pawn || Captions.Shown().Num() == 0 || Alpha <= 0.01f) { return Layer; }
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, nullptr);
	Captions.PaintOver(Canvas, BSRunHudGauges::Room(Canvas.Width(), Layout, Zoom), Zoom, Pawn->GetActorLocation(), static_cast<float>(Player->GetControlRotation().Yaw), Alpha);
	return Canvas.LastLayer();
}

FBSMenuColor FBSHudReading::Ink(const FLinearColor& Color) { return BSHudReadingDetail::Shown(Color); }

int32 FBSHudReading::PaintBoss(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FBSRunHudBoss& Bar, const FBSBossBarModel& Model, float Alpha, float Under,
	float Zoom, FBSTextFit::FMemory& Memory, float& OutBottom)
{
	const float K = FMath::Max(Zoom, 0.1f);
	const FBSComfort Comfort = BSComfort::Get();
	OutBottom = Bar.Bottom(K) * BSHudPaint::Scale1080(Geo);
	FBSMenuSlateCanvas Canvas(Out, Layer, Geo, nullptr);
	FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, Memory, [&](IBSMenuCanvas& C) { Bar.Paint(C, Model, Alpha, Under, K); });
	return Canvas.LastLayer();
}
