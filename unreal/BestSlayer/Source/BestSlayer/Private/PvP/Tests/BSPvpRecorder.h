#pragma once

// Enregistreur de dessin des écrans du PvP (cloud seulement) : textes et images notés pour les tests, et, si
// BS_PVP_DUMP=<dossier>, une ligne JSON par appel que unreal/tools/pvp_previews.py redessine avec les vraies polices.

#if defined(BS_CLOUD_TESTS)

#include <cstdio>
#include <cstdlib>
#include <string>

#include "BSLangueProbe.h"
#include "BSMenuFixture.h"
#include "PvP/BSPvpCanvas.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuTexts.h"

namespace BSPvpRec
{
	inline const FBSMenuTexts& Texts()
	{
		static FBSMenuTexts T;
		static int32 Read = 0; // relus quand la langue change
		if (Read != BSLangue::Revision())
		{
			Read = BSLangue::Revision();
			T = FBSMenuTexts();
			T.ParsePo(FString(BSMenuFixture::Po()));
		}
		return T;
	}

	/** Un texte dessiné et la place qu'il prend. */
	struct FTextBox { FString Text; FBSMenuRect R; float Alpha = 1.f; };

	class FCanvas : public IBSPvpCanvas
	{
	public:
		explicit FCanvas(float InW = 1920.f) : W(InW) {}
		virtual ~FCanvas() override { for (const FTextBox& B : Boxes) { BSLangueProbe::Drawn(B.Text, B.R.X, B.R.Right(), W); } }
		virtual float Width() const override { return W; }
		virtual float TextWidth(const FString& Text, EBSMenuFont Font, float Px) const override
		{
			const std::map<unsigned, int>& Table = BSMenuFixture::Advances(static_cast<int>(Font));
			float Sum = 0.f;
			for (const char* P = *Text; *P != 0;)
			{
				const unsigned char B = static_cast<unsigned char>(*P++);
				unsigned Ch = B;
				int More = 0;
				if (B >= 0xF0) { Ch = B & 7u; More = 3; }
				else if (B >= 0xE0) { Ch = B & 15u; More = 2; }
				else if (B >= 0xC0) { Ch = B & 31u; More = 1; }
				while (More-- > 0 && *P != 0) { Ch = (Ch << 6) | (static_cast<unsigned char>(*P++) & 63u); }
				const auto It = Table.find(Ch);
				if (It == Table.end()) { Missing.Add(Text); }
				Sum += It != Table.end() ? static_cast<float>(It->second) : 600.f;
			}
			return Sum * Px / 1000.f;
		}

		TArray<FTextBox> Boxes;
		TArray<FString> Images;
		mutable TArray<FString> Missing;
		int32 Calls = 0;
		int32 Triangles = 0;
		bool bBadNumber = false;

		bool HasText(const FString& Part) const
		{
			for (const FTextBox& B : Boxes) { if (B.Text.Contains(Part)) { return true; } }
			return false;
		}
		/** Premier texte sorti de l'écran, vide si tout tient. */
		FString Outside() const
		{
			for (const FTextBox& B : Boxes)
			{
				if (B.Alpha > 0.05f && (B.R.X < -0.5f || B.R.Right() > W + 0.5f || B.R.Y < -0.5f || B.R.Bottom() > Height + 0.5f)) { return B.Text; }
			}
			return FString();
		}
		/** Clé de texte absente de fr.po, affichée telle quelle. */
		FString RawKey() const
		{
			for (const FTextBox& B : Boxes) { if (B.Text.Contains(TEXT("pvp.")) || B.Text.Contains(TEXT("{"))) { return B.Text; } }
			return FString();
		}
		/** Deux textes l'un sur l'autre (marge tolérée en px), ou vide. */
		FString Overlap(float Slack = 3.f) const
		{
			for (int32 I = 0; I < Boxes.Num(); ++I)
			{
				for (int32 J = I + 1; J < Boxes.Num(); ++J)
				{
					const FBSMenuRect& A = Boxes[I].R;
					const FBSMenuRect& B = Boxes[J].R;
					if (Boxes[I].Alpha < 0.2f || Boxes[J].Alpha < 0.2f || Boxes[I].Text == Boxes[J].Text) { continue; }
					if (A.X + Slack < B.Right() && B.X + Slack < A.Right() && A.Y + Slack < B.Bottom() && B.Y + Slack < A.Bottom())
					{
						return Boxes[I].Text + FString(" / ") + Boxes[J].Text;
					}
				}
			}
			return FString();
		}
		void Save(const char* Name) const
		{
			const char* Dir = std::getenv("BS_PVP_DUMP");
			const char* Tail = BSLangueProbe::DumpTail();
			if (Dir == nullptr || Tail == nullptr) { return; }
			if (FILE* F = std::fopen((std::string(Dir) + "/" + Name + Tail + ".jsonl").c_str(), "w"))
			{
				std::fprintf(F, "{\"w\":%.1f}\n%s", static_cast<double>(W), Dump.c_str());
				std::fclose(F);
			}
		}

	protected:
		static std::string N(float V) { char B[32]; std::snprintf(B, sizeof(B), "%.3f", static_cast<double>(V)); return B; }
		static std::string C4(const FBSMenuColor& C) { return "[" + N(C.R) + "," + N(C.G) + "," + N(C.B) + "," + N(C.A) + "]"; }
		static std::string R4(const FBSMenuRect& R) { return "[" + N(R.X) + "," + N(R.Y) + "," + N(R.W) + "," + N(R.H) + "]"; }
		static std::string Q(const FString& S)
		{
			std::string O = "\"";
			for (const char* P = *S; *P != 0; ++P)
			{
				if (*P == '"' || *P == '\\') { O += '\\'; }
				O += *P;
			}
			return O + "\"";
		}
		static bool Dumping() { static const bool b = std::getenv("BS_PVP_DUMP") != nullptr; return b; }

		virtual void EmitMesh(const FBSPvpMesh& Mesh) override
		{
			++Calls;
			Triangles += Mesh.Indices.Num() / 3;
			for (const FBSMenuPoint& P : Mesh.Points) { if (!(FMath::Abs(P.X) < 1.0e5f && FMath::Abs(P.Y) < 1.0e5f)) { bBadNumber = true; } }
			if (!Dumping()) { return; }
			std::string P;
			std::string C;
			std::string I;
			for (int32 K = 0; K < Mesh.Points.Num(); ++K)
			{
				P += (K ? "," : "") + N(Mesh.Points[K].X) + "," + N(Mesh.Points[K].Y);
				C += (K ? "," : "") + C4(Mesh.Colors[K]);
			}
			for (int32 K = 0; K < Mesh.Indices.Num(); ++K) { I += (K ? "," : "") + std::to_string(Mesh.Indices[K]); }
			Dump += "{\"k\":\"mesh\",\"p\":[" + P + "],\"c\":[" + C + "],\"i\":[" + I + "]}\n";
		}
		virtual void EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) override
		{
			++Calls;
			// Ombre comprise deux fois : seul le texte clair compte pour les places
			if (C.R + C.G + C.B > 0.15f)
			{
				FTextBox& B = Boxes.AddDefaulted_GetRef();
				B.Text = Text;
				B.R = FBSMenuRect{X, BaselineY - Px * 0.72f, DrawnWidth(Text, Font, Px), Px * 0.72f};
				B.Alpha = C.A;
			}
			Dump += "{\"k\":\"text\",\"x\":" + N(X) + ",\"y\":" + N(BaselineY) + ",\"t\":" + Q(Text) + ",\"f\":" + std::to_string(static_cast<int>(Font)) + ",\"px\":" + N(Px) + ",\"g\":" + N(Gap) + ",\"c\":" + C4(C) + "}\n";
		}
		virtual void EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override
		{
			++Calls;
			Images.Add(Path);
			Dump += "{\"k\":\"img\",\"p\":" + Q(Path) + ",\"r\":" + R4(R) + ",\"uv\":" + R4(Uv) + ",\"a\":" + N(Tint.A) + ",\"c\":" + C4(Tint) + "}\n";
		}

	private:
		float W;
		std::string Dump;
	};

	/** Le même écran avec la taille de texte à 100 et 150 % : premier défaut, ou vide. À 150 %, les petits textes grandissent vraiment. */
	template <typename TPaint>
	FString GrownFault(float W, TPaint&& Paint, const char* Name, float Shot = 1920.f)
	{
		const FBSComfort Was = BSComfort::Get();
		float Mean[2] = {0.f, 0.f};
		FString Bad;
		for (int32 I = 0; I < 2 && Bad.IsEmpty(); ++I)
		{
			FBSComfort Now = Was;
			Now.TextScale = I == 0 ? 1.f : BSComfort::TextMax;
			BSComfort::Set(Now);
			FCanvas C(W);
			FBSPvpFitCanvas Fit(C);
			Paint(static_cast<IBSPvpCanvas&>(Fit));
			Fit.Finish();
			if (I == 0)
			{
				FCanvas Direct(W);
				Paint(static_cast<IBSPvpCanvas&>(Direct));
				Direct.Flush();
				if (C.Triangles != Direct.Triangles) { BSComfort::Set(Was); return FString("dessins perdus : ") + FString::FromInt(Direct.Triangles - C.Triangles); }
			}
			if (I == 1 && W == Shot) { C.Save((std::string(Name) + "_150").c_str()); }
			for (const FTextBox& B : C.Boxes) { Mean[I] += B.R.H / FMath::Max(static_cast<float>(C.Boxes.Num()), 1.f); }
			Bad = C.bBadNumber ? FString("sommet") : (!C.Outside().IsEmpty() ? FString("hors cadre ") + C.Outside() : C.Overlap());
		}
		BSComfort::Set(Was);
		return Bad.IsEmpty() && Mean[1] < Mean[0] * 1.05f ? FString("les textes ne grandissent pas") : Bad;
	}
}

#endif
