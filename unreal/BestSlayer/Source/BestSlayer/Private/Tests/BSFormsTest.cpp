// Formes des transformations (Data/formes_armes.json, Vfx/BSBuildForms) : données entières et d'accord avec loot_items.json, couleurs,
// coup et geste dessinés, sommets bornés, et chemin par le réseau jusqu'à l'écran d'un invité. Au cloud seulement pour ce qui lit les objets.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "../Items/Tests/BSItemsTestData.h"
#include "BSFormTestData.h"
#include "Items/BSItemEffects.h"
#include "Net/BSNetEvents.h"
#include "Vfx/BSVfxTypes.h"

#include <cstdio>
#include <cstdlib>

namespace BSFormsTestUtil
{
	struct FAll
	{
		FBSFormBook Book;
		FBSVfxConfig Vfx;
		TArray<FString> Errors;
		bool bRead = false;
		FAll()
		{
			FBSFlatJson Json;
			bRead = BSFormTestData::Load(Json);
			Book.Load(Json, Errors);
			FBSVfxSources S;
			bRead = BSVfxTestData::LoadAll(S) && Vfx.Load(S, Errors, nullptr, EBSColorblindMode::None) && bRead;
		}
		static const FAll& Once() { static const FAll A; return A; }
	};
	inline const TCHAR* const Heroes[] = {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")};
	/** Transformations qui ont leur forme : l'éveil de chaque héros, et l'Arcaniste. */
	inline TArray<const FBSTransformationDef*> Shaped(const BSItemsTestData::FShipped& Now)
	{
		TArray<const FBSTransformationDef*> Out;
		for (const TCHAR* Hero : Heroes) { Out.Add(Now.Data.Transformations.AwakeningDef(Hero)); }
		Out.Add(Now.Data.Transformations.FamilyDef(TEXT("canalisation")));
		return Out;
	}
	/** Sommets d'une image, toutes couches comprises. */
	inline int32 Count(const FBSFormShow& Show, bool bBody, const FBSVfxSim* Sim = nullptr, const FVector& Eye = FVector(-600, 0, 320), float Density = 1.f, int32* OutMatter = nullptr)
	{
		FBSVfxMesh Glow, Solid, Stone, Veil;
		Glow.Stone = &Stone;
		FBSFormView View;
		View.Eye = Eye;
		View.bBody = bBody;
		View.Sim = Sim;
		View.Density = Density;
		Show.Draw(View, Glow, Solid, &Veil);
		if (OutMatter) { *OutMatter = Solid.Vertices.Num() + Veil.Vertices.Num() + Stone.Vertices.Num(); }
		return Glow.Vertices.Num() + Solid.Vertices.Num() + Veil.Vertices.Num() + Stone.Vertices.Num();
	}
	inline FBSFormHold Hold()
	{
		FBSFormHold H;
		H.At = FVector(0, 0, 120);
		H.Along = FVector(0.2, 0.1, 1.0);
		H.bFaceEye = true;
		return H;
	}
}

BS_TEST(FBSFormsDataTest, "BestSlayer.Formes.Donnees")
{
	using namespace BSFormsTestUtil;
	const FAll& All = FAll::Once();
	const auto& Now = BSItemsTestData::FShipped::Once(true);
	BS_TRUE("fichier lu", All.bRead);
	BS_EQ("aucune erreur", All.Errors.Num(), 0);
	TArray<FString> Strokes, Flights;
	int32 At = 0;
	for (const FBSTransformationDef* D : Shaped(Now))
	{
		BS_TRUE("la transformation existe", D != nullptr);
		if (!D) { continue; }
		const FBSFormDef* F = All.Book.Find(D->Id);
		BS_TRUE("elle a une forme", F != nullptr);
		if (!F) { continue; }
		BS_TRUE("son geste est celui que le serveur joue", !F->Gesture.IsEmpty() && F->Gesture == D->Special);
		BS_TRUE("la carte a une phrase", !D->Look.IsEmpty());
		BS_FALSE("son coup n'est qu'à elle", Strokes.Contains(F->Stroke) || F->Stroke.IsEmpty());
		BS_FALSE("l'image de son geste n'est qu'à elle", Flights.Contains(F->Flight) || F->Flight.IsEmpty());
		Strokes.Add(F->Stroke);
		Flights.Add(F->Flight);
		BS_TRUE("moment fort et court", F->OpenS >= 0.5f && F->OpenS <= 1.f && F->StrokeS <= 0.5f && F->FlightS <= 0.6f);
		const FLinearColor Own = BSVfxMath::HexToLinear(D->Color, FLinearColor(1.f, 1.f, 1.f));
		BS_FALSE("le violet reste à la Faille", BSBuildForms::IsRiftViolet(Own));
		if (!F->bHeroTint) { BS_TRUE("même couleur que la transformation", F->Color.ToLower() == D->Color.ToLower()); }
		const FBSFormPalette P = BSBuildForms::PaletteOf(*F, All.Vfx, At < 4 ? FString(Heroes[At]) : FString(TEXT("fantassin")), Own);
		BS_FALSE("aucune teinte violette à l'écran", BSBuildForms::IsRiftViolet(P.Body) || BSBuildForms::IsRiftViolet(P.Core));
		++At;
	}
	// Un héros dont la teinte serait violette garde une forme lisible, hors du violet
	FBSVfxConfig Purple = All.Vfx;
	Purple.BrecheRamp.Body = Purple.BrecheRamp.Core = BSVfxMath::HexToLinear(TEXT("#8A4DFF"), FLinearColor(1.f, 1.f, 1.f));
	const FBSFormPalette Saved = BSBuildForms::PaletteOf(*All.Book.Find(TEXT("citadelle_vivante")), Purple, TEXT("breche"), FLinearColor(1.f, 1.f, 1.f));
	BS_FALSE("une teinte violette est ramenée hors du violet", BSBuildForms::IsRiftViolet(Saved.Body) || BSBuildForms::IsRiftViolet(Saved.Core));
	BS_PASS;
}

BS_TEST(FBSFormsDrawTest, "BestSlayer.Formes.CoupEtGeste")
{
	using namespace BSFormsTestUtil;
	const FAll& All = FAll::Once();
	for (const FBSFormDef& D : All.Book.Forms)
	{
		const FBSFormPalette P = BSBuildForms::PaletteOf(D, All.Vfx, TEXT("fantassin"), FLinearColor(0.2f, 0.8f, 0.7f));
		FBSFormShow Show;
		BS_TRUE("portée", Show.Wear(D, P));
		BS_FALSE("une seule fois", Show.Wear(D, P));
		TArray<FBSFormHold> Holds;
		Holds.Add(Hold());
		Holds.Add(Hold());
		Show.Place(0, Holds);
		const auto Draw = [&](bool bBody)
		{
			return Count(Show, bBody);
		};
		Show.Tick(D.OpenS + 0.5f);
		const int32 Still = Draw(true);
		BS_TRUE("l'arme se voit au repos", Still > 0);
		BS_EQ("corps caché, arme cachée", Draw(false), 0);
		// Vue dégagée (vfx.json > clear_view) : une matière opaque contre l'œil disparaît, elle ne bouche pas l'image
		FBSVfxSim Air;
		Air.Budget = All.Vfx.Budget;
		const FVector Close = Hold().At + FVector(-Air.Budget.EyeCm * 0.3f, 0, 0);
		BS_EQ("contre l'œil, plus rien", Count(Show, true, &Air, Close), 0);
		BS_TRUE("loin de l'œil, entière", Count(Show, true, &Air) == Still);
		// Densité réduite : des flammèches en moins, la même matière
		int32 Full = 0, Thin = 0;
		Count(Show, true, nullptr, FVector(-600, 0, 320), 1.f, &Full);
		const int32 Sparse = Count(Show, true, nullptr, FVector(-600, 0, 320), 0.45f, &Thin);
		BS_TRUE("densité 0,45 : la matière reste entière", Full > 0 && Thin == Full && Sparse <= Still);
		FBSFormSwing S;
		S.Center = FVector(0, 0, 120);
		BS_TRUE("le coup d'origine cède si la forme le remplace", Show.Swing(S) == D.bReplaces);
		Show.Tick(D.StrokeS * 0.35f);
		const int32 Cut = Draw(true);
		BS_TRUE("le coup se voit", Cut > Still);
		Show.Tick(D.StrokeS);
		BS_EQ("puis il s'efface", Draw(true), Still);
		// Le geste : seul celui de la forme est à elle
		FBSItemCue Cue;
		Cue.Effect = D.Gesture;
		Cue.Shape = EBSItemCue::Line;
		Cue.From = FVector(0, 0, 0.9);
		Cue.To = FVector(7, 0, 0.9);
		Cue.Radius = 1.1f;
		FVector From, To;
		int32 Form = -1;
		BS_TRUE("son geste est à elle", Show.Cue(Cue, From, To, Form) && Form == 0);
		BS_TRUE("en centimètres", FMath::Abs(To.X - 700.0) < 0.1);
		Show.Tick(D.FlightS * 0.4f);
		BS_TRUE("le geste se voit", D.Anchor == EBSFormAnchor::Shoulder ? Draw(false) > 0 : Draw(true) > Still);
		Cue.Effect = TEXT("geste_croix");
		BS_FALSE("celui d'un objet reste à l'objet", Show.Cue(Cue, From, To, Form));
	}
	BS_PASS;
}

BS_TEST(FBSFormsClearTest, "BestSlayer.Formes.CorpsDegage")
{
	using namespace BSFormsTestUtil;
	const FAll& All = FAll::Once();
	// Les aiguilles sont opaques : au troisième coup, d'où que l'on regarde, aucune ne passe entre l'héroïne et la caméra
	const FBSFormDef* const Hands = All.Book.Find(TEXT("spectre_de_demain"));
	BS_TRUE("la forme existe", Hands != nullptr);
	if (!Hands) { BS_PASS; }
	const FBSFormPalette P = BSBuildForms::PaletteOf(*Hands, All.Vfx, TEXT("demain_9"), FLinearColor(1.f, 1.f, 1.f));
	int32 Drawn = 0, Barring = 0;
	for (int32 Look = 0; Look < 24; ++Look)
	{
		const float A = 2.f * PI * static_cast<float>(Look) / 24.f;
		const FVector Gaze(FMath::Cos(A), FMath::Sin(A), 0.0), Right(-Gaze.Y, Gaze.X, 0.0);
		const FVector Eye = Gaze * -420.0 + FVector(0, 0, 230);
		FBSFormShow Show;
		Show.Wear(*Hands, P);
		FBSFormSwing S;
		S.Center = FVector(0, 0, 120);
		S.HalfDeg = 80.f;
		S.Side = Look % 2 == 0 ? 1.f : -1.f;
		S.bFinisher = true;
		Show.Swing(S);
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Show.Tick(Hands->StrokeS * 0.09f);
			FBSVfxMesh Glow, Solid, Stone;
			Glow.Stone = &Stone;
			FBSFormView View;
			View.Eye = Eye;
			Show.Draw(View, Glow, Solid);
			for (const FVector& V : Stone.Vertices)
			{
				++Drawn;
				const double Near = FVector::DotProduct(V - Eye, Gaze);
				if (Near < 400.0 && FMath::Abs(FVector::DotProduct(V - Eye, Right)) * 420.0 / FMath::Max(Near, 1.0) < 25.0) { ++Barring; }
			}
		}
	}
	BS_TRUE("les aiguilles sont dessinées", Drawn > 0);
	BS_EQ("aucune ne barre le corps", Barring, 0);
	BS_PASS;
}

BS_TEST(FBSFormsBudgetTest, "BestSlayer.Formes.Sommets")
{
	using namespace BSFormsTestUtil;
	const FAll& All = FAll::Once();
	// Pire cas d'un héros : son éveil, l'Arcaniste, et autant de coups et de gestes à la fois que la règle en permet
	const FBSFormDef* const Arcane = All.Book.Find(TEXT("arcaniste"));
	int32 Worst = 0;
	for (const FBSFormDef& D : All.Book.Forms)
	{
		const FBSFormPalette P = BSBuildForms::PaletteOf(D, All.Vfx, TEXT("fantassin"), FLinearColor(0.2f, 0.8f, 0.7f));
		FBSFormShow Show;
		Show.Wear(D, P);
		if (Arcane) { Show.Wear(*Arcane, P); }
		TArray<FBSFormHold> Holds;
		Holds.Add(Hold());
		Holds.Add(Hold());
		for (int32 I = 0; I < Show.Num(); ++I) { Show.Place(I, Holds); }
		for (int32 I = 0; I < 12; ++I)
		{
			FBSFormSwing S;
			S.bFinisher = true;
			Show.Swing(S);
			FBSItemCue Cue;
			Cue.Effect = D.Gesture;
			Cue.Shape = EBSItemCue::Line;
			Cue.To = FVector(7, 0, 0.9);
			Cue.Radius = 1.4f;
			FVector From, To;
			int32 Form = 0;
			Show.Cue(Cue, From, To, Form);
		}
		for (int32 I = 0; I < 12; ++I)
		{
			Show.Tick(0.03f);
			Worst = FMath::Max(Worst, Count(Show, true));
		}
	}
	if (std::getenv("BS_FORMES")) { std::printf("pire cas d'un héros : %d sommets\n", Worst); }
	BS_TRUE("quatre héros au pire tiennent dans le plafond de 140 000", Worst * 4 < 140000);
	BS_PASS;
}

BS_TEST(FBSFormsNetTest, "BestSlayer.Formes.Reseau")
{
	using namespace BSFormsTestUtil;
	const auto& Now = BSItemsTestData::FShipped::Once(true);
	BS_TRUE("un objet n'est pas une forme", BSBuildForms::FormOf(TEXT("item:puissance_rare")).IsEmpty());
	// L'hôte annonce la transformation d'un héros (BSNetHostWorld > ShowForm) ; l'invité relit le même nom et porte la même forme
	FBSNetBatch Sent;
	Sent.Tick = 12;
	const TArray<const FBSTransformationDef*> Forms = Shaped(Now);
	for (int32 I = 0; I < Forms.Num(); ++I)
	{
		FBSNetEvent E(EBSNetEvent::Hero);
		E.Int(I % 4 + 1).Int(static_cast<int32>(EBSNetHeroAct::Transform)).Text(Forms[I]->Id);
		Sent.Events.Add(E);
	}
	const FVector Lo(-60, -60, -5), Hi(60, 60, 20);
	FBSNetBatch Read;
	int32 Rejected = 0;
	BS_TRUE("lot lu", BSNetEvents::DecodeBatch(BSNetEvents::EncodeBatch(Sent, Lo, Hi), Lo, Hi, Read, Rejected));
	BS_EQ("rien de refusé", Rejected, 0);
	BS_EQ("toutes arrivent", Read.Events.Num(), Forms.Num());
	for (int32 I = 0; I < Read.Events.Num() && I < Forms.Num(); ++I)
	{
		const FBSTransformationDef* Heard = Now.Data.Transformations.Find(Read.Events[I].TextAt(2));
		BS_TRUE("l'invité connaît la transformation", Heard != nullptr);
		if (Heard) { BS_TRUE("et porte sa forme", FAll::Once().Book.Find(BSBuildForms::FormOf(Heard->Source())) == FAll::Once().Book.Find(Forms[I]->Id)); }
	}
	BS_PASS;
}

#endif
