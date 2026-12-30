#include "UI/Menus/BSMenuTransit.h"

#include "BSMenuSlateCanvas.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Loading/BSRunPreload.h"
#include "Misc/App.h"
#include "MoviePlayer.h"
#include "UI/Menus/BSMenuDataLoader.h"
#include "UI/Menus/BSMenuWidget.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

namespace BSMenuTransitDetail
{
	/** Au-dessus des menus (50) et de tout le reste. */
	constexpr int32 VeilZ = 1000;

	/** Voile et écran de chargement. En Slate pur : le lecteur de films d'Unreal peut le dessiner depuis un autre fil. */
	class SBSMenuVeil : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SBSMenuVeil) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const TSharedRef<FBSMenuVeilState>& InState)
		{
			State = InState;
			// L'image change à chaque dessin, jamais prise dans un cache
			ForceVolatile(true);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			FBSMenuSlateCanvas Canvas(OutDrawElements, LayerId, AllottedGeometry, State->Textures);
			State->Pass.Paint(Canvas, State->Texts, FPlatformTime::Seconds());
			return Canvas.LastLayer();
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override { return FVector2D(1920.0, 1080.0); }
		/** Un clic pendant le passage ne touche ni l'ancien menu, ni le nouveau. */
		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override { return FReply::Handled(); }
		virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override { return FReply::Handled(); }

	private:
		TSharedPtr<FBSMenuVeilState> State;
	};
}

void UBSMenuTransit::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State = MakeShared<FBSMenuVeilState>();
	LoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UBSMenuTransit::HandleMapLoaded);
}

void UBSMenuTransit::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(LoadedHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(StepHandle);
	StepHandle.Reset();
	HideVeil();
	Open = nullptr;
	if (State.IsValid()) { State->Textures = nullptr; }
	Super::Deinitialize();
}

UBSMenuTransit* UBSMenuTransit::Of(const UWorld* World)
{
	const UGameInstance* Game = World != nullptr ? World->GetGameInstance() : nullptr;
	return Game != nullptr ? Game->GetSubsystem<UBSMenuTransit>() : nullptr;
}

bool UBSMenuTransit::IsLeaving(const UWorld* World)
{
	const UBSMenuTransit* Transit = Of(World);
	return Transit != nullptr && Transit->State.IsValid() && Transit->State->Pass.IsLeaving();
}

bool UBSMenuTransit::IsHiding(const UWorld* World)
{
	return Cover(World) >= 1.f;
}

float UBSMenuTransit::Cover(const UWorld* World)
{
	const UBSMenuTransit* Transit = Of(World);
	return Transit != nullptr && Transit->State.IsValid() ? Transit->State->Pass.Veil(FPlatformTime::Seconds()) : 0.f;
}

void UBSMenuTransit::Go(const UWorld* World, const FBSMenuLoadCard& Card, const FBSMenuTexts& Texts, TFunction<void()> OpenMap)
{
	UBSMenuTransit* Transit = Of(World);
	UGameViewportClient* View = Transit != nullptr ? Transit->GetGameInstance()->GetGameViewportClient() : nullptr;
	if (View == nullptr || !FSlateApplication::IsInitialized() || !FApp::CanEverRender())
	{
		OpenMap();
		return;
	}
	if (!Transit->State->Pass.IsLeaving())
	{
		Transit->Viewport = View;
		Transit->Begin(Card, Texts, MoveTemp(OpenMap));
	}
}

void UBSMenuTransit::Begin(const FBSMenuLoadCard& Card, const FBSMenuTexts& Texts, TFunction<void()> OpenMap)
{
	if (!bTuned)
	{
		bTuned = true;
		FBSMenuFiles Files;
		TArray<FString> Errors;
		if (BSMenuDataLoader::LoadFiles(Files, Errors)) { State->Pass.Tuning.Load(Files.Hud); }
	}
	if (Textures == nullptr) { Textures = NewObject<UBSMenuTextures>(this); }
	// Tout ce que l'autre fil lira se charge ici : image, polices, textes
	Textures->Find(Card.Art);
	FBSMenuSlateCanvas::WarmFonts();
	State->Textures = Textures;
	State->Texts = Texts;
	Open = MoveTemp(OpenMap);
	bLoaded = false;

	FBSMenuLoadCard Shown = Card;
	// Hasard d'affichage : ne touche pas au tirage de la partie
	Shown.FirstTip = BSMenuLoading::QuickTip(Texts, State->Pass.Tuning.TipCount, static_cast<int32>(FPlatformTime::Cycles64() % 1000u));
	State->Pass.Start(Shown, FPlatformTime::Seconds());
	for (const FString& Face : State->Pass.Faces()) { Textures->Find(Face); }
	ShowVeil();
	if (!StepHandle.IsValid())
	{
		// Le métronome du moteur tourne aussi quand la partie est en pause
		StepHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBSMenuTransit::Step), 0.f);
	}
}

bool UBSMenuTransit::Step(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	State->Pass.Hold(UBSRunPreload::IsHolding(GetGameInstance()), UBSRunPreload::Share(GetGameInstance()));
	if (bLoaded)
	{
		bLoaded = false;
		State->Pass.Arrive(Now);
		ShowVeil(); // repasse devant les écrans que la nouvelle carte vient de poser
	}
	if (State->Pass.Tick(Now) && Open)
	{
		// L'ouverture bloque le jeu : ce double du voile, dessiné par le lecteur de films, garde l'image en mouvement
		if (IsMoviePlayerEnabled())
		{
			FLoadingScreenAttributes Attributes;
			Attributes.bAutoCompleteWhenLoadingCompletes = true;
			Attributes.bMoviesAreSkippable = false;
			Attributes.MinimumLoadingScreenDisplayTime = -1.f;
			Attributes.WidgetLoadingScreen = SNew(BSMenuTransitDetail::SBSMenuVeil, State.ToSharedRef());
			GetMoviePlayer()->SetupLoadingScreen(Attributes);
		}
		const TFunction<void()> OpenNow = MoveTemp(Open);
		Open = nullptr;
		OpenNow();
	}
	if (State->Pass.IsActive())
	{
		// L'arrivée se découvre : la souris revient au jeu dès que l'image revient
		if (Veil.IsValid() && State->Pass.GetStage() == FBSMenuPassage::EStage::Reveal) { Veil->SetVisibility(EVisibility::HitTestInvisible); }
		return true;
	}
	HideVeil();
	StepHandle.Reset();
	return false;
}

void UBSMenuTransit::HandleMapLoaded(UWorld* LoadedWorld)
{
	bLoaded = bLoaded || (State.IsValid() && State->Pass.IsLeaving() && !Open && Of(LoadedWorld) == this);
}

void UBSMenuTransit::ShowVeil()
{
	UGameViewportClient* View = Viewport.Get();
	if (View == nullptr)
	{
		return;
	}
	HideVeil();
	Veil = SNew(BSMenuTransitDetail::SBSMenuVeil, State.ToSharedRef());
	View->AddViewportWidgetContent(Veil.ToSharedRef(), BSMenuTransitDetail::VeilZ);
}

void UBSMenuTransit::HideVeil()
{
	if (Veil.IsValid() && Viewport.IsValid()) { Viewport->RemoveViewportWidgetContent(Veil.ToSharedRef()); }
	Veil.Reset();
}
