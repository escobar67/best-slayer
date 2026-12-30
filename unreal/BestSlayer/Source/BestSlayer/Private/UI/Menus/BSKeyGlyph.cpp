#include "UI/Menus/BSKeyGlyph.h"

#include "Core/BSLangue.h"
#include "UI/BSComfort.h"

namespace BSKeyGlyphDetail
{
	bool bPadShown = false;

	constexpr FBSMenuColor Steel{0.075f, 0.085f, 0.1f, 0.94f};
	constexpr FBSMenuColor Top{0.17f, 0.185f, 0.205f, 0.96f};
	constexpr FBSMenuColor Rim{0.776f, 0.757f, 0.706f, 0.62f};
	constexpr FBSMenuColor Ivory{0.965f, 0.945f, 0.89f, 1.f};

	enum class EShape : uint8 { Cap, Face, Bumper, Trigger, Stick, Cross, View, Menu, Mouse, Wheel, Side };
	enum class EWay : uint8 { None, Up, Down, Left, Right };

	struct FGlyph
	{
		EShape Shape = EShape::Cap;
		EWay Way = EWay::None;
		/** Texte gravé ; vide : seulement le dessin. */
		FString Mark;
		/** Côté : −1 gauche, +1 droit (gâchettes, clics). */
		int32 Side = 0;
		/** Face : 0 bas, 1 droite, 2 gauche, 3 haut. */
		int32 Face = -1;
		/** Stick enfoncé. */
		bool bClick = false;
	};

	EWay WayOf(const FString& Name)
	{
		if (Name.EndsWith(TEXT("↑"))) { return EWay::Up; }
		if (Name.EndsWith(TEXT("↓"))) { return EWay::Down; }
		if (Name.EndsWith(TEXT("←"))) { return EWay::Left; }
		return Name.EndsWith(TEXT("→")) ? EWay::Right : EWay::None;
	}

	bool IsPad(BSKeyGlyph::EPad Pad) { return Pad == BSKeyGlyph::EPad::Current ? bPadShown : Pad == BSKeyGlyph::EPad::Yes; }

	FGlyph Read(const FString& Name, bool bPad)
	{
		FGlyph G;
		G.Way = WayOf(Name);
		const auto Is = [&Name](const TCHAR* W) { return Name == FString(W); };
		const bool bSony = BSComfort::IsSony();
		const TCHAR* const Faces[] = {TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y")};
		for (int32 I = 0; I < 4 && bPad; ++I)
		{
			// La Switch grave B en bas et A à droite : la lettre suit la place du bouton
			if (Is(Faces[I])) { G.Shape = EShape::Face; G.Face = I; G.Mark = BSComfort::IsSwitch() ? FString(Faces[I ^ 1]) : Name; return G; }
		}
		if (Is(TEXT("LB")) || Is(TEXT("RB"))) { G.Shape = EShape::Bumper; }
		if (Is(TEXT("LT")) || Is(TEXT("RT"))) { G.Shape = EShape::Trigger; }
		if (G.Shape == EShape::Bumper || G.Shape == EShape::Trigger)
		{
			G.Side = Name.StartsWith(TEXT("L")) ? -1 : 1;
			const FString Side = G.Side < 0 ? TEXT("L") : TEXT("R");
			G.Mark = bSony ? Side + (G.Shape == EShape::Bumper ? TEXT("1") : TEXT("2")) : (BSComfort::IsSwitch() ? (G.Shape == EShape::Bumper ? Side : FString(TEXT("Z")) + Side) : Name);
			return G;
		}
		if (Is(TEXT("L3")) || Is(TEXT("R3")) || Name.StartsWith(TEXT("Stick")))
		{
			G.Shape = EShape::Stick;
			G.bClick = Is(TEXT("L3")) || Is(TEXT("R3"));
			// « Stick G », « Stick gauche » ; L et R sont gravés sur les manettes elles-mêmes
			G.Mark = Is(TEXT("L3")) || Name.StartsWith(TEXT("Stick G")) || Name.StartsWith(TEXT("Stick g")) ? TEXT("L") : TEXT("R");
			return G;
		}
		if (Name.StartsWith(TEXT("Croix"))) { G.Shape = EShape::Cross; return G; }
		if (Is(TEXT("Vue"))) { G.Shape = EShape::View; return G; }
		if (Is(TEXT("Start"))) { G.Shape = EShape::Menu; return G; }
		if (Is(TEXT("Clic gauche")) || Is(TEXT("Clic G"))) { G.Shape = EShape::Mouse; G.Side = -1; return G; }
		if (Is(TEXT("Clic droit")) || Is(TEXT("Clic D"))) { G.Shape = EShape::Mouse; G.Side = 1; return G; }
		if (Is(TEXT("Clic molette")) || Name.StartsWith(TEXT("Molette"))) { G.Shape = EShape::Wheel; return G; }
		if (Is(TEXT("Souris"))) { G.Shape = EShape::Mouse; return G; }
		if (Name.StartsWith(TEXT("Souris "))) { G.Shape = EShape::Side; G.Mark = Name.EndsWith(TEXT("4")) ? TEXT("4") : TEXT("5"); return G; }
		G.Mark = Name;
		// Une flèche seule se dessine ; « Page ↑ » garde son nom
		if (G.Way != EWay::None && !Name.StartsWith(TEXT("Page"))) { G.Mark = FString(); }
		else { G.Way = EWay::None; }
		return G;
	}

	FBSMenuTextStyle Letter(float H, float Share = 0.6f)
	{
		FBSMenuTextStyle S;
		S.Font = EBSMenuFont::Label;
		S.Px = H * Share;
		S.Color = Ivory;
		S.Align = EBSMenuAlign::Center;
		S.Shadow = 0.f;
		return S;
	}

	float CapWidth(const IBSMenuCanvas& C, const FGlyph& G, float H)
	{
		if (G.Way != EWay::None) { return H; }
		if (G.Mark == FString(TEXT("Espace"))) { return H * 1.9f; }
		// Mesurée comme elle sera gravée : la touche ne s'élargit pas avec la taille de texte
		const bool bBefore = C.bExactText;
		C.bExactText = true;
		const float W = C.TextWidth(BSLangue::ShowKept(G.Mark), Letter(H));
		C.bExactText = bBefore;
		return FMath::Max(W + H * 0.6f, H);
	}

	/** Plaque aux coins coupés : la forme de toutes les touches du jeu, forgée plutôt que moulée. */
	TArray<FBSMenuPoint> Plate(const FBSMenuRect& R, float Cut)
	{
		return {{R.X + Cut, R.Y}, {R.Right() - Cut, R.Y}, {R.Right(), R.Y + Cut}, {R.Right(), R.Bottom() - Cut},
			{R.Right() - Cut, R.Bottom()}, {R.X + Cut, R.Bottom()}, {R.X, R.Bottom() - Cut}, {R.X, R.Y + Cut}};
	}

	void Closed(IBSMenuCanvas& C, TArray<FBSMenuPoint> P, float T, const FBSMenuColor& Tint)
	{
		const FBSMenuPoint First = P[0];
		P.Add(First);
		C.Stroke(P, T, Tint);
	}

	void Arrow(IBSMenuCanvas& C, const FBSMenuPoint& At, float R, EWay Way, const FBSMenuColor& Tint)
	{
		const float Dx = Way == EWay::Left ? -1.f : (Way == EWay::Right ? 1.f : 0.f);
		const float Dy = Way == EWay::Up ? -1.f : (Way == EWay::Down ? 1.f : 0.f);
		C.Poly({{At.X + Dx * R, At.Y + Dy * R}, {At.X - Dx * R * 0.6f - Dy * R, At.Y - Dy * R * 0.6f + Dx * R},
			{At.X - Dx * R * 0.6f + Dy * R, At.Y - Dy * R * 0.6f - Dx * R}}, Tint);
	}

	void Say(IBSMenuCanvas& C, float X, float MidY, const FString& Text, const FBSMenuTextStyle& Style)
	{
		const bool bBefore = C.bExactText;
		C.bExactText = true;
		C.Text(X, MidY + Style.Px * 0.34f, Text, Style);
		C.bExactText = bBefore;
	}

	void Face(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H)
	{
		const FBSMenuPoint O{X + H * 0.5f, MidY};
		C.Circle(O, H * 0.5f, 0.f, Steel);
		C.Circle(O, H * 0.43f, 0.f, Top);
		C.Circle(O, H * 0.5f - 0.7f, 1.4f, Rim);
		if (!BSComfort::IsSony()) { Say(C, O.X, MidY, G.Mark, Letter(H, 0.66f)); return; }
		const float R = H * 0.24f;
		const float T = FMath::Max(H * 0.075f, 1.6f);
		if (G.Face == 0)
		{
			C.Stroke({{O.X - R, O.Y - R}, {O.X + R, O.Y + R}}, T, Ivory);
			C.Stroke({{O.X + R, O.Y - R}, {O.X - R, O.Y + R}}, T, Ivory);
		}
		else if (G.Face == 1) { C.Circle(O, R, T, Ivory); }
		else if (G.Face == 2) { Closed(C, {{O.X - R, O.Y - R}, {O.X + R, O.Y - R}, {O.X + R, O.Y + R}, {O.X - R, O.Y + R}}, T, Ivory); }
		else { Closed(C, {{O.X, O.Y - R * 1.15f}, {O.X + R * 1.1f, O.Y + R * 0.75f}, {O.X - R * 1.1f, O.Y + R * 0.75f}}, T, Ivory); }
	}

	void Shoulder(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H, float W)
	{
		const bool bTrigger = G.Shape == EShape::Trigger;
		// Tranche : large et basse. Gâchette : haute, un seul coin arrondi côté doigt
		const float Hh = H * (bTrigger ? 0.5f : 0.38f);
		const float Soft = H * (bTrigger ? 0.42f : 0.3f);
		const float Hard = H * 0.1f;
		const float L = G.Side < 0 ? Soft : Hard;
		const float R = G.Side < 0 ? Hard : Soft;
		const float T = MidY - Hh, B = MidY + Hh;
		const TArray<FBSMenuPoint> P = {{X, T + L}, {X + L * 0.3f, T + L * 0.3f}, {X + L, T}, {X + W - R, T}, {X + W - R * 0.3f, T + R * 0.3f}, {X + W, T + R},
			{X + W, B - Hard}, {X + W - Hard, B}, {X + Hard, B}, {X, B - Hard}};
		C.Poly(P, Steel);
		if (bTrigger) { C.Box({X + Hard, B - H * 0.12f, W - 2.f * Hard, H * 0.06f}, Rim.Fade(0.8f)); }
		Closed(C, P, 1.4f, Rim);
		Say(C, X + W * 0.5f, MidY - (bTrigger ? H * 0.03f : 0.f), G.Mark, Letter(H, 0.56f));
	}

	void Stick(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H)
	{
		const FBSMenuPoint O{X + H * 0.5f, MidY};
		C.Circle(O, H * 0.5f, 0.f, Steel);
		C.Circle(O, H * 0.5f - 0.7f, 1.4f, Rim);
		// La tête du stick est penchée du côté demandé
		const float Lean = H * 0.09f;
		const FBSMenuPoint Head{O.X + (G.Way == EWay::Left ? -Lean : (G.Way == EWay::Right ? Lean : 0.f)), O.Y + (G.Way == EWay::Up ? -Lean : (G.Way == EWay::Down ? Lean : 0.f))};
		C.Circle(Head, H * 0.38f, 0.f, G.bClick ? Ivory : Top);
		C.Circle(Head, H * 0.38f, 1.4f, Rim);
		FBSMenuTextStyle S = Letter(H, 0.56f);
		if (G.bClick) { S.Color = Steel.WithA(1.f); }
		Say(C, Head.X, Head.Y, G.Mark, S);
		if (G.Way != EWay::None)
		{
			const float D = H * 0.62f;
			Arrow(C, {O.X + (G.Way == EWay::Left ? -D : (G.Way == EWay::Right ? D : 0.f)), O.Y + (G.Way == EWay::Up ? -D : (G.Way == EWay::Down ? D : 0.f))}, H * 0.13f, G.Way, Ivory);
		}
	}

	void Cross(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H)
	{
		const float A = H * 0.5f, B = H * 0.17f;
		const float Ox = X + A;
		const auto Pt = [&](float Dx, float Dy) { return FBSMenuPoint{Ox + Dx, MidY + Dy}; };
		C.Box({Ox - A, MidY - B, 2.f * A, 2.f * B}, Steel);
		C.Box({Ox - B, MidY - A, 2.f * B, A - B}, Steel);
		C.Box({Ox - B, MidY + B, 2.f * B, A - B}, Steel);
		const FBSMenuRect Arm = G.Way == EWay::Up ? FBSMenuRect{Ox - B, MidY - A, 2.f * B, A - B * 0.4f}
			: (G.Way == EWay::Down ? FBSMenuRect{Ox - B, MidY + B * 0.4f, 2.f * B, A - B * 0.4f}
			: (G.Way == EWay::Left ? FBSMenuRect{Ox - A, MidY - B, A - B * 0.4f, 2.f * B} : FBSMenuRect{Ox + B * 0.4f, MidY - B, A - B * 0.4f, 2.f * B}));
		if (G.Way != EWay::None) { C.Box(Arm, Ivory); }
		Closed(C, {Pt(-B, -A), Pt(B, -A), Pt(B, -B), Pt(A, -B), Pt(A, B), Pt(B, B), Pt(B, A), Pt(-B, A), Pt(-B, B), Pt(-A, B), Pt(-A, -B), Pt(-B, -B)}, 1.4f, Rim);
	}

	/** Vue (deux fenêtres) ou Menu (trois barres) ; sur PlayStation, Créer (trois rayons) et Options ; sur Switch, « − » et « + ». */
	void Small(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H)
	{
		const bool bSony = BSComfort::IsSony();
		const FBSMenuPoint O{X + H * 0.5f, MidY};
		const float T = FMath::Max(H * 0.06f, 1.5f);
		if (bSony)
		{
			// Une pastille haute, comme sur la manette ; le signe la remplit pour se lire à 33 px
			const TArray<FBSMenuPoint> Pill = Plate({O.X - H * 0.36f, MidY - H * 0.48f, H * 0.72f, H * 0.96f}, H * 0.22f);
			C.Poly(Pill, Steel);
			Closed(C, Pill, 1.4f, Rim);
			const float Bold = FMath::Max(H * 0.09f, 2.6f);
			for (int32 I = -1; I <= 1; ++I)
			{
				const float S = static_cast<float>(I);
				if (G.Shape == EShape::View) { C.Stroke({{O.X + S * H * 0.09f, MidY + H * 0.16f}, {O.X + S * H * 0.21f, MidY - H * (I == 0 ? 0.26f : 0.18f)}}, Bold, Ivory); }
				else { C.Stroke({{O.X - H * 0.19f, MidY + S * H * 0.19f}, {O.X + H * 0.19f, MidY + S * H * 0.19f}}, Bold, Ivory); }
			}
			return;
		}
		if (BSComfort::IsSwitch())
		{
			C.Circle(O, H * 0.5f, 0.f, Steel);
			C.Circle(O, H * 0.5f - 0.7f, 1.4f, Rim);
			const float Bold = FMath::Max(H * 0.11f, 3.f);
			C.Box({O.X - H * 0.24f, MidY - Bold * 0.5f, H * 0.48f, Bold}, Ivory);
			if (G.Shape == EShape::Menu) { C.Box({O.X - Bold * 0.5f, MidY - H * 0.24f, Bold, H * 0.48f}, Ivory); }
			return;
		}
		C.Circle(O, H * 0.5f, 0.f, Steel);
		C.Circle(O, H * 0.5f - 0.7f, 1.4f, Rim);
		if (G.Shape == EShape::Menu)
		{
			for (int32 I = -1; I <= 1; ++I) { C.Stroke({{O.X - H * 0.22f, MidY + static_cast<float>(I) * H * 0.15f}, {O.X + H * 0.22f, MidY + static_cast<float>(I) * H * 0.15f}}, T, Ivory); }
			return;
		}
		const float W = H * 0.17f, Off = H * 0.07f;
		Closed(C, {{O.X - W - Off, MidY - W * 0.8f - Off}, {O.X + W - Off, MidY - W * 0.8f - Off}, {O.X + W - Off, MidY + W * 0.8f - Off}, {O.X - W - Off, MidY + W * 0.8f - Off}}, T, Ivory.Fade(0.7f));
		C.Box({O.X - W + Off, MidY - W * 0.8f + Off, 2.f * W, 1.6f * W}, Steel.WithA(1.f));
		Closed(C, {{O.X - W + Off, MidY - W * 0.8f + Off}, {O.X + W + Off, MidY - W * 0.8f + Off}, {O.X + W + Off, MidY + W * 0.8f + Off}, {O.X - W + Off, MidY + W * 0.8f + Off}}, T, Ivory);
	}

	void Mouse(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H)
	{
		// Un corps de souris plus haut que large ; le bouton à presser est plein
		const float W = H * 0.72f, Hh = H * 0.56f;
		const FBSMenuRect R{X + H * 0.06f, MidY - Hh, W, 2.f * Hh};
		const float Cx = R.X + W * 0.5f, Split = R.Y + R.H * 0.44f;
		const auto Body = [&](float D)
		{
			TArray<FBSMenuPoint> P;
			for (int32 I = 0; I < 32; ++I)
			{
				// Superellipse : ni ovale, ni carré
				const float A = 6.2831853f * static_cast<float>(I) / 32.f;
				const float Ca = FMath::Cos(A), Sa = FMath::Sin(A);
				P.Add({Cx + FMath::Sign(Ca) * FMath::Pow(FMath::Abs(Ca), 0.7f) * (W * 0.5f - D), MidY + FMath::Sign(Sa) * FMath::Pow(FMath::Abs(Sa), 0.7f) * (Hh - D)});
			}
			return P;
		};
		C.Poly(Body(0.f), Steel);
		if (G.Side != 0)
		{
			const float S = static_cast<float>(G.Side);
			TArray<FBSMenuPoint> Half;
			Half.Add({Cx + S * 1.2f, Split});
			Half.Add({Cx + S * 1.2f, R.Y + 1.5f});
			for (int32 I = 1; I <= 8; ++I)
			{
				const float A = 1.5707963f * (1.f - static_cast<float>(I) / 8.f);
				const float Y = MidY - FMath::Pow(FMath::Max(FMath::Sin(A), 0.f), 0.7f) * (Hh - 1.5f);
				if (Y > Split) { break; }
				Half.Add({Cx + S * FMath::Pow(FMath::Max(FMath::Cos(A), 0.f), 0.7f) * (W * 0.5f - 1.5f), Y});
			}
			Half.Add({Cx + S * (W * 0.5f - 1.5f), Split});
			C.Poly(Half, Ivory);
		}
		C.Stroke({{R.X + 1.f, Split}, {R.Right() - 1.f, Split}}, 1.3f, Rim);
		C.Stroke({{Cx, R.Y + 1.f}, {Cx, Split}}, 1.3f, Rim);
		if (G.Shape == EShape::Wheel)
		{
			C.Poly(Plate({Cx - H * 0.1f, R.Y + H * 0.12f, H * 0.2f, H * 0.32f}, H * 0.07f), G.Way == EWay::None ? Ivory : Rim);
			if (G.Way != EWay::None) { Arrow(C, {R.Right() + H * 0.2f, MidY - H * 0.16f}, H * 0.14f, G.Way, Ivory); }
		}
		if (G.Shape == EShape::Side)
		{
			// Boutons du pouce : une languette sur le flanc, et son numéro
			C.Box({R.X - H * 0.05f, MidY + (G.Mark == FString(TEXT("4")) ? H * 0.02f : -H * 0.24f), H * 0.12f, H * 0.22f}, Ivory);
			Say(C, Cx + H * 0.02f, MidY + H * 0.2f, G.Mark, Letter(H, 0.56f));
		}
		Closed(C, Body(0.7f), 1.4f, Rim);
	}

	void Cap(IBSMenuCanvas& C, const FGlyph& G, float X, float MidY, float H, float W, float Press)
	{
		const float Sink = H * 0.08f * Press;
		const FBSMenuRect R{X, MidY - H * 0.5f, W, H};
		C.Poly(Plate(R, H * 0.14f), Steel);
		// Le dessus de la touche, un peu plus haut que sa jupe
		const FBSMenuRect Face{X + H * 0.09f, R.Y + H * 0.05f + Sink, W - H * 0.18f, H * 0.78f};
		C.Poly(Plate(Face, H * 0.1f), Top);
		Closed(C, Plate({R.X + 0.7f, R.Y + 0.7f, R.W - 1.4f, R.H - 1.4f}, H * 0.14f), 1.4f, Rim);
		const float Y = Face.Y + Face.H * 0.5f;
		const float Cx = X + W * 0.5f;
		if (G.Way != EWay::None) { Arrow(C, {Cx, Y}, H * 0.2f, G.Way, Ivory); return; }
		if (G.Mark == FString(TEXT("Espace")))
		{
			const float B = W * 0.27f;
			C.Stroke({{Cx - B, Y - H * 0.04f}, {Cx - B, Y + H * 0.13f}, {Cx + B, Y + H * 0.13f}, {Cx + B, Y - H * 0.04f}}, FMath::Max(H * 0.07f, 1.6f), Ivory);
			return;
		}
		Say(C, Cx, Y, BSLangue::ShowKept(G.Mark), Letter(H, 0.62f));
	}

	float WidthOf(const IBSMenuCanvas& C, const FGlyph& G, float H)
	{
		switch (G.Shape)
		{
		case EShape::Cap: return CapWidth(C, G, H);
		case EShape::Bumper: return H * 1.36f;
		case EShape::Trigger: return H * 1.16f;
		case EShape::Stick: return H;
		case EShape::Wheel: return H * (G.Way == EWay::None ? 0.84f : 1.14f);
		case EShape::Mouse:
		case EShape::Side: return H * 0.84f;
		default: return H;
		}
	}

	/** « Z Q S D » : quatre lettres, quatre touches. */
	bool IsRow(const FString& Name)
	{
		const TCHAR* const P = *Name;
		return Name.Len() >= 3 && P[1] == ' ' && P[0] != ' ' && (Name.Len() == 3 || P[3] == ' ');
	}

	/** « L3 TENU » : la touche, puis le mot à côté. Rend la touche seule ; vide : pas de mot. */
	FString HeldKey(const FString& Name)
	{
		const FString Tail(TEXT(" TENU"));
		return Name.EndsWith(Tail) ? Name.Mid(0, Name.Len() - Tail.Len()) : FString();
	}

	float HeldWidth(const IBSMenuCanvas& C, float H)
	{
		const bool bBefore = C.bExactText;
		C.bExactText = true;
		const float W = C.TextWidth(BS_TR("TENU"), Letter(H, 0.56f));
		C.bExactText = bBefore;
		return W;
	}
}

void BSKeyGlyph::SetPadShown(bool bPad) { BSKeyGlyphDetail::bPadShown = bPad; }
bool BSKeyGlyph::IsPadShown() { return BSKeyGlyphDetail::bPadShown; }

float BSKeyGlyph::Width(const IBSMenuCanvas& C, const FString& Name, float H, EPad Pad)
{
	using namespace BSKeyGlyphDetail;
	if (Name.IsEmpty()) { return 0.f; }
	if (const FString Held = HeldKey(Name); !Held.IsEmpty()) { return Width(C, Held, H, Pad) + H * 0.25f + HeldWidth(C, H); }
	if (IsRow(Name))
	{
		float W = 0.f;
		for (int32 I = 0; I < Name.Len(); I += 2) { W += Width(C, Name.Mid(I, 1), H, Pad) + (I > 0 ? H * 0.1f : 0.f); }
		return W;
	}
	return WidthOf(C, Read(Name, IsPad(Pad)), H);
}

void BSKeyGlyph::Draw(IBSMenuCanvas& C, float X, float MidY, const FString& Name, float H, float Alpha, EPad Pad, float Press)
{
	using namespace BSKeyGlyphDetail;
	if (Name.IsEmpty() || Alpha <= 0.f) { return; }
	const FBSMenuLayer Layer(C, Alpha);
	if (const FString Held = HeldKey(Name); !Held.IsEmpty())
	{
		Draw(C, X, MidY, Held, H, 1.f, Pad, Press);
		const float Word = HeldWidth(C, H);
		Say(C, X + Width(C, Held, H, Pad) + H * 0.25f + Word * 0.5f, MidY, BS_TR("TENU"), Letter(H, 0.56f));
		return;
	}
	if (IsRow(Name))
	{
		for (int32 I = 0; I < Name.Len(); I += 2)
		{
			Draw(C, X, MidY, Name.Mid(I, 1), H, 1.f, Pad, Press);
			X += Width(C, Name.Mid(I, 1), H, Pad) + H * 0.1f;
		}
		return;
	}
	const FGlyph G = Read(Name, IsPad(Pad));
	switch (G.Shape)
	{
	case EShape::Face: Face(C, G, X, MidY, H); break;
	case EShape::Bumper:
	case EShape::Trigger: Shoulder(C, G, X, MidY, H, WidthOf(C, G, H)); break;
	case EShape::Stick: Stick(C, G, X, MidY, H); break;
	case EShape::Cross: Cross(C, G, X, MidY, H); break;
	case EShape::View:
	case EShape::Menu: Small(C, G, X, MidY, H); break;
	case EShape::Mouse:
	case EShape::Wheel:
	case EShape::Side: Mouse(C, G, X, MidY, H); break;
	case EShape::Cap: Cap(C, G, X, MidY, H, WidthOf(C, G, H), Press); break;
	}
}

FString BSKeyGlyph::Spoken(const FString& Name, EPad Pad)
{
	if (!BSKeyGlyphDetail::IsPad(Pad) || (!BSComfort::IsSony() && !BSComfort::IsSwitch())) { return BSLangue::ShowKept(Name); }
	const TCHAR* const Pairs[][3] = {{TEXT("A"), TEXT("Croix"), TEXT("B")}, {TEXT("B"), TEXT("Rond"), TEXT("A")}, {TEXT("X"), TEXT("Carré"), TEXT("Y")},
		{TEXT("Y"), TEXT("Triangle"), TEXT("X")}, {TEXT("LB"), TEXT("L1"), TEXT("L")}, {TEXT("RB"), TEXT("R1"), TEXT("R")}, {TEXT("LT"), TEXT("L2"), TEXT("ZL")},
		{TEXT("RT"), TEXT("R2"), TEXT("ZR")}, {TEXT("Vue"), TEXT("Créer"), TEXT("−")}, {TEXT("Start"), TEXT("Options"), TEXT("+")}};
	for (const auto& One : Pairs)
	{
		if (Name == FString(One[0])) { return BSLangue::Tr(FString(One[BSComfort::IsSony() ? 1 : 2])); }
	}
	return BSLangue::ShowKept(Name);
}
