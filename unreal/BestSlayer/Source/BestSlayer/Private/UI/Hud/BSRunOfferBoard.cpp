#include "UI/Hud/BSRunOfferBoard.h"
#include "Core/BSLangue.h"

#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"

namespace BSRunOfferBoardDetail
{
	constexpr FBSMenuColor Ink{0.027f, 0.035f, 0.051f, 1.f};
	constexpr FBSMenuColor OfferWhite{1.f, 1.f, 1.f, 1.f};
	constexpr FBSMenuColor Better{0.62f, 0.86f, 0.58f, 1.f};
	constexpr FBSMenuColor Worse{0.95f, 0.5f, 0.42f, 1.f};
	constexpr float ArtH = 198.f;
	constexpr int32 MaxPreviews = 3;

	FBSMenuColor Mix(const FBSMenuColor& A, const FBSMenuColor& B, float K)
	{
		return FBSMenuColor{A.R + (B.R - A.R) * K, A.G + (B.G - A.G) * K, A.B + (B.B - A.B) * K, A.A + (B.A - A.A) * K};
	}

	/** Couleur pure de la roue, T en tours. */
	FBSMenuColor Hue(float T)
	{
		const float H = FMath::Fmod(FMath::Fmod(T, 1.f) + 1.f, 1.f) * 6.f;
		const auto Channel = [H](float Shift)
		{
			const float X = FMath::Fmod(H + Shift, 6.f);
			return FMath::Clamp(FMath::Abs(X - 3.f) - 1.f, 0.f, 1.f);
		};
		// Adoucie vers le blanc : une lumière, pas un arc-en-ciel d'aplats
		return Mix(FBSMenuColor{Channel(0.f), Channel(4.f), Channel(2.f), 1.f}, OfferWhite, 0.3f);
	}

	/** Cadre par famille (levelup_card.gd > FORGED_FRAMES) : fer, argent violet, or désaturé. */
	FBSMenuColor FrameOf(EBSRarity R)
	{
		const int32 Rank = BSOfferMath::RarityRank(R);
		return Rank >= 4 ? FBSMenuColor::Hex(0xB8975A) : (Rank >= 2 ? FBSMenuColor::Hex(0xA99BC4) : FBSMenuColor::Hex(0x6E747B));
	}

	FString TagOf(EBSCardTag T)
	{
		switch (T)
		{
		case EBSCardTag::Fire: return BS_TR("FEU");
		case EBSCardTag::Lightning: return BS_TR("FOUDRE");
		case EBSCardTag::Rift: return BS_TR("FAILLE");
		case EBSCardTag::Skill:
		case EBSCardTag::KitSkill: return BS_TR("COMPÉTENCE");
		case EBSCardTag::Defense: return BS_TR("DÉFENSE");
		case EBSCardTag::Crit: return BS_TR("CRITIQUE");
		case EBSCardTag::Mobility: return BS_TR("MOBILITÉ");
		case EBSCardTag::Attack:
		case EBSCardTag::KitAttack: return BS_TR("ATTAQUE");
		case EBSCardTag::Loot: return BS_TR("BUTIN");
		case EBSCardTag::KitUltimate: return BS_TR("ULTIME");
		default: return BS_TR("PASSIF");
		}
	}

	/** Fenêtre peinte en haut de la carte : l'emblème sur son fond ; sans fond, ses bords étirés couvrent la largeur. */
	void Art(IBSMenuCanvas& C, const FBSMenuRect& R, const FString& Path, const FString& Ground, const FBSMenuColor& Rarity, float Shine)
	{
		C.Box(R, Mix(Ink, Rarity, 0.10f));
		if (!Ground.IsEmpty()) { C.Image(Ground, R, {0.f, 0.f, 1.f, 1.f}, Mix(OfferWhite, Rarity, 0.55f)); }
		if (C.ImageSize(Path).X > 0.f)
		{
			const FBSMenuRect Mid{R.X + (R.W - R.H) * 0.5f, R.Y, R.H, R.H};
			if (Ground.IsEmpty())
			{
				constexpr float Edge = 0.012f;
				C.Image(Path, {R.X, R.Y, Mid.X - R.X + 0.5f, R.H}, {0.004f, 0.f, Edge, 1.f}, OfferWhite);
				C.Image(Path, {Mid.Right() - 0.5f, R.Y, R.Right() - Mid.Right() + 0.5f, R.H}, {1.f - Edge - 0.004f, 0.f, Edge, 1.f}, OfferWhite);
			}
			C.Image(Path, Mid, {0.f, 0.f, 1.f, 1.f}, OfferWhite);
		}
		C.Gradient({R.X, R.Y, R.W * 0.4f, R.H}, true, {{0.f, Ink.WithA(0.75f)}, {1.f, Ink.WithA(0.f)}});
		C.Gradient({R.X + R.W * 0.6f, R.Y, R.W * 0.4f, R.H}, true, {{0.f, Ink.WithA(0.f)}, {1.f, Ink.WithA(0.75f)}});
		C.Gradient({R.X, R.Y + R.H * 0.62f, R.W, R.H * 0.38f}, false, {{0.f, Ink.WithA(0.f)}, {1.f, Ink.WithA(0.96f)}});
		if (Shine > 0.f) { C.Gradient(R, false, {{0.f, Rarity.WithA(0.22f * Shine)}, {0.7f, Rarity.WithA(0.f)}, {1.f, Rarity.WithA(0.f)}}); }
	}

	/** Lumière multicolore qui court le long du bord (carte Unique), en segments droits. */
	void RunningLight(IBSMenuCanvas& C, const FBSMenuRect& R, float Clock, float Alpha)
	{
		constexpr int32 Steps = 44;
		constexpr float Long = 0.2f;
		const float Around = 2.f * (R.W + R.H);
		const auto Segment = [&](float T0, float T1, float Thick, const FBSMenuColor& Tint)
		{
			float D = FMath::Fmod(FMath::Fmod(T0, 1.f) + 1.f, 1.f) * Around;
			float Left = (T1 - T0) * Around;
			const float H = Thick * 0.5f;
			for (int32 Side = 0; Side < 5 && Left > 0.01f; ++Side)
			{
				const float Len[4] = {R.W, R.H, R.W, R.H};
				float Start = 0.f;
				int32 At = 0;
				while (At < 3 && D >= Start + Len[At]) { Start += Len[At]; ++At; }
				const float On = D - Start;
				const float Run = FMath::Min(Left, FMath::Max(Len[At] - On, 0.02f));
				if (At == 0) { C.Box({R.X + On, R.Y - H, Run, Thick}, Tint); }
				else if (At == 1) { C.Box({R.Right() - H, R.Y + On, Thick, Run}, Tint); }
				else if (At == 2) { C.Box({R.Right() - On - Run, R.Bottom() - H, Run, Thick}, Tint); }
				else { C.Box({R.X - H, R.Bottom() - On - Run, Thick, Run}, Tint); }
				Left -= Run;
				D = FMath::Fmod(D + Run, Around);
			}
		};
		// Le tour entier porte la couleur, même sur une image fixe ; les comètes le parcourent
		constexpr int32 Around4 = 64;
		for (int32 I = 0; I < Around4; ++I)
		{
			const float T = static_cast<float>(I) / static_cast<float>(Around4);
			Segment(T, T + 1.f / static_cast<float>(Around4), 3.f, Hue(T + Clock * 0.05f).WithA(0.8f * Alpha));
		}
		// Deux comètes opposées, traîne douce puis trait vif
		for (int32 Arm = 0; Arm < 2; ++Arm)
		{
			const float Head = Clock * 0.16f + 0.5f * static_cast<float>(Arm);
			for (int32 I = 0; I < Steps; ++I)
			{
				const float U0 = static_cast<float>(I) / static_cast<float>(Steps);
				const float T1 = Head - Long * U0;
				const float T0 = T1 - Long / static_cast<float>(Steps);
				const float A = Alpha * (1.f - U0) * (1.f - U0);
				const FBSMenuColor Tint = Hue(Head * 1.4f + U0 * 0.55f + 0.5f * static_cast<float>(Arm));
				Segment(T0, T1, 12.f, Tint.WithA(0.16f * A));
				Segment(T0, T1, 3.f, Tint.WithA(A));
			}
		}
	}

	/** « Dégâts » puis « ×1,20 → ×1,40 » dessous (bAiry), ou serré sur une ligne quand elle tient ; renvoie sa hauteur. */
	float PreviewLine(IBSMenuCanvas& C, float X, float Top, float W, const FBSRunHudPreview& P, bool bAiry, bool bDraw)
	{
		const FBSMenuColor Tone = P.bSame ? BSMenuTint::Dim : (P.bBetter ? Better : Worse);
		const FBSMenuTextStyle Name = BSMenuDraw::Body(18.f, BSMenuTint::Soft);
		const FBSMenuTextStyle Old = BSMenuDraw::Body(bAiry ? 20.f : 18.f, BSMenuTint::Dim);
		const FBSMenuTextStyle New = BSMenuDraw::Number(bAiry ? 34.f : 27.f, Tone);
		const FString After = P.bSame ? BS_SAY("%s  (plafond)", P.After) : P.After;
		const FString Before = P.bSame ? FString() : P.Before + FString(TEXT("  →  "));
		const float Wa = C.TextWidth(After, New);
		const float Wb = Before.IsEmpty() ? 0.f : C.TextWidth(Before, Old);
		const bool bTwo = bAiry || C.TextWidth(P.Label, Name) + 14.f + Wa + Wb > W;
		if (bDraw)
		{
			const float Base = Top + (bAiry ? 54.f : (bTwo ? 49.f : 23.f));
			if (bAiry)
			{
				// Tout l'axe de la carte est centré : le gain aussi
				const float From = X + (W - Wa - Wb) * 0.5f;
				C.Text(X + W * 0.5f, Top + 19.f, P.Label, Name.Aligned(EBSMenuAlign::Center));
				if (Wb > 0.f) { C.Text(From, Base, Before, Old); }
				C.Text(From + Wb, Base, After, New);
				return 68.f;
			}
			C.TextFit(X, Top + (bTwo ? 19.f : 22.f), bTwo ? W : W - Wa - Wb - 8.f, P.Label, Name);
			C.Text(X + W, Base, After, New.Aligned(EBSMenuAlign::Right));
			if (Wb > 0.f) { C.Text(X + W - Wa, Base, Before, Old.Aligned(EBSMenuAlign::Right)); }
		}
		return bAiry ? 68.f : (bTwo ? 58.f : 33.f);
	}

	/** Phrases d'un effet ; la fin de phrase est un point suivi d'un blanc ou de la fin. */
	TArray<FString> Sentences(const FString& Text)
	{
		TArray<FString> Out;
		int32 From = 0;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const bool bLast = I + 1 == Text.Len();
			if (!bLast && !(Text.Mid(I, 1) == FString(TEXT(".")) && Text.Mid(I + 1, 1) == FString(TEXT(" ")))) { continue; }
			Out.Add(Text.Mid(From, I + 1 - From));
			From = I + 2;
		}
		return Out;
	}

	/** Bonus chiffrés d'un texte (« +20 % », « −45 % ») ; un « + » sans chiffre ne compte pas. */
	int32 Bonuses(const FString& Text)
	{
		const FString Minus = TEXT("−");
		int32 N = 0;
		for (int32 I = 0; I < Text.Len(); ++I)
		{
			const int32 Sign = Text.Mid(I, 1) == FString(TEXT("+")) ? 1 : (Text.Mid(I, Minus.Len()) == Minus ? Minus.Len() : 0);
			const FString Next = Sign > 0 ? Text.Mid(I + Sign, 1) : FString();
			for (int32 D = 0; D < 10 && !Next.IsEmpty(); ++D) { N += Next == FString::FromInt(D) ? 1 : 0; }
		}
		return N;
	}

	/**
	 * Un seul chiffre par gain : quand le tableau montre déjà la vraie valeur de CHAQUE bonus du texte, les phrases qui ne
	 * font que l'annoncer se taisent (« +30 % » à côté d'un gain réel de 27 % avait l'air faux). Au moindre doute, tout reste.
	 */
	TArray<FString> WithoutTwins(const TArray<FString>& Effects, int32 ShownValues, bool& bOutDropped)
	{
		int32 Told = 0;
		TArray<FString> Out;
		for (const FString& E : Effects)
		{
			FString Kept;
			for (const FString& S : Sentences(BSRunHudFormat::Clean(E)))
			{
				const int32 N = Bonuses(S);
				Told += N;
				const FString Minus = TEXT("−");
				const bool bOnlyNumbers = N > 0 && (S.Mid(0, 1) == FString(TEXT("+")) || S.Mid(0, Minus.Len()) == Minus);
				if (!bOnlyNumbers) { Kept = Kept.IsEmpty() ? S : Kept + FString(TEXT(" ")) + S; }
			}
			if (!Kept.IsEmpty()) { Out.Add(Kept); }
		}
		bOutDropped = Told > 0 && Told == ShownValues;
		return bOutDropped ? Out : Effects;
	}

	/** Rareté : couleur, mot et nombre de crans, pour ne jamais dépendre de la couleur seule. */
	void RarityLine(IBSMenuCanvas& C, float Cx, float Top, EBSRarity R)
	{
		const FString Id = BSRunOfferBoard::RarityId(R);
		const FBSMenuColor Tone = BSMenuRarity::Color(Id);
		C.Text(Cx, Top + 22.f, BSMenuFormat::Upper(BSMenuRarity::Name(Id)), BSMenuDraw::Label(18.f, Tone).Aligned(EBSMenuAlign::Center));
		const int32 Rank = BSOfferMath::RarityRank(R) + 1;
		for (int32 I = 0; I < 6; ++I) { C.Box({Cx - 57.f + 20.f * static_cast<float>(I), Top + 32.f, 14.f, 3.f}, I < Rank ? Tone : OfferWhite.WithA(0.13f)); }
	}

	/** Bords d'une carte : métal, filet de rareté, visée, verrou, éclair du choix. */
	void Rim(IBSMenuCanvas& C, const FBSRunOfferView& V, const FBSMenuRect& Shell, EBSRarity R, float Aim, bool bChosen)
	{
		const bool bOut = V.Exit >= 0.f;
		const bool bUnique = R == EBSRarity::Unique;
		const FBSMenuColor Rarity = BSMenuRarity::Color(BSRunOfferBoard::RarityId(R));
		// Cadre : métal de la famille, qui s'éclaire sur la carte visée ; Unique : la lumière en fait le tour
		C.Frame(Shell, 2.f, Mix(FrameOf(R), OfferWhite, 0.35f * Aim).WithA(0.72f + 0.28f * Aim));
		if (!bUnique) { C.Box({Shell.X, Shell.Y, Shell.W, 4.f}, Rarity.WithA(0.9f)); }
		if (Aim > 0.01f && !bUnique) { C.Box({Shell.X, Shell.Bottom() - 4.f, Shell.W, 4.f}, Rarity.WithA(Aim)); }
		if (bUnique) { RunningLight(C, Shell.Grow(-1.5f), V.bReduceMotion ? 0.12f : V.Clock, 1.f); }
		// Carte visée : le même filet ivoire pour toutes les raretés, et les autres cartes en retrait
		if (Aim > 0.01f) { C.Frame(Shell.Grow(6.f), 2.f, BSMenuTint::Ink.WithA(Aim)); }
		else if (!bOut && V.bUnlocked) { C.Box(Shell, FBSMenuColor{0.f, 0.f, 0.f, 0.12f}); }
		if (!bOut && !V.bUnlocked) { C.Box(Shell, FBSMenuColor{0.f, 0.f, 0.f, 0.42f}); }
		if (bChosen) { C.Box(Shell, OfferWhite.WithA((V.bPhotosensitive ? 0.12f : 0.5f) * FMath::Max(1.f - V.Exit * 2.f, 0.f))); }
	}

	/** Dos d'une carte : une dalle de la forge, marquée du poinçon du Banc. La rareté la chauffe par en dessous. */
	void Back(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Index, const FBSMenuColor& Rarity, float Aim)
	{
		const FBSMenuRect Slab = R.Grow(-2.f);
		BSMenuDraw::Stone(C, Slab, 21 + Index * 5, FBSMenuColor{0.95f, 0.95f, 0.95f, 1.f}, Rarity.WithA(0.45f + 0.4f * Aim));
		C.Gradient(Slab, false, {{0.f, Ink.WithA(0.5f)}, {0.4f, Ink.WithA(0.12f)}, {0.62f, Rarity.WithA(0.04f)}, {1.f, Rarity.WithA(0.2f + 0.14f * Aim)}});
		// La pierre s'assombrit sous les mots : ils se lisent même posés sur une fissure
		C.Gradient({Slab.X, R.Y + ArtH - 10.f, Slab.W, 124.f}, false, {{0.f, Ink.WithA(0.f)}, {0.22f, Ink.WithA(0.74f)}, {0.78f, Ink.WithA(0.74f)}, {1.f, Ink.WithA(0.f)}});
		BSMenuDraw::Punch(C, {R.X + R.W * 0.5f, R.Y + ArtH * 0.54f}, 132.f, 0.f);
	}

	/** Hauteur encore libre sous le nom, une fois l'effet entier et les valeurs serrées posés. */
	float Room(IBSMenuCanvas& C, const FBSOfferCard& Item, const FBSRunOfferExtra& More, float X, float W, float Top, float Floor)
	{
		float Need = 40.f;
		int32 Shown = 0;
		for (const FBSRunHudPreview& P : More.Previews) { if (Shown++ < MaxPreviews) { Need += PreviewLine(C, X, 0.f, W, P, false, false); } }
		bool bDropped = false;
		for (const FString& T : WithoutTwins(Item.EffectLines, More.Previews.Num(), bDropped)) { Need += 26.f * static_cast<float>(C.Wrap(BSRunHudFormat::Clean(T), BSMenuDraw::Body(20.f, BSMenuTint::Soft), W).Num()) + 5.f; }
		return Floor - Top - Need;
	}

	/** Dessine une carte ; renvoie vrai si tout n'a pas tenu dessus. */
	bool Card(IBSMenuCanvas& C, const FBSRunOfferView& V, int32 Index)
	{
		const FBSOfferCard& Item = V.Cards[Index];
		const FBSRunOfferExtra None;
		const FBSRunOfferExtra& More = V.Extras.IsValidIndex(Index) ? V.Extras[Index] : None;
		const bool bOut = V.Exit >= 0.f;
		const bool bChosen = bOut && Index == V.Chosen;
		const float Lift = V.Lift.IsValidIndex(Index) ? V.Lift[Index] : 0.f;
		const bool bAimed = !bOut && Index == V.Selected;
		const float Aim = V.bReduceMotion ? (bAimed ? 1.f : 0.f) : Lift;
		const float In = bOut ? 1.f : BSMenuDraw::Ease(V.SinceCards, static_cast<float>(Index) * BSRunOfferBoard::StaggerS, BSRunOfferBoard::AppearS);
		float Alpha = In;
		float Dy = V.bReduceMotion ? 0.f : (1.f - In) * 40.f;
		float Dx = 0.f;
		float Grow = 0.f;
		if (bChosen)
		{
			Grow = V.bReduceMotion ? 0.f : 12.f * FMath::Min(V.Exit * 2.5f, 1.f);
			Alpha = 1.f - FMath::Max(V.Exit - 0.55f, 0.f) / 0.45f;
		}
		else if (bOut)
		{
			Dy = V.bReduceMotion ? 0.f : 34.f * V.Exit;
			Alpha = 1.f - FMath::Min(V.Exit * 1.8f, 1.f);
		}
		if (!bOut && Index == V.RefusedIndex && V.RefusedAge < 0.25f && !V.bReduceMotion)
		{
			Dx = FMath::Sin(V.RefusedAge * 70.f) * 6.f * (1.f - V.RefusedAge / 0.25f);
		}
		const FBSMenuLayer Layer(C, Alpha, Dx, Dy);
		if (Alpha <= 0.002f) { return false; }

		const FBSMenuRect R = BSRunOfferBoard::CardRect(C.Width(), Index, V.Cards.Num(), Lift);
		const FBSMenuRect Shell = R.Grow(Grow);
		const FBSMenuColor Rarity = BSMenuRarity::Color(BSRunOfferBoard::RarityId(Item.Rarity));
		const FBSMenuColor Metal = FrameOf(Item.Rarity);
		C.Glow(Shell, 30.f, FBSMenuColor{0.f, 0.f, 0.f, 0.55f});
		if (bChosen && !V.bPhotosensitive) { C.Glow(Shell, 46.f, Rarity.WithA(0.7f * (1.f - V.Exit))); }
		C.Box(Shell, Ink.WithA(0.96f));
		// Prise, la carte se retourne : la sortie la montre
		const bool bDown = More.bFaceDown && !V.bBoss && !bChosen;
		if (bDown) { Back(C, Shell, Index, Rarity, Aim); }
		else
		{
			Art(C, {Shell.X + 2.f, Shell.Y + 2.f, Shell.W - 4.f, ArtH + Grow}, More.Emblem, More.Ground, Rarity, 0.4f + 0.6f * Aim);
			C.Gradient({Shell.X, Shell.Y + ArtH, Shell.W, Shell.H - ArtH}, false, {{0.f, OfferWhite.WithA(0.f)}, {0.25f, OfferWhite.WithA(0.03f)}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.3f}}});
		}

		const float Cx = R.X + R.W * 0.5f;
		RarityLine(C, Cx, R.Y + ArtH, Item.Rarity);

		if (bDown)
		{
			C.Paragraph(Cx, R.Y + ArtH + 84.f, R.W - 90.f, BS_TR("Tu la verras en la prenant."), BSMenuDraw::Body(22.f, BSMenuTint::Soft).Aligned(EBSMenuAlign::Center), 28.f, 3);
			if (!V.bPad) { BSMenuDraw::Key(C, R.X + 16.f, R.Y + 38.f, FString::FromInt(Index + 1)); }
			Rim(C, V, Shell, Item.Rarity, Aim, bChosen);
			return false;
		}
		FBSMenuTextStyle Name = BSMenuDraw::Title(32.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
		TArray<FString> NameLines = C.Wrap(Item.Name, Name, R.W - 32.f);
		if (NameLines.Num() > 1)
		{
			Name = Name.At(28.f);
			NameLines = C.Wrap(Item.Name, Name, R.W - 32.f);
		}
		float Y = R.Y + ArtH + 68.f;
		for (int32 I = 0; I < NameLines.Num() && I < 2; ++I)
		{
			C.Text(Cx, Y, I == 1 && NameLines.Num() > 2 ? NameLines[I] + FString(TEXT(" …")) : NameLines[I], Name);
			Y += 30.f;
		}
		// Une carte croisée dit d'abord ce qu'elle marie
		FString Tags = BSMenuFormat::Upper(More.Families);
		for (const EBSCardTag T : BSOfferMath::TagsFor(Item))
		{
			if (!More.Families.IsEmpty()) { break; }
			const FString Next = Tags.IsEmpty() ? TagOf(T) : Tags + FString(TEXT("  ·  ")) + TagOf(T);
			if (C.TextWidth(Next, BSMenuDraw::Label(18.f)) <= R.W - 36.f) { Tags = Next; }
		}
		if (!Tags.IsEmpty())
		{
			C.Text(Cx, Y, Tags, BSMenuDraw::Label(18.f, More.Families.IsEmpty() ? BSMenuTint::Steel : BSMenuTint::Gold).Aligned(EBSMenuAlign::Center));
			Y += 12.f;
		}
		else { Y -= 16.f; }
		// Le tableau commence à la même hauteur sur les trois cartes, avec ou sans étiquettes
		Y = FMath::Max(Y, R.Y + ArtH + 110.f);
		C.Gradient({R.X + 40.f, Y, R.W - 80.f, 1.f}, true, {{0.f, Metal.WithA(0.f)}, {0.5f, Metal.WithA(0.7f)}, {1.f, Metal.WithA(0.f)}});

		// Bas de la carte, du plus fixe au plus haut : exemplaires, transformation, avant et après
		const float X = R.X + 20.f;
		const float W = R.W - 40.f;
		float Floor = R.Bottom() - 26.f;
		// Exemplaires déjà pris : dans le coin de l'image, hors du texte à lire
		if (Item.Owned > 0)
		{
			const FString Owned = FString(TEXT("×")) + FString::FromInt(Item.Owned) + FString(TEXT("  →  ×")) + FString::FromInt(Item.Owned + 1);
			C.Gradient({R.Right() - 130.f, R.Y + 14.f, 128.f, 32.f}, true, {{0.f, Ink.WithA(0.f)}, {0.3f, Ink.WithA(0.72f)}, {1.f, Ink.WithA(0.82f)}});
			C.Text(R.Right() - 16.f, R.Y + 36.f, Owned, BSMenuDraw::Strong(18.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Right));
		}
		else if (More.bNew) { BSMenuDraw::NewTag(C, R.Right() - 12.f, R.Y + 38.f); }
		if (!More.Progress.IsEmpty())
		{
			const FBSMenuRect Line{R.X + 12.f, Floor - 23.f, R.W - 24.f, 32.f};
			C.Box(Line, More.ProgressColor.WithA(More.bCompletes ? 0.26f : 0.1f));
			C.Box({Line.X, Line.Y, 3.f, Line.H}, More.ProgressColor);
			const FBSMenuTextStyle S = BSMenuDraw::Strong(18.f, More.bCompletes ? OfferWhite : More.ProgressColor);
			const float Pw = FMath::Min(C.TextWidth(More.Progress, S), Line.W - 20.f);
			C.TextFit(Cx - Pw * 0.5f, Floor - 1.f, Line.W - 20.f, More.Progress, S);
			Floor -= 36.f;
			// Ce qui changera à l'écran, au-dessus de la jauge
			const FBSMenuTextStyle Promise = BSMenuDraw::Body(18.f, More.bCompletes ? OfferWhite : BSMenuTint::Soft).Aligned(EBSMenuAlign::Center);
			const TArray<FString> Told = More.Look.IsEmpty() ? TArray<FString>() : C.Wrap(More.Look, Promise, W);
			const float Tall = 23.f * static_cast<float>(Told.Num()) + 6.f;
			if (Told.Num() > 0 && Told.Num() <= 2 && Room(C, Item, More, X, W, Y, Floor) >= Tall)
			{
				for (int32 I = 0; I < Told.Num(); ++I) { C.Text(Cx, Floor - 23.f * static_cast<float>(Told.Num() - 1 - I), Told[I], Promise); }
				Floor -= Tall;
			}
			else if (Told.Num() > 0)
			{
				// Texte trop long pour la partager : la phrase se pose au bas de l'image, sans rien couper
				const int32 Rows = FMath::Min(Told.Num(), 3);
				const float Band = 23.f * static_cast<float>(Rows) + 44.f;
				const float Foot = R.Y + ArtH;
				C.Gradient({R.X + 2.f, Foot - Band, R.W - 4.f, Band}, false, {{0.f, Ink.WithA(0.f)}, {0.35f, Ink.WithA(0.78f)}, {1.f, Ink.WithA(0.94f)}});
				for (int32 I = 0; I < Rows; ++I) { C.Text(Cx, Foot - 20.f - 23.f * static_cast<float>(Rows - 1 - I), Told[I], BSMenuDraw::Body(18.f, OfferWhite).Aligned(EBSMenuAlign::Center)); }
			}
		}
		const FBSMenuTextStyle Effect = BSMenuDraw::Body(20.f, More.Previews.Num() > 0 ? BSMenuTint::Soft : BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
		constexpr float Leading = 26.f;
		// Un effet au moins reste lisible : les valeurs laissent la place d'un texte de trois lignes
		bool bDropped = false;
		const TArray<FString> Told = WithoutTwins(Item.EffectLines, More.Previews.Num(), bDropped);
		int32 Lines3 = 0;
		for (const FString& T : Told) { Lines3 += C.Wrap(T, Effect, W).Num(); }
		const float Words = Leading * static_cast<float>(FMath::Min(Lines3, 3));
		// Libellé puis valeur dessous, partout ; serré seulement si la carte déborde
		float AllAiry = 0.f;
		for (const FBSRunHudPreview& P : More.Previews) { AllAiry += PreviewLine(C, X, 0.f, W, P, true, false); }
		const bool bAiry = Floor - AllAiry - 14.f >= Y + Words + 12.f;
		int32 Kept = 0;
		float Tall = 0.f;
		for (const FBSRunHudPreview& P : More.Previews)
		{
			const float Step = PreviewLine(C, X, 0.f, W, P, bAiry, false);
			// Une valeur de trop se tait : le texte de la carte la dit déjà
			if (Kept >= MaxPreviews || Floor - Tall - Step - 14.f < Y + Words + 12.f) { break; }
			Tall += Step;
			++Kept;
		}
		const TArray<FString>& Effects = bDropped && Kept == More.Previews.Num() ? Told : Item.EffectLines;
		// Le texte annonce encore +30 % et la valeur monte de 27 % : dire pourquoi, sinon la carte a l'air de mentir
		bool bReduced = false;
		const bool bAnnounced = !(bDropped && Kept == More.Previews.Num()) || Bonuses(Told.Num() > 0 ? Told[0] : FString()) > 0;
		for (int32 I = 0; I < Kept; ++I) { bReduced = bReduced || More.Previews[I].bReduced; }
		constexpr float NoteH = 25.f;
		bReduced = bReduced && bAnnounced && Floor - Tall - NoteH - 14.f >= Y + 3.f * Leading + 12.f;
		if (bReduced) { Tall += NoteH; }
		if (Kept > 0)
		{
			// Le gain réel d'abord, en grand ; le texte de l'objet le suit
			float Py = Y + 16.f;
			C.Gradient({R.X + 2.f, Py - 8.f, R.W - 4.f, Tall + 14.f}, false, {{0.f, OfferWhite.WithA(0.045f)}, {1.f, OfferWhite.WithA(0.015f)}});
			for (int32 I = 0; I < Kept; ++I) { Py += PreviewLine(C, X, Py, W, More.Previews[I], bAiry, true); }
			if (bReduced) { C.Text(Cx, Py + 18.f, BS_TR("Rendements décroissants"), BSMenuDraw::Body(18.f, BSMenuTint::Dim).Aligned(EBSMenuAlign::Center)); }
			Y += Tall + 20.f;
		}
		bool bCut = false;
		float Used = Y + 28.f;
		for (int32 E = 0; E < Effects.Num(); ++E)
		{
			const TArray<FString> Lines = C.Wrap(BSRunHudFormat::Clean(Effects[E]), Effect, W);
			const bool bLast = E + 1 >= Effects.Num();
			const float Need = Leading * static_cast<float>(Lines.Num() - 1 + (bLast ? 0 : 1));
			if (Used + Need > Floor - 4.f)
			{
				bCut = true;
				C.Text(Cx, Used, BS_COUNT(Effects.Num() - E, "+ %d effet, voir dessous", "+ %d effets, voir dessous"), BSMenuDraw::Body(18.f, BSMenuTint::Steel).Aligned(EBSMenuAlign::Center));
				break;
			}
			for (const FString& Line : Lines)
			{
				C.Text(Cx, Used, Line, Effect);
				Used += Leading;
			}
			Used += 5.f;
		}

		if (!V.bPad)
		{
			// La touche de la carte, sur la carte
			const FString Digit = FString::FromInt(Index + 1);
			BSMenuDraw::Key(C, R.X + 16.f, R.Y + 38.f, Digit);
		}
		Rim(C, V, Shell, Item.Rarity, Aim, bChosen);
		return bCut;
	}

	void Reroll(IBSMenuCanvas& C, const FBSRunOfferView& V)
	{
		if (V.Rerolls < 0) { return; }
		const FBSMenuRect R = BSRunOfferBoard::RerollRect(C.Width());
		const bool bDenied = V.RerollDeniedAge < BSRunOfferBoard::DeniedS;
		const bool bCan = V.Rerolls > 0 && V.bUnlocked;
		const float Shake = bDenied && !V.bReduceMotion ? FMath::Sin(V.RerollDeniedAge * 60.f) * 5.f * FMath::Max(1.f - V.RerollDeniedAge / 0.3f, 0.f) : 0.f;
		const FBSMenuLayer L(C, V.Rerolls > 0 || bDenied ? 1.f : 0.55f, Shake);
		const FBSMenuColor Tone = (V.bRerollHover && bCan ? BSMenuTint::SteelLight : BSMenuTint::Steel);
		if (V.Rerolls > 0) { C.Box(R, Ink.WithA(0.86f)); }
		if (V.bRerollHover && bCan) { C.Box(R, BSMenuTint::Steel.WithA(0.14f)); }
		if (V.Rerolls > 0) { C.Frame(R, 1.f, Tone.WithA(bCan ? 0.75f : 0.35f)); }
		// Plus de relance : plus de touche non plus
		const FString Key = V.Rerolls <= 0 ? FString() : (V.bPad ? FString(TEXT("Y")) : FString(TEXT("R")));
		const FString Words = V.Rerolls <= 0 ? BS_TR("Plus de relance") : BS_TR("Changer les cartes");
		const FBSMenuTextStyle S = BSMenuDraw::Strong(20.f, (bCan ? BSMenuTint::Ink : BSMenuTint::Soft));
		const float Kw = Key.IsEmpty() ? -12.f : BSMenuDraw::KeyWidth(C, Key);
		constexpr float Pip = 16.f;
		const float Pips = V.Rerolls > 0 ? 10.f + Pip * static_cast<float>(V.Rerolls) : 0.f;
		const float W = Kw + 12.f + C.TextWidth(Words, S) + Pips;
		const float X = R.X + (R.W - W) * 0.5f;
		const float Base = R.Y + R.H * 0.5f + 6.5f;
		if (!Key.IsEmpty()) { BSMenuDraw::Key(C, X, Base, Key); }
		C.Text(X + Kw + 12.f, Base, Words, S);
		// Une petite carte par relance restante : le compte se lit sans chiffre
		for (int32 I = 0; I < V.Rerolls; ++I)
		{
			C.Box({X + W - Pips + 12.f + Pip * static_cast<float>(I), Base - 14.f, 10.f, 15.f}, BSMenuTint::Steel);
		}
	}
}

FString BSRunOfferBoard::RarityId(EBSRarity Rarity)
{
	switch (Rarity)
	{
	case EBSRarity::Rare: return FString(TEXT("rare"));
	case EBSRarity::SuperRare: return FString(TEXT("super_rare"));
	case EBSRarity::Epique: return FString(TEXT("epique"));
	case EBSRarity::Legendaire: return FString(TEXT("legendaire"));
	case EBSRarity::Unique: return FString(TEXT("unique"));
	default: return FString(TEXT("commun"));
	}
}

FBSMenuRect BSRunOfferBoard::CardRect(float Width, int32 Index, int32 Count, float Lift)
{
	const int32 N = FMath::Max(Count, 1);
	// L'écart se resserre sur les écrans étroits, jamais la carte
	const float Room = (Width - 60.f - CardW * static_cast<float>(N)) / static_cast<float>(FMath::Max(N - 1, 1));
	const float Gap = FMath::Clamp(Room, 8.f, 44.f);
	const float Row = CardW * static_cast<float>(N) + Gap * static_cast<float>(N - 1);
	return FBSMenuRect{(Width - Row) * 0.5f + (CardW + Gap) * static_cast<float>(Index), CardTop - 14.f * Lift, CardW, CardH};
}

FBSMenuRect BSRunOfferBoard::RerollRect(float Width)
{
	return FBSMenuRect{(Width - 340.f) * 0.5f, CardTop + CardH + 34.f, 340.f, 46.f};
}

namespace BSRunOfferBoardDetail
{
	/** Moment de la sortie où les autres cartes sont parties et où la carte prise est encore pleine. */
	constexpr float HoldShare = 0.55f;
	/** Fin de la sortie, une fois la carte lue (s). */
	constexpr float LeaveS = BSRunOfferBoard::ExitS * (1.f - HoldShare);
}

float BSRunOfferBoard::ExitShare(float Age, bool bReveal)
{
	using namespace BSRunOfferBoardDetail;
	if (!bReveal) { return FMath::Clamp(Age / ExitS, 0.f, 1.f); }
	const float Late = Age - (RevealS - LeaveS);
	return Late <= 0.f ? FMath::Clamp(Age / ExitS, 0.f, HoldShare) : FMath::Min(HoldShare + Late / ExitS, 1.f);
}

float BSRunOfferBoard::SkipReveal(float Age, bool bReveal)
{
	return bReveal && Age >= RevealSkipAfterS ? FMath::Max(Age, RevealS - BSRunOfferBoardDetail::LeaveS) : Age;
}

bool BSRunOfferBoard::IsReveal(const TArray<FBSRunOfferExtra>& Extras, int32 Chosen, bool bBoss)
{
	return !bBoss && Extras.IsValidIndex(Chosen) && Extras[Chosen].bFaceDown;
}

void BSRunOfferBoard::PaintBlank(IBSMenuCanvas& C, const FBSMenuRect& R, float ArtTall, EBSRarity Rarity, const FString& Emblem, float Aim, float Clock)
{
	using namespace BSRunOfferBoardDetail;
	const FBSMenuColor Tone = BSMenuRarity::Color(RarityId(Rarity));
	C.Glow(R, 30.f, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
	C.Box(R, Ink.WithA(0.96f));
	Art(C, {R.X + 2.f, R.Y + 2.f, R.W - 4.f, ArtTall}, Emblem, FString(), Tone, 0.4f + 0.6f * Aim);
	C.Gradient({R.X, R.Y + ArtTall, R.W, R.H - ArtTall}, false, {{0.f, OfferWhite.WithA(0.f)}, {0.25f, OfferWhite.WithA(0.03f)}, {1.f, FBSMenuColor{0.f, 0.f, 0.f, 0.3f}}});
	RarityLine(C, R.X + R.W * 0.5f, R.Y + ArtTall, Rarity);
	const FBSRunOfferView Plain = [Clock]() { FBSRunOfferView V; V.Clock = Clock; return V; }();
	Rim(C, Plain, R, Rarity, Aim, false);
}

bool BSRunOfferBoard::PaintCards(IBSMenuCanvas& C, const FBSRunOfferView& V)
{
	using namespace BSRunOfferBoardDetail;
	const int32 Front = V.Exit >= 0.f ? V.Chosen : V.Selected;
	for (int32 I = 0; I < V.Cards.Num(); ++I)
	{
		// La carte visée se dessine en dernier : sa lueur passe sur les voisines
		if (I != Front) { (void)Card(C, V, I); }
	}
	return V.Cards.IsValidIndex(Front) && Card(C, V, Front);
}

void BSRunOfferBoard::Paint(IBSMenuCanvas& C, const FBSRunOfferView& V)
{
	using namespace BSRunOfferBoardDetail;
	const float Wide = C.Width();
	const float Mid = Wide * 0.5f;
	const bool bOut = V.Exit >= 0.f;
	// Carte révélée : le voile et le titre tiennent pendant qu'on la lit, puis partent avec elle
	const float Stay = !bOut ? 1.f : (V.bReveal ? FMath::Min((1.f - V.Exit) / (1.f - HoldShare), 1.f) : 1.f - V.Exit);
	const float Veil = V.Scrim * (bOut && V.Waiting == 0 ? Stay : 1.f);
	// Le jeu reste visible derrière : voile sombre et bords plus denses, jamais d'image plein écran
	C.Box({0.f, 0.f, Wide, IBSMenuCanvas::Height}, Ink.WithA(0.6f * Veil));
	C.Gradient({0.f, 0.f, Wide, IBSMenuCanvas::Height}, false, {{0.f, Ink.WithA(0.6f * Veil)}, {0.35f, Ink.WithA(0.f)}, {0.65f, Ink.WithA(0.f)}, {1.f, Ink.WithA(0.65f * Veil)}});

	FString Title = V.bBoss ? BS_TR("Récompense du boss !") : BS_SAY("Niveau %d !", V.Level);
	if (V.BatchTotal > 1)
	{
		Title = Title + FString(TEXT("  (")) + FString::FromInt(V.BatchIndex) + FString(TEXT("/")) + FString::FromInt(V.BatchTotal) + FString(TEXT(")"));
	}
	const float TitleIn = BSMenuDraw::Ease(V.SinceOpen, 0.f, 0.3f);
	{
		const FBSMenuLayer L(C, (bOut ? Stay : TitleIn) * V.Scrim, 0.f, V.bReduceMotion ? 0.f : (1.f - TitleIn) * 12.f);
		const FBSMenuColor Tone = V.bBoss ? BSMenuTint::GoldLight : BSMenuTint::Ink;
		const FBSMenuTextStyle S = BSMenuDraw::Title(66.f, Tone).Aligned(EBSMenuAlign::Center);
		C.Text(Mid, CardTop - 78.f, Title, S);
		const float Rule = C.TextWidth(Title, S) + 240.f;
		const FBSMenuColor Line = V.bBoss ? BSMenuTint::Gold : BSMenuTint::Steel;
		C.Gradient({Mid - Rule * 0.5f, CardTop - 54.f, Rule, 1.f}, true, {{0.f, Line.WithA(0.f)}, {0.5f, Line.WithA(0.75f)}, {1.f, Line.WithA(0.f)}});
	}
	if (V.Cards.Num() == 0) { return; }

	const bool bCut = PaintCards(C, V);
	if (bOut) { return; }

	const FBSMenuLayer Under(C, V.Scrim * BSMenuDraw::Ease(V.SinceCards, 0.f, AppearS));
	if (!V.bUnlocked)
	{
		constexpr float GaugeW = 220.f;
		C.Box({Mid - GaugeW * 0.5f, CardTop + CardH + 22.f, GaugeW, 3.f}, BSMenuTint::Dim.WithA(0.3f));
		C.Box({Mid - GaugeW * 0.5f, CardTop + CardH + 22.f, GaugeW * FMath::Clamp(V.LockShare, 0.f, 1.f), 3.f}, BSMenuTint::Steel);
	}
	Reroll(C, V);
	const bool bWarn = !V.bUnlocked && V.bPressedLocked;
	FString Hint = V.Cards.Num() >= 3 ? BS_TR("Clic ou touches 1 / 2 / 3 pour choisir") : (V.Cards.Num() == 2 ? BS_TR("Clic ou touches 1 / 2 pour choisir") : BS_TR("Clic ou touche 1 pour choisir"));
	if (bWarn) { Hint = BS_TR("Arrête de cliquer pour choisir…"); }
	float Y = RerollRect(Wide).Bottom() + 34.f;
	// Pendant le verrou, la jauge parle seule : une consigne qu'on ne peut pas suivre tromperait
	if (V.bPad && !bWarn)
	{
		if (V.bUnlocked)
		{
			const FBSMenuTextStyle S = BSMenuDraw::Strong(19.f, BSMenuTint::Soft);
			const FString Move = BS_TR("Gauche / droite, puis");
			const FString Take = BS_TR("pour choisir");
			const float KeyW = BSMenuDraw::KeyWidth(C, TEXT("A"));
			float X = Mid - (C.TextWidth(Move, S) + KeyW + C.TextWidth(Take, S) + 20.f) * 0.5f;
			C.Text(X, Y, Move, S);
			X += C.TextWidth(Move, S) + 10.f;
			BSMenuDraw::Key(C, X, Y, TEXT("A"));
			C.Text(X + KeyW + 10.f, Y, Take, S);
		}
	}
	else if (V.bUnlocked || bWarn) { C.Text(Mid, Y, Hint, BSMenuDraw::Strong(19.f, bWarn ? BSMenuTint::Ink : BSMenuTint::Soft).Aligned(EBSMenuAlign::Center)); }
	if (V.Waiting > 0)
	{
		Y += 28.f;
		C.Text(Mid, Y, BS_SAY("Offres en attente : %d", V.Waiting), BSMenuDraw::Body(18.f, BSMenuTint::GoldLight).Aligned(EBSMenuAlign::Center));
	}
	if (bCut && V.Cards.IsValidIndex(V.Selected))
	{
		// Seulement quand la carte n'a pas tout pu dire : tous ses effets et toutes ses valeurs
		const FBSOfferCard& Item = V.Cards[V.Selected];
		FString All;
		for (const FString& E : Item.EffectLines) { All = All.IsEmpty() ? E : All + FString(TEXT("  ·  ")) + E; }
		const float W = FMath::Min(1240.f, Wide - 80.f);
		const FBSMenuTextStyle S = BSMenuDraw::Body(19.f, BSMenuTint::Ink).Aligned(EBSMenuAlign::Center);
		const TArray<FString> Lines = C.Wrap(All, S, W - 80.f);
		const int32 Shown = FMath::Min(Lines.Num(), 4);
		const float Top = Y + 16.f;
		C.Gradient({Mid - W * 0.5f, Top, W, 25.f * static_cast<float>(Shown) + 16.f}, true, {{0.f, Ink.WithA(0.f)}, {0.12f, Ink.WithA(0.85f)}, {0.88f, Ink.WithA(0.85f)}, {1.f, Ink.WithA(0.f)}});
		for (int32 I = 0; I < Shown; ++I)
		{
			C.Text(Mid, Top + 25.f * static_cast<float>(I + 1), I == Shown - 1 && Lines.Num() > Shown ? Lines[I] + FString(TEXT(" …")) : Lines[I], S);
		}
	}
}
