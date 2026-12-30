#pragma once
// Tiny hand-written stand-ins for the Unreal types this project uses.
// They only let a normal compiler find typos and type mistakes. They are NOT Unreal and prove nothing about a real build.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
typedef int32_t int32; typedef uint32_t uint32; typedef uint8_t uint8; typedef char16_t TCHAR; typedef char ANSICHAR;
#define TEXT(x) u##x
#define UCLASS(...)
#define UENUM(...)
#define UPROPERTY(...)
#define GENERATED_BODY() public:
#define DROUB_API
#define UE_HALF_PI 1.57079632679
#define UE_PI 3.14159265359
#define UE_TWO_PI 6.28318530718
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define SCENE_QUERY_STAT(x) 0
#define IMPLEMENT_PRIMARY_GAME_MODULE(a, b, c)
struct FConv { std::u16string w; std::string n; operator const TCHAR*() const { return w.c_str(); } operator const char*() const { return n.c_str(); } };
inline const TCHAR* UTF8_TO_TCHAR(const char*) { return u""; }
inline const char* TCHAR_TO_UTF8(const TCHAR*) { return ""; }
template <class T> struct TArray {
  std::vector<T> v; TArray() = default; TArray(std::initializer_list<T> l) : v(l) {}
  int32 Num() const { return (int32)v.size(); } int32 Add(const T& x) { v.push_back(x); return 0; } void Append(std::initializer_list<T>) {} void Reset() { v.clear(); }
  T& operator[](int32 i) { return v[i]; } const T& operator[](int32 i) const { return v[i]; }
  auto begin() { return v.begin(); } auto end() { return v.end(); } auto begin() const { return v.begin(); } auto end() const { return v.end(); }
  template <class F> void Sort(const F& f) { (void)f(v[0], v[0]); }
};
struct FString {
  FString() {} FString(const TCHAR*) {} bool IsEmpty() const { return true; }
  template <int N, class... A> static FString Printf(const TCHAR (&)[N], A...) { static_assert((... && (std::is_arithmetic_v<A> || std::is_same_v<A, const TCHAR*> || std::is_same_v<A, TCHAR*>)), "bad Printf argument"); return {}; }
  static FString FromInt(int32) { return {}; } const TCHAR* operator*() const { return u""; }
  FString& operator+=(const FString&) { return *this; }
  friend FString operator+(const FString&, const FString&) { return {}; } friend FString operator+(const FString&, const TCHAR*) { return {}; } friend FString operator+(const TCHAR*, const FString&) { return {}; }
  friend FString operator/(const FString&, const TCHAR*) { return {}; }
  friend bool operator==(const FString&, const TCHAR*) { return false; }
};
struct FCString { static int32 Strcmp(const TCHAR*, const TCHAR*) { return 0; } };
struct FName { FName(const TCHAR*) {} };
struct FText { static FText FromString(const FString&) { return {}; } };
struct FVector2D { double X = 0, Y = 0; FVector2D() {} FVector2D(double x, double y) : X(x), Y(y) {} };
struct FIntPoint { int32 X = 0, Y = 0; FIntPoint(int32 x, int32 y) : X(x), Y(y) {} };
struct FVector; struct FRotator { double Pitch, Yaw, Roll; FRotator(double p, double y, double r) : Pitch(p), Yaw(y), Roll(r) {} static const FRotator ZeroRotator; FVector Vector() const; };
struct FVector {
  double X = 0, Y = 0, Z = 0; FVector() {} explicit FVector(double f) : X(f), Y(f), Z(f) {} FVector(double x, double y, double z) : X(x), Y(y), Z(z) {}
  static const FVector ZeroVector, UpVector, RightVector, ForwardVector;
  FVector operator+(const FVector& o) const { return o; } FVector operator-(const FVector& o) const { return o; } FVector operator-() const { return *this; } FVector operator*(double) const { return *this; } FVector operator/(double) const { return *this; }
  static FVector CrossProduct(const FVector& a, const FVector&) { return a; } static double DotProduct(const FVector&, const FVector&) { return 0; } static double Dist2D(const FVector&, const FVector&) { return 0; } static double DistSquared(const FVector&, const FVector&) { return 0; }
  static FVector VectorPlaneProject(const FVector& a, const FVector&) { return a; }
  FVector GetSafeNormal() const { return *this; } FVector GetSafeNormal2D() const { return *this; } bool Normalize() { return true; } double Size2D() const { return 0; } FRotator Rotation() const { return {0, 0, 0}; }
};
struct FQuat { FQuat() {} FQuat(const FVector&, double) {} static const FQuat Identity; FQuat operator*(const FQuat& o) const { return o; } FVector RotateVector(const FVector& v) const { return v; } };
inline FVector FRotator::Vector() const { return {}; }
struct FTransform { FTransform(const FQuat&, const FVector&, const FVector&) {} };
struct FColor { FColor() {} FColor(uint8, uint8, uint8) {} };
struct FLinearColor { float R, G, B, A; FLinearColor(float r, float g, float b, float a = 1) : R(r), G(g), B(b), A(a) {} static const FLinearColor White; };
// Like the real FMath: float and double may mix, integers and floats may not.
template <class A, class B> constexpr bool OneKind = std::is_same_v<A, B> || (std::is_floating_point_v<A> && std::is_floating_point_v<B>);
struct FMath {
  template <class A, class B> static auto Max(A a, B b) { static_assert(OneKind<A, B>, "FMath::Max needs one type"); return a > b ? a : b; }
  template <class A> static A Max(double a, double b) { return a > b ? a : b; }
  template <class A, class B> static auto Min(A a, B b) { static_assert(OneKind<A, B>, "FMath::Min needs one type"); return a < b ? a : b; }
  template <class T, class L, class H> static T Clamp(T v, L l, H h) { static_assert(OneKind<T, L> && OneKind<T, H>, "FMath::Clamp needs one type"); return v < l ? l : v > h ? h : v; }
  template <class T, class U> static T Lerp(const T& a, const T&, const U&) { return a; }
  template <class T> static T Abs(T v) { return v < 0 ? -v : v; } template <class T> static T Sign(T v) { return v; } template <class T> static T Square(T v) { return v * v; }
  static double Sin(double v) { return v; } static double Cos(double v) { return v; } static double Asin(double v) { return v; } static double Atan2(double a, double) { return a; }
  static float Fmod(float a, float) { return a; } static double Fmod(double a, double) { return a; } static double RadiansToDegrees(double v) { return v; } static double DegreesToRadians(double v) { return v; }
  static int32 RoundToInt(double) { return 0; } static int32 CeilToInt(double) { return 0; } static float FRandRange(float a, float) { return a; }
  static float FInterpTo(float a, float, float, float) { return a; } static double FInterpTo(double a, double, double, double) { return a; } static FRotator RInterpTo(const FRotator& a, const FRotator&, float, float) { return a; } static FVector VInterpTo(const FVector& a, const FVector&, float, float) { return a; }
};
struct FRandomStream { FRandomStream(int32) {} float FRandRange(float a, float) { return a; } int32 RandRange(int32 a, int32) { return a; } float FRand() { return 0; } };
template <class T> struct TObjectPtr { T* p = nullptr; TObjectPtr() {} TObjectPtr(T* x) : p(x) {} operator T*() const { return p; } T* operator->() const { return p; } T* Get() const { return p; } };
template <class T> struct TWeakObjectPtr { T* p = nullptr; TWeakObjectPtr() {} TWeakObjectPtr(T* x) : p(x) {} T* Get() const { return p; } };
template <class T> using TUniquePtr = std::unique_ptr<T>;
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... a) { return std::make_unique<T>(std::forward<A>(a)...); }
template <class T> using TFunction = std::function<T>;
template <class T> struct TSharedRef { T* p = nullptr; TSharedRef() {} TSharedRef(T* x) : p(x) {} template <class U> requires std::is_base_of_v<T, U> TSharedRef(const TSharedRef<U>& o) : p(o.p) {} T* operator->() const { return p; } };
template <class T> struct TSharedPtr { T* p = nullptr; TSharedPtr() {} template <class U> TSharedPtr(const TSharedRef<U>& o) : p(o.p) {} explicit operator bool() const { return p; } TSharedRef<T> ToSharedRef() const { return {p}; } void Reset() {} };
template <class T> struct TAttribute { TAttribute() {} TAttribute(const T&) {} template <class F> static TAttribute CreateLambda(F f) { T t = f(); (void)t; return {}; } };
struct UObject { void* Outer; };
template <class T> T* NewObject(UObject*) { return new T; }
template <class T, class U> T* Cast(U* u) { return dynamic_cast<T*>(u); }
enum ELoad { LOAD_NoWarn = 1, LOAD_Quiet = 2 };
template <class T> T* LoadObject(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = 0) { return nullptr; }
struct ConstructorHelpers { template <class T> struct FObjectFinder { T* Object = nullptr; FObjectFinder(const TCHAR*) {} }; };
struct UMaterialInterface : UObject {}; struct UStaticMesh : UObject {};
struct UMaterialInstanceDynamic : UMaterialInterface { static UMaterialInstanceDynamic* Create(UMaterialInterface*, UObject*) { return nullptr; } void SetVectorParameterValue(FName, FLinearColor) {} void SetScalarParameterValue(FName, float) {} };
enum ECollisionChannel { ECC_WorldStatic, ECC_Vehicle, ECC_Pawn, ECC_Camera }; enum ECollisionResponse { ECR_Ignore, ECR_Block };
namespace ECollisionEnabled { enum Type { NoCollision, QueryOnly }; } namespace EComponentMobility { enum Type { Movable }; }
enum class ETeleportType : uint8 { None, TeleportPhysics }; enum class ELightUnits : uint8 { Candelas }; enum class EAutoPossessAI : uint8 { Disabled };
struct AActor; struct UPrimitiveComponent;
struct FHitResult { float Time; FVector ImpactPoint, ImpactNormal, Normal; bool bBlockingHit, bStartPenetrating; float PenetrationDepth; UPrimitiveComponent* GetComponent() const { return nullptr; } AActor* GetActor() const { return nullptr; } };
struct USceneComponent : UObject {
  TArray<FName> ComponentTags; void SetupAttachment(USceneComponent*) {} void SetRelativeLocation(const FVector&) {} void SetRelativeRotation(const FRotator&) {} void SetRelativeRotation(const FQuat&) {} void SetRelativeScale3D(const FVector&) {} void SetRelativeLocationAndRotation(const FVector&, const FQuat&) {} void SetRelativeLocationAndRotation(const FVector&, const FRotator&) {}
  void SetWorldLocation(const FVector&) {} void SetWorldRotation(const FRotator&) {} void SetWorldLocationAndRotation(const FVector&, const FQuat&) {} void SetWorldLocationAndRotation(const FVector&, const FRotator&) {} void RegisterComponent() {} void SetMobility(EComponentMobility::Type) {} void SetUsingAbsoluteLocation(bool) {} void SetUsingAbsoluteRotation(bool) {} void SetVisibility(bool, bool = false) {} bool ComponentHasTag(FName) const { return false; } };
struct UPrimitiveComponent : USceneComponent { void SetCollisionEnabled(ECollisionEnabled::Type) {} void SetCollisionObjectType(ECollisionChannel) {} void SetCollisionResponseToAllChannels(ECollisionResponse) {} void SetCollisionResponseToChannel(ECollisionChannel, ECollisionResponse) {} void SetCastShadow(bool) {} void SetMaterial(int32, UMaterialInterface*) {} void SetOwnerNoSee(bool) {} bool bCastHiddenShadow; };
struct UBoxComponent : UPrimitiveComponent { void SetBoxExtent(FVector) {} }; struct UStaticMeshComponent : UPrimitiveComponent { bool SetStaticMesh(UStaticMesh*) { return true; } };
struct UHierarchicalInstancedStaticMeshComponent : UStaticMeshComponent { int32 AddInstance(const FTransform&, bool = false) { return 0; } };
struct FProcMeshTangent {};
struct UProceduralMeshComponent : UPrimitiveComponent { bool bUseComplexAsSimpleCollision; void CreateMeshSection(int32, const TArray<FVector>&, const TArray<int32>&, const TArray<FVector>&, const TArray<FVector2D>&, const TArray<FColor>&, const TArray<FProcMeshTangent>&, bool) {} };
struct UCameraComponent : USceneComponent { float FieldOfView; void SetFieldOfView(float) {} };
struct ULightComponent : USceneComponent { void SetIntensity(float) {} void SetLightColor(FLinearColor) {} void SetCastShadows(bool) {} void SetVolumetricScatteringIntensity(float) {} };
struct UPointLightComponent : ULightComponent { void SetIntensityUnits(ELightUnits) {} void SetAttenuationRadius(float) {} }; struct USpotLightComponent : UPointLightComponent { void SetInnerConeAngle(float) {} void SetOuterConeAngle(float) {} };
struct UDirectionalLightComponent : ULightComponent { bool bAtmosphereSunLight; int32 AtmosphereSunLightIndex; }; struct USkyLightComponent : ULightComponent { bool bRealTimeCapture; }; struct USkyAtmosphereComponent : USceneComponent {};
struct UExponentialHeightFogComponent : USceneComponent { void SetFogDensity(float) {} void SetFogInscatteringColor(FLinearColor) {} void SetVolumetricFog(bool) {} };
struct FPostProcessSettings { bool bOverride_MotionBlurAmount, bOverride_BloomIntensity, bOverride_AmbientOcclusionIntensity; float MotionBlurAmount, BloomIntensity, AmbientOcclusionIntensity; }; struct UPostProcessComponent : USceneComponent { bool bUnbound; FPostProcessSettings Settings; };
struct USynthComponent : USceneComponent { bool bAllowSpatialization; void Initialize(int32 = -1) {} void Start() {} void SetVolumeMultiplier(float) {} virtual ~USynthComponent() {} protected: int32 NumChannels; virtual bool Init(int32&) { return true; } virtual int32 OnGenerateAudio(float*, int32) { return 0; } };
enum EHorizTextAligment { EHTA_Center }; enum EVerticalTextAligment { EVRTA_TextCenter };
struct UTextRenderComponent : UPrimitiveComponent { void SetHorizontalAlignment(EHorizTextAligment) {} void SetVerticalAlignment(EVerticalTextAligment) {} void SetWorldSize(float) {} void SetTextRenderColor(FColor) {} void SetText(const FText&) {} };
struct FCollisionShape { static FCollisionShape MakeCapsule(float, float) { return {}; } static FCollisionShape MakeSphere(float) { return {}; } };
struct FCollisionObjectQueryParams { FCollisionObjectQueryParams(ECollisionChannel) {} }; struct FCollisionQueryParams { FCollisionQueryParams(int, bool, const AActor*) {} };
enum class ESpawnActorCollisionHandlingMethod : uint8 { AlwaysSpawn }; struct FActorSpawnParameters { ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingOverride; };
struct SWidget { virtual ~SWidget() {} }; struct UGameViewportClient : UObject { void AddViewportWidgetContent(TSharedRef<SWidget>, int32 = 0) {} void RemoveViewportWidgetContent(TSharedRef<SWidget>) {} };
struct APlayerController;
struct UWorld : UObject { template <class T> T* SpawnActor() { return new T; } template <class T> T* SpawnActor(const FVector&, const FRotator&, const FActorSpawnParameters&) { return new T; } bool LineTraceSingleByObjectType(FHitResult&, const FVector&, const FVector&, const FCollisionObjectQueryParams&, const FCollisionQueryParams&) const { return false; } bool OverlapBlockingTestByChannel(const FVector&, const FQuat&, ECollisionChannel, const FCollisionShape&, const FCollisionQueryParams&) const { return false; } bool SweepSingleByChannel(FHitResult&, const FVector&, const FVector&, const FQuat&, ECollisionChannel, const FCollisionShape&, const FCollisionQueryParams&) const { return false; } UGameViewportClient* GetGameViewport() const { return nullptr; } APlayerController* GetFirstPlayerController() const { return nullptr; } };
struct FTick { bool bCanEverTick; }; namespace EEndPlayReason { enum Type { Quit }; }
struct AActor : UObject { FTick PrimaryActorTick; virtual ~AActor() {} template <class T> T* CreateDefaultSubobject(const TCHAR*) { return new T; } bool SetRootComponent(USceneComponent*) { return true; } bool Destroy() { return true; } UWorld* GetWorld() const { return nullptr; } FVector GetActorLocation() const { return {}; } FQuat GetActorQuat() const { return {}; } FRotator GetActorRotation() const { return {0, 0, 0}; } bool SetActorRotation(FRotator) { return true; } FVector GetVelocity() const { return {}; } bool SetActorLocation(const FVector&, bool = false) { return true; } bool SetActorLocationAndRotation(const FVector&, FRotator, bool = false, FHitResult* = nullptr, ETeleportType = ETeleportType::None) { return true; } virtual void BeginPlay() {} virtual void EndPlay(const EEndPlayReason::Type) {} virtual void Tick(float) {} };
struct APawn : AActor { EAutoPossessAI AutoPossessAI; bool bUseControllerRotationYaw; void AddMovementInput(FVector, float = 1.f) {} };
struct UCapsuleComponent : UPrimitiveComponent { void InitCapsuleSize(float, float) {} float GetScaledCapsuleHalfHeight() const { return 0; } };
struct FNavAgentProperties { bool bCanCrouch; }; struct UCharacterMovementComponent : UObject { bool bOrientRotationToMovement; float MaxStepHeight, JumpZVelocity, MaxAcceleration, BrakingDecelerationWalking, MaxWalkSpeed, MaxWalkSpeedCrouched; FNavAgentProperties Nav; FNavAgentProperties& GetNavAgentPropertiesRef() { return Nav; } void SetCrouchedHalfHeight(float) {} bool IsMovingOnGround() const { return true; } void SetComponentTickEnabled(bool) {} };
struct ACharacter : APawn { UCapsuleComponent* GetCapsuleComponent() const { return nullptr; } UCharacterMovementComponent* GetCharacterMovement() const { return nullptr; } void Jump() {} void Crouch(bool = false) {} void UnCrouch(bool = false) {} }; struct UClass; struct AGameModeBase : AActor { UClass* DefaultPawnClass; using Super = AGameModeBase; };
struct FKey {}; struct EKeys { static const FKey PageDown, Delete, Home, End, MiddleMouseButton, MouseScrollUp, MouseScrollDown, V, Z, G, H, LeftAlt, LeftControl, Gamepad_RightX, Gamepad_RightY, Gamepad_LeftY, Gamepad_LeftThumbstick, Gamepad_FaceButton_Top, Gamepad_DPad_Down, Escape, P, M, D, A, W, S, Right, Left, Up, Down, SpaceBar, LeftShift, I, L, B, C, T, F, Q, R, X, E, Gamepad_Special_Right, Gamepad_Special_Left, Gamepad_LeftX, Gamepad_RightTriggerAxis, Gamepad_LeftTriggerAxis, Gamepad_FaceButton_Right, Gamepad_FaceButton_Bottom, Gamepad_FaceButton_Left, Gamepad_DPad_Up, Gamepad_DPad_Right, Gamepad_DPad_Left, Gamepad_RightThumbstick, Gamepad_RightShoulder, Gamepad_LeftShoulder; };
struct FInputModeGameOnly {}; struct FInputModeGameAndUI { FInputModeGameAndUI& SetHideCursorDuringCapture(bool) { return *this; } };
struct APlayerController : AActor { void Possess(APawn*) {} void SetShowMouseCursor(bool) {} template <class T> void SetInputMode(const T&) {} bool WasInputKeyJustPressed(FKey) const { return false; } bool WasInputKeyJustReleased(FKey) const { return false; } void GetInputMouseDelta(float&, float&) const {} bool IsInputKeyDown(FKey) const { return false; } float GetInputAnalogKeyState(FKey) const { return 0; } };
struct FCommandLine { static const TCHAR* Get() { return u""; } }; struct FParse { static bool Value(const TCHAR*, const TCHAR*, FString&) { return false; } };
struct FFileHelper { enum class EEncodingOptions { ForceUTF8WithoutBOM }; static bool SaveStringToFile(const FString&, const TCHAR*, EEncodingOptions) { return true; } static bool LoadFileToString(FString&, const TCHAR*) { return true; } };
struct IFileManager { static IFileManager& Get(); bool Move(const TCHAR*, const TCHAR*) { return true; } uint32 Copy(const TCHAR*, const TCHAR*) { return 0; } }; struct FPaths { static FString ProjectSavedDir() { return {}; } };
namespace EWindowMode { enum Type { Fullscreen, WindowedFullscreen }; }
struct UGameUserSettings : UObject { static FIntPoint GetDesktopResolution() { return {0, 0}; } void SetOverallScalabilityLevel(int32) {} void SetScreenResolution(FIntPoint) {} void SetFullscreenMode(EWindowMode::Type) {} void ApplySettings(bool) {} void SaveSettings() {} };
struct UEngine { UGameUserSettings* GetGameUserSettings() { return nullptr; } }; extern UEngine* GEngine;
struct FConfigCacheIni { bool GetInt(const TCHAR*, const TCHAR*, int32&, const FString&) { return false; } bool GetBool(const TCHAR*, const TCHAR*, bool&, const FString&) { return false; } void SetInt(const TCHAR*, const TCHAR*, int32, const FString&) {} void SetBool(const TCHAR*, const TCHAR*, bool, const FString&) {} void Flush(bool, const FString&) {} }; extern FConfigCacheIni* GConfig; extern FString GGameUserSettingsIni;
enum EConsoleVariableFlags { ECVF_SetByCode }; struct IConsoleVariable { void Set(float, EConsoleVariableFlags) {} }; struct IConsoleManager { static IConsoleManager& Get(); IConsoleVariable* FindConsoleVariable(const TCHAR*) { return nullptr; } };
struct EQuitPreference { enum Type { Quit }; }; struct UKismetSystemLibrary { static void QuitGame(const UObject*, APlayerController*, EQuitPreference::Type, bool) {} };
// Slate
struct FMargin { FMargin(float) {} FMargin(float, float) {} FMargin(float, float, float, float) {} }; struct FSlateColor { FSlateColor(FLinearColor) {} }; struct FSlateBrush {}; struct FSlateFontInfo {}; struct FReply { static FReply Handled() { return {}; } };
struct FCoreStyle { static FCoreStyle& Get(); const FSlateBrush* GetBrush(const char*) const { return nullptr; } static FSlateFontInfo GetDefaultFontStyle(const char*, float) { return {}; } };
struct EVisibility { static const EVisibility Visible, Collapsed, SelfHitTestInvisible; }; enum EHorizontalAlignment { HAlign_Left, HAlign_Center, HAlign_Right }; enum EVerticalAlignment { VAlign_Top, VAlign_Center, VAlign_Bottom }; enum class EWidgetClipping { ClipToBounds };
struct FSlateLayoutTransform { explicit FSlateLayoutTransform(FVector2D) {} }; struct FPaintGeometry {}; struct FGeometry { FVector2D GetLocalSize() const { return {}; } FPaintGeometry ToPaintGeometry() const { return {}; } FPaintGeometry ToPaintGeometry(FVector2D, const FSlateLayoutTransform&) const { return {}; } };
struct FPaintArgs {}; struct FSlateRect {}; struct FSlateWindowElementList {}; struct FWidgetStyle {}; enum class ESlateDrawEffect { None };
struct FSlateDrawElement { static void MakeBox(FSlateWindowElementList&, uint32, const FPaintGeometry&, const FSlateBrush*, ESlateDrawEffect, const FLinearColor&) {} static void MakeLines(FSlateWindowElementList&, uint32, const FPaintGeometry&, const TArray<FVector2D>&, ESlateDrawEffect, const FLinearColor&, bool, float) {} };
struct FArgsBase {};
#define SLATE_BEGIN_ARGS(W) struct FArguments : FArgsBase { using Self = FArguments; FArguments()
#define SLATE_ARGUMENT(T, N) T _##N; Self& N(T v) { _##N = v; return *this; }
#define SLATE_END_ARGS() };
struct SLeafWidget : SWidget { void SetCanTick(bool) {} void SetClipping(EWidgetClipping) {} virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const = 0; virtual FVector2D ComputeDesiredSize(float) const = 0; };
struct FChild { FChild& operator[](const TSharedRef<SWidget>&) { return *this; } }; struct SCompoundWidget : SWidget { FChild ChildSlot; };
template <class W, class S> struct FCommon { using FArg = S;
  S& me() { return static_cast<S&>(*this); } S& operator[](const TSharedRef<SWidget>&) { return me(); } S& HAlign(EHorizontalAlignment) { return me(); } S& VAlign(EVerticalAlignment) { return me(); } S& Padding(FMargin) { return me(); } S& Padding(float, float) { return me(); } S& Padding(float, float, float, float) { return me(); } S& Visibility(TAttribute<EVisibility>) { return me(); } };
struct FSlot : FCommon<void, FSlot> { FSlot& AutoHeight() { return *this; } FSlot& AutoWidth() { return *this; } };
#define PANEL(N) struct N : SWidget { struct FArguments : FCommon<N, FArguments> { FArguments& operator+(const FSlot&) { return *this; } }; static FSlot Slot() { return {}; } FSlot AddSlot() { return {}; } void Construct(const FArguments&) {} };
PANEL(SVerticalBox) PANEL(SHorizontalBox) PANEL(SOverlay) PANEL(SScrollBox)
namespace ETextJustify { enum Type { Center }; }
struct SBox : SWidget { struct FArguments : FCommon<SBox, FArguments> { FArguments& WidthOverride(float) { return *this; } FArguments& HeightOverride(float) { return *this; } }; void Construct(const FArguments&) {} };
struct SBorder : SWidget { struct FArguments : FCommon<SBorder, FArguments> { FArguments& BorderImage(const FSlateBrush*) { return *this; } FArguments& BorderBackgroundColor(FSlateColor) { return *this; } FArguments& BorderBackgroundColor(FLinearColor) { return *this; } }; void Construct(const FArguments&) {} };
struct SButton : SWidget { struct FArguments : FCommon<SButton, FArguments> { FArguments& ButtonColorAndOpacity(FLinearColor) { return *this; } FArguments& ContentPadding(FMargin) { return *this; } template <class F> FArguments& OnClicked_Lambda(F f) { FReply r = f(); (void)r; return *this; } }; void Construct(const FArguments&) {} };
struct STextBlock : SWidget { struct FArguments : FCommon<STextBlock, FArguments> { FArguments& Text(FText) { return *this; } template <class F> FArguments& Text_Lambda(F f) { FText t = f(); (void)t; return *this; } FArguments& Font(FSlateFontInfo) { return *this; } FArguments& Justification(ETextJustify::Type) { return *this; } FArguments& ColorAndOpacity(FLinearColor) { return *this; } FArguments& ShadowOffset(FVector2D) { return *this; } FArguments& ShadowColorAndOpacity(FLinearColor) { return *this; } }; void Construct(const FArguments&) {} };
template <class T, class... X> struct TDecl { std::tuple<X...>* unused = nullptr; std::function<TSharedRef<T>(const typename T::FArguments&)> make; TSharedRef<T> operator<<=(const typename T::FArguments& a) const { return make(a); } };
template <class T, class... X> TDecl<T> MakeDecl(X... x) { TDecl<T> d; d.make = [=](const typename T::FArguments& a) { T* t = new T; t->Construct(a, x...); return TSharedRef<T>(t); }; return d; }
#define SNew(T, ...) MakeDecl<T>(__VA_ARGS__) <<= typename T::FArguments()
enum class EWidgetSpace : uint8 { World };
struct UWidgetComponent : UPrimitiveComponent { void SetWidgetSpace(EWidgetSpace) {} void SetDrawSize(FVector2D) {} void SetTwoSided(bool) {} void SetSlateWidget(const TSharedPtr<SWidget>&) {} };
