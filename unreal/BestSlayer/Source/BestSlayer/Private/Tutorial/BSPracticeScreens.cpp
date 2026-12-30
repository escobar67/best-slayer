#include "Tutorial/BSPracticeScreens.h"
#include "Core/BSLangue.h"

namespace BSPracticeScreensDetail
{
	using namespace BSMenuTint;
	static constexpr float InfoY = 220.f;
	static constexpr float BossY = 292.f;
	static constexpr float RowH = 50.f;
}

void FBSPracticeOverlay::OnTick(float Dt)
{
	Danger.Health = bDown || Hero.MaxHealth <= 0.f ? 1.f : Hero.Health / Hero.MaxHealth;
	Danger.Tick(Dt);
	if (Boss.IsEmpty() || BossRatio > BossTrail)
	{
		BossTrail = BossRatio;
		return;
	}
	BossTrail = FMath::Max(BossTrail - Dt * 0.25f, BossRatio);
}

void FBSPracticeOverlay::Paint(IBSMenuCanvas& C) const
{
	using namespace BSPracticeScreensDetail;
	// Centré dans ce que le panneau laisse libre
	const float Room = bPanel ? C.Width() - 518.f : C.Width();
	Danger.PaintUnder(C, Env);
	if (!bDown)
	{
		Danger.PaintOver(C, Env, Room, FMath::Clamp(Scale, 0.8f, 1.3f));
	}
	const FBSMenuLayer Seen(C, Opacity);
	const float Still = bPanel ? 1.f : 1.f - Danger.BandsIn(); // panneau ouvert : les raccourcis restent utiles
	{
		const FBSMenuLayer Aimed(C, Still);
		BSTrainingDraw::Crosshair(C, Aim, Hero.Spread);
		if (!bDown) { BSTrainingDraw::Around(C, *this, FMath::Clamp(Scale, 0.8f, 1.3f)); }
	}
	const float Zoom = FMath::Clamp(Scale, 0.8f, 1.3f);
	FBSTrainingScaled Low(C, Zoom, IBSMenuCanvas::Height);
	const FBSMenuLayer Calm(Low, Still);
	{
		FBSTrainingRoom Free(C, Room);
		BSTrainingDraw::Vitals(Free, *this, Zoom, Danger.Melee, bShield);
	}
	if (!Boss.IsEmpty() && Danger.BarAlpha() > 0.01f)
	{
		FBSTrainingScaled High(C, Zoom, 0.f);
		const FBSMenuLayer BarIn(High, Danger.BarAlpha());
		const float W = FMath::Min(780.f, Room / Zoom - 120.f);
		const float X = (Room / Zoom - W) * 0.5f;
		High.Gradient({X - 60.f, 26.f, W + 120.f, 84.f}, true, {{0.f, InkGround.WithA(0.f)}, {0.15f, InkGround.WithA(0.62f)}, {0.85f, InkGround.WithA(0.62f)}, {1.f, InkGround.WithA(0.f)}});
		High.TextFit(X, 66.f, W - 130.f, Boss, BSMenuDraw::Title(34.f), 24.f);
		High.Text(X + W, 66.f, BS_SAY("Phase %d", BossPhase), BSMenuDraw::Strong(20.f, Soft).Aligned(EBSMenuAlign::Right));
		const FBSMenuRect Bar{X, 80.f, W, 14.f};
		High.Box(Bar, FBSMenuColor{0.f, 0.f, 0.f, 0.6f});
		High.Box({Bar.X, Bar.Y, W * FMath::Clamp(BossTrail, 0.f, 1.f), Bar.H}, FBSMenuColor{1.f, 0.82f, 0.62f, 0.75f});
		High.Gradient({Bar.X, Bar.Y, W * FMath::Clamp(BossRatio, 0.f, 1.f), Bar.H}, true, {{0.f, Danger.Melee.WithA(0.7f)}, {1.f, Danger.Melee}});
		High.Frame(Bar, 1.f, Steel.WithA(0.3f));
	}
	if (!bPanel)
	{
		const FString KeyName(Env.bPad ? TEXT("Vue") : TEXT("F1"));
		const float KeyW = BSMenuDraw::KeyWidth(Low, KeyName);
		BSMenuDraw::Key(Low, 48.f, 1032.f, KeyName);
		Low.Text(48.f + KeyW + 12.f, 1032.f, BS_TR("Boss et réglages"), BSMenuDraw::Body(20.f));
		const FString Who = Hero.Level > 0 ? BS_SAY("%s  ·  niveau %d", Hero.Name, Hero.Level) : Hero.Name;
		Low.TextFit(48.f, 944.f, Low.Width() * 0.3f, Who, BSMenuDraw::Strong(20.f, Soft));
		Low.Text(48.f, 988.f, BSMenuFormat::GroupDigits(Dps), BSMenuDraw::Number(34.f, Dps > 0 ? Ink : Dim));
		Low.Text(48.f + Low.TextWidth(BSMenuFormat::GroupDigits(Dps), BSMenuDraw::Number(34.f)) + 10.f, 988.f, BSTutorial::Phrase(Catalog.Texts, TEXT("practice.sheet.dps")), BSMenuDraw::Body(19.f, Dim));
	}
	if (bDown)
	{
		FBSTrainingScaled Middle(C, Zoom, 560.f);
		BSTrainingDraw::Ribbon(Middle, 560.f, BS_TR("À terre. Tu reviens dans l'arène."), BSMenuDraw::Strong(30.f), Red);
	}
}

void FBSPracticePanel::Rebuild()
{
	using namespace BSPracticeScreensDetail;
	const FBSMenuRect R = Plate();
	const float X = R.X + 32.f;
	const float W = R.W - 64.f;
	TArray<FBSMenuItem> Items;
	float Y = BossY + 16.f;
	for (int32 I = 0; I < Bosses.Num(); ++I)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("boss.")) + Bosses[I].Id;
		It.Label = Bosses[I].Name;
		It.Kind = EBSMenuItemKind::Button;
		It.Tag = Env.bPad ? FString() : FString(TEXT("Ctrl ")) + FString::FromInt(I + 1);
		It.Rect = {X, Y, W, RowH};
		Items.Add(It);
		Y += RowH + 8.f;
	}
	{
		FBSMenuItem It;
		It.Id = TEXT("clear");
		It.Label = T(TEXT("practice.clear_boss"));
		It.Kind = EBSMenuItemKind::Minor;
		It.Rect = {X, Y, W, RowH};
		Items.Add(It);
		Y += RowH + 60.f;
	}
	const auto Row = [&Items, &Y, X, W](const TCHAR* Id, const FString& Label, const FString& Value)
	{
		FBSMenuItem It;
		It.Id = Id;
		It.Label = Label;
		It.Value = Value;
		It.Kind = EBSMenuItemKind::Option;
		It.Rect = {X, Y, W, RowH};
		Items.Add(It);
		Y += RowH;
	};
	const auto YesNo = [this](bool bOn) { const FString V = T(bOn ? TEXT("practice.on") : TEXT("practice.off")); return BSMenuFormat::Upper(V.Mid(0, 1)) + V.Mid(1, V.Len() - 1); };
	Row(TEXT("invincible"), T(TEXT("practice.sheet.invincible")), YesNo(Cheats.bInvincible));
	Row(TEXT("cooldowns"), T(TEXT("practice.sheet.cooldowns")), YesNo(Cheats.bFastCooldowns));
	Row(TEXT("damage"), T(TEXT("practice.sheet.damage")), FString(TEXT("× ")) + FString::FromInt(Cheats.DamageMult));
	Y += 60.f;
	{
		FBSMenuItem It;
		It.Id = TEXT("level");
		It.Label = T(TEXT("practice.sheet.level_up"));
		It.Kind = EBSMenuItemKind::Button;
		It.Rect = {X, Y, W, RowH};
		Items.Add(It);
		Y += RowH + 8.f;
	}
	// Trois ennemis à règle, côte à côte : on apprend l'esquive, le silence et le dos sans attendre leur vague
	const TArray<FString> Foes = BSPractice::FoeOrder();
	const float FoeW = (W - 8.f * static_cast<float>(Foes.Num() - 1)) / static_cast<float>(FMath::Max(Foes.Num(), 1));
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		FBSMenuItem It;
		It.Id = FString(TEXT("foe.")) + Foes[I];
		It.Label = BSPractice::FoeLabel(Foes[I]);
		It.Kind = EBSMenuItemKind::Minor;
		It.Rect = {X + static_cast<float>(I) * (FoeW + 8.f), Y, FoeW, RowH};
		Items.Add(It);
	}
	Page.Set(Items, Bosses.Num() > 0 ? FString(TEXT("boss.")) + Bosses[0].Id : FString(TEXT("clear")));
}

bool FBSPracticePanel::Change(const FString& Id, int32 Step)
{
	if (Id == FString(TEXT("invincible")))
	{
		Cheats.bInvincible = !Cheats.bInvincible;
	}
	else if (Id == FString(TEXT("cooldowns")))
	{
		Cheats.bFastCooldowns = !Cheats.bFastCooldowns;
	}
	else if (Id == FString(TEXT("damage")))
	{
		Cheats.DamageMult = BSPractice::DamageStep(Cheats.DamageMult, Step);
	}
	else
	{
		return false;
	}
	Sound(EBSMenuSound::Mode);
	Emit(TEXT("cheats"));
	Rebuild();
	return true;
}

void FBSPracticePanel::OnAdjust(const FBSMenuItem& Item, int32 Step)
{
	const FString Id = Item.Id;
	Change(Id, Step);
}

void FBSPracticePanel::OnAccept(const FBSMenuItem& Item)
{
	const FString Id = Item.Id;
	if (Change(Id, 1))
	{
		return;
	}
	const FString Prefix(TEXT("boss."));
	Sound(EBSMenuSound::Accept);
	if (Id.StartsWith(Prefix))
	{
		Emit(TEXT("summon"), Id.Mid(Prefix.Len(), Id.Len() - Prefix.Len()));
		return;
	}
	const FString FoePrefix(TEXT("foe."));
	if (Id.StartsWith(FoePrefix))
	{
		Emit(TEXT("foe"), Id.Mid(FoePrefix.Len(), Id.Len() - FoePrefix.Len()));
		return;
	}
	Emit(Id);
}

void FBSPracticePanel::OnPaint(IBSMenuCanvas& C) const
{
	using namespace BSPracticeScreensDetail;
	const float K = Env.bReduceMotion ? 1.f : BSMenuDraw::Ease(Time, 0.f, 0.18f);
	const FBSMenuLayer Layer(C, K, 30.f * (1.f - K));
	const FBSMenuRect R = Plate();
	const float X = R.X + 32.f;
	const float W = R.W - 64.f;
	BSMenuDraw::Panel(C, R, SteelLight, 0.95f, EBSMatter::Wood);
	C.Text(X, R.Y + 58.f, Catalog.T(TEXT("practice.title")), BSMenuDraw::Title(42.f));
	const FString KeyName(Env.bPad ? TEXT("B") : TEXT("F1"));
	BSMenuDraw::KeyHintRight(C, X + W, R.Y + 54.f, KeyName, Catalog.T(TEXT("tuto.close")));
	// Dégâts par seconde : la mesure pour laquelle on ouvre le panneau, en grand
	const FString Big = BSMenuFormat::GroupDigits(Dps);
	const FBSMenuTextStyle Number = BSMenuDraw::Number(72.f, Dps > 0 ? Ink : Dim);
	C.TextFit(X, R.Y + 136.f, W - 100.f, Big, Number, 40.f);
	C.Text(X + FMath::Min(C.TextWidth(Big, Number), W - 100.f) + 14.f, R.Y + 136.f, BSTutorial::Phrase(Catalog.Texts, TEXT("practice.sheet.dps")), BSMenuDraw::Body(20.f, Dim));
	BSMenuDraw::Rule(C, X, R.Y + 156.f, W, SteelLight.WithA(0.5f));
	if (!Notice.IsEmpty())
	{
		const float Lit = Env.bReduceMotion ? 1.f : FMath::Clamp(NoticeAge / 0.15f, 0.f, 1.f);
		C.Paragraph(X, InfoY + 2.f, W, Notice, BSMenuDraw::Strong(20.f, SteelLight.WithA(Lit)), 25.f, 2); // la règle d'un ennemi prend deux lignes
	}
	BSMenuDraw::Section(C, X, BossY - 8.f, W, Catalog.T(TEXT("practice.sheet.bosses")));
	if (const FBSMenuItem* Hero = Page.Find(TEXT("invincible")))
	{
		BSMenuDraw::Section(C, X, Hero->Rect.Y - 18.f, W, Catalog.T(TEXT("practice.sheet.hero")));
	}
	if (const FBSMenuItem* Up = Page.Find(TEXT("level")))
	{
		BSMenuDraw::Section(C, X, Up->Rect.Y - 18.f, W, Catalog.T(TEXT("practice.sheet.progress")));
		if (Level > 0)
		{
			C.Text(X + W, Up->Rect.Y - 18.f, BS_SAY("Niveau %d", Level), BSMenuDraw::Strong(20.f, Ink).Aligned(EBSMenuAlign::Right));
		}
	}
	DrawItems(C);
}
