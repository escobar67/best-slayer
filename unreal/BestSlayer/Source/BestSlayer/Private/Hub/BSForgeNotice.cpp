#include "Hub/BSForgeNotice.h"

#include "UI/Menus/BSMenuDraw.h"
#include "Core/BSLangue.h"

namespace BSForgeNoticeDetail
{
	constexpr float InS = 0.28f;
	constexpr float OutS = 0.16f;
	constexpr float GlintS = 0.7f;
	constexpr float PlateH = 92.f;
	const FBSMenuColor Iron = FBSMenuColor::Hex(0x16140F);
	const FBSMenuColor Edge = FBSMenuColor::Hex(0xB8975A);
	const FBSMenuColor Lit = FBSMenuColor::Hex(0xE2CC97);

	FBSMenuTextStyle Head() { return BSMenuDraw::Strong(20.f, Lit); }
	FBSMenuTextStyle Sub() { return BSMenuDraw::Body(20.f, BSMenuTint::Ink); }
}

FString FBSForgeNotice::SubLine(const FBSMenuTexts& Texts) const
{
	return bCanPay ? BS_TR("Forger maintenant") : Texts.Get(TEXT("forge.screen_title"));
}

void FBSForgeNotice::Tick(float Dt)
{
	using namespace BSForgeNoticeDetail;
	if (bWanted && Shown <= 0.f)
	{
		Age = 0.f;
	}
	const float Step = bReduceMotion ? 1.f : Dt / (bWanted ? InS : OutS);
	Shown = FMath::Clamp(Shown + (bWanted ? Step : -Step), 0.f, 1.f);
	Age += Dt;
}

FBSMenuRect FBSForgeNotice::Rect(const IBSMenuCanvas& C, const FBSMenuTexts& Texts) const
{
	using namespace BSForgeNoticeDetail;
	const float KeyW = bKeyTaken ? 0.f : BSMenuDraw::KeyWidth(C, KeyLine()) + 14.f;
	const float W = FMath::Max(C.TextWidth(Texts.Get(TEXT("forge.available")), Head()), KeyW + C.TextWidth(SubLine(Texts), Sub())) + 52.f;
	return FBSMenuRect{C.Width() - RightPad - W, Top, W, PlateH};
}

void FBSForgeNotice::Paint(IBSMenuCanvas& C, const FBSMenuTexts& Texts) const
{
	using namespace BSForgeNoticeDetail;
	if (Shown <= 0.f)
	{
		return;
	}
	const FBSMenuRect R = Rect(C, Texts);
	const float K = BSMenuDraw::Ease(Shown, 0.f, 1.f);
	const FBSMenuLayer Layer(C, K, (1.f - K) * 46.f, 0.f);
	C.Box(R, Iron.WithA(0.82f));
	C.Gradient({R.X, R.Y, R.W, R.H}, true, {{0.f, Edge.WithA(bCanPay ? 0.22f : 0.1f)}, {0.55f, Edge.WithA(0.f)}, {1.f, Edge.WithA(0.f)}});
	C.Box({R.X, R.Y, 5.f, R.H}, bCanPay ? Lit : Edge);
	C.Box({R.X, R.Bottom() - 1.f, R.W, 1.f}, Edge.WithA(0.45f));
	const float Glint = bReduceMotion ? 1.f : FMath::Clamp((Age - InS) / GlintS, 0.f, 1.f);
	if (Glint > 0.f && Glint < 1.f)
	{
		// Reflet de lame : traverse la plaque une fois et s'éteint à son bord
		const float Wide = 70.f;
		const float X = R.X + 5.f + (R.W - 5.f - Wide) * Glint;
		C.Gradient({X, R.Y, Wide, R.H}, true, {{0.f, Lit.WithA(0.f)}, {0.5f, Lit.WithA(0.34f * FMath::Sin(Glint * 3.1416f))}, {1.f, Lit.WithA(0.f)}});
	}
	const float X = R.X + 26.f;
	C.Text(X, R.Y + 36.f, Texts.Get(TEXT("forge.available")), Head());
	float LineX = X;
	if (!bKeyTaken)
	{
		BSMenuDraw::Key(C, LineX, R.Y + 70.f, KeyLine());
		LineX += BSMenuDraw::KeyWidth(C, KeyLine()) + 14.f;
	}
	C.Text(LineX, R.Y + 70.f, SubLine(Texts), Sub());
}
