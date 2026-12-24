#!/usr/bin/env python3
"""Mini Unreal Header Tool : écrit les .generated.h factices et contrôle ce que le vrai UHT refuserait.

Usage : mini_uht.py <Source/BestSlayer> <dossier de sortie>
Écrit <sortie>/<Fichier>.generated.h (macros GENERATED_BODY par ligne) et <sortie>/uht_check.cpp, où chaque UFUNCTION
est rejouée comme dans le .gen.cpp : un paramètre du nom d'un membre y devient un masquage (C4458 de MSVC).
Les constats sortent en « ERREUR chemin:ligne: message ». Ne remplace pas UHT : voir engine-shim/README.md.
"""
import re
import sys
from collections import Counter
from pathlib import Path

src, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
errors = []
SCALARS = {"bool", "int32", "int64", "uint8", "float", "double", "FString", "FName", "FText"}
NO_BP = {"int8", "int16", "uint16", "uint32", "uint64"}
ENGINE_STRUCTS = {"FVector", "FVector2D", "FVector4", "FRotator", "FQuat", "FTransform", "FColor", "FLinearColor", "FHitResult", "FKey",
	"FTimerHandle", "FGuid", "FIntPoint", "FIntVector", "FBox", "FBox2D", "FRandomStream", "FSlateBrush", "FSlateFontInfo", "FSlateColor", "FMargin",
	"FInputActionValue", "FPostProcessSettings", "FSoftObjectPath", "FRuntimeFloatCurve", "FDateTime", "FTimespan", "FVector2f", "FVector3f",
	"FGeometry", "FKeyEvent", "FPointerEvent", "FFloatRange", "FCollisionProfileName", "FTableRowBase", "FMatrix", "FPlane", "FDamageEvent", "FTickFunction"}


def err(path, line, msg):
	errors.append((str(path.relative_to(src)), line, msg))


def strip(text):
	"""Efface commentaires et chaînes sans bouger les numéros de ligne ni les colonnes."""
	return re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"', lambda m: re.sub(r"[^\n]", " ", m.group(0)) if m.group(0)[0] == "/" else '"' + " " * (len(m.group(0)) - 2) + '"', text, flags=re.S)


def close(text, i, a="(", b=")"):
	"""Indice juste après le délimiteur fermant de celui en position i."""
	depth = 0
	while i < len(text):
		depth += (text[i] == a) - (text[i] == b)
		i += 1
		if depth == 0:
			return i
	return len(text)


def split_args(text):
	parts, depth, cur = [], 0, ""
	for ch in text:
		depth += (ch in "<({[") - (ch in ">)}]")
		if ch == "," and depth == 0:
			parts.append(cur)
			cur = ""
		else:
			cur += ch
	return [p.strip() for p in parts + [cur] if p.strip()]


class Type:
	def __init__(self, kind, name, path, line, spec):
		self.kind, self.name, self.path, self.line, self.spec = kind, name, path, line, spec
		self.super, self.bases, self.props, self.funcs, self.body, self.gen_line = None, [], {}, {}, "", 0


types, headers, extra = {}, {}, {}
raw = {}
for path in sorted(src.rglob("*.h")):
	text = path.read_text(encoding="utf-8-sig")
	raw[path] = text
	clean = strip(text)
	line_of = lambda i, c=clean: c.count("\n", 0, i) + 1
	found = []
	for m in re.finditer(r"^[ \t]*(UCLASS|USTRUCT|UINTERFACE|UENUM)\s*\(", clean, flags=re.M):
		end = close(clean, m.end() - 1)
		spec = clean[m.end():end - 1]
		d = re.match(r"\s*(?:enum\s+(?:class\s+|struct\s+)?|class\s+|struct\s+)(?:[A-Z_]+_API\s+)?(\w+)\s*(?:final\s*)?(?::\s*([^{]*?))?\s*\{", clean[end:], flags=re.S)
		if not d:
			err(path, line_of(m.start()), f"{m.group(1)} sans déclaration reconnue juste après")
			continue
		t = Type(m.group(1), d.group(1), path, line_of(end + d.start(1)), spec)
		t.bases = [re.sub(r"\b(public|protected|private|virtual)\b", "", b).strip() for b in split_args(d.group(2) or "")]
		start = end + d.end() - 1
		t.start, t.body = start, clean[start:close(clean, start, "{", "}")]
		found.append(t)
		if t.name in types:
			err(path, t.line, f"type {t.name} déjà déclaré dans {types[t.name].path.name} (nom unique exigé par UHT)")
		types[t.name] = t
		if t.kind == "UENUM":
			if not t.bases:
				err(path, t.line, f"{t.name} : UENUM sans « : uint8 »")
			continue
		if t.kind == "UINTERFACE":
			i = re.search(r"\bclass\s+(?:[A-Z_]+_API\s+)?(I" + t.name[1:] + r")\b[^;{]*\{", clean)
			if not i:
				err(path, t.line, f"interface I{t.name[1:]} introuvable")
			else:
				it = Type("INTERFACE", i.group(1), path, line_of(i.start(1)), "")
				it.start = i.end() - 1
				it.body = clean[it.start:close(clean, it.start, "{", "}")]
				found.append(it)
				types[it.name] = it
	if not found:
		if ".generated.h" in clean:
			err(path, 1, "inclut un .generated.h sans type réfléchi")
		continue
	if path.name in headers:
		err(path, 1, f"en-tête homonyme de {headers[path.name].relative_to(src)} (UHT refuse deux en-têtes du même nom)")
	headers[path.name] = path
	incs = re.findall(r'^\s*#\s*include\s+["<]([^">]+)', text, flags=re.M)
	want = path.stem + ".generated.h"
	if want not in incs:
		err(path, 1, f'#include "{want}" manque')
	elif incs[-1] != want:
		err(path, 1, f"{want} doit être le dernier #include")
	for t in found:
		if t.kind == "UENUM":
			continue
		g = re.search(r"\bGENERATED_(?:UCLASS_|USTRUCT_|UINTERFACE_|IINTERFACE_)?BODY\s*\(", t.body)
		if not g:
			err(path, t.line, f"{t.name} : GENERATED_BODY() manque")
			continue
		t.gen_line = line_of(t.start + g.start())
		access = "public" if t.kind == "USTRUCT" else "private"
		for m in re.finditer(r"\b(public|protected|private)\s*:(?!:)|\b(UPROPERTY|UFUNCTION)\s*\(", t.body):
			if m.group(1):
				access = m.group(1)
				continue
			end = close(t.body, m.end() - 1)
			spec = t.body[m.end():end - 1]
			rest = re.match(r"\s*(?:UE_DEPRECATED\s*\([^)]*\)\s*)?([^;{]*)", t.body[end:], flags=re.S)
			decl, line = " ".join(rest.group(1).split()), line_of(t.start + m.start())
			if m.group(2) == "UPROPERTY":
				decl = re.sub(r"\s*=.*", "", decl)
				p = re.match(r"(.*?[\s*&>])(\w+)\s*(\[[^]]*\]|:\s*\d+)?$", decl)
				if not p:
					err(path, line, f"{t.name} : UPROPERTY illisible « {decl[:60]} »")
					continue
				ty, name = p.group(1).strip(), p.group(2)
				if name in t.props:
					err(path, line, f"{t.name}::{name} : UPROPERTY en double")
				t.props[name] = (ty, spec, line, access, p.group(3) or "")
			else:
				p = re.match(r"(.*?)\b(\w+)\s*\(", decl)
				if not p:
					err(path, line, f"{t.name} : UFUNCTION illisible « {decl[:60]} »")
					continue
				a = close(decl, p.end() - 1)
				ret = re.sub(r"\b(virtual|static|inline|FORCEINLINE|explicit|[A-Z_]+_API)\b", "", p.group(1)).strip()
				if p.group(2) in t.funcs:
					err(path, line, f"{t.name}::{p.group(2)} : UHT refuse deux UFUNCTION du même nom")
				extra[(t.name, p.group(2))] = ("virtual" in p.group(1), access)
				t.funcs[p.group(2)] = (ret, split_args(decl[p.end():a - 1]), spec, line, "const" in decl[a:])
# Classe exportée (dllexport) : MSVC écrit sa copie même si personne ne s'en sert ; un conteneur de TUniquePtr la rend impossible (C2280)
for path, text in raw.items():
	clean = strip(text)
	for m in re.finditer(r"^[ \t]*(?:class|struct)\s+[A-Z_]+_API\s+(\w+)[^;{(]*\{", clean, flags=re.M):
		body, name = clean[m.end() - 1:close(clean, m.end() - 1, "{", "}")], m.group(1)
		held = re.search(r"\b(TArray|TMap|TSet|vector)\s*<[^;()]*\b(TUniquePtr|unique_ptr)\b", body)
		if held and "GENERATED_BODY" not in body and not re.search(rf"\b{name}\s*\(\s*const\s+{name}\s*&\s*\w*\s*\)\s*=\s*delete", body):
			err(path, clean.count("\n", 0, m.start(1)) + 1, f"{name} : classe exportée qui contient des TUniquePtr en conteneur, copie à interdire (= delete)")

delegates = {}
for path, text in raw.items():
	for m in re.finditer(r"\bDECLARE_DYNAMIC_(?:MULTICAST_)?(?:SPARSE_)?DELEGATE(?:_\w+)?\s*\(([^;]*)\)\s*;", strip(text)):
		args = split_args(m.group(1))
		delegates[args[0]] = (path, text.count("\n", 0, m.start()) + 1, args[1:])


def chain(t):
	while t:
		yield t
		t = types.get(t.bases[0]) if t.bases else None


def check_type(where, ty, blueprint, param=False):
	"""Type accepté par UHT ? Sinon, motif du refus."""
	ty = re.sub(r"\b(const|class|struct|enum|mutable)\b", "", ty).strip().rstrip("&").strip()
	m = re.match(r"(TArray|TSet|TMap|TOptional)\s*<(.*)>$", ty, flags=re.S)
	if m:
		for a in split_args(m.group(2)):
			if re.match(r"(TArray|TSet|TMap)\s*<", a):
				return "conteneurs imbriqués refusés"
			if re.match(r"(FDefaultAllocator|TInlineAllocator|TSizedDefaultAllocator)", a):
				continue
			bad = check_type(where, a, blueprint)
			if bad:
				return bad
		return None
	m = re.match(r"(TObjectPtr|TSubclassOf|TWeakObjectPtr|TSoftObjectPtr|TSoftClassPtr|TLazyObjectPtr|TScriptInterface|TEnumAsByte)\s*<(.*)>$", ty)
	if m:
		if param and m.group(1) == "TObjectPtr":
			return "TObjectPtr interdit en paramètre d'UFUNCTION"
		if m.group(1) == "TEnumAsByte":
			return None
		inner = re.sub(r"\bconst\b", "", m.group(2)).strip()
		return None if inner[:1] in "UAI" and (types.get(inner) or not re.match(r".BS", inner)) else f"{inner} n'est pas un UCLASS connu"
	if ty.endswith("*"):
		inner = ty.rstrip("* ").strip()
		if ty.count("*") > 1:
			return "pointeur de pointeur refusé"
		if inner[:1] in "UA" and (inner in types or not re.match(r".BS", inner)):
			return None
		return f"pointeur vers {inner}, qui n'est pas un UCLASS"
	if ty in SCALARS or ty == "void" or ty in delegates:
		return None
	if ty in NO_BP:
		return f"{ty} n'est pas utilisable par Blueprint" if blueprint else None
	if ty in types:
		t = types[ty]
		if t.kind == "INTERFACE":
			return f"{ty} : utiliser TScriptInterface"
		if blueprint and "BlueprintType" not in t.spec:
			return f"{ty} n'est pas BlueprintType"
		if blueprint and t.kind == "UENUM" and t.bases and t.bases[0] != "uint8":
			return f"{ty} : un enum Blueprint doit être en uint8"
		return None
	if ty in ENGINE_STRUCTS or re.match(r"E(?!BS)\w+(::Type)?$", ty) or re.match(r"FOn(?!BS)\w+$|F\w+Signature$", ty):
		return None
	return f"type {ty} inconnu d'UHT (USTRUCT / UENUM / délégué dynamique attendu)"


# Spécificateurs : une faute de frappe est refusée par UHT
SPECS = {
	"UPROPERTY": "EditAnywhere EditDefaultsOnly EditInstanceOnly VisibleAnywhere VisibleDefaultsOnly VisibleInstanceOnly EditFixedSize BlueprintReadOnly BlueprintReadWrite BlueprintGetter BlueprintSetter Getter Setter BlueprintAssignable BlueprintCallable BlueprintAuthorityOnly Category Config GlobalConfig Transient DuplicateTransient NonPIEDuplicateTransient TextExportTransient SkipSerialization SaveGame Replicated ReplicatedUsing NotReplicated Instanced Export NoClear Interp NonTransactional Localized AssetRegistrySearchable SimpleDisplay AdvancedDisplay Native FieldNotify meta DisplayName Const Ref Experimental",
	"UFUNCTION": "BlueprintCallable BlueprintPure BlueprintImplementableEvent BlueprintNativeEvent BlueprintAuthorityOnly BlueprintCosmetic BlueprintInternalUseOnly BlueprintGetter BlueprintSetter CallInEditor Category Exec Server Client NetMulticast Reliable Unreliable WithValidation ServiceRequest ServiceResponse SealedEvent CustomThunk Variadic FieldNotify meta DisplayName",
	"UCLASS": "Abstract AdvancedClassDisplay AutoCollapseCategories AutoExpandCategories Blueprintable BlueprintType Category ClassGroup CollapseCategories Config ConfigDoNotCheckDefaults Const ConversionRoot CustomConstructor CustomFieldNotify DefaultConfig DefaultToInstanced DependsOn Deprecated DontAutoCollapseCategories DontCollapseCategories EarlyAccessPreview EditInlineNew EditorConfig Experimental GlobalUserConfig HideCategories HideDropdown HideFunctions HideCategories Interface Intrinsic MinimalAPI NeedsDeferredDependencyLoading NoExport NotBlueprintable NotBlueprintType NotEditInlineNew NotPlaceable Optional PerObjectConfig PerPlatformConfig Placeable ProjectUserConfig ShowCategories ShowFunctions SparseClassDataType Transient NonTransient Within meta DisplayName",
	"USTRUCT": "Atomic BlueprintType NotBlueprintType HasDefaults HasNoOpConstructor Immutable IsAlwaysAccessible IsCoreType NoExport meta DisplayName",
	"UENUM": "BlueprintType NotBlueprintType Flags meta DisplayName",
	"UINTERFACE": "Blueprintable NotBlueprintable BlueprintType MinimalAPI ConversionRoot DependsOn meta DisplayName",
}
SPECS = {k: {w.lower() for w in v.split()} for k, v in SPECS.items()}


def specs(kind, spec, path, line, who):
	"""Noms des spécificateurs, contrôlés contre la liste d'UHT."""
	got = {re.match(r"\w*", p).group(0).lower() for p in split_args(spec)} - {""}
	for w in sorted(got - SPECS[kind]):
		err(path, line, f"{who} : spécificateur {kind} inconnu « {w} »")
	return got


check_cpp = ["// Écrit par mini_uht.py : rejoue les signatures comme le .gen.cpp d'UHT."]
for t in types.values():
	if t.kind in SPECS:
		specs(t.kind, t.spec, t.path, t.line, t.name)
	if t.kind == "UENUM":
		continue
	if t.kind in ("UCLASS", "UINTERFACE") and t.name[0] not in "UA" or t.kind == "USTRUCT" and t.name[0] != "F":
		err(t.path, t.line, f"{t.name} : préfixe U, A ou F attendu")
	if t.kind == "UCLASS" and not t.bases:
		err(t.path, t.line, f"{t.name} : UCLASS sans classe de base")
	supers = list(chain(t))[1:]
	for name, (ty, spec, line, access, suffix) in t.props.items():
		bp = bool(re.search(r"\bBlueprint(ReadOnly|ReadWrite|Assignable|Callable)\b", spec))
		got = specs("UPROPERTY", spec, t.path, line, f"{t.name}::{name}")
		if {"blueprintreadonly", "blueprintreadwrite"} <= got:
			err(t.path, line, f"{t.name}::{name} : BlueprintReadOnly et BlueprintReadWrite ensemble")
		if len(got & {"editanywhere", "editdefaultsonly", "editinstanceonly", "visibleanywhere", "visibledefaultsonly", "visibleinstanceonly"}) > 1:
			err(t.path, line, f"{t.name}::{name} : deux spécificateurs Edit/Visible")
		rep = re.search(r"\bReplicatedUsing\s*=\s*(\w+)", spec, flags=re.I)
		if rep and not any(rep.group(1) in c.funcs for c in chain(t)):
			err(t.path, line, f"{t.name}::{name} : ReplicatedUsing vers {rep.group(1)}, qui n'est pas une UFUNCTION")
		if re.match(r"const\b(?!.*\*)", ty):
			err(t.path, line, f"{t.name}::{name} : UPROPERTY const refusée")
		if suffix.startswith("["):
			if bp:
				err(t.path, line, f"{t.name}::{name} : tableau C exposé à Blueprint")
		bad = check_type(t, ty, bp and "Assignable" not in spec)
		if bad:
			err(t.path, line, f"{t.name}::{name} : {bad}")
		if re.search(r"\bBlueprint(ReadOnly|ReadWrite)\b", spec) and access == "private" and "AllowPrivateAccess" not in spec:
			err(t.path, line, f"{t.name}::{name} : BlueprintReadOnly/ReadWrite sur un membre privé (AllowPrivateAccess)")
		if "BlueprintAssignable" in spec and ty not in delegates and re.match(r"F\w*BS", ty):
			err(t.path, line, f"{t.name}::{name} : BlueprintAssignable veut un délégué dynamique multicast")
		for s in supers:
			if name in s.props:
				err(t.path, line, f"{t.name}::{name} : UPROPERTY déjà déclarée dans {s.name}")
	for name, (ret, params, spec, line, const) in t.funcs.items():
		bp = bool(re.search(r"\bBlueprint(Callable|Pure|ImplementableEvent|NativeEvent)\b", spec))
		got = specs("UFUNCTION", spec, t.path, line, f"{t.name}::{name}")
		if t.kind == "USTRUCT":
			err(t.path, line, f"{t.name}::{name} : UFUNCTION interdite dans un USTRUCT")
		if got & {"server", "client", "netmulticast"} and not got & {"reliable", "unreliable"}:
			err(t.path, line, f"{t.name}::{name} : RPC sans Reliable ni Unreliable")
		if any(re.match(r"(const\s+)?T(Array|Map|Set)\b.*=", p) for p in params):
			err(t.path, line, f"{t.name}::{name} : valeur par défaut de conteneur refusée")
		if got & {"blueprintimplementableevent", "blueprintnativeevent"} and extra[(t.name, name)][0] and t.kind != "INTERFACE":
			err(t.path, line, f"{t.name}::{name} : un événement Blueprint ne peut pas être virtual")
		if got & {"blueprintimplementableevent", "blueprintnativeevent"} and extra[(t.name, name)][1] == "private":
			err(t.path, line, f"{t.name}::{name} : un événement Blueprint ne peut pas être privé")
		if ret and check_type(t, ret, bp):
			err(t.path, line, f"{t.name}::{name} : retour, {check_type(t, ret, bp)}")
		if "BlueprintPure" in spec and ret == "void" and not any("&" in p and "const" not in p for p in params):
			err(t.path, line, f"{t.name}::{name} : BlueprintPure sans valeur de retour")
		names = []
		for p in params:
			p0 = re.sub(r"\bUPARAM\s*\([^)]*\)", "", re.sub(r"=.*", "", p, flags=re.S)).strip()
			m = re.match(r"(.*?[\s*&>])(\w+)$", p0, flags=re.S)
			if not m or m.group(2) in ("int32", "float", "bool"):
				err(t.path, line, f"{t.name}::{name} : paramètre sans nom « {p0} »")
				continue
			bad = check_type(t, m.group(1).strip(), bp, True)
			if bad:
				err(t.path, line, f"{t.name}::{name}({m.group(2)}) : {bad}")
			names.append((m.group(2), p0))
			for s in chain(t):
				if m.group(2) in s.props:
					err(t.path, line, f"{t.name}::{name} : le paramètre {m.group(2)} porte le nom de la propriété {s.name}::{m.group(2)} (C4458 / UHT)")
			if m.group(2) in t.funcs:
				err(t.path, line, f"{t.name}::{name} : le paramètre {m.group(2)} porte le nom d'une UFUNCTION")
		for s in supers:
			if name in s.funcs:
				err(t.path, line, f"{t.name}::{name} : redéclare l'UFUNCTION de {s.name} (override sans UFUNCTION())")
		t.funcs[name] += (names,)
for name, (path, line, args) in delegates.items():
	if name[:1] != "F":
		err(path, line, f"{name} : un délégué dynamique commence par F")
	for ty in args[0::2]:
		bad = check_type(None, ty, True)
		if bad:
			err(path, line, f"{name} : {bad}")

# Définitions et liaisons dans les .cpp
funcs_by_name = {}
for t in types.values():
	for f, d in t.funcs.items():
		funcs_by_name.setdefault(f, []).append((t, d))
for path in sorted(list(src.rglob("*.cpp")) + list(src.rglob("*.h"))):
	text = strip(path.read_text(encoding="utf-8-sig"))
	line_of = lambda i: text.count("\n", 0, i) + 1
	for m in re.finditer(r"\b(?:Add|AddUnique|Remove|Bind)Dynamic\s*\(", text):
		args = split_args(text[m.end():close(text, m.end() - 1) - 1])
		f = re.match(r"&\s*(\w+)::(\w+)", args[1]) if len(args) == 2 else None
		if not f:
			if not text[:m.start()].rstrip().endswith("define"):
				err(path, line_of(m.start()), "liaison dynamique : &Classe::Fonction attendu")
			continue
		cls = f.group(1)
		pool = [t for t, _ in funcs_by_name.get(f.group(2), [])]
		if cls in types and not any(s in pool for s in chain(types[cls])) or cls not in types and not pool:
			err(path, line_of(m.start()), f"{cls}::{f.group(2)} est liée en dynamique mais n'est pas une UFUNCTION (échec à l'exécution)")
	if path.suffix == ".cpp":
		for m in re.finditer(r"^[\w:<>*& \t]*?\b(\w+)::(\w+)\s*\(", text, flags=re.M):
			t = types.get(m.group(1))
			if t and m.group(2) in t.funcs and not text[m.start():m.end()].startswith((" ", "\t")):
				if "BlueprintImplementableEvent" in t.funcs[m.group(2)][2]:
					err(path, line_of(m.start()), f"{t.name}::{m.group(2)} : corps écrit pour un BlueprintImplementableEvent (défini par UHT)")
				if "BlueprintNativeEvent" in t.funcs[m.group(2)][2]:
					err(path, line_of(m.start()), f"{t.name}::{m.group(2)} : écrire {m.group(2)}_Implementation (BlueprintNativeEvent)")

# Masquages dans les fonctions statiques : MSVC les refuse (C4458), clang et g++ n'en disent rien.
members, statics, bases_of, declared = {}, {}, {}, []
for path in list(raw) + sorted(src.rglob("*.cpp")):
	text = strip(raw.get(path) or path.read_text(encoding="utf-8-sig"))
	for m in re.finditer(r"\b(?:class|struct)\s+(?:[A-Z_]+_API\s+)?(\w+)\s*(?:final\s*)?(?::\s*([^;{(]*))?\{", text):
		body = text[m.end():close(text, m.end() - 1, "{", "}") - 1]
		bases_of[m.group(1)] = [re.sub(r"\b(public|protected|private|virtual)\b", "", b).strip() for b in split_args(m.group(2) or "")]
		# Niveau 1 seulement : on vide les corps et les parenthèses, puis on lit instruction par instruction
		flat, depth = "", 0
		for ch in body:
			if ch == "}":
				depth -= 1
				if depth == 0:
					head = flat.rstrip("{ \t\n")
					ch = ";" if not re.search(r"=\s*[^;]*$|\w$", head) or head.endswith((")", "const", "override", "final", "noexcept")) else " "
			if depth == 0:
				flat += ch
			if ch == "{":
				depth += 1
		for st in re.split(r";|\b(?:public|protected|private)\s*:(?!:)", flat):
			st = " ".join(re.sub(r"\b(UPROPERTY|UFUNCTION|GENERATED_BODY)\s*\((?:[^()]|\([^()]*\))*\)", "", st).split())
			g = re.match(r"(?!using|typedef|friend|template|class|enum|struct|return|DECLARE|UE_)[^=({]*?(~?\w+|\boperator\W+)\s*\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\s*(const|noexcept|override|final|\s)*$", st)
			if g and path.suffix == ".h" and not st.startswith("SLATE") and "FORCEINLINE" not in st:
				declared.append((path, m.group(1), g.group(1).strip()))
			f = re.match(r"static\b(?!\s+constexpr\s+\w+\s+\w+\s*=)[^=(]*?\b(\w+)\s*\(", st)
			if f:
				statics.setdefault(m.group(1), set()).add(f.group(1))
			elif "(" not in st.split("=")[0] and not re.match(r"(using|typedef|friend|enum|class|struct|template)\b", st):
				for d in split_args(st):
					d = re.sub(r"\s*(\{.*|=.*|\[.*|:\s*\d+.*)", "", d)
					n = re.search(r"(\w+)$", d)
					if n:
						members.setdefault(m.group(1), set()).add(n.group(1))


def all_members(cls, depth=0):
	got = set(members.get(cls, ()))
	for b in bases_of.get(cls, []) if depth < 8 else []:
		got |= all_members(b, depth + 1)
	return got


for path in sorted(list(src.rglob("*.cpp"))):
	text = strip(path.read_text(encoding="utf-8-sig"))
	for m in re.finditer(r"^[^\s#/][^;{}()=]*?\b(\w+)::(\w+)\s*\(", text, flags=re.M):
		if m.group(2) not in statics.get(m.group(1), ()):
			continue
		end = close(text, m.end() - 1)
		brace = re.match(r"\s*(const|noexcept)?\s*\{", text[end:])
		if not brace:
			continue
		stop = close(text, end + brace.end() - 1, "{", "}")
		zone = text[m.end() - 1:stop]
		for v in re.finditer(r"(\w+|[>&*])\s*[&*]?\s+[&*]?(\w+)\s*(=(?!=)|;|\{|:(?!:)|,|\)|\()", zone):
			if v.group(2) in all_members(m.group(1)) and v.group(1) not in ("return", "else", "case", "goto", "new", "delete", "&", "*"):
				err(path, text.count("\n", 0, m.end() - 1 + v.start(2)) + 1, f"{m.group(1)}::{m.group(2)} (statique) : la variable {v.group(2)} porte le nom d'un membre (C4458)")

# Fonctions déclarées sans corps nulle part (LNK2019), classes restées abstraites, modules absents de Build.cs
sources = {p: strip(raw.get(p) or p.read_text(encoding="utf-8-sig")) for p in list(raw) + sorted(src.rglob("*.cpp"))}
bodies = set()
for text in sources.values():
	bodies |= {(a, re.sub(r"\s+", "", b)) for a, b in re.findall(r"\b(\w+)(?:<[^<>()]*>)?::(~?\w+|operator\s*\W+?)\s*\(", text)}
everything = "\n".join(sources.values())
cited_count = Counter(re.findall(r"\w+", everything))
for path, cls, fn in sorted(set(declared), key=str):
	t = types.get(cls)
	spec = t.funcs.get(fn, ("", (), ""))[2] if t and t.kind != "UENUM" else ""
	want = re.sub(r"\s+", "", fn)
	if "BlueprintImplementableEvent" in spec or want.isupper() or fn in ("GENERATED_BODY", "alignas", "static_assert"):
		continue
	if re.search(r"\b(BlueprintNativeEvent|Server|Client|NetMulticast)\b", spec):
		want += "_Implementation"
	# Jamais citée ailleurs : l'édition de liens ne la cherche pas (sauf UFUNCTION, appelée par le .gen.cpp)
	if not spec and cited_count[fn.lstrip("~")] < 2:
		continue
	if (cls, want) not in bodies:
		at = re.search(r"\b" + re.escape(cls) + r"\b[^;{]*\{[\s\S]*?(" + re.escape(fn) + r")\s*\(", sources[path])
		err(path, sources[path].count("\n", 0, at.start(1)) + 1 if at else 1, f"{cls}::{want} déclarée mais sans corps nulle part (édition de liens)")
for path, text in sources.items():
	for m in re.finditer(r"\bDECLARE_LOG_CATEGORY_EXTERN\s*\(\s*(\w+)", text):
		if not re.search(r"\bDEFINE_LOG_CATEGORY\s*\(\s*" + m.group(1), everything):
			err(path, text.count("\n", 0, m.start()) + 1, f"catégorie {m.group(1)} sans DEFINE_LOG_CATEGORY")
MODULES = {
	"ApplicationCore": r"HAL/PlatformApplicationMisc",
	"UMG": r"Blueprint/|Components/(Widget|Panel|Canvas|Text(?!Render)|Image|Button|Border|Overlay|Vertical|Horizontal|Progress|SizeBox|Slider|Scroll|Named|BackgroundBlur)",
	"AIModule": r"AIController\.h|AITypes\.h|Navigation/PathFollowing|BehaviorTree/|Perception/", "NavigationSystem": r"Navigation(System|Path|Data|InvokerComponent)\.h|NavMesh/|NavModifier",
	"ProceduralMeshComponent": r"ProceduralMeshComponent\.h", "EnhancedInput": r"EnhancedInput|Input(Action|ActionValue|MappingContext|Modifiers|Triggers)\.h",
	"InputCore": r"InputCoreTypes\.h", "Json": r"Dom/Json|Serialization/Json", "JsonUtilities": r"JsonObjectConverter\.h", "Slate": r"Framework/Application/|Widgets/",
	"SlateCore": r"Fonts/|Styling/|Rendering/(DrawElements|RenderingCommon|SlateRenderer)|SlateCore\.h|Textures/Slate", "Niagara": r"Niagara(Component|System|FunctionLibrary)\.h",
	"Sockets": r"Sockets\.h|SocketSubsystem\.h|IPAddress\.h", "AudioMixer": r"AudioMixerBlueprintLibrary\.h|SubmixEffects/", "MoviePlayer": r"MoviePlayer\.h", "GameplayTags": r"GameplayTag", "Landscape": r"Landscape", "CinematicCamera": r"CineCamera", "MediaAssets": r"Media(Player|Source|Texture)\.h",
}
build = next(iter(src.glob("*.Build.cs")), None)
if build:
	have = set(re.findall(r'"(\w+)"', re.sub(r"//[^\n]*", "", build.read_text(encoding="utf-8-sig"))))
	for path in sources:
		text = raw.get(path) or path.read_text(encoding="utf-8-sig")
		for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', text, flags=re.M):
			for mod, pat in MODULES.items():
				if mod not in have and re.match(pat, m.group(1)):
					err(path, text.count("\n", 0, m.start(1)) + 1, f"{m.group(1)} vient du module {mod}, absent de {build.name}")
for t in types.values():
	if t.kind == "UCLASS" and "abstract" not in t.spec.lower().replace(",", " ").split():
		check_cpp += [f'#line {t.line} "{t.path}"', f'static_assert(!std::is_abstract_v<{t.name}>, "{t.name} : méthode virtuelle pure non implémentée");']
for name, path in headers.items():
	fid = "FID_" + re.sub(r"\W", "_", str(path.relative_to(src))) + "_"
	lines = ["#undef CURRENT_FILE_ID", f"#define CURRENT_FILE_ID {fid}"]
	# UHT déclare d'avance les types cités par les UFUNCTION et les délégués dynamiques (pas ceux des UPROPERTY)
	cited = " ".join([" ".join(d[2]) for d in delegates.values() if d[0] == path] + [d[0] + " " + " ".join(d[1]) for t in types.values() if t.path == path for d in t.funcs.values()])
	for n in sorted(set(re.findall(r"\b[UAFE][A-Z]\w+", cited))):
		k = types[n].kind if n in types else "UCLASS" if n[0] in "UA" else ""
		if k:
			lines.append({"UENUM": f"enum class {n} : uint8;", "USTRUCT": f"struct {n};"}.get(k, f"class {n};"))
	for t in types.values():
		if t.path != path or not t.gen_line:
			continue
		body = []
		if t.kind == "USTRUCT":
			body.append("static UScriptStruct* StaticStruct();")
			if t.bases:
				body.append(f"typedef {t.bases[0]} Super;")
		elif t.kind == "INTERFACE":
			body.append(f"public: virtual ~{t.name}() {{}} typedef U{t.name[1:]} UClassType; typedef {t.name} ThisClass; virtual UObject* _getUObject() const;")
		else:
			body.append(f"public: typedef {t.bases[0] if t.bases else 'UObject'} Super; typedef {t.name} ThisClass; static UClass* StaticClass();")
			if t.kind == "UCLASS" and not re.search(r"(?<![~\w:])" + t.name + r"\s*\(", t.body):
				body.append(f"{t.name}(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());")
		for f, d in t.funcs.items():
			ps = ", ".join(p for _, p in d[5])
			if re.search(r"\b(BlueprintNativeEvent|Server|Client|NetMulticast)\b", d[2]):
				body.append(f"virtual {d[0]} {f}_Implementation({ps}){' const' if d[4] else ''}{' {}' if t.kind == 'INTERFACE' and d[0] == 'void' else ''};".replace("{};", "{}"))
			if t.kind == "INTERFACE" and re.search("Event", d[2]):
				body.append(f"static {d[0]} Execute_{f}({'const ' if d[4] else ''}UObject* O{', ' + ps if ps else ''});")
			if d[5]:
				body.append(f"void ShimUFunction_{f}({ps}) const;")
				check_cpp += [f'#line {d[3]} "{path}"', f"void {t.name}::ShimUFunction_{f}({ps}) const {{ {' '.join(f'(void){n};' for n, _ in d[5])} }}"]
		if t.kind != "USTRUCT":
			body.append("private:")
		lines.append(f"#define {fid}{t.gen_line}_GENERATED_BODY " + " ".join(body))
	(out / (path.stem + ".generated.h")).write_text("\n".join(lines) + "\n", encoding="utf-8")
	check_cpp.insert(1, f'#include "{path}"')
(out / "uht_check.cpp").write_text("\n".join(check_cpp) + "\n", encoding="utf-8")
for p, line, msg in sorted(set(errors)):
	print(f"ERREUR {p}:{line}: {msg}")
