#include "UI/Hud/BSRunHudSheet.h"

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

	/** Niveaux en acier, objets à leur rareté, le reste en cuivre. */
	FBSMenuColor PartColor(const FBSRunHudStatPart& P)
	{
		if (!P.Rarity.IsEmpty()) { return BSMenuRarity::Color(P.Rarity); }
		return P.Name == FString(TEXT("Niveaux")) ? BSMenuTint::Steel : BSMenuTint::Copper;
	}

	/** Côté de l'image d'un mutateur, et la place qu'elle prend au texte. */
	constexpr float NoteArt = 60.f;
	float NoteInset(const FBSRunHudMutator& M) { return M.Emblem.IsEmpty() ? 0.f : NoteArt + 12.f; }

	/** Hauteur d'une section de transformations ou de mutateurs, titre compris ; nulle si elle est vide. */
	float NotesHeight(IBSMenuCanvas& C, const TArray<FBSRunHudMutator>& Lines, float W)
	{
		float Out = Lines.Num() > 0 ? 62.f : 0.f;
		for (const FBSRunHudMutator& M : Lines) { Out += 38.f + 23.f * static_cast<float>(FMath::Clamp(C.Wrap(M.Effect, BSMenuDraw::Body(18.f), W - NoteInset(M)).Num(), 1, 2)); }
		return Out;
	}

	/** Une section de transformations ou de mutateurs ; renvoie le bas. Low : bas de la colonne. */
	float Notes(IBSMenuCanvas& C, const TArray<FBSRunHudMutator>& Lines, const TCHAR* Title, float X, float Y, float W, float Low)
	{
		if (Y > Low - 130.f) { return Y; }
		BSMenuDraw::Section(C, X, Y, W, Title);
		Y += 36.f;
		if (Lines.Num() == 0) { C.Text(X, Y, FString(TEXT("Aucun")), BSMenuDraw::Body(19.f, BSMenuTint::Dim)); }
		for (const FBSRunHudMutator& M : Lines)
		{
			if (Y > Low - 90.f) { break; }
			const float In = NoteInset(M);
			if (In > 0.f) { C.Image(M.Emblem, {X - 4.f, Y - 17.f, NoteArt, NoteArt}, {0.f, 0.f, 1.f, 1.f}, SheetWhite); }
			C.TextFit(X + In, Y, W - In, M.Name, BSMenuDraw::Strong(20.f, M.Color));
			Y = C.Paragraph(X + In, Y + 25.f, W - In, M.Effect, BSMenuDraw::Body(18.f), 23.f, 2) + 13.f;
		}
		return Y;
	}

	/** Ligne de la première ressource, sous la vie. */
	constexpr float PurseTop = Top + 330.f;

	/** Ce que la colonne du héros garde : Silent premières ressources sans usage ; Aside 1 : mutateurs sous la défense, 2 : transformations aussi. */
	struct FHeroPlan
	{
		int32 Silent = 0;
		int32 Aside = 0;
	};

	FHeroPlan PlanHero(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float W, float SpareW, float SpareH)
	{
		TArray<float> Rows;
		for (const FBSRunHudResource& R : V.Resources)
		{
			if (R.Count > 0) { Rows.Add(R.Usage.IsEmpty() ? 0.f : 5.f + 21.f * static_cast<float>(FMath::Min(C.Wrap(R.Usage, BSMenuDraw::Body(18.f), W - 40.f).Num(), 3))); }
		}
		FHeroPlan Out;
		for (Out.Silent = 0; Out.Silent <= Rows.Num(); ++Out.Silent)
		{
			float Purse = 32.f * static_cast<float>(FMath::Max(Rows.Num(), 1));
			for (int32 I = Out.Silent; I < Rows.Num(); ++I) { Purse += Rows[I]; }
			for (Out.Aside = 0; Out.Aside < 3; ++Out.Aside)
			{
				const float Here = Purse + (Out.Aside < 2 ? NotesHeight(C, V.Forms, W) : 0.f) + (Out.Aside < 1 ? NotesHeight(C, V.Mutators, W) : 0.f);
				const float There = (Out.Aside > 0 ? NotesHeight(C, V.Mutators, SpareW) : 0.f) + (Out.Aside > 1 ? NotesHeight(C, V.Forms, SpareW) : 0.f);
				if (Here <= Bottom - 60.f - PurseTop && (There <= 0.f || There <= SpareH)) { return Out; }
			}
		}
		Out.Aside = 0;
		return Out;
	}

	/** Spare : place sous la colonne de défense, pour ce que le plan y envoie. */
	void HeroColumn(IBSMenuCanvas& C, const FBSRunHudSheetView& V, float X, float W, const FBSMenuRect& Spare, const FHeroPlan& Plan)
	{
		const float Side = FMath::Min(150.f, W * 0.42f);
		const FBSMenuRect Face{X, Top, Side, Side};
		C.Box(Face, V.Ground);
		C.Image(V.Art, Face, V.FaceUv, SheetWhite);
		C.Frame(Face, 1.f, V.Color.WithA(0.7f));
		C.Box({Face.X, Face.Bottom() - 3.f, Face.W, 3.f}, V.Color);
		const float Tx = Face.Right() + 20.f;
		// Un nom long passe sur deux lignes plutôt que d'être coupé
		const FBSMenuTextStyle NameStyle = BSMenuDraw::Title(C.TextWidth(V.HeroName, BSMenuDraw::Title(38.f)) <= X + W - Tx ? 38.f : 28.f);
		const TArray<FString> NameLines = C.Wrap(V.HeroName, NameStyle, X + W - Tx);
		float Ny = Top + (NameLines.Num() > 1 ? 18.f : 38.f);
		for (int32 I = 0; I < NameLines.Num() && I < 2; ++I)
		{
			C.TextFit(Tx, Ny, X + W - Tx, NameLines[I], NameStyle, 22.f);
			Ny += 28.f;
		}
		C.TextFit(Tx, Ny + 1.f, X + W - Tx, V.Role, BSMenuDraw::Body(19.f, BSMenuTint::Dim));
		C.Text(Tx, Top + 112.f, FString(TEXT("Niveau ")) + FString::FromInt(V.Level), BSMenuDraw::Strong(24.f));
		C.TextFit(Tx, Top + 141.f, X + W - Tx, FString(TEXT("XP  ")) + FString::FromInt(V.Xp) + FString(TEXT(" / ")) + FString::FromInt(V.XpNeeded), BSMenuDraw::Body(18.f));
		float Y = Top + 172.f;
		BSMenuDraw::Bar(C, {X, Y, W, 6.f}, V.XpNeeded > 0 ? static_cast<float>(V.Xp) / static_cast<float>(V.XpNeeded) : 0.f, BSMenuTint::Steel);
		Y += 46.f;
		C.Text(X, Y, FString(TEXT("Points de vie")), BSMenuDraw::Body(19.f));
		C.Text(X + W, Y, FString::FromInt(FMath::CeilToInt(V.Health)) + FString(TEXT(" / ")) + FString::FromInt(FMath::RoundToInt(V.MaxHealth)), BSMenuDraw::Number(24.f).Aligned(EBSMenuAlign::Right));
		const float Share = V.MaxHealth > 0.f ? V.Health / V.MaxHealth : 0.f;
		BSMenuDraw::Bar(C, {X, Y + 14.f, W, 10.f}, Share, Share < 0.3f ? BSMenuTint::Red : (Share < 0.6f ? BSMenuTint::Ink : Better));

		Y += 76.f;
		BSMenuDraw::Section(C, X, Y, W, TEXT("Ressources"));
		Y += 36.f;
		// À quoi sert chaque ressource : écrit tant qu'il y a la place. Quand la colonne déborde, les mutateurs puis les
		// transformations passent sous la défense ; en dernier recours l'usage se tait, l'or d'abord
		const FBSMenuTextStyle Uses = BSMenuDraw::Body(18.f, BSMenuTint::Dim);
		bool bPurse = false;
		int32 Seen = 0;
		for (const FBSRunHudResource& R : V.Resources)
		{
			if (R.Count <= 0) { continue; } // une ressource vide prend la place d'un mutateur
			bPurse = true;
			Fit(C, R.Icon, {X, Y - 20.f, 26.f, 26.f});
			// Le plafond se lit à côté du compte ; plein, la suite devient de l'XP : le nombre passe au cuivre
			const FString Cap = R.Cap > 0 ? FString(TEXT(" / ")) + BSMenuFormat::GroupDigits(R.Cap) : FString();
			const FBSMenuTextStyle CapStyle = BSMenuDraw::Body(18.f, BSMenuTint::Dim).Aligned(EBSMenuAlign::Right);
			const FBSMenuTextStyle CountStyle = BSMenuDraw::Number(20.f, R.Cap > 0 && R.Count >= R.Cap ? BSMenuTint::Copper : BSMenuTint::Ink).Aligned(EBSMenuAlign::Right);
			const FString Count = BSMenuFormat::GroupDigits(R.Count);
			const float CapW = C.TextWidth(Cap, CapStyle);
			C.TextFit(X + 40.f, Y, W - 54.f - CapW - C.TextWidth(Count, CountStyle), R.Label, BSMenuDraw::Body(19.f));
			if (!Cap.IsEmpty()) { C.Text(X + W, Y, Cap, CapStyle); }
			C.Text(X + W - CapW, Y, Count, CountStyle);
			const bool bUse = Seen++ >= Plan.Silent && !R.Usage.IsEmpty();
			Y = bUse ? C.Paragraph(X + 40.f, Y + 22.f, W - 40.f, R.Usage, Uses, 21.f, 3) + 15.f : Y + 32.f;
		}
		if (!bPurse)
		{
			C.Text(X, Y, FString(TEXT("Aucune")), BSMenuDraw::Body(19.f, BSMenuTint::Dim));
			Y += 32.f;
		}
		// Transformations gagnées d'abord : ce que le joueur a construit ; la section n'existe pas avant la première
		if (V.Forms.Num() > 0 && Plan.Aside < 2) { Y = Notes(C, V.Forms, TEXT("Transformations"), X, Y + 26.f, W, Bottom); }
		if (Plan.Aside < 1) { (void)Notes(C, V.Mutators, TEXT("Mutateurs"), X, Y + 26.f, W, Bottom); }
		float Sy = Spare.Y;
		if (V.Forms.Num() > 0 && Plan.Aside > 1) { Sy = Notes(C, V.Forms, TEXT("Transformations"), Spare.X, Sy, Spare.W, Bottom + 60.f) + 26.f; }
		if (Plan.Aside > 0) { (void)Notes(C, V.Mutators, TEXT("Mutateurs"), Spare.X, Sy, Spare.W, Bottom + 60.f); }
		if (V.Rerolls >= 0)
		{
			C.Text(X, Bottom - 30.f, FString(TEXT("Relances de cartes")), BSMenuDraw::Body(18.f, BSMenuTint::Dim));
			C.Text(X + W, Bottom - 30.f, FString::FromInt(V.Rerolls), BSMenuDraw::Number(18.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
		}
		if (!V.Seed.IsEmpty())
		{
			C.Text(X, Bottom, FString(TEXT("Graine")), BSMenuDraw::Body(18.f, BSMenuTint::Dim));
			C.Text(X + W, Bottom, V.Seed, BSMenuDraw::Number(18.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Right));
		}
	}

	/** Effet d'un objet ; brûlé, ce qu'il en reste. */
	FString Told(const FBSRunHudItem& I)
	{
		if (I.IsAsh()) { return TEXT("Brûlée : plus de bonus. Elle compte encore pour tes transformations."); }
		return I.Burned > 0 ? FString(I.Burned > 1 ? FString::FromInt(I.Burned) + TEXT(" brûlées. ") : FString(TEXT("Une brûlée. "))) + I.Description : I.Description;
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
		BSMenuDraw::Section(C, X, Y, W, FString(bAugments ? TEXT("Augments") : TEXT("Objets")) + (Total > 0 ? FString(TEXT(" · ")) + FString::FromInt(Total) : FString()));
		Y += 18.f;
		if (Kinds == 0)
		{
			C.Text(X, Y + 20.f, FString(bAugments ? TEXT("Aucun augment pour l'instant") : TEXT("Aucun objet pour l'instant")), BSMenuDraw::Body(19.f, BSMenuTint::Dim));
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
			C.TextFit(Tx, Py + (bBig ? 18.f : 26.f), Px + Cell - Tx - Mw, I.Name + (I.IsAsh() && !bBig ? TEXT(" · brûlée") : TEXT("")), BSMenuDraw::Strong(20.f, I.IsAsh() ? BSMenuTint::Dim : Tint));
			if (Mw > 0.f) { C.Text(Px + Cell, Py + (bBig ? 18.f : 26.f), Many, Ms.Aligned(EBSMenuAlign::Right)); }
			if (bBig) { C.Paragraph(Tx, Py + 41.f, Px + Cell - Tx, Told(I), Says, 21.f, 3); }
			++At;
		}
		if (Kinds > Shown)
		{
			const float Px = X + (Cell + 16.f) * static_cast<float>(At % Columns);
			C.Text(Px, Y + Step * static_cast<float>(At / Columns) + 26.f, FString(TEXT("+")) + FString::FromInt(Kinds - Shown) + FString(TEXT(" autres, à lire en pause")), BSMenuDraw::Body(19.f, BSMenuTint::Dim));
			++At;
		}
		if (bBig) { return Down + 30.f; }
		return Y + Step * static_cast<float>((At + Columns - 1) / Columns) + 30.f;
	}

	FString PartWord(const FBSRunHudStatPart& P)
	{
		return (P.Name.StartsWith(TEXT("Rendements")) ? FString(TEXT("Rendement réduit")) : P.Name) + FString(TEXT(" ")) + P.Text;
	}

	/** Sources nommées en entier, à la ligne quand il le faut ; Draw nul : mesure seule. Renvoie le nombre de lignes. */
	int32 PartLines(const IBSMenuCanvas& C, IBSMenuCanvas* Draw, const FBSRunHudStatRow& R, float X, float Base, float W)
	{
		constexpr int32 MaxPartLines = 3;
		float Tx = X;
		int32 Line = 0;
		for (int32 I = 0; I < R.Parts.Num(); ++I)
		{
			const FBSRunHudStatPart& P = R.Parts[I];
			const FBSMenuTextStyle S = BSMenuDraw::Body(18.f, P.bGood ? PartColor(P) : Worse);
			const FString Word = PartWord(P);
			const float Ww = C.TextWidth(Word, S);
			if (Tx > X && Tx + Ww > X + W)
			{
				Tx = X;
				++Line;
				if (Line + 1 == MaxPartLines && I + 1 < R.Parts.Num())
				{
					const int32 Left = R.Parts.Num() - I;
					if (Draw) { Draw->Text(X, Base + 22.f * static_cast<float>(Line), FString(TEXT("+")) + FString::FromInt(Left) + FString(TEXT(" autres")), BSMenuDraw::Body(18.f, BSMenuTint::Dim)); }
					break;
				}
			}
			if (Draw) { Draw->TextFit(Tx, Base + 22.f * static_cast<float>(Line), X + W - Tx, Word, S); }
			Tx += Ww + 16.f;
		}
		return Line + 1;
	}

	/** Hauteur d'une ligne de stat ; Detail 2 : sources nommées, 1 : barre seule, 0 : valeur seule. */
	float RowHeight(const IBSMenuCanvas& C, const FBSRunHudStatRow& R, int32 Detail, float W)
	{
		if (!R.bChanged || R.Parts.Num() == 0) { return R.Note.IsEmpty() ? 31.f : 52.f; }
		return 31.f + (R.Note.IsEmpty() ? 0.f : 21.f) + (Detail >= 1 && R.Parts.Num() > 1 ? 11.f : 0.f)
			+ (Detail >= 2 ? 4.f + 22.f * static_cast<float>(PartLines(C, nullptr, R, 0.f, 0.f, W)) : 0.f);
	}

	void StatRow(IBSMenuCanvas& C, const FBSRunHudStatRow& R, float X, float Y, float W, int32 Detail)
	{
		const FBSMenuColor Tone = !R.bChanged ? BSMenuTint::Soft.WithA(0.75f) : (R.bBetter ? Better : Worse);
		const FString Value = R.bAtCap ? R.Value + FString(TEXT("  (plafond)")) : R.Value;
		const FBSMenuTextStyle Vs = BSMenuDraw::Number(20.f, Tone);
		C.TextFit(X, Y + 20.f, W - C.TextWidth(Value, Vs) - 14.f, R.Label, BSMenuDraw::Body(19.f, R.bChanged ? BSMenuTint::Ink : BSMenuTint::Dim));
		C.Text(X + W, Y + 20.f, Value, Vs.Aligned(EBSMenuAlign::Right));
		float At = Y + 28.f;
		if (!R.Note.IsEmpty())
		{
			// Ce que vaut la valeur, sous le libellé ; la source vient après
			C.Text(X, At + 13.f, R.Note, BSMenuDraw::Body(18.f, BSMenuTint::Soft));
			At += 21.f;
		}
		if (!R.bChanged || R.Parts.Num() == 0 || Detail < 1) { return; }
		float Sum = 0.f;
		for (const FBSRunHudStatPart& P : R.Parts) { Sum += P.Weight; }
		// Chaque segment vaut sa part du bonus ; un malus est creux
		float Px = X;
		const float Room = W - 3.f * static_cast<float>(R.Parts.Num() - 1);
		// Une seule source : son nom suffit, une barre pleine n'apprendrait rien
		const bool bBar = R.Parts.Num() > 1;
		if (!bBar) { At -= 11.f; }
		for (const FBSRunHudStatPart& P : R.Parts)
		{
			if (!bBar) { break; }
			const float Pw = FMath::Max(Room * P.Weight / FMath::Max(Sum, 0.0001f), 3.f);
			const FBSMenuRect Seg{Px, At, FMath::Min(Pw, X + W - Px), 5.f};
			if (P.bGood) { C.Box(Seg, PartColor(P)); }
			else { C.Frame(Seg, 1.f, Worse); }
			Px += Pw + 3.f;
		}
		if (Detail < 2) { return; }
		(void)PartLines(C, &C, R, X, At + 24.f, W);
	}

	/** Bonus nul et sans intérêt à lire ligne par ligne : « 0 % », « ×1,00 », « +0 % ». */
	bool IsNeutral(const FBSRunHudStatRow& R)
	{
		return !R.bChanged && (R.Value == BSRunHudFormat::Stat(TEXT("pct"), 0.0) || R.Value == FString(TEXT("+")) + BSRunHudFormat::Stat(TEXT("pct"), 0.0)
			|| R.Value == BSRunHudFormat::Stat(TEXT("mult"), 1.0) || R.Value == BSRunHudFormat::Stat(TEXT("int"), 0.0));
	}

	/** Renvoie le bas de la colonne, où peut venir « Sans bonus ». */
	float StatColumn(IBSMenuCanvas& C, const FBSRunHudSheetView& V, EBSRunHudStatGroup A, EBSRunHudStatGroup B, const FString& TitleA, const FString& TitleB, float X, float W)
	{
		// Le détail se retire par degrés plutôt que de couper des lignes
		int32 Detail = 2;
		bool bIdle = true;
		for (; ; --Detail)
		{
			float Need = 2.f * 42.f + 20.f + 110.f; // les stats sans bonus, repliées en bas
			for (const FBSRunHudStatRow& R : V.Stats)
			{
				if ((R.Group == A || R.Group == B) && !IsNeutral(R)) { Need += RowHeight(C, R, Detail, W); }
			}
			if (Need <= Bottom - Top + 16.f) { break; }
			if (Detail == 0)
			{
				bIdle = false;
				break;
			}
		}
		float Y = Top + 16.f;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const EBSRunHudStatGroup G = Pass == 0 ? A : B;
			bool bAny = false;
			for (const FBSRunHudStatRow& R : V.Stats)
			{
				if (R.Group != G || IsNeutral(R) || (!bIdle && !R.bChanged)) { continue; }
				if (!bAny)
				{
					BSMenuDraw::Section(C, X, Y, W, Pass == 0 ? TitleA : TitleB);
					Y += 18.f;
					bAny = true;
				}
				StatRow(C, R, X, Y, W, Detail);
				Y += RowHeight(C, R, Detail, W);
			}
			if (bAny) { Y += 44.f; }
		}
		return Y;
	}

	/** Tout ce qui vaut zéro tient en une phrase : les vrais bonus ressortent. Vide s'il n'y a rien ou pas la place. */
	FString IdleOf(const FBSRunHudSheetView& V, EBSRunHudStatGroup A, EBSRunHudStatGroup B, float Y)
	{
		FString Idle;
		for (const FBSRunHudStatRow& R : V.Stats)
		{
			if ((R.Group == A || R.Group == B) && IsNeutral(R)) { Idle = Idle.IsEmpty() ? R.Label : Idle + FString(TEXT(" · ")) + R.Label; }
		}
		return Y > Bottom - 50.f ? FString() : Idle;
	}

	int32 IdleLines(float Y) { return FMath::Max(FMath::FloorToInt((Bottom - Y - 30.f) / 24.f), 1); }

	void PaintIdle(IBSMenuCanvas& C, const FString& Idle, float X, float Y, float W)
	{
		if (Idle.IsEmpty()) { return; }
		BSMenuDraw::Section(C, X, Y, W, TEXT("Sans bonus"));
		(void)C.Paragraph(X, Y + 38.f, W, Idle, BSMenuDraw::Body(18.f, BSMenuTint::Dim), 24.f, IdleLines(Y));
	}
}

void BSRunHudSheet::Paint(IBSMenuCanvas& Screen, const FBSRunHudSheetView& V, float Shown, bool bReduceMotion)
{
	using namespace BSRunHudSheetDetail;
	if (Shown <= 0.005f) { return; }
	const FBSMenuLayer Fade(Screen, Shown, 0.f, bReduceMotion ? 0.f : (1.f - Shown) * 18.f);
	// Le combat continue derrière : on le devine encore, au centre surtout
	Screen.Box({0.f, -20.f, Screen.Width(), IBSMenuCanvas::Height + 40.f}, Ink.WithA(0.74f));
	const float Design = FMath::Clamp(Screen.Width(), NarrowWidth, DesignWidth);
	const float Ease = (Design - NarrowWidth) / (DesignWidth - NarrowWidth);
	const float K = FMath::Min(Screen.Width() / Design, 1.f);
	FBSRunHudZoom C(Screen, K, (Screen.Width() - Design * K) * 0.5f, IBSMenuCanvas::Height * (1.f - K) * 0.5f);
	constexpr float Left = 40.f;
	const float HeroW = 276.f + 84.f * Ease;
	const float Pad = 18.f + 8.f * Ease;
	const float LootX = Left + HeroW + 56.f + 14.f * Ease;
	const float LootW = 372.f + 138.f * Ease;
	const float StatX = LootX + LootW + 56.f + 14.f * Ease;
	const float StatGap = 26.f + 14.f * Ease;
	const float StatW = (Design - Left - StatX - StatGap) * 0.5f;
	BSMenuDraw::Panel(C, {Left - Pad, Top - 34.f, HeroW + 2.f * Pad, Bottom - Top + 62.f}, V.Color, 0.55f);
	BSMenuDraw::Panel(C, {LootX - Pad, Top - 34.f, LootW + 2.f * Pad, Bottom - Top + 62.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.f}, 0.55f);
	BSMenuDraw::Panel(C, {StatX - Pad, Top - 34.f, 2.f * StatW + StatGap + 2.f * Pad, Bottom - Top + 62.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.f}, 0.55f);
	// Les augments d'abord (ils changent la façon de jouer), en laissant toujours leur place aux objets
	const float Middle = Loot(C, V.Items, true, LootX, Top + 16.f, LootW, Top + (Bottom - Top) * 0.55f);
	(void)Loot(C, V.Items, false, LootX, Middle + 14.f, LootW, Bottom + 8.f);
	const float AttackEnd = StatColumn(C, V, EBSRunHudStatGroup::Attack, EBSRunHudStatGroup::Kit, TEXT("Attaque"), TEXT("Kit du héros"), StatX, StatW);
	PaintIdle(C, IdleOf(V, EBSRunHudStatGroup::Attack, EBSRunHudStatGroup::Kit, AttackEnd), StatX, AttackEnd, StatW);
	const float GuardX = StatX + StatW + StatGap;
	float Under = StatColumn(C, V, EBSRunHudStatGroup::Defense, EBSRunHudStatGroup::Utility, TEXT("Défense"), TEXT("Mobilité et butin"), GuardX, StatW);
	// À quoi sert une ressource vaut mieux que la liste des bonus nuls : elle cède sa place s'il le faut
	const FString Idle = IdleOf(V, EBSRunHudStatGroup::Defense, EBSRunHudStatGroup::Utility, Under);
	const float IdleH = Idle.IsEmpty() ? 0.f : 64.f + 24.f * static_cast<float>(FMath::Min(C.Wrap(Idle, BSMenuDraw::Body(18.f), StatW).Num(), IdleLines(Under)));
	constexpr float Slack = 26.f + 13.f + 8.f; // NotesHeight compte un écart avant et après, inutiles ici ; même bas que les objets
	FHeroPlan Plan = PlanHero(C, V, HeroW, StatW, Bottom - Under - IdleH + Slack);
	const FHeroPlan Bare = PlanHero(C, V, HeroW, StatW, Bottom - Under + Slack);
	if (Bare.Silent < Plan.Silent) { Plan = Bare; }
	else
	{
		PaintIdle(C, Idle, GuardX, Under, StatW);
		Under += IdleH;
	}
	HeroColumn(C, V, Left, HeroW, {GuardX, Under, StatW, Bottom - Under}, Plan);
	if (!V.Key.IsEmpty()) { BSMenuDraw::KeyHintRight(C, StatX + 2.f * StatW + StatGap, Bottom + 58.f, V.Key, TEXT("Relâcher pour fermer")); }
}
