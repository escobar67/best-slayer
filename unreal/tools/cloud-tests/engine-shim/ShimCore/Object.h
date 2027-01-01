// Faux en-tête Unreal (vérification au cloud) : voir README.md
#pragma once
#include "ShimCore/Math.h"
#include "ShimCore/Delegates.h"
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UINTERFACE(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define UPARAM(...)
#define UMETA(...)
#define UDELEGATE(...)
#define SHIM_CAT_(A, B, C) A##B##C
#define SHIM_CAT(A, B, C) SHIM_CAT_(A, B, C)
// Le vrai GENERATED_BODY : une macro par fichier et par ligne, écrite par mini_uht.py dans <Fichier>.generated.h
#define GENERATED_BODY(...) SHIM_CAT(CURRENT_FILE_ID, __LINE__, _GENERATED_BODY)
#define GENERATED_UCLASS_BODY(...) GENERATED_BODY()
#define GENERATED_USTRUCT_BODY(...) GENERATED_BODY()
class UObject; class UClass; class UPackage; class UWorld; class UScriptStruct; class UEnum; class FObjectInitializer; class FReferenceCollector;
enum EObjectFlags { RF_NoFlags = 0, RF_Public = 1, RF_Standalone = 2, RF_Transactional = 8, RF_Transient = 0x40 }; inline EObjectFlags operator|(EObjectFlags A, EObjectFlags B) { return (EObjectFlags)((int)A | (int)B); } inline EObjectFlags& operator|=(EObjectFlags& A, EObjectFlags B) { return A = A | B; } inline EObjectFlags operator&(EObjectFlags A, EObjectFlags B) { return (EObjectFlags)((int)A & (int)B); }
enum ELoadFlags { LOAD_None = 0, LOAD_NoWarn = 2, LOAD_Quiet = 0x2000 };
class UObjectBase { public: uint32 GetUniqueID() const; UClass* GetClass() const; UObject* GetOuter() const; FName GetFName() const; private: EObjectFlags ObjectFlags; int32 InternalIndex; UClass* ClassPrivate; FName NamePrivate; UObject* OuterPrivate; };
// UObject/Stack.h : FFrame est global dans Unreal, un type local du même nom devient ambigu (vu sur PC le 22/12)
struct FOutputDevice; struct FFrame { class UObject* Object; unsigned char* Locals; };
class UObject : public UObjectBase
{
public: bool MarkPackageDirty() const;
	UObject(); explicit UObject(const FObjectInitializer&); virtual ~UObject(); static UClass* StaticClass();
	FString GetName() const; FString GetPathName(const UObject* = nullptr) const; FString GetFullName() const; virtual UWorld* GetWorld() const; bool IsA(const UClass*) const; template <typename T> bool IsA() const { static_assert(sizeof(T) > 0); return false; } template <typename T> T* GetTypedOuter() const; UPackage* GetPackage() const; UPackage* GetOutermost() const;
	void AddToRoot(); void RemoveFromRoot(); bool IsRooted() const; void MarkAsGarbage(); bool HasAnyFlags(EObjectFlags) const; void SetFlags(EObjectFlags); bool IsTemplate(EObjectFlags = RF_NoFlags) const; virtual void PostInitProperties(); virtual void PostLoad(); virtual void BeginDestroy(); virtual void Serialize(class FArchive&); virtual bool IsSupportedForNetworking() const; virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>&) const; void Rename(const TCHAR* = nullptr, UObject* = nullptr, uint32 = 0); void SaveConfig(uint64 = 0x4000, const TCHAR* = nullptr); void LoadConfig(UClass* = nullptr, const TCHAR* = nullptr, uint32 = 0, class FProperty* = nullptr);
	template <typename T> T* CreateDefaultSubobject(FName, bool = false) { static_assert(sizeof(T) > 0, "CreateDefaultSubobject : inclure l'en-tête du composant"); static_assert(std::is_base_of_v<UObject, T>); return nullptr; }
	template <typename T> T* CreateOptionalDefaultSubobject(FName, bool = false);
	bool ImplementsInterfaceShim() const;
	void ProcessEvent(class UFunction*, void*); class UFunction* FindFunction(FName) const;
};
class UField : public UObject { public: static UClass* StaticClass(); }; class UStruct : public UField { public: bool IsChildOf(const UStruct*) const; template <typename T> bool IsChildOf() const; class UFunction* FindFunctionByNameShim(FName) const; static UClass* StaticClass(); }; class UScriptStruct : public UStruct {}; class UEnum : public UField { public: FString GetNameStringByValue(int64) const; int32 NumEnums() const; FText GetDisplayNameTextByValue(int64) const; };
class UClass : public UStruct { public: bool ImplementsInterface(const UClass*) const; UObject* GetDefaultObject(bool = true) const; template <typename T> T* GetDefaultObject() const; UClass* GetSuperClass() const; class UFunction* FindFunctionByName(FName) const; bool HasAnyClassFlags(uint32) const; static UClass* StaticClass(); };
class UPackage : public UObject { public: static UClass* StaticClass(); bool IsFullyLoaded() const; }; class UInterface : public UObject { public: static UClass* StaticClass(); }; class UFunction : public UStruct {};
class FObjectInitializer { public: static const FObjectInitializer& Get(); template <typename T> const FObjectInitializer& SetDefaultSubobjectClass(FName) const; const FObjectInitializer& DoNotCreateDefaultSubobject(FName) const; };
template <typename T> concept CShimUObject = std::is_base_of_v<UObject, T>;
template <typename T> class TObjectPtr
{
public:
	using ElementType = T;
	TObjectPtr() = default; TObjectPtr(std::nullptr_t) {} TObjectPtr(const TObjectPtr&) = default; TObjectPtr(T* P) : Ptr(P) {} TObjectPtr& operator=(const TObjectPtr&) = default; TObjectPtr& operator=(T* P) { Ptr = P; return *this; } TObjectPtr& operator=(std::nullptr_t) { return *this; } template <typename U> requires (!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>) TObjectPtr& operator=(const TObjectPtr<U>&);
	template <typename U> requires (!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>) TObjectPtr(const TObjectPtr<U>&); template <typename U> requires (!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>) TObjectPtr(U*);
	T* Get() const { return Ptr; } operator T*() const { return Ptr; } T* operator->() const { return Ptr; } T& operator*() const { return *Ptr; } explicit operator bool() const { return Ptr != nullptr; }
	template <typename U> requires (!std::is_same_v<U, T> && std::is_convertible_v<T*, U*>) operator U*() const { return Ptr; }
	bool operator==(std::nullptr_t) const { return Ptr == nullptr; } template <typename U> bool operator==(const TObjectPtr<U>& O) const { return Ptr == O.Get(); } template <typename U> bool operator==(U* O) const { return Ptr == O; }
private: T* Ptr = nullptr;
};
template <typename T> uint32 GetTypeHash(const TObjectPtr<T>&); template <typename T> T* ToRawPtr(const TObjectPtr<T>&); template <typename T> T* ToRawPtr(T*);
template <typename T> class TWeakObjectPtr
{
public:
	TWeakObjectPtr(); TWeakObjectPtr(std::nullptr_t); TWeakObjectPtr(const TWeakObjectPtr&); template <typename U> requires std::is_convertible_v<U*, T*> TWeakObjectPtr(U*); template <typename U> requires std::is_convertible_v<U*, T*> TWeakObjectPtr(const TObjectPtr<U>&); template <typename U> requires (!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>) TWeakObjectPtr(const TWeakObjectPtr<U>&); TWeakObjectPtr& operator=(const TWeakObjectPtr&); template <typename U> requires std::is_convertible_v<U*, T*> TWeakObjectPtr& operator=(U*); TWeakObjectPtr& operator=(std::nullptr_t);
	T* Get() const; T* Get(bool) const; bool IsValid(bool = false) const; bool IsStale() const; bool IsExplicitlyNull() const; void Reset(); T* operator->() const; T& operator*() const; explicit operator bool() const;
	bool operator==(const TWeakObjectPtr&) const; template <typename U> requires (!std::is_same_v<U, T>) bool operator==(const TWeakObjectPtr<U>&) const; bool operator==(const T*) const; bool operator==(std::nullptr_t) const;
};
template <typename T> uint32 GetTypeHash(const TWeakObjectPtr<T>&); template <typename T> TWeakObjectPtr<T> MakeWeakObjectPtr(T*);
template <typename T> class TStrongObjectPtr { public: TStrongObjectPtr(); explicit TStrongObjectPtr(T*); T* Get() const; T* operator->() const; bool IsValid() const; void Reset(T* = nullptr); };
struct FSoftObjectPath { FSoftObjectPath(); FSoftObjectPath(const FString&); FString ToString() const; bool IsValid() const; bool IsNull() const; UObject* TryLoad() const; };
template <typename T> class TSoftObjectPtr { public: TSoftObjectPtr(); TSoftObjectPtr(const T*); explicit TSoftObjectPtr(const FSoftObjectPath&); T* Get() const; T* LoadSynchronous() const; bool IsNull() const; bool IsValid() const; const FSoftObjectPath& ToSoftObjectPath() const; FString ToString() const; };
template <typename T> class TSoftClassPtr { public: TSoftClassPtr(); UClass* Get() const; UClass* LoadSynchronous() const; bool IsNull() const; };
template <typename T> class TSubclassOf { public: TSubclassOf(); TSubclassOf(UClass*); TSubclassOf(std::nullptr_t); template <typename U> requires std::is_base_of_v<T, U> TSubclassOf(const TSubclassOf<U>&); UClass* Get() const; UClass* operator*() const; UClass* operator->() const; operator UClass*() const; T* GetDefaultObject() const; };
template <typename T> uint32 GetTypeHash(const TSubclassOf<T>&);
template <typename T> class TScriptInterface { public: TScriptInterface(); template <typename U> TScriptInterface(U*); T* GetInterface() const; UObject* GetObject() const; T* operator->() const; explicit operator bool() const; void SetObject(UObject*); void SetInterface(void*); };
template <typename T> class TInterfaceShim {};
namespace UEShim { template <typename T, typename F> concept CCastable = requires { sizeof(T); sizeof(F); }; }
template <typename To, typename From> requires (!std::is_const_v<From>) To* Cast(From*) { static_assert(UEShim::CCastable<To, From>, "Cast : inclure les deux en-têtes"); return nullptr; } template <typename To, typename From> const To* Cast(const From*) { static_assert(UEShim::CCastable<To, From>, "Cast : inclure les deux en-têtes"); return nullptr; }
template <typename To, typename From> To* Cast(const TObjectPtr<From>&) { static_assert(UEShim::CCastable<To, From>, "Cast : inclure les deux en-têtes"); return nullptr; } template <typename To, typename From> To* Cast(const TWeakObjectPtr<From>&) = delete; template <typename To, typename From> To* Cast(const TScriptInterface<From>&);
template <typename To, typename From> To* CastChecked(From*); template <typename To, typename From> To* CastChecked(const TObjectPtr<From>&); template <typename To, typename From> To* ExactCast(From*);
FString GetNameSafe(const UObject*); FString GetPathNameSafe(const UObject*); FString GetFullNameSafe(const UObject*); bool IsValid(const UObject*); template <typename T> requires std::is_base_of_v<UObject, T> bool IsValid(const TObjectPtr<T>&); bool IsValidChecked(const UObject*);
template <typename T> requires CShimUObject<T> T* NewObject(UObject* = nullptr); template <typename T> requires CShimUObject<T> T* NewObject(UObject*, FName, EObjectFlags = RF_NoFlags, UObject* = nullptr); template <typename T> requires CShimUObject<T> T* NewObject(UObject*, const UClass*, FName = NAME_None, EObjectFlags = RF_NoFlags, UObject* = nullptr);
template <typename T> requires CShimUObject<T> T* DuplicateObject(const T*, UObject*, FName = NAME_None);
template <typename T> requires CShimUObject<T> T* LoadObject(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = LOAD_None, class UPackageMap* = nullptr); template <typename T> requires CShimUObject<T> T* FindObject(UObject*, const TCHAR*, bool = false); template <typename T> requires CShimUObject<T> UClass* LoadClass(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = LOAD_None, class UPackageMap* = nullptr); UObject* StaticLoadObject(UClass*, UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = LOAD_None);
template <typename T> T* GetMutableDefault(); template <typename T> const T* GetDefault(); template <typename T> T* GetMutableDefault(const UClass*); template <typename T> const T* GetDefault(const UClass*); UPackage* GetTransientPackage(); template <typename T> UEnum* StaticEnum(); FName MakeUniqueObjectName(UObject*, const UClass*, FName = NAME_None); void CollectGarbage(EObjectFlags, bool = true);
#define GET_FUNCTION_NAME_CHECKED(C, F) ((void)sizeof(&C::F), FName(L## #F))
#define GET_MEMBER_NAME_CHECKED(C, M) ((void)sizeof(((C*)0)->M), FName(L## #M))
#define UE_PRIVATE_PROPERTY_SHIM
template <typename T> struct TStructOpsTypeTraitsBase2 { enum { WithCopy = true, WithIdenticalViaEquality = false, WithSerializer = false, WithNetSerializer = false }; }; template <typename T> struct TStructOpsTypeTraits : TStructOpsTypeTraitsBase2<T> {};
class FReferenceCollector { public: template <typename T> void AddReferencedObject(TObjectPtr<T>&, const UObject* = nullptr); template <typename T> void AddReferencedObjects(TArray<TObjectPtr<T>>&); }; class FGCObject { public: virtual ~FGCObject(); virtual void AddReferencedObjects(FReferenceCollector&) = 0; virtual FString GetReferencerName() const = 0; };
struct TStatId {}; class FArchive { public: bool IsSaving() const; bool IsLoading() const; };
#define STATGROUP_Tickables 0
#define RETURN_QUICK_DECLARE_CYCLE_STAT(N, G) return TStatId()
#define DECLARE_CYCLE_STAT(...) 
#define SCOPE_CYCLE_COUNTER(...)
#define TRACE_CPUPROFILER_EVENT_SCOPE(...)
#define DECLARE_STATS_GROUP(...)
#define QUICK_SCOPE_CYCLE_COUNTER(...)
// Noms globaux d'Unreal visibles partout : un type du jeu du même nom, atteint par « using namespace », devient ambigu (C2872)
class FField; class FProperty; class FOutputDevice; class FArchive; struct FFrame; class FScene; class FSceneView; class FMaterial; class FViewport; class FCanvas; struct FSphere; struct FCapsuleShape; struct FPlane; struct FTableRowBase; class FEvent; class FRunnable; class FConfigFile; class FModuleManager; class FSceneInterface;
