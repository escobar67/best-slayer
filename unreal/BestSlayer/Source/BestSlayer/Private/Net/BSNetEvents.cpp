#include "Net/BSNetEvents.h"

#include "Enemies/BSSurvivorExit.h"
#include "Net/BSNetSounds.h"
#include "Net/BSNetWire.h"

FBSNetValue FBSNetValue::Int(int32 Value) { FBSNetValue O; O.Kind = TEXT('i'); O.I = Value; return O; }
FBSNetValue FBSNetValue::Num(double Value) { FBSNetValue O; O.Kind = TEXT('f'); O.F = static_cast<float>(Value); return O; }
FBSNetValue FBSNetValue::Flag(bool Value) { FBSNetValue O; O.Kind = TEXT('b'); O.I = Value ? 1 : 0; return O; }
FBSNetValue FBSNetValue::Vec(const FVector& Value) { FBSNetValue O; O.Kind = TEXT('v'); O.V = Value; return O; }
FBSNetValue FBSNetValue::Text(const FString& Value) { FBSNetValue O; O.Kind = TEXT('t'); O.T = Value; return O; }
FBSNetValue FBSNetValue::Color(const FLinearColor& Value) { FBSNetValue O; O.Kind = TEXT('c'); O.C = Value; return O; }
FBSNetValue FBSNetValue::Data(const TArray<uint8>& Value) { FBSNetValue O; O.Kind = TEXT('x'); O.X = Value; return O; }

FString FBSNetWhisper::ToText() const
{
	if (bBig && Slot == 0 && Cue.IsEmpty() && Rank == RankEvent) { return FString(TEXT("big")); }
	const FString Last = Rank == RankEvent ? FString() : FString(TEXT("|")) + FString::FromInt(FMath::Clamp(Rank, 0, RankMax));
	return FString(bBig ? TEXT("big:") : TEXT("small:")) + FString::FromInt(FMath::Clamp(Slot, 0, 9)) + FString(TEXT(":")) + Cue + Last;
}

FBSNetWhisper FBSNetWhisper::From(const FString& Text)
{
	FBSNetWhisper Out;
	const bool bSmall = Text.StartsWith(FString(TEXT("small:")));
	if (!bSmall && !Text.StartsWith(FString(TEXT("big:")))) { return Out; }
	const int32 At = bSmall ? 6 : 4;
	const TCHAR* Chars = *Text;
	if (Text.Len() < At + 2 || Chars[At] < TEXT('0') || Chars[At] > TEXT('9') || Chars[At + 1] != TEXT(':')) { return Out; }
	Out.bBig = !bSmall;
	Out.Slot = static_cast<int32>(Chars[At] - TEXT('0'));
	int32 End = Text.Len();
	if (End >= At + 4 && Chars[End - 2] == TEXT('|') && Chars[End - 1] >= TEXT('0') && Chars[End - 1] <= TEXT('0') + RankMax)
	{
		Out.Rank = static_cast<int32>(Chars[End - 1] - TEXT('0'));
		End -= 2;
	}
	Out.Cue = Text.Mid(At + 2, End - At - 2);
	return Out;
}

namespace BSNetEvents
{
	const TArray<FString>& EntityKinds()
	{
		static const TArray<FString> Kinds = { TEXT(""), TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"),
			TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique"),
			TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"),
			TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur") };
		return Kinds;
	}

	bool IsBossKind(int32 Kind) { return Kind >= 5 && Kind <= 8; }

	const TArray<FString>& DamageTypes()
	{
		static const TArray<FString> Types = { TEXT("physique"), TEXT("feu"), TEXT("foudre"), TEXT("faille"), TEXT("acide"),
			TEXT("givre"), TEXT("poison"), TEXT("saignement") };
		return Types;
	}

	const TArray<FString>& HitTags()
	{
		static const TArray<FString> Tags = { TEXT("combo"), TEXT("finisher"), TEXT("moulinet"), TEXT("dash_attack"), TEXT("plunge"),
			TEXT("estoc_charge"), TEXT("lame_montante"), TEXT("estoc_devorant"), TEXT("elan"), TEXT("couronne"), TEXT("poussee"), TEXT("remparts"),
			TEXT("ultimate"), TEXT("skill"), TEXT("item"), TEXT("elan_echo") }; // seize au plus : quatre bits dans le coup
		return Tags;
	}

	int32 HitTagOf(const FString& Tag, bool bItem)
	{
		const auto At = [](const TCHAR* Name)
		{
			for (int32 I = 0; I < HitTags().Num(); ++I)
			{
				if (HitTags()[I] == FString(Name)) { return I; }
			}
			return 0;
		};
		if (bItem) { return At(TEXT("item")); }
		if (Tag.IsEmpty()) { return 0; }
		for (int32 I = 0; I < HitTags().Num(); ++I)
		{
			if (HitTags()[I] == Tag) { return I; }
		}
		if (Tag == FString(TEXT("breche_belier")) || Tag == FString(TEXT("belier_blinde"))) { return At(TEXT("dash_attack")); }
		if (Tag == FString(TEXT("faille_ligne"))) { return At(TEXT("plunge")); }
		if (Tag == FString(TEXT("remparts_charges"))) { return At(TEXT("remparts")); }
		if (Tag == FString(TEXT("citadelle")) || Tag == FString(TEXT("point_zero")) || Tag == FString(TEXT("blade_ult"))) { return At(TEXT("ultimate")); }
		if (Tag == FString(TEXT("elan_inverse")) || Tag == FString(TEXT("paradoxe"))) { return At(TEXT("elan_echo")); }
		return At(TEXT("skill"));
	}

	const TArray<FString>& FxKinds()
	{
		static const TArray<FString> Kinds = { TEXT("ring"), TEXT("disc"), TEXT("sector"), TEXT("rect"), TEXT("wall"), TEXT("shock"), TEXT("fissure"), TEXT("strike"),
			TEXT("stagger"), TEXT("foe"), TEXT("execute") };
		return Kinds;
	}

	const TArray<FString>& DecoShapes()
	{
		static const TArray<FString> Kinds = { TEXT("box"), TEXT("sphere"), TEXT("cyl"), TEXT("torus"), TEXT("sector"), TEXT("prop") };
		return Kinds;
	}

	namespace
	{
		struct FNamedShape { const TCHAR* Name; const TCHAR* Shape; };

		// Récompense de la Faille : emplacement, or, rareté minimale (Godot envoyait un dictionnaire libre)
		constexpr FNamedShape MatchShapes[] = {
			{ TEXT("announced"), TEXT("ttttf") }, { TEXT("ended"), TEXT("tt") }, { TEXT("rift_announced"), TEXT("tt") },
			{ TEXT("rift_accepted"), TEXT("i") }, { TEXT("rift_wave"), TEXT("tt") }, { TEXT("rift_reward"), TEXT("iit") },
			// Pièges laissés par les boss : places et âges (FBSArenaShift::Pack), éveillés, horloge, centre de l'arène
			{ TEXT("sound"), TEXT("ttivf") }, { TEXT("mue"), TEXT("tbfv") } };
		// « fact » : BSNetPvpMirror::Fact ; forge (emplacement, grand) et form (emplacement, transformation) : gerbe et lueur que tous voient ;
		// foe : l'entité du réseau est ce monstre de la partie (moitié bleue, envoyé, miniboss, taille) ; home : héros ramené chez lui, protégé tant de secondes
		constexpr FNamedShape PvpShapes[] = {
			{ TEXT("fact"), TEXT("iiiiifffvtt") }, { TEXT("forge"), TEXT("ib") }, { TEXT("form"), TEXT("it") },
			{ TEXT("foe"), TEXT("iibbbf") }, { TEXT("home"), TEXT("if") } };

		template <typename TShapes>
		bool FindShape(const TShapes& Shapes, const FString& Kind, FString& Out)
		{
			for (const FNamedShape& S : Shapes)
			{
				if (Kind == FString(S.Name))
				{
					Out = FString(S.Shape);
					return true;
				}
			}
			return false;
		}

		bool InList(const TArray<FString>& List, const FString& Name)
		{
			for (const FString& S : List)
			{
				if (S == Name)
				{
					return true;
				}
			}
			return false;
		}

		bool Between(float V, float Lo, float Hi) { return BSNetWire::Finite(V) && V >= Lo && V <= Hi; }

		/** Champ écrit ou lu selon une lettre du schéma ('n' et 'k' sont des entiers en mémoire). */
		TCHAR Stored(TCHAR Letter) { return Letter == TEXT('n') || Letter == TEXT('k') ? TEXT('i') : Letter; }

		void WriteValue(FBSNetWriter& W, TCHAR Letter, const FBSNetValue& V)
		{
			switch (Letter)
			{
			case TEXT('n'): W.U16(V.I); break;
			case TEXT('k'): W.U8(V.I); break;
			case TEXT('i'): W.I32(V.I); break;
			case TEXT('f'): W.F32(V.F); break;
			case TEXT('b'): W.Bool(V.I != 0); break;
			case TEXT('v'): W.Vec(V.V); break;
			case TEXT('t'): W.Text(V.T.Mid(0, TextMax)); break;
			case TEXT('c'): W.F32(V.C.R); W.F32(V.C.G); W.F32(V.C.B); W.F32(V.C.A); break;
			case TEXT('x'): W.Blob(V.X); break;
			default: break;
			}
		}

		FBSNetValue ReadValue(FBSNetReader& R, TCHAR Letter)
		{
			switch (Letter)
			{
			case TEXT('n'): return FBSNetValue::Int(R.U16());
			case TEXT('k'): return FBSNetValue::Int(R.U8());
			case TEXT('i'): return FBSNetValue::Int(R.I32());
			case TEXT('f'): return FBSNetValue::Num(R.F32());
			case TEXT('b'): return FBSNetValue::Flag(R.Bool());
			case TEXT('v'): return FBSNetValue::Vec(R.Vec());
			case TEXT('t'): return FBSNetValue::Text(R.Text(TextMax));
			case TEXT('c'):
			{
				const float Red = R.F32();
				const float Green = R.F32();
				const float Blue = R.F32();
				const float Alpha = R.F32();
				return FBSNetValue::Color(FLinearColor(Red, Green, Blue, Alpha));
			}
			case TEXT('x'): return FBSNetValue::Data(R.Blob(BlobMax));
			default: R.Fail(); return FBSNetValue();
			}
		}

		/** Un paramètre libre porte sa lettre ; les octets n'y sont pas admis. */
		bool FreeLetter(TCHAR L)
		{
			return L == TEXT('i') || L == TEXT('f') || L == TEXT('b') || L == TEXT('v') || L == TEXT('t') || L == TEXT('c');
		}

		void WriteFree(FBSNetWriter& W, const FBSNetValue& V)
		{
			W.U8(static_cast<int32>(V.Kind));
			WriteValue(W, V.Kind, V);
		}

		FBSNetValue ReadFree(FBSNetReader& R)
		{
			const TCHAR Letter = static_cast<TCHAR>(R.U8());
			if (!FreeLetter(Letter))
			{
				R.Fail();
				return FBSNetValue();
			}
			return ReadValue(R, Letter);
		}

		/** Les champs de Fields à partir de At ont-ils la forme Shape ? */
		bool Matches(const TArray<FBSNetValue>& Fields, int32 At, const FString& Shape)
		{
			if (Fields.Num() - At != Shape.Len())
			{
				return false;
			}
			const TCHAR* Letters = *Shape;
			for (int32 I = 0; I < Shape.Len(); ++I)
			{
				if (Fields[At + I].Kind != Stored(Letters[I]))
				{
					return false;
				}
			}
			return true;
		}

		/**
		 * Bornes des paramètres d'un impact de boss : mesures jusqu'à 1 000, textes courts. Les entiers sont des identifiants et
		 * des graines, sans borne commune : chaque effet vérifie les siens (BSNetBossFx).
		 */
		bool FxParams(const FBSNetEvent& E)
		{
			for (int32 I = 1; I < E.Fields.Num(); ++I)
			{
				const FBSNetValue& V = E.Fields[I];
				if ((V.Kind == TEXT('f') && !Between(V.F, -1000.f, 1000.f)) || (V.Kind == TEXT('t') && V.T.Len() > 32))
				{
					return false;
				}
			}
			return true;
		}

		/** Nombre de champs d'une répétition et forme de l'événement ; faux si la suite des champs ne colle pas au schéma. */
		bool ShapeOk(const FBSNetEvent& E)
		{
			const FString Schema = FString(SchemaOf(E.Type));
			if (Schema.IsEmpty())
			{
				return false;
			}
			const TCHAR* S = *Schema;
			if (S[0] == TEXT('('))
			{
				const int32 Width = Schema.Len() - 2;
				if (E.Fields.Num() % Width != 0 || E.Fields.Num() / Width > GroupMax)
				{
					return false;
				}
				for (int32 I = 0; I < E.Fields.Num(); ++I)
				{
					if (E.Fields[I].Kind != Stored(S[1 + I % Width]))
					{
						return false;
					}
				}
				return true;
			}
			const TCHAR LastLetter = S[Schema.Len() - 1];
			if (LastLetter == TEXT('P') || LastLetter == TEXT('p'))
			{
				const int32 Fixed = Schema.Len() - 1;
				const int32 Free = E.Fields.Num() - Fixed;
				if (Free < 0 || Free > ParamsMax || (LastLetter == TEXT('p') && Free != 1))
				{
					return false;
				}
				for (int32 I = 0; I < E.Fields.Num(); ++I)
				{
					if (I < Fixed ? E.Fields[I].Kind != Stored(S[I]) : !FreeLetter(E.Fields[I].Kind))
					{
						return false;
					}
				}
				return true;
			}
			return Matches(E.Fields, 0, Schema);
		}
	}

	bool MatchShape(const FString& Kind, FString& Out) { return FindShape(MatchShapes, Kind, Out); }
	bool PvpShape(const FString& Kind, FString& Out) { return FindShape(PvpShapes, Kind, Out); }

	const TCHAR* SchemaOf(EBSNetEvent Type)
	{
		switch (Type)
		{
		case EBSNetEvent::Enemy: return TEXT("nkvfbttfi");
		case EBSNetEvent::Gone: return TEXT("n");
		case EBSNetEvent::Kill: return TEXT("iik");
		case EBSNetEvent::Shot: return TEXT("nvvfftfb");
		case EBSNetEvent::Gem: return TEXT("nvi");
		case EBSNetEvent::Loot: return TEXT("nvtii");
		case EBSNetEvent::Hero: return TEXT("kkp");
		case EBSNetEvent::Boss: return TEXT("nktf");
		case EBSNetEvent::Status: return TEXT("iiiiiiiiiiiit");
		case EBSNetEvent::Deco: return TEXT("ntvcvfbf");
		case EBSNetEvent::DecoMoves: return TEXT("x");
		case EBSNetEvent::Hazard: return TEXT("nvfffbcfft");
		case EBSNetEvent::Egg: return TEXT("nvfffft");
		case EBSNetEvent::Marker: return TEXT("nvcffb");
		case EBSNetEvent::Downs: return TEXT("(kffvk)");
		case EBSNetEvent::Fx: return TEXT("tP");
		case EBSNetEvent::Match: return TEXT("tP");
		case EBSNetEvent::Poi: return TEXT("nvttcb");
		case EBSNetEvent::Team: return TEXT("(kii)");
		case EBSNetEvent::Frames: return TEXT("kix");
		case EBSNetEvent::Pvp: return TEXT("x");
		case EBSNetEvent::PvpEvent: return TEXT("tP");
		case EBSNetEvent::Places: return TEXT("(ktvcf)");
		default: return TEXT("");
		}
	}

	bool Valid(const FBSNetEvent& E)
	{
		if (!ShapeOk(E))
		{
			return false;
		}
		const TCHAR First = SchemaOf(E.Type)[0];
		if (First == TEXT('n') && (E.IntAt(0) < 1 || E.IntAt(0) > 65535))
		{
			return false;
		}
		FString Shape;
		switch (E.Type)
		{
		case EBSNetEvent::Enemy:
			return E.IntAt(1) > 0 && E.IntAt(1) < EntityKinds().Num() && E.NumAt(3) > 0.f && E.NumAt(7) > 0.f;
		case EBSNetEvent::Kill:
			return E.IntAt(0) != 0 && E.IntAt(2) >= 0 && E.IntAt(2) <= static_cast<int32>(EBSNetKill::Rift)
				&& (E.IntAt(2) < static_cast<int32>(EBSNetKill::Flee) || E.IntAt(1) == 0); // un départ n'a pas de tueur
		case EBSNetEvent::Shot:
			return Between(E.NumAt(3), 0.f, 1000.f) && Between(E.NumAt(4), 0.f, 20.f) && Between(E.NumAt(6), 0.f, 60.f);
		case EBSNetEvent::Hero:
			return E.IntAt(0) >= 1 && E.IntAt(0) <= 8 && E.IntAt(1) >= 1 && E.IntAt(1) <= static_cast<int32>(EBSNetHeroAct::Overflow);
		case EBSNetEvent::Deco:
		{
			const FVector Size = E.VecAt(2);
			return InList(DecoShapes(), E.TextAt(1)) && Between(static_cast<float>(Size.X), 0.f, SizeMax)
				&& Between(static_cast<float>(Size.Y), 0.f, SizeMax) && Between(static_cast<float>(Size.Z), 0.f, SizeMax);
		}
		case EBSNetEvent::Hazard:
			return Between(E.NumAt(2), 0.f, SizeMax) && E.NumAt(3) >= 0.f && E.NumAt(4) >= 0.f && E.NumAt(8) >= 0.f;
		case EBSNetEvent::Egg:
			return Between(E.NumAt(2), 0.f, SizeMax) && Between(E.NumAt(3), 0.f, SizeMax);
		case EBSNetEvent::Marker:
			return Between(E.NumAt(3), 0.f, SizeMax) && Between(E.NumAt(4), 0.f, 1.f);
		case EBSNetEvent::Fx:
			if (!InList(FxKinds(), E.TextAt(0)) || !FxParams(E))
			{
				return false;
			}
			return E.TextAt(0) != FString(TEXT("ring"))
				|| (Matches(E.Fields, 1, TEXT("vfcf")) && Between(E.NumAt(2), 0.f, SizeMax) && Between(E.NumAt(4), 0.f, 5.f));
		case EBSNetEvent::Match:
			if (!MatchShape(E.TextAt(0), Shape) || !Matches(E.Fields, 1, Shape))
			{
				return false;
			}
			if (E.TextAt(0) == FString(TEXT("mue"))) { return !E.TextAt(1).IsEmpty() && Between(E.NumAt(3), 0.f, 1.0e6f); }
			return !(E.TextAt(0) == FString(TEXT("sound"))) || (BSNetSounds::SafeName(E.TextAt(1), false) && BSNetSounds::SafeName(E.TextAt(2), true)
				&& E.IntAt(3) >= 0 && E.IntAt(3) <= 15 && Between(E.NumAt(5), 0.f, 1.f));
		case EBSNetEvent::PvpEvent:
			if (!PvpShape(E.TextAt(0), Shape) || !Matches(E.Fields, 1, Shape))
			{
				return false;
			}
			for (const FBSNetValue& V : E.Fields)
			{
				if ((V.Kind == TEXT('t') && V.T.Len() > 48) || (V.Kind == TEXT('f') && !Between(V.F, -1.0e9f, 1.0e9f)))
				{
					return false;
				}
			}
			return true;
		case EBSNetEvent::Poi:
			return E.TextAt(3) == FString(TEXT("altar")) || E.TextAt(3) == FString(TEXT("merchant")) || E.TextAt(3) == FString(TEXT("rift"));
		case EBSNetEvent::Team:
			for (int32 I = 0; I < E.Fields.Num(); I += 3)
			{
				if (E.IntAt(I) < 1 || E.IntAt(I) > 8 || E.IntAt(I + 1) < 0 || E.IntAt(I + 1) > 999 || E.IntAt(I + 2) < 0 || E.IntAt(I + 2) > 99)
				{
					return false;
				}
			}
			return true;
		case EBSNetEvent::Places:
			for (int32 I = 0; I + 4 < E.Fields.Num(); I += 5)
			{
				if (E.IntAt(I) < 0 || E.IntAt(I) > 1 || !Between(E.NumAt(I + 4), -1.f, 3600.f))
				{
					return false;
				}
			}
			return true;
		case EBSNetEvent::Frames:
		{
			TArray<FBSNetInputFrame> Frames;
			return E.IntAt(0) >= 1 && E.IntAt(0) <= 8 && BSNetInputCodec::Decode(E.Fields[2].X, Frames);
		}
		case EBSNetEvent::DecoMoves:
			return E.Fields[0].X.Num() % 28 == 0;
		case EBSNetEvent::Pvp:
			return E.Fields[0].X.Num() <= 1024;
		default:
			return true;
		}
	}

	void Write(FBSNetWriter& W, const FBSNetEvent& E)
	{
		W.U8(static_cast<int32>(E.Type));
		const FString Schema = FString(SchemaOf(E.Type));
		const TCHAR* S = *Schema;
		if (S[0] == TEXT('('))
		{
			const int32 Width = Schema.Len() - 2;
			W.U8(E.Fields.Num() / Width);
			for (int32 I = 0; I < E.Fields.Num(); ++I)
			{
				WriteValue(W, S[1 + I % Width], E.Fields[I]);
			}
			return;
		}
		for (int32 I = 0; I < Schema.Len(); ++I)
		{
			if (S[I] == TEXT('p'))
			{
				WriteFree(W, E.Fields[I]);
			}
			else if (S[I] == TEXT('P'))
			{
				W.U8(E.Fields.Num() - I);
				for (int32 J = I; J < E.Fields.Num(); ++J)
				{
					WriteFree(W, E.Fields[J]);
				}
			}
			else
			{
				WriteValue(W, S[I], E.Fields[I]);
			}
		}
	}

	FBSNetEvent Read(FBSNetReader& R, bool& bOutValid)
	{
		const int32 Raw = R.U8();
		FBSNetEvent E(Raw < static_cast<int32>(EBSNetEvent::Count) ? static_cast<EBSNetEvent>(Raw) : EBSNetEvent::None);
		const FString Schema = FString(SchemaOf(E.Type));
		bOutValid = false;
		if (Schema.IsEmpty())
		{
			R.Fail();   // genre inconnu : la suite du lot n'est plus lisible
			return E;
		}
		const TCHAR* S = *Schema;
		if (S[0] == TEXT('('))
		{
			const int32 Width = Schema.Len() - 2;
			const int32 Rows = R.U8();
			if (Rows > GroupMax)
			{
				R.Fail();
				return E;
			}
			for (int32 I = 0; I < Rows * Width && R.Ok(); ++I)
			{
				E.Fields.Add(ReadValue(R, S[1 + I % Width]));
			}
		}
		else
		{
			for (int32 I = 0; I < Schema.Len() && R.Ok(); ++I)
			{
				if (S[I] == TEXT('p'))
				{
					E.Fields.Add(ReadFree(R));
				}
				else if (S[I] == TEXT('P'))
				{
					const int32 Free = R.U8();
					if (Free > ParamsMax)
					{
						R.Fail();
						return E;
					}
					for (int32 J = 0; J < Free && R.Ok(); ++J)
					{
						E.Fields.Add(ReadFree(R));
					}
				}
				else
				{
					E.Fields.Add(ReadValue(R, S[I]));
				}
			}
		}
		bOutValid = R.Ok() && Valid(E);
		return E;
	}

	void WriteHit(FBSNetWriter& W, const FBSNetHit& Hit, const FVector& Lo, const FVector& Hi)
	{
		W.U16(FMath::Clamp(FMath::Abs(Hit.Target), 0, 65535));
		W.U16(FMath::Clamp(Hit.Amount, 0, 65535));
		// Trois bits de type (huit au plus), un de coup lourd, quatre de geste : 0 (combo) garde les octets de Godot
		W.U8((Hit.DamageType >= 0 && Hit.DamageType < DamageTypes().Num() ? Hit.DamageType : 0)
			| ((Hit.Flags & FBSNetHit::Heavy) != 0 ? 8 : 0) | (Hit.Tag > 0 && Hit.Tag < HitTags().Num() ? Hit.Tag << 4 : 0));
		const int32 Who = Hit.Attacker >= 1 && Hit.Attacker <= 7 ? Hit.Attacker << 5 : 0;
		W.U8((Hit.Flags & 15) | (Hit.Target < 0 ? FBSNetHit::TargetHero : 0) | Who);
		W.VecQ(Hit.Origin, Lo, Hi);
	}

	FBSNetHit ReadHit(FBSNetReader& R, const FVector& Lo, const FVector& Hi)
	{
		FBSNetHit Hit;
		const int32 Target = R.U16();
		Hit.Amount = R.U16();
		const int32 Nature = R.U8();
		Hit.DamageType = FMath::Min(Nature & 7, DamageTypes().Num() - 1);
		Hit.Tag = Nature >> 4 < HitTags().Num() ? Nature >> 4 : 0;
		const int32 Flags = R.U8();
		Hit.Target = (Flags & FBSNetHit::TargetHero) != 0 ? -Target : Target;
		Hit.Flags = (Flags & 15) | ((Nature & 8) != 0 ? FBSNetHit::Heavy : 0);
		Hit.Attacker = Flags >> 5;
		Hit.Origin = R.VecQ(Lo, Hi);
		return Hit;
	}

	TArray<uint8> EncodeBatch(const FBSNetBatch& Batch, const FVector& Lo, const FVector& Hi)
	{
		FBSNetWriter Body;
		int32 Count = 0;
		for (const FBSNetEvent& E : Batch.Events)
		{
			if (Count < 65535 && Valid(E))   // un événement mal formé par l'hôte ne casse pas le lot des autres
			{
				Write(Body, E);
				++Count;
			}
		}
		FBSNetWriter W;
		W.U32(Batch.Tick);
		W.Bool(Batch.bImage);
		W.U16(Count);
		W.Raw(Body.Bytes);
		const int32 HitNum = FMath::Min(Batch.Hits.Num(), 65535);
		W.U16(HitNum);
		for (int32 I = 0; I < HitNum; ++I)
		{
			WriteHit(W, Batch.Hits[I], Lo, Hi);
		}
		return W.Bytes;
	}

	bool DecodeBatch(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, FBSNetBatch& Out, int32& OutRejected)
	{
		OutRejected = 0;
		FBSNetReader R(Bytes);
		FBSNetBatch Batch;
		Batch.Tick = R.U32();
		Batch.bImage = R.Bool();
		const int32 Count = R.U16();
		for (int32 I = 0; I < Count && R.Ok(); ++I)
		{
			bool bValid = false;
			const FBSNetEvent E = Read(R, bValid);
			if (bValid)
			{
				Batch.Events.Add(E);
			}
			else
			{
				++OutRejected;
			}
		}
		const int32 HitNum = R.U16();
		if (!R.Ok() || R.Left() != HitNum * FBSNetHit::Bytes)
		{
			return false;
		}
		for (int32 I = 0; I < HitNum; ++I)
		{
			Batch.Hits.Add(ReadHit(R, Lo, Hi));
		}
		if (!R.Done())
		{
			return false;
		}
		Out = Batch;
		return true;
	}
}

// --- État de partie ----------------------------------------------------------------------------------------------------

TArray<int32> FBSNetStatus::Values() const
{
	TArray<int32> Out;
	Out.Add(Phase);
	Out.Add(Wave);
	Out.Add(FinalWave);
	Out.Add(Kills);
	Out.Add(Streak);
	Out.Add(Countdown);
	Out.Add((bFinalBoss ? BSNetEvents::StatusFinalBoss : 0) | (bBossNext ? BSNetEvents::StatusBossNext : 0));
	Out.Add(Alive);
	Out.Add(WaveLeft);
	Out.Add(Escort < 0 ? -1 : FMath::Min(Escort, 100) * 2 + (bEscorted ? 1 : 0));
	Out.Add(Clock);
	return Out;
}

bool FBSNetStatus::FromEvent(const FBSNetEvent& Event, FBSNetStatus& Out)
{
	if (Event.Type != EBSNetEvent::Status || Event.Fields.Num() < ValueCount + 2)
	{
		return false;
	}
	// Le champ 0 est le tick
	Out.Phase = FMath::Clamp(Event.IntAt(1), 0, 64);
	Out.Wave = FMath::Clamp(Event.IntAt(2), 0, 999);
	Out.FinalWave = FMath::Clamp(Event.IntAt(3), -1, 999);
	Out.Kills = FMath::Clamp(Event.IntAt(4), 0, 999999);
	Out.Streak = FMath::Clamp(Event.IntAt(5), 0, 999999);
	Out.Countdown = FMath::Clamp(Event.IntAt(6), 0, 3600);
	Out.bFinalBoss = (Event.IntAt(7) & BSNetEvents::StatusFinalBoss) != 0;
	Out.bBossNext = (Event.IntAt(7) & BSNetEvents::StatusBossNext) != 0;
	Out.Alive = FMath::Clamp(Event.IntAt(8), 0, 9999);
	Out.WaveLeft = FMath::Clamp(Event.IntAt(9), -1, 36000);
	const int32 Trip = FMath::Clamp(Event.IntAt(10), -1, 201);
	Out.Escort = Trip < 0 ? -1 : Trip / 2;
	Out.bEscorted = Trip >= 0 && Trip % 2 == 1;
	Out.Clock = FMath::Clamp(Event.IntAt(11), 0, 360000);
	Out.Special = Event.TextAt(12);
	return true;
}

EBSNetKill BSNetExit::ToNet(EBSExitStyle Style)
{
	return Style == EBSExitStyle::None ? EBSNetKill::Hit : static_cast<EBSNetKill>(static_cast<int32>(EBSNetKill::Flee) + static_cast<int32>(Style) - 1);
}

EBSExitStyle BSNetExit::FromNet(EBSNetKill How)
{
	const int32 Rank = static_cast<int32>(How) - static_cast<int32>(EBSNetKill::Flee) + 1;
	return Rank >= 1 && Rank <= static_cast<int32>(EBSExitStyle::Rift) ? static_cast<EBSExitStyle>(Rank) : EBSExitStyle::None;
}
