#include "UI/Menus/BSMenuWidget.h"
#include "Core/BSInputBinder.h"

#include "Async/Async.h"
#include "BSMenuSlateCanvas.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "BestSlayer.h"
#include "Core/BSKeyboardLayout.h"
#include "Core/BSSaveJson.h"
#include "CoreGlobals.h"
#include "Data/BSGamePaths.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Loading/BSRunPreload.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "UI/Menus/BSMenuHub.h"
#include "UI/Menus/BSMenuOnline.h"
#include "UI/Menus/BSMenuTransit.h"

namespace BSMenuWidgetDetail
{
	constexpr float StickOn = 0.55f;
	constexpr float StickOff = 0.35f;
	/** Stick revenu au centre, et le temps qu'il doit y passer. */
	constexpr float StickRest = 0.2f;
	constexpr float StickRestS = 0.15f;
	/** Temps pendant lequel un stick doit rester poussé pour être choisi. */
	constexpr float StickHoldS = 0.12f;

	bool IsStickKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right
			|| Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down || Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
	}
	constexpr float FirstRepeatS = 0.38f;
	constexpr float NextRepeatS = 0.12f;

	/** Commande de menu d'une touche ; faux si la touche n'en est pas une. */
	bool Translate(const FKey& Key, bool bTyping, bool bInteractFirst, EBSMenuInput& OutInput)
	{
		struct FBinding
		{
			FKey Key;
			EBSMenuInput Input;
			/** Lettre ou espace : va au champ pendant une saisie. */
			bool bLetter;
		};
		static const TArray<FBinding> Bindings = {
			{EKeys::Up, EBSMenuInput::Up, false}, {EKeys::Down, EBSMenuInput::Down, false}, {EKeys::Left, EBSMenuInput::Left, false},
			{EKeys::Right, EBSMenuInput::Right, false}, {EKeys::Enter, EBSMenuInput::Accept, false}, {EKeys::SpaceBar, EBSMenuInput::Accept, true},
			{EKeys::Escape, EBSMenuInput::Back, false}, {EKeys::Tab, EBSMenuInput::Details, false}, {EKeys::BackSpace, EBSMenuInput::Erase, false},
			{EKeys::Gamepad_DPad_Up, EBSMenuInput::Up, false}, {EKeys::Gamepad_DPad_Down, EBSMenuInput::Down, false},
			{EKeys::Gamepad_DPad_Left, EBSMenuInput::Left, false}, {EKeys::Gamepad_DPad_Right, EBSMenuInput::Right, false},
			{EKeys::Gamepad_FaceButton_Bottom, EBSMenuInput::Accept, false}, {EKeys::Gamepad_FaceButton_Right, EBSMenuInput::Back, false},
			{EKeys::Gamepad_FaceButton_Top, EBSMenuInput::Details, false}, {EKeys::Gamepad_FaceButton_Left, EBSMenuInput::Erase, false}, {EKeys::Gamepad_LeftShoulder, EBSMenuInput::PrevTab, false},
			{EKeys::Gamepad_RightShoulder, EBSMenuInput::NextTab, false}, {EKeys::Gamepad_Special_Right, EBSMenuInput::Start, false}};
		// La touche Interagir du joueur referme ce qu'elle a ouvert (forge) ; elle passe devant les raccourcis, pas devant les flèches et la validation
		const bool bInteract = (!bTyping || Key.IsGamepadKey()) && UBSInputBinder::IsKeyOf(Key, TEXT("interact"));
		const std::string Place = Key.IsGamepadKey() || bTyping ? std::string() : BSKeyboardLayout::Current().ToPhysical(BSSaveJson::ToUtf8(Key.GetFName().ToString()));
		if (!(bInteract && bInteractFirst) && (Place == "Q" || Place == "E"))
		{
			OutInput = Place == "Q" ? EBSMenuInput::PrevTab : EBSMenuInput::NextTab;
			return true;
		}
		for (const FBinding& B : Bindings)
		{
			if (B.Key == Key && !(bTyping && B.bLetter))
			{
				if (bInteract && bInteractFirst && !UBSMenuWidget::IsCoreKey(Key))
				{
					break;
				}
				OutInput = B.Input;
				return true;
			}
		}
		OutInput = bInteract ? EBSMenuInput::Interact : OutInput;
		return bInteract;
	}

	/** Une touche tenue se répète pour naviguer et effacer, jamais pour valider ou fermer. */
	bool Repeats(EBSMenuInput In)
	{
		return In == EBSMenuInput::Up || In == EBSMenuInput::Down || In == EBSMenuInput::Left || In == EBSMenuInput::Right || In == EBSMenuInput::Erase;
	}
}

namespace BSMenuTexturesDetail
{
	/** Les grands fonds sont peints en 4K ; sous 1440p, leur version 1080p suffit et se lit quatre fois plus vite. */
	bool WantsLight(const FString& Path)
	{
		if (!Path.Contains(TEXT("/Data/fonds/")) || GEngine == nullptr || GEngine->GameViewport == nullptr) { return false; }
		FVector2D Size = FVector2D::ZeroVector;
		GEngine->GameViewport->GetViewportSize(Size);
		return Size.Y > 1.0 && Size.Y < 1440.0;
	}

	FString FileOf(const FString& Path)
	{
		const FString Full = BSGamePaths::UiImage(Path);
		if (!WantsLight(Path)) { return Full; }
		const FString Light = FPaths::Combine(FPaths::GetPath(Full), TEXT("1080"), FPaths::GetCleanFilename(Full));
		return FPaths::FileExists(Light) ? Light : Full;
	}

	const TCHAR* const SmallTag = TEXT("@petit");

	bool IsCard(const FString& Path) { return Path.Contains(TEXT("/Data/cards/emblem_")) || Path.Contains(TEXT("/Data/forge/mut_")); }

	/** Petite image peinte pour elle-même (contour épais, sans étincelles) : dossier petit/ à côté, même nom. Vide : cette image n'en a pas. */
	FString OwnSmall(const FString& Path)
	{
		if (!IsCard(Path)) { return FString(); }
		const FString Full = FileOf(Path);
		const FString Own = FPaths::Combine(FPaths::GetPath(Full), TEXT("petit"), FPaths::GetCleanFilename(Full));
		return FPaths::FileExists(Own) ? Own : FString();
	}

	/** Version pour les petites cases ; faux si l'image est déjà petite. Marche hors du fil de jeu. */
	bool Reduce(const FString& Path, const FImage& Big, FImage& OutSmall)
	{
		constexpr int32 Px = UBSMenuTextures::SmallPx;
		const FString Own = OwnSmall(Path);
		if (!Own.IsEmpty() && FImageUtils::LoadImage(*Own, OutSmall)) { return true; }
		if (Big.SizeX <= Px || Big.SizeY <= 0) { return false; }
		Big.ResizeTo(OutSmall, Px, FMath::Max(Px * Big.SizeY / Big.SizeX, 1), ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		return true;
	}
}

const FSlateBrush* UBSMenuTextures::Keep(const FString& Name, UTexture2D* Texture, const FString& File)
{
	TSharedPtr<FSlateBrush> Brush;
	if (Texture != nullptr)
	{
		Loaded.Add(Name, Texture);
		Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		Brush->ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		Brush->DrawAs = ESlateBrushDrawType::Image;
	}
	else
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Menus : image absente : %s"), *File);
	}
	Brushes.Add(Name, Brush);
	return Brush.Get();
}

const FSlateBrush* UBSMenuTextures::KeepBoth(const FString& Path, const FString& File, const FImage& Big, const FImage* Small)
{
	const FString Name = Path + BSMenuTexturesDetail::SmallTag;
	if (Small != nullptr && !Brushes.Contains(Name)) { Keep(Name, FImageUtils::CreateTexture2DFromImage(*Small), File); }
	return Brushes.Contains(Path) ? Brushes.FindRef(Path).Get() : Keep(Path, FImageUtils::CreateTexture2DFromImage(Big), File);
}

const FSlateBrush* UBSMenuTextures::Find(const FString& Path)
{
	if (const TSharedPtr<FSlateBrush>* Known = Brushes.Find(Path))
	{
		return Known->Get();
	}
	if (!IsInGameThread())
	{
		return nullptr; // écran de chargement : ses images ont été lues avant
	}
	const FString Full = BSMenuTexturesDetail::FileOf(Path);
	UBSRunPreload::NoteStall(this, Path);
	Ahead.Remove(Path);
	FImage Big;
	FImage Small;
	if (Path.IsEmpty() || !FPaths::FileExists(Full) || !FImageUtils::LoadImage(*Full, Big)) { return Keep(Path, nullptr, Full); }
	return KeepBoth(Path, Full, Big, BSMenuTexturesDetail::Reduce(Path, Big, Small) ? &Small : nullptr);
}

bool UBSMenuTextures::IsComing(const FString& Path)
{
	if (OnTheWay.Contains(Path)) { return true; }
	if (Ahead.Remove(Path) == 0) { return false; }
	Ahead.Insert(Path, 0);
	return true;
}

const FSlateBrush* UBSMenuTextures::Drawn(const FString& Path, float OnScreen)
{
	const bool bSmall = OnScreen <= static_cast<float>(SmallPx);
	if (bSmall && BSMenuTexturesDetail::IsCard(Path)) { return FindSmall(Path); }
	if (!Brushes.Contains(Path) && IsInGameThread() && IsComing(Path)) { return nullptr; }
	const FSlateBrush* Big = Find(Path);
	return bSmall && Big != nullptr && static_cast<float>(Big->ImageSize.X) > OnScreen * 2.5f ? FindSmall(Path) : Big;
}

void UBSMenuTextures::LoadAhead(const FString& Path)
{
	if (Path.IsEmpty() || Brushes.Contains(Path) || OnTheWay.Contains(Path) || Ahead.Contains(Path)) { return; }
	Ahead.Add(Path);
	PumpAhead();
}

void UBSMenuTextures::LoadAhead(const TArray<FString>& Paths)
{
	for (const FString& Path : Paths) { LoadAhead(Path); }
}

void UBSMenuTextures::PumpAhead()
{
	while (Ahead.Num() > 0 && OnTheWay.Num() < AheadAtOnce)
	{
		const FString Path = Ahead[0];
		Ahead.RemoveAt(0);
		const FString Full = BSMenuTexturesDetail::FileOf(Path);
		if (Brushes.Contains(Path) || !FPaths::FileExists(Full)) { continue; }
		OnTheWay.Add(Path);
		// Le module se charge sur le fil de jeu ; la lecture et le décodage n'y touchent plus
		FModuleManager::LoadModuleChecked<IModuleInterface>(TEXT("ImageWrapper"));
		const TWeakObjectPtr<UBSMenuTextures> Weak(this);
		AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Weak, Path, Full]()
		{
			const TSharedPtr<FImage> Pixels = MakeShared<FImage>();
			const TSharedPtr<FImage> Reduced = MakeShared<FImage>();
			const bool bRead = FImageUtils::LoadImage(*Full, *Pixels);
			const bool bReduced = bRead && BSMenuTexturesDetail::Reduce(Path, *Pixels, *Reduced);
			AsyncTask(ENamedThreads::GameThread, [Weak, Path, Full, Pixels, Reduced, bRead, bReduced]()
			{
				UBSMenuTextures* Self = Weak.Get();
				if (Self == nullptr)
				{
					return;
				}
				Self->OnTheWay.Remove(Path);
				if (bRead) { Self->KeepBoth(Path, Full, *Pixels, bReduced ? Reduced.Get() : nullptr); }
				Self->PumpAhead();
			});
		});
	}
}

const FSlateBrush* UBSMenuTextures::FindSmall(const FString& Path)
{
	const FString Name = Path + BSMenuTexturesDetail::SmallTag;
	if (const TSharedPtr<FSlateBrush>* Known = Brushes.Find(Name))
	{
		return Known->Get();
	}
	if (!IsInGameThread() || Brushes.Contains(Path))
	{
		return Find(Path); // écran de chargement, ou image déjà petite : l'entière est là
	}
	if (IsComing(Path)) { return nullptr; }
	// Une carte vue seulement en petit ne charge pas sa grande image
	FImage Small;
	const FString Own = BSMenuTexturesDetail::OwnSmall(Path);
	if (!Own.IsEmpty() && FImageUtils::LoadImage(*Own, Small)) { return Keep(Name, FImageUtils::CreateTexture2DFromImage(Small), Own); }
	const FSlateBrush* Big = Find(Path);
	const TSharedPtr<FSlateBrush> Both = Brushes.FindRef(Name);
	return Both.IsValid() ? Both.Get() : Big;
}

void UBSMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
}

void UBSMenuWidget::SetScreen(const TSharedPtr<FBSMenuScreen>& InScreen)
{
	// Une touche relâchée après la fermeture part au jeu : ne pas la croire encore tenue à la prochaine station
	if (!Screen.IsValid() || !InScreen.IsValid()) { HeldKey = FKey(); }
	Screen = InScreen;
	Stick = FBSMenuStickRepeat();
	SetVisibility(Screen.IsValid() ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	if (Screen.IsValid())
	{
		Screen->Resize(BaseWidth);
	}
}

void UBSMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2f Size = MyGeometry.GetLocalSize();
	if (Size.Y > 1.f)
	{
		BaseWidth = static_cast<float>(Size.X / Size.Y) * IBSMenuCanvas::Height;
	}
	// Une image longue (chargement) ne fait pas sauter une animation d'entrée
	const float Dt = FMath::Min(InDeltaTime, 0.05f);
	if (BackT >= 0.f)
	{
		BackT = BackT + Dt < BSMenuOnline::BackS ? BackT + Dt : -1.f;
	}
	if (NoteT >= 0.f) { NoteT = NoteT + Dt < BSMenuOnline::NoteS ? NoteT + Dt : -1.f; }
	if (!Screen.IsValid())
	{
		// Un écran ouvert fige le hub : consigne, fenêtre d'enchaînement et mesure reprennent où elles en étaient
		if (Overlay.IsValid()) { Overlay->Time += Dt; }
		return;
	}
	Screen->Resize(BaseWidth);
	if (UBSMenuTransit::IsHiding(GetWorld()))
	{
		return; // l'entrée de l'écran se joue une fois le voile levé
	}
	if (StickWish.IsValid())
	{
		StickWishS -= Dt;
		if (!Screen->WantsKey()) { StickWish = FKey(); }
		else if (StickWishS <= 0.f) { Take(StickWish); }
	}
	TickStick(Dt);
	// Fenêtre quittée touche tenue : son relâchement n'arrivera pas, un maintien s'arrête donc ici
	if (FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive()) { Screen->Release(); }
	Screen->Tick(Dt);
}

int32 UBSMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	FBSMenuSlateCanvas Canvas(OutDrawElements, Base, AllottedGeometry, Textures);
	if (Overlay.IsValid() && !Screen.IsValid())
	{
		BSKeyGlyph::SetPadShown(Overlay->Env.bPad);
		const FBSComfort Comfort = BSComfort::Get();
		FBSTextFit::Run(Canvas, Comfort.TextScale, Comfort.bContrast, TextRoom, [this](IBSMenuCanvas& C) { Overlay->Paint(C); });
	}
	if (Screen.IsValid())
	{
		Screen->Paint(Canvas);
	}
	BSMenuOnline::PaintBack(Canvas, BackT, bBackStill);
	if (BackT < 0.f) { BSMenuOnline::PaintNote(Canvas, NoteT, Note, bBackStill); }
	return Canvas.LastLayer();
}

bool UBSMenuWidget::IsCoreKey(const FKey& Key)
{
	return Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Enter || Key == EKeys::Escape
		|| Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right
		|| Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right;
}

FReply UBSMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!Screen.IsValid())
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (UBSMenuTransit::IsHiding(GetWorld()) || UBSMenuTransit::IsLeaving(GetWorld()))
	{
		return FReply::Handled(); // un écran que le voile cache ne répond pas à l'aveugle
	}
	const FKey Key = InKeyEvent.GetKey();
	HeldKey = Key;
	if (Key == Taken)
	{
		// Encore tenue depuis qu'elle a été choisie : sa répétition ne pilote pas le menu
		if (InKeyEvent.IsRepeat()) { return FReply::Handled(); }
		Taken = FKey();
	}
	if (Screen->WantsKey())
	{
		// La touche qui a ouvert la capture se répète tant qu'elle est tenue : seul un nouvel appui compte
		if (!InKeyEvent.IsRepeat()) { Capture(Key); }
		return FReply::Handled();
	}
	Screen->Env.bPad = Key.IsGamepadKey();
	bCharTaken = false;
	if (Screen->WantsPaste() && InKeyEvent.IsControlDown() && !InKeyEvent.IsAltDown()) // AltGr = Ctrl + Alt : il écrit [ ou @
	{
		// Coller : une adresse ou une graine reçue d'un ami ; les autres raccourcis n'écrivent rien
		if (Key == EKeys::V && !InKeyEvent.IsRepeat())
		{
			FString Pasted;
			FPlatformApplicationMisc::ClipboardPaste(Pasted);
			Screen->Pasted(Pasted);
		}
		bCharTaken = true;
		return FReply::Handled();
	}
	EBSMenuInput Command = EBSMenuInput::Accept;
	if (BSMenuWidgetDetail::Translate(Key, Screen->IsTyping(), Screen->ClosesOnInteract(), Command))
	{
		// Au pavé de la manette, Y tenu efface toute l'adresse
		if (!InKeyEvent.IsRepeat() || BSMenuWidgetDetail::Repeats(Command) || (Command == EBSMenuInput::Details && Screen->IsTyping()))
		{
			Screen->Input(Command);
		}
		bCharTaken = true;
		return FReply::Handled();
	}
	return Screen->IsTyping() ? FReply::Handled() : Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UBSMenuWidget::NativeOnKeyChar(const FGeometry& InGeometry, const FCharacterEvent& InCharEvent)
{
	if (!Screen.IsValid() || !Screen->IsTyping())
	{
		return Super::NativeOnKeyChar(InGeometry, InCharEvent);
	}
	// Le caractère vraiment tapé, Maj compris : sur un clavier AZERTY, les chiffres et le point en dépendent
	const TCHAR Code = InCharEvent.GetCharacter();
	if (!bCharTaken && Code >= 32 && Code != 127)
	{
		FString Typed;
		Typed.AppendChar(Code);
		Screen->Typed(Typed);
	}
	return FReply::Handled();
}

FReply UBSMenuWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == StickWish) { StickWish = FKey(); }
	if (InKeyEvent.GetKey() == HeldKey) { HeldKey = FKey(); }
	if (InKeyEvent.GetKey() == Taken) { Taken = FKey(); }
	EBSMenuInput Let = EBSMenuInput::Back;
	if (Screen.IsValid() && BSMenuWidgetDetail::Translate(InKeyEvent.GetKey(), Screen->IsTyping(), Screen->ClosesOnInteract(), Let) && Let == EBSMenuInput::Accept) { Screen->Release(); }
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void UBSMenuWidget::NativeOnFocusLost(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusLost(InFocusEvent);
	if (Screen.IsValid()) { Screen->Release(); }
}

FReply UBSMenuWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey Key = InAnalogEvent.GetKey();
	if (Screen.IsValid() && (Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY))
	{
		(Key == EKeys::Gamepad_LeftX ? Stick.X : Stick.Y) = InAnalogEvent.GetAnalogValue();
		return FReply::Handled();
	}
	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

void UBSMenuWidget::Capture(const FKey& Key)
{
	if (BSMenuWidgetDetail::IsStickKey(Key))
	{
		StickWish = Key;
		StickWishS = BSMenuWidgetDetail::StickHoldS;
		return;
	}
	Take(Key);
}

void UBSMenuWidget::Take(const FKey& InKey)
{
	const FKey Key = InKey; // InKey peut être StickWish, vidé ici
	StickWish = FKey();
	Screen->Env.bPad = Key.IsGamepadKey();
	Taken = Key;
	if (Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right)
	{
		Stick.bLocked = true;
		Stick.Wait = BSMenuWidgetDetail::StickRestS;
	}
	Screen->KeyPressed(Key.GetFName().ToString());
}

void UBSMenuWidget::TickStick(float Dt)
{
	using namespace BSMenuWidgetDetail;
	if (Stick.bLocked)
	{
		// Unreal annonce le stick bien avant la butée : il doit rester au centre un moment avant de piloter de nouveau
		Stick.Wait = FMath::Max(FMath::Abs(Stick.X), FMath::Abs(Stick.Y)) < StickRest ? Stick.Wait - Dt : StickRestS;
		Stick.bLocked = Stick.Wait > 0.f;
		Stick.Held = -1;
		return;
	}
	const float Threshold = Stick.Held >= 0 ? StickOff : StickOn;
	int32 Dir = -1;
	if (FMath::Max(FMath::Abs(Stick.X), FMath::Abs(Stick.Y)) > Threshold)
	{
		const bool bVertical = FMath::Abs(Stick.Y) >= FMath::Abs(Stick.X);
		// Vers le haut : Y positif
		Dir = static_cast<int32>(bVertical ? (Stick.Y > 0.f ? EBSMenuInput::Up : EBSMenuInput::Down) : (Stick.X > 0.f ? EBSMenuInput::Right : EBSMenuInput::Left));
	}
	if (Dir < 0)
	{
		Stick.Held = -1;
		return;
	}
	if (Screen->WantsKey()) { return; }
	Stick.Wait -= Dt;
	if (Dir != Stick.Held || Stick.Wait <= 0.f)
	{
		Stick.Wait = Dir != Stick.Held ? FirstRepeatS : NextRepeatS;
		Stick.Held = Dir;
		Screen->Env.bPad = true;
		Screen->Input(static_cast<EBSMenuInput>(Dir));
	}
}

FBSMenuPoint UBSMenuWidget::ToBase(const FGeometry& Geo, const FPointerEvent& Event) const
{
	const FVector2f Local = Geo.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const double K = IBSMenuCanvas::Height / FMath::Max(static_cast<double>(Geo.GetLocalSize().Y), 1.0);
	return FBSMenuPoint{static_cast<float>(Local.X * K), static_cast<float>(Local.Y * K)};
}

FReply UBSMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Screen.IsValid())
	{
		return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	}
	if (Screen->Env.bPad && FBSHeroKeyWatch::IsOnPad())
	{
		return FReply::Handled(); // table bousculée : même seuil qu'en jeu, ni les icônes ni le curseur ne bougent
	}
	if (!InMouseEvent.GetCursorDelta().IsNearlyZero())
	{
		Screen->Env.bPad = false;
	}
	Screen->PointerMove(ToBase(InGeometry, InMouseEvent));
	return FReply::Handled();
}

FReply UBSMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Screen.IsValid())
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	Screen->Env.bPad = false; // un clic, lui, est toujours voulu
	if (Screen->WantsKey())
	{
		Capture(InMouseEvent.GetEffectingButton());
	}
	else if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Screen->PointerDown(ToBase(InGeometry, InMouseEvent));
	}
	else if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Screen->Input(EBSMenuInput::Back);
	}
	else if (Screen->ClosesOnInteract() && UBSInputBinder::IsKeyOf(InMouseEvent.GetEffectingButton(), TEXT("interact")))
	{
		Screen->Input(EBSMenuInput::Interact);
	}
	// Un clic dans le vide ne fait pas perdre le clavier au menu
	SetKeyboardFocus();
	return FReply::Handled();
}

FReply UBSMenuWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Deux clics rapides : le second compte comme un appui, il peut être la touche choisie
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UBSMenuWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Screen.IsValid())
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}
	Screen->PointerUp();
	return FReply::Handled();
}

FReply UBSMenuWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!Screen.IsValid())
	{
		return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
	}
	if (Screen->WantsKey())
	{
		if (InMouseEvent.GetWheelDelta() != 0.f) { Capture(InMouseEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown); }
		return FReply::Handled();
	}
	const float Turned = InMouseEvent.GetWheelDelta();
	if (Turned != 0.f && Screen->ClosesOnInteract() && UBSInputBinder::IsKeyOf(Turned > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown, TEXT("interact")))
	{
		Screen->Input(EBSMenuInput::Interact);
		return FReply::Handled();
	}
	Screen->Wheel(Turned);
	return FReply::Handled();
}
