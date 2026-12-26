#include "UI/Hud/BSRunHudSheet.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSRunHudSheetDetail
{
	constexpr FBSMenuColor Ink{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor SheetWhite{1.f, 1.f, 1.f, 1.f};
	constexpr FBSMenuColor Better{0.62f, 0.86f, 0.58f, 1.f};
	constexpr FBSMenuColor Worse{0.95f, 0.5f, 0.42f, 1.f};
	constexpr float Top = 84.f;
	constexpr float Bottom = 1000.f;

	void Fit(IBSMenuCanvas& C, const FString& Path, const FBSMenuRect& R)
	{
		const FBSMenuPoint Size = C.ImageSize(Path);
		if (Size.X <= 0.f || Size.Y <= 0.f) { return; }
		const float K = FMath::Min(R.W / Size.X, R.H / Size.Y);
		C.Image(Path, {R.X + (R.W - Size.X * K) * 0.5f, R.Y + (R.H - Size.Y * K) * 0.5f, Size.X * K, Size.Y * K}, {0.f, 0.f, 1.f, 1.f}, SheetWhite);
	}

	/** Côté de l'image d'un mutateur, et la place qu'elle prend au texte. */
	constexpr float NoteArt = 60.f;
	float NoteInset(const FBSRunHudMutator& M) { return M.Emblem.IsEmpty() ? 0.f : NoteArt + 12.f; }

	/** Une section de transformations ou de mutateurs ; renvoie le bas. Low : bas de la colonne. */
	float Notes(IBSMenuCanvas& C, const TArray<FBSRunHudMutator>& Lines, const FString& Title, float X, float Y, float W, float Low)
	{
		if (Y > Low - 130.f) { return Y; }
		BSMenuDraw::Section(C, X, Y, W, Title);
		Y += 36.f;
		if (Lines.Num() == 0) { C.Text(X, Y, BS_TR("Aucun"), BSMenuDraw::Body(19.f, BSMenuTint::Dim)); }
		for (const FBSRunHudMutator& M : Lines)
		{
			if (Y > Low - 90.f) { break; }
			const float In = NoteInset(M);
			if (In > 0.f) { C.Image(M.Emblem, {X - 4.f, Y - 17.f, NoteArt, NoteArt}, {0.f, 0.f, 1.f, 1.f}, SheetWhite); }
			C.TextFit(X + In, Y, W - In, M.Name, BSMenuDraw::Strong(20.f, M.Color));
			Y = C.Paragraph(X + In, Y + 25.f, W - In, M.Effect, BSMenuDraw::Body(18.f), 23.f, M.Kind.IsEmpty() ? 2 : 3) + 13.f;
		}
		return Y;
	}

	/** Bas de l'étendard, puis ligne de la première ressource. */
	constexpr float HemY = Top + 396.f;
	constexpr float PurseTop = HemY + 128.f;

	/** Nombre de premières ressources dont l'usage se tait, l'or d'abord, pour que la colonne tienne. */
	int32 SilentUses(const IBSMenuCanvas& C, const FBSRunHudSheetView& V, float W, float Low)
	{
		TArray<float> Rows;
		for (const FBSRunHudResource& R : V.Resources)
		{
			if (R.Count > 0) { Rows.Add(R.Usage.IsEmpty() ? 0.f : 2.f + 21.f * static_cast<float>(FMath::Min(C.Wrap(R.Usage, BSMenuDraw::Body(18.f), W - 40.f).Num(), 2))); }
		}
		int32 Out = 0;
		for (; Out < Rows.Num(); ++Out)
		{
			float Purse = 34.f * static_cast<float>(Rows.Num());
			for (int32 I = Out; I < Rows.Num(); ++I) { Purse += Rows[I]; }
			if (PurseTop + Purse <= Low) { break; }
		}
		return Out;
	}

	/** Le héros sur son étendard, sa vie, sa bourse. */
	void HeroColumn(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float X, float W)
	{
		const float Mid = X + W * 0.5f;
		const float Full = W * 900.f / 480.f;
		const float Drop = HemY - Top + 22.f;
		const FBSMenuColor Dye{V.Color.R * 0.4f + 0.04f, V.Color.G * 0.4f + 0.04f, V.Color.B * 0.4f + 0.04f, 1.f};
		BSMenuDraw::Banner(C, {X, Top - 26.f, W, Full}, Dye, FMath::Min(Drop / Full, 1.f));
		const FBSMenuPoint Size = C.ImageSize(V.Cut);
		if (Size.X > 0.f && Size.Y > 0.f)
		{
			const float K = FMath::Min(270.f / Size.Y, W / Size.X);
			C.Image(V.Cut, {Mid - Size.X * K * 0.5f, Top + 258.f - Size.Y * K, Size.X * K, Size.Y * K}, {0.f, 0.f, 1.f, 1.f}, SheetWhite);
		}
		const float Hem = W * 0.06f;
		C.Gradient({X + Hem, Top + 190.f, W - 2.f * Hem, 80.f}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.55f}}});
		C.Gradient({X + Hem, Top + 270.f, W - 2.f * Hem, 90.f}, false, {{0.f, FBSMenuColor{0.f, 0.f, 0.f, 0.55f}}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.f}}});
		C.TextFit(Mid, Top + 284.f, W - 2.f * Hem - 16.f, V.HeroName, BSMenuDraw::Title(36.f).Aligned(EBSMenuAlign::Center), 22.f);
		C.TextFit(Mid, Top + 314.f, W - 2.f * Hem - 16.f, BS_SAY("Niveau %d", V.Level) + FString(TEXT("  ·  ")) + V.Role, BSMenuDraw::Strong(20.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Center), 18.f);
		C.TextFit(Mid, Top + 338.f, W - 2.f * Hem - 60.f, BS_SAY("XP  %d / %d", V.Xp, V.XpNeeded), BSMenuDraw::Body(18.f).Aligned(EBSMenuAlign::Center), 18.f);

		float Y = HemY + 34.f;
		C.Text(X, Y, BS_TR("Points de vie"), BSMenuDraw::Body(20.f));
		C.Text(X + W, Y, FString::FromInt(FMath::CeilToInt(V.Health)) + FString(TEXT(" / ")) + FString::FromInt(FMath::RoundToInt(V.MaxHealth)), BSMenuDraw::Number(26.f).Aligned(EBSMenuAlign::Right));
		const float Share = V.MaxHealth > 0.f ? V.Health / V.MaxHealth : 0.f;
		BSMenuDraw::Bar(C, {X, Y + 13.f, W, 10.f}, Share, Share < 0.3f ? BSMenuTint::Red : (Share < 0.6f ? BSMenuTint::Ink : Better));

		BSMenuDraw::Section(C, X, PurseTop - 34.f, W, BS_TR("Ressources"));
		Y = PurseTop;
		const float Low = Bottom - (V.Seed.IsEmpty() ? 0.f : 30.f) - (V.Rerolls >= 0 ? 30.f : 0.f);
		const int32 Silent = SilentUses(C, V, W, Low);
		const FBSMenuTextStyle Uses = BSMenuDraw::Body(18.f, BSMenuTint::Dim);
		bool bPurse = false;
		int32 Seen = 0;
		for (const FBSRunHudResource& R : V.Resources)
		{
			if (R.Count <= 0) { continue; }
			bPurse = true;
			Fit(C, R.Icon, {X, Y - 20.f, 26.f, 26.f});
			// Le plafond ne se dit que lorsqu'il approche ; plein, la suite devient de l'XP : le nombre passe au cuivre
			const FString Cap = R.Cap > 0 && R.Count * 5 >= R.Cap * 4 ? FString(TEXT(" / ")) + BSMenuFormat::GroupDigits(R.Cap) : FString();
			const FBSMenuTextStyle CapStyle = BSMenuDraw::Body(18.f, BSMenuTint::Dim).Aligned(EBSMenuAlign::Right);
			const FBSMenuTextStyle CountStyle = BSMenuDraw::Number(22.f, R.Cap > 0 && R.Count >= R.Cap ? BSMenuTint::Copper : BSMenuTint::Ink).Aligned(EBSMenuAlign::Right);
			const FString Count = BSMenuFormat::GroupDigits(R.Count);
			const float CapW = Cap.IsEmpty() ? 0.f : C.TextWidth(Cap, CapStyle);
			C.TextFit(X + 40.f, Y, W - 54.f - CapW - C.TextWidth(Count, CountStyle), R.Label, BSMenuDraw::Body(20.f, BSMenuTint::Ink));
			if (!Cap.IsEmpty()) { C.Text(X + W, Y, Cap, CapStyle); }
			C.Text(X + W - CapW, Y, Count, CountStyle);
			const bool bUse = Seen++ >= Silent && !R.Usage.IsEmpty();
			Y = bUse ? C.Paragraph(X + 40.f, Y + 22.f, W - 40.f, R.Usage, Uses, 21.f, 2) + 15.f : Y + 34.f;
		}
		if (!bPurse) { C.Text(X, Y, BS_TR("Aucune"), BSMenuDraw::Body(20.f, BSMenuTint::Dim)); }
		float Foot = Bottom;
		const auto Say = [&C, &Foot, X, W](const FString& Label, const FString& Value)
		{
			C.Text(X, Foot, Label, BSMenuDraw::Body(18.f, BSMenuTint::Dim));
			C.Text(X + W, Foot, Value, BSMenuDraw::Number(18.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
			Foot -= 30.f;
		};
		if (!V.Seed.IsEmpty()) { Say(BS_TR("Graine"), V.Seed); }
		if (V.Rerolls >= 0) { Say(BS_TR("Relances de cartes"), FString::FromInt(V.Rerolls)); }
	}

	/** Effet d'un objet ; brûlé, ce qu'il en reste. */
	FString Told(const FBSRunHudItem& I)
	{
		if (I.IsAsh()) { return BS_TR("Brûlée : ne fait plus effet. Elle compte encore pour tes transformations."); }
		return I.Burned > 0 ? FBSMenuPicked::BurnedOf(I.Burned, I.Count) + TEXT(" ") + I.Description : I.Description;
	}

	/** Une section d'objets ; renvoie le bas. Room : bas à ne pas dépasser. */
	float Loot(IBSMenuCanvas& C, const TArray<FBSRunHudItem>& Items, bool bAugments, float X, float Y, float W, float Room)
	{
		int32 Total = 0;
		int32 Kinds = 0;
		for (const FBSRunHudItem& I : Items)
		{
			if (I.bAugment == bAugments)
			{
				Total += I.Count;
				++Kinds;
			}
		}
		BSMenuDraw::Section(C, X, Y, W, (bAugments ? BS_TR("Augments") : BS_TR("Objets")) + (Total > 0 ? FString(TEXT(" · ")) + FString::FromInt(Total) : FString()));
		Y += 18.f;
		if (Kinds == 0)
		{
			C.Text(X, Y + 20.f, (bAugments ? BS_TR("Aucun augment pour l'instant") : BS_TR("Aucun objet pour l'instant")), BSMenuDraw::Body(19.f, BSMenuTint::Dim));
			return Y + 62.f;
		}
		// Large quand tout tient (effet en clair), puis une ligne par objet, puis une grille d'emblèmes nommés
		const float Space = Room - Y;
		const FBSMenuTextStyle Says = BSMenuDraw::Body(18.f);
		const auto Tall = [&](const FBSRunHudItem& I) { return 76.f + 21.f * static_cast<float>(FMath::Clamp(C.Wrap(Told(I), Says, W - 74.f).Num() - 2, 0, 1)); };
		float Sum = 0.f;
		for (const FBSRunHudItem& I : Items) { Sum += I.bAugment == bAugments ? Tall(I) : 0.f; }
		const bool bBig = Sum <= Space;
		const float Step = 50.f;
		const int32 Columns = bBig || static_cast<float>(Kinds) * Step <= Space ? 1 : 2;
		const float Cell = (W - 16.f * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
		const int32 Rows = FMath::Max(FMath::FloorToInt(Space / Step), 1);
		const int32 Fits = Rows * Columns;
		const int32 Shown = !bBig && Kinds > Fits ? Fits - 1 : Kinds;
		int32 At = 0;
		float Down = Y;
		for (const FBSRunHudItem& I : Items)
		{
			if (I.bAugment != bAugments) { continue; }
			if (At >= Shown) { break; }
			const float Px = X + (Cell + 16.f) * static_cast<float>(At % Columns);
			const float Py = bBig ? Down : Y + Step * static_cast<float>(At / Columns);
			Down += bBig ? Tall(I) : 0.f;
			const FBSMenuColor Tint = BSMenuRarity::Color(I.Rarity);
			const float Side = bBig ? 60.f : 40.f;
			const FBSMenuRect E{Px, Py, Side, Side};
			C.Box(E, Ink);
			{
				// Au Brasier : l'emblème pâlit, la carte dit ce qu'il en reste
				const FBSMenuLayer Ash(C, I.IsAsh() ? 0.35f : 1.f);
				Fit(C, I.Emblem, E);
			}
			C.Frame(E, 1.f, Tint.WithA(0.5f));
			C.Box({E.X, E.Bottom() - 3.f, E.W, 3.f}, Tint);
			const float Tx = E.Right() + 14.f;
			const FString Many = I.Count > 1 ? FString(TEXT("×")) + FString::FromInt(I.Count) : FString();
			const FBSMenuTextStyle Ms = BSMenuDraw::Number(19.f);
			const float Mw = Many.IsEmpty() ? 0.f : C.TextWidth(Many, Ms) + 12.f;
			C.TextFit(Tx, Py + (bBig ? 18.f : 26.f), Px + Cell - Tx - Mw, I.IsAsh() && !bBig ? BS_SAY("%s · brûlée", I.Name) : I.Name, BSMenuDraw::Strong(20.f, I.IsAsh() ? BSMenuTint::Dim : Tint));
			if (Mw > 0.f) { C.Text(Px + Cell, Py + (bBig ? 18.f : 26.f), Many, Ms.Aligned(EBSMenuAlign::Right)); }
			if (bBig) { C.Paragraph(Tx, Py + 41.f, Px + Cell - Tx, Told(I), Says, 21.f, 3); }
			++At;
		}
		if (Kinds > Shown)
		{
			const float Px = X + (Cell + 16.f) * static_cast<float>(At % Columns);
			C.Text(Px, Y + Step * static_cast<float>(At / Columns) + 26.f, BS_COUNT(Kinds - Shown, "+%d autre, à lire en pause", "+%d autres, à lire en pause"), BSMenuDraw::Body(19.f, BSMenuTint::Dim));
			++At;
		}
		if (bBig) { return Down + 30.f; }
		return Y + Step * static_cast<float>((At + Columns - 1) / Columns) + 30.f;
	}

	/** Les six chiffres qui disent où en est le héros ; le reste n'apparaît que s'il a changé. */
	const TCHAR* const KeyFigures[6] = {TEXT("damage_mult"), TEXT("attack_speed_mult"), TEXT("crit_chance"), TEXT("skill_cooldown_mult"), TEXT("armor"), TEXT("move_speed_mult")};

	bool IsKeyFigure(const FString& Key)
	{
		for (const TCHAR* const One : KeyFigures) { if (Key == One) { return true; } }
		return false;
	}

	/** D'où vient le bonus, en une ligne : la plus forte source, et combien d'autres si la place le permet. */
	FString SourceOf(const IBSMenuCanvas& C, const FBSRunHudStatRow& R, const FBSMenuTextStyle& Style, float Room)
	{
		for (const FBSRunHudStatPart& P : R.Parts)
		{
			if (P.bSoftCap) { continue; }
			int32 Others = -1;
			for (const FBSRunHudStatPart& Q : R.Parts) { Others += Q.bSoftCap ? 0 : 1; }
			const FString First = P.Name + FString(TEXT(" ")) + P.Text;
			const FString More = Others > 0 ? First + FString(TEXT("  ·  ")) + BS_COUNT(Others, "+%d autre", "+%d autres") : First;
			return C.TextWidth(More, Style) <= Room ? More : First;
		}
		return R.Note;
	}

	/** Six grands chiffres sur deux rangs (trois si la colonne est étroite) ; renvoie le bas. */
	float Figures(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float X, float Y, float W)
	{
		const int32 Columns = W < 640.f ? 2 : 3;
		const float Cell = W / static_cast<float>(Columns);
		constexpr float RowH = 124.f;
		int32 At = 0;
		for (const TCHAR* const Key : KeyFigures)
		{
			for (const FBSRunHudStatRow& R : V.Stats)
			{
				if (!(R.Key == Key)) { continue; }
				const float Px = X + Cell * static_cast<float>(At % Columns);
				const float Py = Y + RowH * static_cast<float>(At / Columns);
				if (At % Columns == 0 && At > 0) { BSMenuDraw::Groove(C, X, Py - 12.f, W); }
				const FBSMenuColor Tone = !R.bChanged ? BSMenuTint::Ink : (R.bBetter ? Better : Worse);
				C.TextFit(Px, Py + 40.f, Cell - 24.f, R.Value, BSMenuDraw::Number(42.f, Tone), 26.f);
				C.TextFit(Px, Py + 66.f, Cell - 24.f, R.bAtCap ? BS_SAY("%s (plafond)", R.Label) : R.Label, BSMenuDraw::Body(20.f, BSMenuTint::Ink), 18.f);
				if (R.bChanged)
				{
					const FBSMenuTextStyle Origin = BSMenuDraw::Body(18.f, BSMenuTint::Dim);
					C.TextFit(Px, Py + 91.f, Cell - 24.f, SourceOf(C, R, Origin, Cell - 24.f), Origin, 18.f);
				}
				++At;
				break;
			}
		}
		return Y + RowH * static_cast<float>((At + Columns - 1) / Columns);
	}

	/** Les autres stats que la partie a changées, une ligne chacune sur deux colonnes ; renvoie le bas. */
	float OtherFigures(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float X, float Y, float W, float Low)
	{
		TArray<const FBSRunHudStatRow*> Rows;
		for (const FBSRunHudStatRow& R : V.Stats) { if (R.bChanged && !IsKeyFigure(R.Key)) { Rows.Add(&R); } }
		if (Rows.Num() == 0) { return Y; }
		BSMenuDraw::Section(C, X, Y, W, BS_TR("Autres bonus"));
		constexpr float Gap = 44.f;
		constexpr float Step = 34.f;
		const float Cell = (W - Gap) * 0.5f;
		const int32 Lines = FMath::Min((Rows.Num() + 1) / 2, FMath::Max(FMath::FloorToInt((Low - Y - 20.f) / Step), 1));
		for (int32 I = 0; I < FMath::Min(Rows.Num(), Lines * 2); ++I)
		{
			const FBSRunHudStatRow& R = *Rows[I];
			const float Px = X + (Cell + Gap) * static_cast<float>(I % 2);
			const float Py = Y + 38.f + Step * static_cast<float>(I / 2);
			const FBSMenuTextStyle Vs = BSMenuDraw::Number(20.f, R.bBetter ? Better : Worse);
			C.TextFit(Px, Py, Cell - C.TextWidth(R.Value, Vs) - 14.f, R.Label, BSMenuDraw::Body(20.f), 18.f);
			C.Text(Px + Cell, Py, R.Value, Vs.Aligned(EBSMenuAlign::Right));
		}
		return Y + 38.f + Step * static_cast<float>(Lines);
	}
}

void BSRunHudSheet::Paint(IBSMenuCanvas& Screen, const FBSRunHudSheetView& V, float Shown, bool bReduceMotion)
{
	using namespace BSRunHudSheetDetail;
	if (Shown <= 0.005f) { return; }
	const FBSMenuLayer Fade(Screen, Shown, 0.f, bReduceMotion ? 0.f : (1.f - Shown) * 18.f);
	// Le combat continue derrière : on le devine encore, au centre surtout
	Screen.Box({0.f, -20.f, Screen.Width(), IBSMenuCanvas::Height + 40.f}, Ink.WithA(0.82f));
	const float Design = FMath::Clamp(Screen.Width(), NarrowWidth, DesignWidth);
	const float Ease = (Design - NarrowWidth) / (DesignWidth - NarrowWidth);
	const float K = FMath::Min(Screen.Width() / Design, 1.f);
	FBSRunHudZoom C(Screen, K, (Screen.Width() - Design * K) * 0.5f, IBSMenuCanvas::Height * (1.f - K) * 0.5f);
	const float Left = 40.f + 16.f * Ease;
	const float HeroW = 288.f + 52.f * Ease;
	const float Gap = 44.f + 32.f * Ease;
	const float LootX = Left + HeroW + Gap;
	const float LootW = 412.f + 88.f * Ease;
	const float StatX = LootX + LootW + Gap;
	const float StatW = Design - Left - StatX;
	// Trois colonnes sur le combat assombri, sans cadre : l'étendard tient la page
	HeroColumn(C, V, Left, HeroW);
	// Les augments d'abord (ils changent la façon de jouer), en laissant toujours leur place aux objets
	const float Middle = Loot(C, V.Items, true, LootX, Top, LootW, Top + (Bottom - Top) * 0.55f);
	(void)Loot(C, V.Items, false, LootX, Middle + 14.f, LootW, Bottom + 8.f);
	BSMenuDraw::Section(C, StatX, Top, StatW, BS_TR("Ton héros en six chiffres"));
	float Y = Figures(C, V, StatX, Top + 14.f, StatW) + 22.f;
	Y = OtherFigures(C, V, StatX, Y, StatW, Bottom - 200.f) + 22.f;
	// Transformations gagnées et mutateurs, côte à côte : ce qui change les règles de cette partie
	const bool bBoth = V.Forms.Num() > 0 && V.Mutators.Num() > 0;
	const float NoteW = bBoth ? (StatW - 44.f) * 0.5f : StatW;
	if (V.Forms.Num() > 0) { (void)Notes(C, V.Forms, BS_TR("Transformations"), StatX, Y, NoteW, Bottom + 60.f); }
	if (V.Mutators.Num() > 0) { (void)Notes(C, V.Mutators, BS_TR("Mutateurs"), bBoth ? StatX + NoteW + 44.f : StatX, Y, NoteW, Bottom + 60.f); }
	if (!V.Key.IsEmpty()) { BSMenuDraw::KeyHintRight(C, Design - Left, Bottom + 54.f, V.Key, BS_TR("Relâcher pour fermer")); }
}
