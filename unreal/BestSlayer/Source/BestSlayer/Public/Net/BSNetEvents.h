#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetInput.h"
#include "Core/BSLangue.h"

class FBSNetReader;
class FBSNetWriter;

/** Genre d'un événement fiable (mêmes numéros que event_batch.gd). */
enum class EBSNetEvent : uint8
{
	None = 0,
	/** id, genre (BSNetEvents::EntityKinds), position, PV max, élite, affixe, second affixe, multiplicateur de PV. */
	Enemy = 1,
	/** id : l'entité a quitté la partie. */
	Gone = 2,
	/** victime, tueur (références : id > 0, −emplacement d'un héros, 0 personne), manière (EBSNetKill). */
	Kill = 3,
	/** id, position, direction, vitesse, taille, type de dégâts, durée, renvoyé. */
	Shot = 4,
	/** id, position, valeur, tombée d'un boss. */
	Gem = 5,
	/** id, position, ressource, valeur, emplacement, tombé d'un boss. */
	Loot = 6,
	/** emplacement, action (EBSNetHeroAct), argument libre. */
	Hero = 7,
	/** id, état, attaque, durée de préparation. */
	Boss = 8,
	/** tick, phase, vague, vagues au total, éliminations, série, pause restante, drapeaux de pause, surplus de pause. */
	Status = 9,
	/** id, forme (BSNetEvents::DecoShapes), taille, couleur, position, lacet, visible, jauge. */
	Deco = 10,
	/** mises à jour serrées du décor (BSNetProps). */
	DecoMoves = 11,
	/** id, position, rayon, avertissement, durée, explosion, couleur, opacité active, âge, son. */
	Hazard = 12,
	/** id, position, côté du cube, rayon, délai d'éclosion, âge, visuel. */
	Egg = 13,
	/** id, position, couleur, rayon, progression, sauveteur présent. */
	Marker = 14,
	/** répété : emplacement, secondes restantes, réanimation, position. */
	Downs = 15,
	/** genre (BSNetEvents::FxKinds), paramètres. */
	Fx = 16,
	/** genre (BSNetEvents::MatchKinds), paramètres. */
	Match = 17,
	/** id, position, titre, genre (altar, merchant, rift), couleur, socle. */
	Poi = 18,
	/** répété : emplacement, niveau, offres en attente. */
	Team = 19,
	/** emplacement, tick de la dernière trame, paquet d'entrées. */
	Frames = 20,
	/** état du Débordement (BSNetPvpMirror). */
	Pvp = 21,
	/** genre (fact, forge, form), paramètres. */
	PvpEvent = 22,
	/** répété : avec un endroit (1) ou non (0), titre, position, couleur, secondes restantes (BSNetPlaces). */
	Places = 23,
	Count = 24
};

/** Manière de disparaître. À partir de Flee, il n'est pas mort : il cède l'arène à un boss (EBSExitStyle, dans le même ordre). */
enum class EBSNetKill : uint8 { Hit = 0, Fuse = 1, Fall = 2, Flee = 3, Blast = 4, Magnet = 5, Rift = 6 };

enum class EBSExitStyle : uint8;

namespace BSNetExit
{
	/** Départ d'un survivant sur le fil ; Hit pour None. */
	BESTSLAYER_API EBSNetKill ToNet(EBSExitStyle Style);
	/** None : une vraie mort. */
	BESTSLAYER_API EBSExitStyle FromNet(EBSNetKill How);
}

/** Geste d'un héros rejoué par les invités (présentation seulement). Attack à Special : numéros réservés, plus envoyés (trames de commandes). Item : rang sur deux chiffres puis objet, ou « * » puis effet. Pace : BSNetMotion::Pack. */
enum class EBSNetHeroAct : uint8 { None = 0, Attack = 1, Dash = 2, Jump = 3, Skill = 4, Ultimate = 5, Special = 6, Transform = 7, Left = 8, Item = 9, Pace = 10, Breath = 11, Overflow = 12 };

/** Valeur d'un champ d'événement. Kind est la lettre du schéma (voir BSNetEvents::SchemaOf). */
struct BESTSLAYER_API FBSNetValue
{
	TCHAR Kind = TEXT('i');
	int32 I = 0;
	float F = 0.f;
	FVector V = FVector::ZeroVector;
	FLinearColor C = FLinearColor(0.f, 0.f, 0.f, 0.f);
	FString T;
	TArray<uint8> X;

	static FBSNetValue Int(int32 Value);
	static FBSNetValue Num(double Value);
	static FBSNetValue Flag(bool Value);
	static FBSNetValue Vec(const FVector& Value);
	static FBSNetValue Text(const FString& Value);
	static FBSNetValue Color(const FLinearColor& Value);
	static FBSNetValue Data(const TArray<uint8>& Value);
};

/** Événement : un genre et ses champs, dans l'ordre documenté par EBSNetEvent. */
struct BESTSLAYER_API FBSNetEvent
{
	EBSNetEvent Type = EBSNetEvent::None;
	TArray<FBSNetValue> Fields;

	FBSNetEvent() = default;
	explicit FBSNetEvent(EBSNetEvent InType) : Type(InType) {}
	FBSNetEvent& Int(int32 V) { Fields.Add(FBSNetValue::Int(V)); return *this; }
	FBSNetEvent& Num(double V) { Fields.Add(FBSNetValue::Num(V)); return *this; }
	FBSNetEvent& Flag(bool V) { Fields.Add(FBSNetValue::Flag(V)); return *this; }
	FBSNetEvent& Vec(const FVector& V) { Fields.Add(FBSNetValue::Vec(V)); return *this; }
	FBSNetEvent& Text(const FString& V) { Fields.Add(FBSNetValue::Text(V)); return *this; }
	FBSNetEvent& Color(const FLinearColor& V) { Fields.Add(FBSNetValue::Color(V)); return *this; }
	FBSNetEvent& Data(const TArray<uint8>& V) { Fields.Add(FBSNetValue::Data(V)); return *this; }

	/** Champ I lu selon son type attendu ; zéro s'il manque (un événement décodé a toujours tous ses champs). */
	int32 IntAt(int32 I) const { return Fields.IsValidIndex(I) ? Fields[I].I : 0; }
	float NumAt(int32 I) const { return Fields.IsValidIndex(I) ? Fields[I].F : 0.f; }
	bool FlagAt(int32 I) const { return IntAt(I) != 0; }
	FVector VecAt(int32 I) const { return Fields.IsValidIndex(I) ? Fields[I].V : FVector::ZeroVector; }
	FString TextAt(int32 I) const { return Fields.IsValidIndex(I) ? Fields[I].T : FString(); }
	FLinearColor ColorAt(int32 I) const { return Fields.IsValidIndex(I) ? Fields[I].C : FLinearColor(0.f, 0.f, 0.f, 0.f); }
};

/** État de la partie tel qu'il voyage (EBSNetEvent::Status) : ces onze valeurs, après le tick, puis Special. */
struct BESTSLAYER_API FBSNetStatus
{
	/** EBSMatchPhase. */
	int32 Phase = 0;
	int32 Wave = 0;
	int32 FinalWave = 0;
	int32 Kills = 0;
	int32 Streak = 0;
	/** Secondes avant la suite, arrondies au-dessus ; 0 sans compte à rebours. */
	int32 Countdown = 0;
	bool bFinalBoss = false;
	/** Pause qui mène à un boss : le décompte l'annonce. */
	bool bBossNext = false;
	int32 Alive = 0;
	/** Secondes avant la fin de la vague, arrondies au-dessus ; −1 : elle ne finit pas à l'horloge. */
	int32 WaveLeft = -1;
	/** Trajet du convoi escorté, en % ; −1 : aucun. */
	int32 Escort = -1;
	/** Quelqu'un est assez près : le convoi avance. */
	bool bEscorted = false;
	/** Nom de la vague spéciale en cours ; vide sinon. Voyage à part des valeurs. */
	FString Special;

	/** Horloge de la partie (s) : l'invité compte seul et s'y recale. */
	int32 Clock = 0;

	static constexpr int32 ValueCount = 11;
	/** Valeurs à donner à FBSNetReplicator::SetStatus. */
	TArray<int32> Values() const;
	/** Faux si l'événement n'est pas un état de partie complet. */
	static bool FromEvent(const FBSNetEvent& Event, FBSNetStatus& Out);
};

/** Coup montré par les invités (12 octets sur le réseau). */
struct BESTSLAYER_API FBSNetHit
{
	/** Empowered partage le bit de Soft : l'un sur un ennemi, l'autre sur un héros. Heavy voyage avec le type ; sur un héros
	 *  touché par l'hôte (Attacker 0), le même bit dit Plain : aucun étourdissement ne suivra dans l'accusé. */
	enum : int32 { Crit = 1, Area = 2, Soft = 4, Empowered = 4, HeroTeam = 8, TargetHero = 16, Heavy = 32, Plain = 32 };
	static constexpr int32 Bytes = 12;

	/** Référence de la cible : id > 0, ou −emplacement d'un héros. */
	int32 Target = 0;
	int32 Amount = 0;
	/** Indice dans BSNetEvents::DamageTypes. */
	int32 DamageType = 0;
	/** Geste, indice dans BSNetEvents::HitTags. */
	int32 Tag = 0;
	/** Drapeaux Crit, Area, Soft ou Empowered, HeroTeam, Heavy (geste lourd de feedback.json : le nom exact ne voyage pas). */
	int32 Flags = 0;
	/** Emplacement du héros qui frappe (0 : ennemi ou piège) : chacun ne voit que ses propres chiffres. */
	int32 Attacker = 0;
	FVector Origin = FVector::ZeroVector;
};

/** Lot fiable d'un instantané : les événements puis les coups du même tick. */
struct BESTSLAYER_API FBSNetBatch
{
	uint32 Tick = 0;
	/** Vrai : image complète du monde (reprise), à appliquer sans sons ni effets d'apparition. */
	bool bImage = false;
	TArray<FBSNetEvent> Events;
	TArray<FBSNetHit> Hits;
};

/**
 * Format et validation des événements (portage d'event_batch.gd). Chaque genre a un schéma : une lettre par champ.
 *   n identifiant u16, k petit entier u8, i entier 32 bits, f réel, b booléen, v vecteur, t texte (64 au plus),
 *   c couleur, x octets, p paramètre libre, P liste de paramètres libres (12 au plus), ( ) groupe répété (8 au plus).
 * Rien de ce qui arrive du réseau n'est un chemin d'asset : seulement des indices ou des noms de listes blanches.
 */
/**
 * À qui s'adresse une annonce « announced », sa taille et son son : quatrième texte de l'événement.
 * « big » : tout le monde, en grand ; « small:3:item_gain » : le joueur 3 seulement, en petit, avec ce son ; « |4 » à la fin : son rang.
 */
struct BESTSLAYER_API FBSNetWhisper
{
	/** 0 : toute l'équipe. */
	int32 Slot = 0;
	bool bBig = true;
	/** Événement d'audio.json ; vide : aucun. */
	FString Cue;
	/** Rang dans la file d'annonces (EBSAnnounce) ; 1, un événement, ne s'écrit pas. */
	int32 Rank = RankEvent;
	static constexpr int32 RankEvent = 1;
	static constexpr int32 RankMax = 4;
	bool IsFor(int32 MySlot) const { return Slot == 0 || Slot == MySlot; }
	FString ToText() const;
	/** Texte inconnu : une grande annonce pour tous, sans son. */
	static FBSNetWhisper From(const FString& Text);
};

namespace BSNetEvents
{
	/** Une annonce voyage en français avec ses morceaux (BSLangue::Pack) ; chacun la lit dans sa langue. */
	constexpr int32 TextMax = 200;
	/** Champs libres au plus : le plus long est un coup de boss (FBSNetStrike::ToEvent), six valeurs et ses directions. */
	constexpr int32 ParamsMax = 13;
	constexpr int32 GroupMax = 8;
	constexpr int32 BlobMax = 4096;
	/** Taille maximale d'un impact, d'une zone ou d'un accessoire (m). */
	constexpr float SizeMax = 200.f;
	/** Bits « boss final » et « boss à venir », et rang des portes dans les drapeaux de pause. */
	constexpr int32 StatusFinalBoss = 1;
	constexpr int32 StatusBossNext = 2;
	constexpr int32 StatusGatesShift = 8;

	/** Ennemis et boss répliqués, l'indice est le genre (0 : aucun). Ajouter en fin de liste seulement. */
	BESTSLAYER_API const TArray<FString>& EntityKinds();
	/** Premier et dernier indices des boss dans EntityKinds. */
	BESTSLAYER_API bool IsBossKind(int32 Kind);
	BESTSLAYER_API const TArray<FString>& DamageTypes();
	/** Gestes d'un coup de héros, quinze au plus ; le premier (« combo ») sert aussi d'inconnu. */
	BESTSLAYER_API const TArray<FString>& HitTags();
	/** Indice du geste d'après l'étiquette du kit ; les compétences propres à un héros se rangent sous « skill » ou « ultimate ». */
	BESTSLAYER_API int32 HitTagOf(const FString& Tag, bool bItem);
	BESTSLAYER_API const TArray<FString>& FxKinds();
	BESTSLAYER_API const TArray<FString>& DecoShapes();
	/** Forme des paramètres d'un genre de Match ou de PvpEvent ; faux si le genre est inconnu. */
	BESTSLAYER_API bool MatchShape(const FString& Kind, FString& Out);
	BESTSLAYER_API bool PvpShape(const FString& Kind, FString& Out);
	BESTSLAYER_API const TCHAR* SchemaOf(EBSNetEvent Type);

	/** Vrai si l'événement a la forme et les bornes attendues. */
	BESTSLAYER_API bool Valid(const FBSNetEvent& Event);
	BESTSLAYER_API void Write(FBSNetWriter& W, const FBSNetEvent& Event);
	/** Lit un événement ; un champ illisible rend tout le message invalide, un champ hors bornes seulement l'événement (bOutValid). */
	BESTSLAYER_API FBSNetEvent Read(FBSNetReader& R, bool& bOutValid);

	BESTSLAYER_API void WriteHit(FBSNetWriter& W, const FBSNetHit& Hit, const FVector& Lo, const FVector& Hi);
	BESTSLAYER_API FBSNetHit ReadHit(FBSNetReader& R, const FVector& Lo, const FVector& Hi);

	BESTSLAYER_API TArray<uint8> EncodeBatch(const FBSNetBatch& Batch, const FVector& Lo, const FVector& Hi);
	/** Faux si le lot est illisible ; OutRejected compte les événements écartés parce que hors bornes. */
	BESTSLAYER_API bool DecodeBatch(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, FBSNetBatch& Out, int32& OutRejected);
}
