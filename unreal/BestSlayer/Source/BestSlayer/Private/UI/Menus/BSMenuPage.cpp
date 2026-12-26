#include "UI/Menus/BSMenuPage.h"

#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"
#include "Core/BSLangue.h"

namespace BSMenuPageDetail
{
	constexpr float FocusS = 0.11f;
	constexpr float PressS = 0.16f;

	/** Zone du curseur d'une ligne Slider : même calcul au dessin et à la souris. */
	float RatioAt(const FBSMenuRect& R, float X)
	{
		const FBSMenuRect Track = BSMenuDraw::SliderTrack(R);
		return Track.W > 0.f ? FMath::Clamp((X - Track.X) / Track.W, 0.f, 1.f) : 0.f;
	}
}

void FBSMenuPage::Set(const TArray<FBSMenuItem>& NewItems, const FString& DefaultFocus)
{
	const FString Kept = FocusId();
	const TArray<FBSMenuItem> Old = Items;
	Items = NewItems;
	for (FBSMenuItem& Item : Items)
	{
		for (const FBSMenuItem& Before : Old)
		{
			if (Before.Id == Item.Id)
			{
				Item.Glow = Before.Glow;
				Item.Press = Before.Press;
				break;
			}
		}
	}
	Focus = -1;
	if (!Kept.IsEmpty() && SetFocus(Kept))
	{
		return;
	}
	if (!DefaultFocus.IsEmpty() && SetFocus(DefaultFocus))
	{
		return;
	}
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (Items[I].bEnabled)
		{
			Focus = I;
			return;
		}
	}
}

int32 FBSMenuPage::IndexOf(const FString& Id) const
{
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (Items[I].Id == Id)
		{
			return I;
		}
	}
	return -1;
}

FBSMenuItem* FBSMenuPage::Find(const FString& Id)
{
	const int32 I = IndexOf(Id);
	return I >= 0 ? &Items[I] : nullptr;
}

const FBSMenuItem* FBSMenuPage::Find(const FString& Id) const
{
	const int32 I = IndexOf(Id);
	return I >= 0 ? &Items[I] : nullptr;
}

FString FBSMenuPage::FocusId() const
{
	return Items.IsValidIndex(Focus) ? Items[Focus].Id : FString();
}

bool FBSMenuPage::SetFocus(const FString& Id)
{
	const int32 I = IndexOf(Id);
	if (I < 0 || !Reachable(Items[I]) || I == Focus)
	{
		return false;
	}
	Focus = I;
	return true;
}

bool FBSMenuPage::Move(EBSMenuInput Dir)
{
	if (!Items.IsValidIndex(Focus))
	{
		return false;
	}
	const bool bVertical = Dir == EBSMenuInput::Up || Dir == EBSMenuInput::Down;
	const float Sign = Dir == EBSMenuInput::Down || Dir == EBSMenuInput::Right ? 1.f : -1.f;
	const FBSMenuRect& From = Items[Focus].Rect;
	int32 Best = -1;
	float BestCost = 0.f;
	int32 Wrap = -1;
	float WrapCost = 0.f;
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		if (I == Focus || !Reachable(Items[I]))
		{
			continue;
		}
		const FBSMenuRect& R = Items[I].Rect;
		// Écart entre bords dans l'axe perpendiculaire : 0 si les deux éléments se font face
		const float Side = bVertical ? FMath::Max(FMath::Max(R.X - From.Right(), From.X - R.Right()), 0.f)
									 : FMath::Max(FMath::Max(R.Y - From.Bottom(), From.Y - R.Bottom()), 0.f);
		const float Center = bVertical ? FMath::Abs((R.X + R.W * 0.5f) - (From.X + From.W * 0.5f)) : FMath::Abs((R.Y + R.H * 0.5f) - (From.Y + From.H * 0.5f));
		const float Ahead = Sign * (bVertical ? (R.Y + R.H * 0.5f) - (From.Y + From.H * 0.5f) : (R.X + R.W * 0.5f) - (From.X + From.W * 0.5f));
		const float Half = 0.5f * FMath::Min(bVertical ? From.H : From.W, bVertical ? R.H : R.W);
		if (Ahead > Half * 0.5f)
		{
			// À gauche ou à droite, on ne quitte pas la ligne pour un élément loin en diagonale
			if (!bVertical && Side > 60.f && Side > Ahead)
			{
				continue;
			}
			const float Cost = Ahead + 3.f * Side + 0.15f * Center;
			if (Best < 0 || Cost < BestCost)
			{
				Best = I;
				BestCost = Cost;
			}
		}
		else if (bVertical && Ahead < 0.f)
		{
			const float Cost = Ahead + 3.f * Side;
			if (Wrap < 0 || Cost < WrapCost)
			{
				Wrap = I;
				WrapCost = Cost;
			}
		}
	}
	const int32 Next = Best >= 0 ? Best : Wrap;
	if (Next < 0)
	{
		return false;
	}
	Focus = Next;
	return true;
}

int32 FBSMenuPage::At(const FBSMenuPoint& P) const
{
	for (int32 I = Items.Num() - 1; I >= 0; --I)
	{
		if (Items[I].Rect.Contains(P))
		{
			return I;
		}
	}
	return -1;
}

void FBSMenuPage::Tick(float Dt, bool bInstant)
{
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		FBSMenuItem& Item = Items[I];
		const float Target = I == Focus ? 1.f : 0.f;
		const float Step = bInstant ? 1.f : Dt / BSMenuPageDetail::FocusS;
		Item.Glow = Item.Glow < Target ? FMath::Min(Item.Glow + Step, Target) : FMath::Max(Item.Glow - Step * 0.6f, Target);
		Item.Press = FMath::Max(Item.Press - Dt / BSMenuPageDetail::PressS, 0.f);
	}
}

EBSMatter FBSMenuScreen::Stuff() const { return EBSMatter::Slate; }

void FBSMenuScreen::Resize(float NewWidth)
{
	const float Scale = BSComfort::Get().TextScale;
	if (NewWidth > 0.f && (FMath::Abs(NewWidth - Width) > 0.5f || Page.Items.Num() == 0 || Scale != LaidScale || LaidLangue != BSLangue::Revision()))
	{
		LaidLangue = BSLangue::Revision();
		Width = NewWidth;
		LaidScale = Scale;
		Rebuild();
		LayoutConfirm();
	}
}

void FBSMenuScreen::Tick(float Dt)
{
	Time += Dt;
	if (bTagsForPad != Env.bPad)
	{
		bTagsForPad = Env.bPad;
		Rebuild();   // les pastilles suivent l'appareil en main ; le focus est gardé
	}
	Page.Tick(Dt, Env.bReduceMotion);
	if (Confirm.bOpen)
	{
		Confirm.Time += Dt;
		Confirm.Page.Tick(Dt, Env.bReduceMotion);
	}
	OnTick(Dt);
}

bool FBSMenuScreen::HasEvent(const FString& Id) const
{
	for (const FBSMenuEvent& E : Events)
	{
		if (E.Id == Id)
		{
			return true;
		}
	}
	return false;
}

void FBSMenuScreen::Ask(const FString& Title, const FString& InText, const FString& Yes, const FString& No, const FBSMenuEvent& OnYes)
{
	Confirm = FBSMenuConfirm();
	Confirm.bOpen = true;
	Confirm.Title = Title;
	Confirm.Text = InText;
	Confirm.OnYes = OnYes;
	FBSMenuItem NoItem;
	NoItem.Id = TEXT("no");
	NoItem.Label = No;
	NoItem.Kind = EBSMenuItemKind::Button;
	FBSMenuItem YesItem = NoItem;
	YesItem.Id = TEXT("yes");
	YesItem.Label = Yes;
	Confirm.Page.Set({YesItem, NoItem}, TEXT("no"));
	LayoutConfirm();
	Sound(EBSMenuSound::Open);
}

void FBSMenuScreen::LayoutConfirm()
{
	if (Confirm.Page.Items.Num() == 2)
	{
		const FBSMenuRect Box = BSMenuDraw::ConfirmBox(Width);
		const float W = (Box.W - 96.f - 20.f) * 0.5f;
		Confirm.Page.Items[0].Rect = FBSMenuRect{Box.X + 48.f, Box.Bottom() - 100.f, W, 58.f};
		Confirm.Page.Items[1].Rect = FBSMenuRect{Box.X + 48.f + W + 20.f, Box.Bottom() - 100.f, W, 58.f};
	}
}

void FBSMenuScreen::Activate(FBSMenuPage& P, int32 Index)
{
	if (!P.Items.IsValidIndex(Index))
	{
		return;
	}
	if (!P.Items[Index].bEnabled)
	{
		Sound(EBSMenuSound::Refuse);
		return;
	}
	P.Items[Index].Press = 1.f;
	// Copie : l'action peut reconstruire la page
	const FBSMenuItem Item = P.Items[Index];
	if (&P == &Confirm.Page)
	{
		Confirm.bOpen = false;
		if (Item.Id == FString(TEXT("yes")))
		{
			Sound(EBSMenuSound::Accept);
			const FBSMenuEvent Yes = Confirm.OnYes;
			OnConfirmed(Yes);
		}
		else
		{
			Sound(EBSMenuSound::Back);
		}
		return;
	}
	OnAccept(Item);
}

void FBSMenuScreen::Input(EBSMenuInput In)
{
	if (Confirm.bOpen)
	{
		if (In == EBSMenuInput::Back)
		{
			Confirm.bOpen = false;
			Sound(EBSMenuSound::Back);
		}
		else if (In == EBSMenuInput::Accept)
		{
			Activate(Confirm.Page, Confirm.Page.Focus);
		}
		else if ((In == EBSMenuInput::Left || In == EBSMenuInput::Right || In == EBSMenuInput::Up || In == EBSMenuInput::Down) && Confirm.Page.Items.Num() == 2)
		{
			Confirm.Page.Focus = 1 - Confirm.Page.Focus;
			Sound(EBSMenuSound::Focus);
		}
		return;
	}
	if (OnInput(In) || !AcceptsInput())
	{
		return;
	}
	const FBSMenuItem* Current = Page.Focused();
	const bool bRow = Current != nullptr && Current->bEnabled && (Current->Kind == EBSMenuItemKind::Option || Current->Kind == EBSMenuItemKind::Slider);
	switch (In)
	{
	case EBSMenuInput::Accept:
		Activate(Page, Page.Focus);
		break;
	case EBSMenuInput::Back:
		OnBack();
		break;
	case EBSMenuInput::Left:
	case EBSMenuInput::Right:
		if (bRow)
		{
			const FBSMenuItem Item = *Current;
			OnAdjust(Item, In == EBSMenuInput::Right ? 1 : -1);
			break;
		}
		[[fallthrough]];
	case EBSMenuInput::Up:
	case EBSMenuInput::Down:
		if (Page.Move(In))
		{
			const FBSMenuItem Item = *Page.Focused();
			OnFocus(Item);
		}
		break;
	case EBSMenuInput::Interact:
	case EBSMenuInput::Start:
		// La touche qui a ouvert la station la referme ; l'appui d'ouverture lui-même ne compte pas
		if (bInteractCloses && Time > 0.2f) { OnBack(); }
		break;
	default:
		break;
	}
}

void FBSMenuScreen::PointerMove(const FBSMenuPoint& P)
{
	const bool bFirst = LastPointer.X < 0.f;
	const bool bMoved = FMath::Abs(P.X - LastPointer.X) + FMath::Abs(P.Y - LastPointer.Y) > 1.f;
	LastPointer = P;
	if (bFirst || !bMoved)
	{
		return;
	}
	if (!DragId.IsEmpty())
	{
		SlideTo(P);
		return;
	}
	if (!Confirm.bOpen && (!AcceptsInput() || IgnoresHover()))
	{
		return;
	}
	FBSMenuPage& Target = Confirm.bOpen ? Confirm.Page : Page;
	const int32 I = Target.At(P);
	if (I >= 0 && Target.SetFocus(Target.Items[I].Id))
	{
		if (Confirm.bOpen)
		{
			Sound(EBSMenuSound::Focus);
			return;
		}
		const FBSMenuItem Item = Target.Items[I];
		OnFocus(Item);
	}
}

void FBSMenuScreen::SlideTo(const FBSMenuPoint& P)
{
	const FBSMenuItem* Item = Page.Find(DragId);
	if (Item != nullptr)
	{
		const FBSMenuItem Copy = *Item;
		OnSlide(Copy, BSMenuPageDetail::RatioAt(Copy.Rect, P.X));
	}
}

void FBSMenuScreen::PointerDown(const FBSMenuPoint& P)
{
	LastPointer = P;
	if (!Confirm.bOpen && !AcceptsInput())
	{
		// Un clic pendant l'entrée en scène la termine, comme une touche
		OnInput(EBSMenuInput::Accept);
		return;
	}
	FBSMenuPage& Target = Confirm.bOpen ? Confirm.Page : Page;
	const int32 I = Target.At(P);
	if (I < 0)
	{
		return;
	}
	Target.SetFocus(Target.Items[I].Id);
	const FBSMenuItem Item = Target.Items[I];
	if (Item.bEnabled && Item.Kind == EBSMenuItemKind::Slider)
	{
		DragId = Item.Id;
		SlideTo(P);
		return;
	}
	if (Item.bEnabled && Item.Kind == EBSMenuItemKind::Option)
	{
		// Moitié gauche de la valeur : précédent ; ailleurs : suivant
		const FBSMenuRect Track = BSMenuDraw::ChoiceTrack(Item.Rect);
		OnAdjust(Item, P.X >= Track.X && P.X < Track.X + Track.W * 0.5f ? -1 : 1);
		return;
	}
	Activate(Target, I);
}

void FBSMenuScreen::DrawItems(IBSMenuCanvas& Canvas) const
{
	for (int32 I = 0; I < Page.Items.Num(); ++I)
	{
		BSMenuDraw::Item(Canvas, Page.Items[I], I == Page.Focus && !Confirm.bOpen, Time);
	}
}

void FBSMenuScreen::Paint(IBSMenuCanvas& Canvas) const
{
	BSKeyGlyph::SetPadShown(Env.bPad);
	const FBSComfort& Look = BSComfort::Get();
	FBSTextFit::Run(Canvas, Look.TextScale, Look.bContrast, TextRoom, [this](IBSMenuCanvas& C)
	{
		OnPaint(C);
		if (Confirm.bOpen) { BSMenuDraw::ConfirmWindow(C, Confirm, Texts, Env, Stuff()); }
	});
}
