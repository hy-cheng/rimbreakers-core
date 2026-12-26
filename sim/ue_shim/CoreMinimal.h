#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

// Basic UE types
using int8 = int8_t;
using int16 = int16_t;
using int32 = int32_t;
using int64 = int64_t;
using uint8 = uint8_t;
using uint16 = uint16_t;
using uint32 = uint32_t;
using uint64 = uint64_t;
using SIZE_T = size_t;
using TCHAR = char;
using ANSICHAR = char;

#ifndef TEXT
#define TEXT(x) x
#endif
#ifndef LINE_TERMINATOR
#define LINE_TERMINATOR "\n"
#endif

#ifndef WITH_EDITOR
#define WITH_EDITOR 0
#endif

#ifndef WITH_DEV_AUTOMATION_TESTS
#define WITH_DEV_AUTOMATION_TESTS 0
#endif

// Empty UE reflection macros
#define USTRUCT(...)
#define UCLASS(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define UENUM(...)
#define UMETA(...)
#define GENERATED_BODY(...)
#define GENERATED_USTRUCT_BODY(...)
#define T3HOOPS_API
#define FORCEINLINE inline
#define UE_DEPRECATED(...)

// Constants
constexpr int32 INDEX_NONE = -1;
constexpr int32 MAX_int32 = 2147483647;
constexpr int32 MIN_int32 = -2147483648;
constexpr uint16 MAX_uint16 = 65535;
constexpr float MAX_flt = 3.402823466e+38F;
constexpr float UE_SMALL_NUMBER = 1.e-8f;
constexpr float UE_KINDA_SMALL_NUMBER = 1.e-4f;
constexpr double UE_DOUBLE_SMALL_NUMBER = 1.e-8;
constexpr double UE_DOUBLE_KINDA_SMALL_NUMBER = 1.e-4;
constexpr float UE_BIG_NUMBER = 3.4e+38f;
constexpr float UE_PI = 3.14159265358979323846f;
constexpr double UE_DOUBLE_PI = 3.14159265358979323846;
#ifndef PI
#define PI 3.14159265358979323846f
#endif
#ifndef HALF_PI
#define HALF_PI 1.57079632679489661923f
#endif
#ifndef UE_HALF_PI
#define UE_HALF_PI 1.57079632679489661923f
#endif
#ifndef SMALL_NUMBER
#define SMALL_NUMBER UE_SMALL_NUMBER
#endif
#ifndef KINDA_SMALL_NUMBER
#define KINDA_SMALL_NUMBER UE_KINDA_SMALL_NUMBER
#endif

template <typename T, size_t N>
constexpr int32 UE_ARRAY_COUNT_IMPL(const T (&)[N]) { return static_cast<int32>(N); }
#define UE_ARRAY_COUNT(arr) UE_ARRAY_COUNT_IMPL(arr)

// Assertions & logging
inline void RimLogPrintf(const char* Level, const char* Fmt, ...) {
    va_list Args;
    va_start(Args, Fmt);
    std::fprintf(stderr, "[%s] ", Level);
    std::vfprintf(stderr, Fmt, Args);
    std::fprintf(stderr, "\n");
    va_end(Args);
}

#define DECLARE_LOG_CATEGORY_EXTERN(Name, DefaultVerbosity, CompileTimeVerbosity)
#define DEFINE_LOG_CATEGORY(Name)
#define UE_LOG(Category, Verbosity, Format, ...) do { (void)0; } while(0)

#define check(expr) do { if (!(expr)) { std::fprintf(stderr, "CHECK FAILED: %s (%s:%d)\n", #expr, __FILE__, __LINE__); std::abort(); } } while(0)
#define checkf(expr, fmt, ...) do { if (!(expr)) { std::fprintf(stderr, "CHECKF FAILED: %s (%s:%d)\n", #expr, __FILE__, __LINE__); std::abort(); } } while(0)
#define ensure(expr) (!!(expr))
#define ensureMsgf(expr, fmt, ...) (!!(expr))
#define verify(expr) check(expr)

namespace FMemory {
inline void* Memcpy(void* Dest, const void* Src, size_t Count) { return std::memcpy(Dest, Src, Count); }
inline void* Memzero(void* Dest, size_t Count) { return std::memset(Dest, 0, Count); }
inline void* Memset(void* Dest, uint8 Char, size_t Count) { return std::memset(Dest, Char, Count); }
}

template <typename T>
struct TNumericLimits {
    static constexpr T Max() { return std::numeric_limits<T>::max(); }
    static constexpr T Lowest() { return std::numeric_limits<T>::lowest(); }
    static constexpr T Min() { return std::numeric_limits<T>::min(); }
};

template <typename T>
inline void Swap(T& A, T& B) { std::swap(A, B); }

template <typename T>
inline std::remove_reference_t<T>&& MoveTemp(T&& Val) { return std::move(Val); }

enum class EAllowShrinking { No, Yes };

template <typename T>
inline uint32 GetTypeHash(const T& Val) {
    if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
        return static_cast<uint32>(Val);
    } else if constexpr (std::is_floating_point_v<T>) {
        uint32 Bits = 0;
        float F = static_cast<float>(Val);
        std::memcpy(&Bits, &F, sizeof(Bits));
        return Bits;
    } else {
        return static_cast<uint32>(std::hash<T>{}(Val));
    }
}

inline uint32 HashCombine(uint32 A, uint32 B) {
    return A ^ (B + 0x9e3779b9u + (A << 6) + (A >> 2));
}
inline uint32 HashCombineFast(uint32 A, uint32 B) { return HashCombine(A, B); }

// Forward declarations
struct FVector2D;
struct FVector;
class FString;
class FName;

namespace ESearchCase {
enum Type { CaseSensitive, IgnoreCase };
}
namespace ESearchDir {
enum Type { FromStart, FromEnd };
}

enum EForceInit { ForceInit, ForceInitToZero };
enum ENoInit { NoInit };
enum EName { NAME_None = 0 };

// ==================== FString ====================
class FString {
public:
    std::string Data;
    FString() = default;
    FString(const char* S) : Data(S ? S : "") {}
    FString(const std::string& S) : Data(S) {}
    FString(std::string&& S) : Data(std::move(S)) {}
    FString(std::string_view S) : Data(S) {}
    FString(int32 Len, const char* S) : Data(S ? S : "", Len > 0 ? static_cast<size_t>(Len) : 0) {}

    const char* operator*() const { return Data.c_str(); }
    bool IsEmpty() const { return Data.empty(); }
    int32 Len() const { return static_cast<int32>(Data.size()); }
    void Reset(int32 NewReserved = 0) { Data.clear(); if (NewReserved > 0) Data.reserve(NewReserved); }
    void Empty(int32 Slack = 0) { Data.clear(); if (Slack > 0) Data.reserve(Slack); }
    void Append(const FString& Other) { Data.append(Other.Data); }
    void Append(const char* S) { if (S) Data.append(S); }
    void AppendChar(char C) { Data.push_back(C); }

    std::string_view ToView() const { return Data; }

    FString ToUpper() const {
        FString Out = *this;
        for (char& C : Out.Data) C = static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
        return Out;
    }
    FString ToLower() const {
        FString Out = *this;
        for (char& C : Out.Data) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
        return Out;
    }
    FString TrimStartAndEnd() const {
        size_t Start = 0;
        while (Start < Data.size() && std::isspace(static_cast<unsigned char>(Data[Start]))) ++Start;
        size_t End = Data.size();
        while (End > Start && std::isspace(static_cast<unsigned char>(Data[End - 1]))) --End;
        return FString(Data.substr(Start, End - Start));
    }
    void TrimStartAndEndInline() { *this = TrimStartAndEnd(); }
    bool RemoveFromStart(const FString& Prefix, ESearchCase::Type Case = ESearchCase::IgnoreCase) {
        if (!StartsWith(Prefix, Case)) return false;
        Data.erase(0, Prefix.Data.size());
        return true;
    }
    bool RemoveFromEnd(const FString& Suffix, ESearchCase::Type Case = ESearchCase::IgnoreCase) {
        if (!EndsWith(Suffix, Case)) return false;
        Data.erase(Data.size() - Suffix.Data.size());
        return true;
    }
    template <typename ArrT>
    int32 ParseIntoArray(ArrT& Out, const char* Delim, bool CullEmpty = true) const {
        Out.Empty();
        if (!Delim || !*Delim) { if (!Data.empty() || !CullEmpty) Out.Add(*this); return Out.Num(); }
        std::string D(Delim);
        size_t Pos = 0, Next = 0;
        while ((Next = Data.find(D, Pos)) != std::string::npos) {
            std::string Part = Data.substr(Pos, Next - Pos);
            if (!CullEmpty || !Part.empty()) Out.Add(FString(std::move(Part)));
            Pos = Next + D.size();
        }
        std::string LastPart = Data.substr(Pos);
        if (!CullEmpty || !LastPart.empty()) Out.Add(FString(std::move(LastPart)));
        return Out.Num();
    }
    FString Replace(const char* From, const char* To, ESearchCase::Type Case = ESearchCase::IgnoreCase) const {
        if (!From || !*From) return *this;
        std::string Result;
        std::string Needle(From);
        std::string Rep(To ? To : "");
        std::string Hay = (Case == ESearchCase::IgnoreCase) ? ToLower().Data : Data;
        std::string LowNeedle = (Case == ESearchCase::IgnoreCase) ? FString(Needle).ToLower().Data : Needle;
        size_t Pos = 0, Prev = 0;
        while ((Pos = Hay.find(LowNeedle, Prev)) != std::string::npos) {
            Result.append(Data, Prev, Pos - Prev);
            Result.append(Rep);
            Prev = Pos + Needle.size();
        }
        Result.append(Data, Prev, std::string::npos);
        return FString(std::move(Result));
    }
    bool Equals(const FString& Other, ESearchCase::Type Case = ESearchCase::CaseSensitive) const {
        if (Case == ESearchCase::CaseSensitive) return Data == Other.Data;
        if (Data.size() != Other.Data.size()) return false;
        for (size_t i = 0; i < Data.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(Data[i])) != std::tolower(static_cast<unsigned char>(Other.Data[i])))
                return false;
        return true;
    }
    bool Equals(const char* Other, ESearchCase::Type Case = ESearchCase::CaseSensitive) const {
        return Equals(FString(Other), Case);
    }
    bool StartsWith(const FString& Prefix, ESearchCase::Type Case = ESearchCase::IgnoreCase) const {
        if (Prefix.Len() > Len()) return false;
        return FString(Data.substr(0, Prefix.Data.size())).Equals(Prefix, Case);
    }
    bool EndsWith(const FString& Suffix, ESearchCase::Type Case = ESearchCase::IgnoreCase) const {
        if (Suffix.Len() > Len()) return false;
        return FString(Data.substr(Data.size() - Suffix.Data.size())).Equals(Suffix, Case);
    }
    bool Contains(const FString& Sub, ESearchCase::Type Case = ESearchCase::IgnoreCase) const {
        if (Case == ESearchCase::CaseSensitive) return Data.find(Sub.Data) != std::string::npos;
        return ToLower().Data.find(Sub.ToLower().Data) != std::string::npos;
    }
    int32 Find(const FString& Sub, ESearchCase::Type Case = ESearchCase::IgnoreCase, ESearchDir::Type Dir = ESearchDir::FromStart, int32 StartPos = INDEX_NONE) const {
        std::string Hay = (Case == ESearchCase::CaseSensitive) ? Data : ToLower().Data;
        std::string Ned = (Case == ESearchCase::CaseSensitive) ? Sub.Data : Sub.ToLower().Data;
        size_t Pos = (Dir == ESearchDir::FromStart)
            ? Hay.find(Ned, StartPos < 0 ? 0 : static_cast<size_t>(StartPos))
            : Hay.rfind(Ned, StartPos < 0 ? std::string::npos : static_cast<size_t>(StartPos));
        return Pos == std::string::npos ? INDEX_NONE : static_cast<int32>(Pos);
    }
    FString Left(int32 Count) const { return Count <= 0 ? FString() : FString(Data.substr(0, static_cast<size_t>(Count))); }
    FString Right(int32 Count) const {
        if (Count <= 0) return FString();
        size_t N = static_cast<size_t>(Count);
        return N >= Data.size() ? *this : FString(Data.substr(Data.size() - N));
    }
    FString Mid(int32 Start, int32 Count = 0x7fffffff) const {
        if (Start < 0) { Count += Start; Start = 0; }
        if (Start >= Len() || Count <= 0) return FString();
        return FString(Data.substr(static_cast<size_t>(Start), static_cast<size_t>(Count)));
    }
    bool FindChar(char C, int32& Index) const {
        size_t P = Data.find(C);
        if (P == std::string::npos) { Index = INDEX_NONE; return false; }
        Index = static_cast<int32>(P);
        return true;
    }
    void RightChopInline(int32 Count) {
        if (Count <= 0) return;
        if (Count >= Len()) Data.clear();
        else Data.erase(0, static_cast<size_t>(Count));
    }
    bool Split(const FString& InS, FString* LeftS, FString* RightS, ESearchCase::Type Case = ESearchCase::IgnoreCase) const {
        int32 Idx = Find(InS, Case);
        if (Idx == INDEX_NONE) return false;
        if (LeftS) *LeftS = Left(Idx);
        if (RightS) *RightS = Mid(Idx + InS.Len());
        return true;
    }

    FString operator+(const FString& Other) const { return FString(Data + Other.Data); }
    FString operator+(const char* Other) const { return FString(Data + (Other ? Other : "")); }
    friend FString operator+(const char* Lhs, const FString& Rhs) { return FString(std::string(Lhs ? Lhs : "") + Rhs.Data); }
    FString& operator+=(const FString& Other) { Data += Other.Data; return *this; }
    FString& operator+=(const char* Other) { if (Other) Data += Other; return *this; }
    FString& operator+=(char C) { Data.push_back(C); return *this; }
    FString operator/(const FString& Other) const {
        if (Data.empty()) return Other;
        if (Other.Data.empty()) return *this;
        if (Data.back() == '/' || Data.back() == '\\') return FString(Data + Other.Data);
        return FString(Data + "/" + Other.Data);
    }
    FString operator/(const char* Other) const { return *this / FString(Other); }

    bool operator==(const FString& Other) const { return Equals(Other, ESearchCase::IgnoreCase); }
    bool operator!=(const FString& Other) const { return !(*this == Other); }
    bool operator==(const char* Other) const { return Equals(Other, ESearchCase::IgnoreCase); }
    bool operator!=(const char* Other) const { return !(*this == Other); }
    bool operator<(const FString& Other) const { return Data < Other.Data; }
    char operator[](int32 i) const { return Data[static_cast<size_t>(i)]; }
    char& operator[](int32 i) { return Data[static_cast<size_t>(i)]; }

    bool ToBool() const {
        return Equals("true", ESearchCase::IgnoreCase) || Data == "1" || Equals("yes", ESearchCase::IgnoreCase);
    }
    static FString Printf(const char* Fmt, ...) {
        char Buf[4096];
        va_list Args;
        va_start(Args, Fmt);
        std::vsnprintf(Buf, sizeof(Buf), Fmt, Args);
        va_end(Args);
        return FString(Buf);
    }
    static FString FromInt(int32 Val) { return FString(std::to_string(Val)); }
    static FString SanitizeFloat(double Val) {
        char Buf[64];
        std::snprintf(Buf, sizeof(Buf), "%.4f", Val);
        return FString(Buf);
    }
    template <typename RangeT, typename ProjT>
    static FString JoinBy(const RangeT& Range, const char* Sep, ProjT Proj) {
        FString Out;
        bool First = true;
        for (const auto& Item : Range) {
            if (!First && Sep) Out += Sep;
            First = false;
            Out += Proj(Item);
        }
        return Out;
    }
};

namespace FCString {
inline int32 Atoi(const char* S) { return S ? std::atoi(S) : 0; }
inline float Atof(const char* S) { return S ? static_cast<float>(std::atof(S)) : 0.f; }
inline double Atod(const char* S) { return S ? std::atof(S) : 0.0; }
inline int32 Strlen(const char* S) { return S ? static_cast<int32>(std::strlen(S)) : 0; }
inline int32 Strcmp(const char* A, const char* B) { return std::strcmp(A ? A : "", B ? B : ""); }
inline int32 Stricmp(const char* A, const char* B) {
    if (!A) A = "";
    if (!B) B = "";
    while (*A && *B) {
        int Ca = std::tolower(static_cast<unsigned char>(*A++));
        int Cb = std::tolower(static_cast<unsigned char>(*B++));
        if (Ca != Cb) return Ca - Cb;
    }
    return std::tolower(static_cast<unsigned char>(*A)) - std::tolower(static_cast<unsigned char>(*B));
}
inline const char* Stristr(const char* Str, const char* Find) {
    if (!Str || !Find) return nullptr;
    if (!*Find) return Str;
    size_t Len = std::strlen(Find);
    for (const char* P = Str; *P; ++P) {
        size_t i = 0;
        while (i < Len && P[i] && std::tolower(static_cast<unsigned char>(P[i])) == std::tolower(static_cast<unsigned char>(Find[i]))) ++i;
        if (i == Len) return P;
    }
    return nullptr;
}
}

// ==================== FName ====================
class FName {
    int32 Index = 0; // 0 == NAME_None
    static std::vector<std::string>& Table() {
        static std::vector<std::string> T = {"None"};
        return T;
    }
    static std::unordered_map<std::string, int32>& Lookup() {
        static std::unordered_map<std::string, int32> M = {{"none", 0}};
        return M;
    }
    static int32 Intern(const char* S) {
        if (!S || !*S) return 0;
        std::string Low(S);
        for (char& C : Low) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
        if (Low == "none") return 0;
        auto& Map = Lookup();
        auto It = Map.find(Low);
        if (It != Map.end()) return It->second;
        auto& Tab = Table();
        int32 Id = static_cast<int32>(Tab.size());
        Tab.emplace_back(S);
        Map.emplace(std::move(Low), Id);
        return Id;
    }
public:
    FName() = default;
    FName(EName) : Index(0) {}
    FName(const char* S) : Index(Intern(S)) {}
    FName(const FString& S) : Index(Intern(S.Data.c_str())) {}
    FName(const std::string& S) : Index(Intern(S.c_str())) {}

    bool IsNone() const { return Index == 0; }
    bool IsValid() const { return Index != 0; }
    FString ToString() const { return FString(Table()[static_cast<size_t>(Index)]); }
    const char* ToCStr() const { return Table()[static_cast<size_t>(Index)].c_str(); }
    int32 RawIndex() const { return Index; }

    bool operator==(const FName& O) const { return Index == O.Index; }
    bool operator!=(const FName& O) const { return Index != O.Index; }
    bool operator==(EName) const { return Index == 0; }
    bool operator!=(EName) const { return Index != 0; }
    bool operator==(const char* S) const { return Index == Intern(S); }
    bool operator!=(const char* S) const { return Index != Intern(S); }
    bool operator<(const FName& O) const { return Index < O.Index; }
    bool LexicalLess(const FName& O) const { return Table()[Index] < Table()[O.Index]; }
};

inline uint32 GetTypeHash(const FName& N) { return static_cast<uint32>(N.RawIndex() * 2654435761u); }
inline uint32 GetTypeHash(const FString& S) {
    uint32 H = 2166136261u;
    for (char C : S.Data) H = (H ^ static_cast<uint8>(std::tolower(static_cast<unsigned char>(C)))) * 16777619u;
    return H;
}

namespace std {
template <> struct hash<FName> { size_t operator()(const FName& N) const { return static_cast<size_t>(GetTypeHash(N)); } };
template <> struct hash<FString> { size_t operator()(const FString& S) const { return static_cast<size_t>(GetTypeHash(S)); } };
}

// ==================== FText ====================
struct FText {
    FString Str;
    FText() = default;
    explicit FText(FString InStr) : Str(std::move(InStr)) {}
    static FText FromString(const FString& S) { return FText(S); }
    static FText FromName(const FName& N) { return FText(N.ToString()); }
    static FText AsNumber(int32 N) { return FText(FString::FromInt(N)); }
    FString ToString() const { return Str; }
    bool IsEmpty() const { return Str.IsEmpty(); }
};

// ==================== FMath ====================
struct FMath {
    template <typename T> static constexpr T Abs(T A) { return A < T(0) ? -A : A; }
    template <typename T> static constexpr T Sign(T A) { return (A > T(0)) ? T(1) : ((A < T(0)) ? T(-1) : T(0)); }
    template <typename A, typename B> static constexpr auto Min(A X, B Y) -> std::common_type_t<A, B> {
        using R = std::common_type_t<A, B>;
        return static_cast<R>(X) < static_cast<R>(Y) ? static_cast<R>(X) : static_cast<R>(Y);
    }
    template <typename A, typename B> static constexpr auto Max(A X, B Y) -> std::common_type_t<A, B> {
        using R = std::common_type_t<A, B>;
        return static_cast<R>(X) > static_cast<R>(Y) ? static_cast<R>(X) : static_cast<R>(Y);
    }
    template <typename T> static constexpr T Min3(T A, T B, T C) { return Min(Min(A, B), C); }
    template <typename T> static constexpr T Max3(T A, T B, T C) { return Max(Max(A, B), C); }
    template <typename X, typename Lo, typename Hi> static constexpr auto Clamp(X V, Lo L, Hi H) -> std::common_type_t<X, Lo, Hi> {
        using R = std::common_type_t<X, Lo, Hi>;
        R rV = static_cast<R>(V), rL = static_cast<R>(L), rH = static_cast<R>(H);
        return rV < rL ? rL : (rV > rH ? rH : rV);
    }
    template <typename T> static constexpr T Square(T A) { return A * A; }
    template <typename T, typename U> static constexpr T Lerp(const T& A, const T& B, U Alpha) { return static_cast<T>(A + (B - A) * Alpha); }
    template <typename T> static constexpr T SmoothStep(T A, T B, T X) {
        if (X < A) return T(0);
        if (X >= B) return T(1);
        T U = (X - A) / (B - A);
        return U * U * (T(3) - T(2) * U);
    }
    template <typename T> static constexpr T GetRangePct(T MinV, T MaxV, T Val) {
        T Span = MaxV - MinV;
        return std::fabs(static_cast<double>(Span)) <= 1.e-8 ? T(0) : (Val - MinV) / Span;
    }
    static float GetRangePct(const FVector2D& Range, float Val);
    template <typename T> static T FInterpConstantTo(T Current, T Target, T DeltaTime, T InterpSpeed) {
        const T Dist = Target - Current;
        if (std::fabs(static_cast<double>(Dist)) < 1.e-8 || InterpSpeed <= T(0)) return Target;
        const T Step = InterpSpeed * DeltaTime;
        return Current + Clamp(Dist, -Step, Step);
    }

    template <typename T> static constexpr T DivideAndRoundUp(T Dividend, T Divisor) {
        return (Dividend + Divisor - 1) / Divisor;
    }
    static float Sqrt(float V) { return std::sqrt(V); }
    static double Sqrt(double V) { return std::sqrt(V); }
    static float InvSqrt(float V) { return 1.0f / std::sqrt(V); }
    static double InvSqrt(double V) { return 1.0 / std::sqrt(V); }
    static float Sin(float V) { return std::sin(V); }
    static double Sin(double V) { return std::sin(V); }
    static float Cos(float V) { return std::cos(V); }
    static double Cos(double V) { return std::cos(V); }
    static float Tan(float V) { return std::tan(V); }
    static double Tan(double V) { return std::tan(V); }
    static float Asin(float V) { return std::asin(Clamp(V, -1.f, 1.f)); }
    static double Asin(double V) { return std::asin(Clamp(V, -1.0, 1.0)); }
    static float Acos(float V) { return std::acos(Clamp(V, -1.f, 1.f)); }
    static double Acos(double V) { return std::acos(Clamp(V, -1.0, 1.0)); }
    static float Atan(float V) { return std::atan(V); }
    static float Atan2(float Y, float X) { return std::atan2(Y, X); }
    static double Atan2(double Y, double X) { return std::atan2(Y, X); }
    static float Pow(float A, float B) { return std::pow(A, B); }
    static double Pow(double A, double B) { return std::pow(A, B); }
    static float Exp(float V) { return std::exp(V); }
    static double Exp(double V) { return std::exp(V); }
    static float Loge(float V) { return std::log(V); }
    static double Loge(double V) { return std::log(V); }
    static float Tanh(float V) { return std::tanh(V); }
    static double Tanh(double V) { return std::tanh(V); }
    static float Fmod(float X, float Y) { return std::fmod(X, Y); }
    static double Fmod(double X, double Y) { return std::fmod(X, Y); }
    static float FloorToFloat(float F) { return std::floor(F); }
    static double FloorToDouble(double F) { return std::floor(F); }
    static float CeilToFloat(float F) { return std::ceil(F); }
    static double CeilToDouble(double F) { return std::ceil(F); }
    static float Frac(float F) { return F - std::floor(F); }
    static double Frac(double F) { return F - std::floor(F); }
    static int32 FloorToInt(float F) { return static_cast<int32>(std::floor(F)); }
    static int32 FloorToInt(double F) { return static_cast<int32>(std::floor(F)); }
    static int32 CeilToInt(float F) { return static_cast<int32>(std::ceil(F)); }
    static int32 CeilToInt(double F) { return static_cast<int32>(std::ceil(F)); }
    static int32 RoundToInt(float F) { return static_cast<int32>(std::floor(F + 0.5f)); }
    static int32 RoundToInt(double F) { return static_cast<int32>(std::floor(F + 0.5)); }
    static float RoundToFloat(float F) { return std::floor(F + 0.5f); }
    static double RoundToDouble(double F) { return std::floor(F + 0.5); }
    static int32 TruncToInt(float F) { return static_cast<int32>(F); }
    static int32 TruncToInt(double F) { return static_cast<int32>(F); }
    static bool IsFinite(float F) { return std::isfinite(F); }
    static bool IsFinite(double F) { return std::isfinite(F); }
    static bool IsNaN(float F) { return std::isnan(F); }
    static bool IsNaN(double F) { return std::isnan(F); }
    static bool IsNearlyZero(float V, float Tol = UE_SMALL_NUMBER) { return std::fabs(V) <= Tol; }
    static bool IsNearlyZero(double V, double Tol = UE_DOUBLE_SMALL_NUMBER) { return std::fabs(V) <= Tol; }
    static bool IsNearlyEqual(float A, float B, float Tol = UE_SMALL_NUMBER) { return std::fabs(A - B) <= Tol; }
    static bool IsNearlyEqual(double A, double B, double Tol = UE_DOUBLE_SMALL_NUMBER) { return std::fabs(A - B) <= Tol; }
    static float DegreesToRadians(float Deg) { return Deg * (UE_PI / 180.f); }
    static double DegreesToRadians(double Deg) { return Deg * (UE_DOUBLE_PI / 180.0); }
    static float RadiansToDegrees(float Rad) { return Rad * (180.f / UE_PI); }
    static double RadiansToDegrees(double Rad) { return Rad * (180.0 / UE_DOUBLE_PI); }
    static float UnwindDegrees(float A) {
        while (A > 180.f) A -= 360.f;
        while (A < -180.f) A += 360.f;
        return A;
    }
    static double UnwindDegrees(double A) {
        while (A > 180.0) A -= 360.0;
        while (A < -180.0) A += 360.0;
        return A;
    }
    static float FindDeltaAngleDegrees(float A1, float A2) { return UnwindDegrees(A2 - A1); }
    static double FindDeltaAngleDegrees(double A1, double A2) { return UnwindDegrees(A2 - A1); }
    static float FindDeltaAngleRadians(float A1, float A2) {
        float D = A2 - A1;
        while (D > UE_PI) D -= 2.f * UE_PI;
        while (D < -UE_PI) D += 2.f * UE_PI;
        return D;
    }
    static double FindDeltaAngleRadians(double A1, double A2) {
        double D = A2 - A1;
        while (D > UE_DOUBLE_PI) D -= 2.0 * UE_DOUBLE_PI;
        while (D < -UE_DOUBLE_PI) D += 2.0 * UE_DOUBLE_PI;
        return D;
    }
    static float GetMappedRangeValueClamped(const FVector2D& InRange, const FVector2D& OutRange, float Value);
    static FVector ClosestPointOnSegment(const FVector& Point, const FVector& StartPoint, const FVector& EndPoint);
    static FVector2D ClosestPointOnSegment2D(const FVector2D& Point, const FVector2D& StartPoint, const FVector2D& EndPoint);
    static float PointDistToSegment(const FVector& Point, const FVector& StartPoint, const FVector& EndPoint);
    static double PointDistToSegment2D(const FVector2D& Point, const FVector2D& StartPoint, const FVector2D& EndPoint);
};

// ==================== FVector2D ====================
struct FVector2D {
    double X = 0.0, Y = 0.0;
    constexpr FVector2D() = default;
    constexpr FVector2D(double InX, double InY) : X(InX), Y(InY) {}
    explicit constexpr FVector2D(double InV) : X(InV), Y(InV) {}
    explicit FVector2D(const FVector& V);
    constexpr FVector2D(EForceInit) : X(0.0), Y(0.0) {}

    static const FVector2D ZeroVector;
    static const FVector2D UnitVector;

    FVector2D operator+(const FVector2D& V) const { return {X + V.X, Y + V.Y}; }
    FVector2D operator-(const FVector2D& V) const { return {X - V.X, Y - V.Y}; }
    FVector2D operator-() const { return {-X, -Y}; }
    FVector2D operator*(double S) const { return {X * S, Y * S}; }
    FVector2D operator/(double S) const { return {X / S, Y / S}; }
    friend FVector2D operator*(double S, const FVector2D& V) { return {V.X * S, V.Y * S}; }
    FVector2D& operator+=(const FVector2D& V) { X += V.X; Y += V.Y; return *this; }
    FVector2D& operator-=(const FVector2D& V) { X -= V.X; Y -= V.Y; return *this; }
    FVector2D& operator*=(double S) { X *= S; Y *= S; return *this; }
    FVector2D& operator/=(double S) { X /= S; Y /= S; return *this; }
    bool operator==(const FVector2D& V) const { return X == V.X && Y == V.Y; }
    bool operator!=(const FVector2D& V) const { return X != V.X || Y != V.Y; }

    // UE dot (|) and 2D cross (^)
    double operator|(const FVector2D& V) const { return X * V.X + Y * V.Y; }
    double operator^(const FVector2D& V) const { return X * V.Y - Y * V.X; }

    static double DotProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }
    static double CrossProduct(const FVector2D& A, const FVector2D& B) { return A.X * B.Y - A.Y * B.X; }
    static double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }
    static double DistSquared(const FVector2D& A, const FVector2D& B) { return (A - B).SizeSquared(); }

    double SizeSquared() const { return X * X + Y * Y; }
    double Size() const { return std::sqrt(X * X + Y * Y); }
    double Length() const { return Size(); }
    bool IsNearlyZero(double Tol = UE_DOUBLE_KINDA_SMALL_NUMBER) const { return std::fabs(X) <= Tol && std::fabs(Y) <= Tol; }
    bool Equals(const FVector2D& V, double Tol = UE_DOUBLE_KINDA_SMALL_NUMBER) const {
        return std::fabs(X - V.X) <= Tol && std::fabs(Y - V.Y) <= Tol;
    }
    bool IsZero() const { return X == 0.0 && Y == 0.0; }
    FVector2D GetSafeNormal(double Tol = UE_DOUBLE_SMALL_NUMBER) const {
        double S = SizeSquared();
        if (S <= Tol * Tol) return {0.0, 0.0};
        double Inv = 1.0 / std::sqrt(S);
        return {X * Inv, Y * Inv};
    }
    bool Normalize(double Tol = UE_DOUBLE_SMALL_NUMBER) {
        double S = SizeSquared();
        if (S <= Tol * Tol) { X = 0.0; Y = 0.0; return false; }
        double Inv = 1.0 / std::sqrt(S);
        X *= Inv; Y *= Inv;
        return true;
    }
    FVector2D GetRotated(double AngleDeg) const {
        double Rad = AngleDeg * (UE_DOUBLE_PI / 180.0);
        double C = std::cos(Rad), S = std::sin(Rad);
        return {X * C - Y * S, X * S + Y * C};
    }
    FVector2D ClampAxes(double MinV, double MaxV) const {
        return {FMath::Clamp(X, MinV, MaxV), FMath::Clamp(Y, MinV, MaxV)};
    }
    FVector2D GetClampedToMaxSize(double MaxSize) const {
        if (MaxSize <= 0.0) return {0.0, 0.0};
        double Sq = SizeSquared();
        if (Sq > MaxSize * MaxSize) {
            double Scale = MaxSize / std::sqrt(Sq);
            return {X * Scale, Y * Scale};
        }
        return *this;
    }
    FString ToString() const { return FString::Printf("X=%.3f Y=%.3f", X, Y); }
};
inline const FVector2D FVector2D::ZeroVector{0.0, 0.0};
inline const FVector2D FVector2D::UnitVector{1.0, 1.0};
using FVector2f = FVector2D;

struct FBox2D {
    FVector2D Min{0, 0}, Max{0, 0};
    bool bIsValid = false;
    FBox2D() = default;
    FBox2D(const FVector2D& InMin, const FVector2D& InMax) : Min(InMin), Max(InMax), bIsValid(true) {}
    FVector2D GetSize() const { return Max - Min; }
    FVector2D GetCenter() const { return (Min + Max) * 0.5; }
    bool IsInside(const FVector2D& P) const { return P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y; }
    bool Intersect(const FBox2D& O) const {
        return Min.X <= O.Max.X && Max.X >= O.Min.X && Min.Y <= O.Max.Y && Max.Y >= O.Min.Y;
    }
};

// ==================== FVector ====================
struct FVector {
    double X = 0.0, Y = 0.0, Z = 0.0;
    constexpr FVector() = default;
    constexpr FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
    constexpr FVector(const FVector2D& V, double InZ) : X(V.X), Y(V.Y), Z(InZ) {}
    explicit constexpr FVector(double InV) : X(InV), Y(InV), Z(InV) {}

    static const FVector ZeroVector;
    static const FVector UpVector;

    FVector operator+(const FVector& V) const { return {X + V.X, Y + V.Y, Z + V.Z}; }
    FVector operator-(const FVector& V) const { return {X - V.X, Y - V.Y, Z - V.Z}; }
    FVector operator-() const { return {-X, -Y, -Z}; }
    FVector operator*(double S) const { return {X * S, Y * S, Z * S}; }
    FVector operator/(double S) const { return {X / S, Y / S, Z / S}; }
    friend FVector operator*(double S, const FVector& V) { return {V.X * S, V.Y * S, V.Z * S}; }
    FVector& operator+=(const FVector& V) { X += V.X; Y += V.Y; Z += V.Z; return *this; }
    FVector& operator-=(const FVector& V) { X -= V.X; Y -= V.Y; Z -= V.Z; return *this; }
    FVector& operator*=(double S) { X *= S; Y *= S; Z *= S; return *this; }
    bool operator==(const FVector& V) const { return X == V.X && Y == V.Y && Z == V.Z; }
    bool operator!=(const FVector& V) const { return !(*this == V); }

    double operator|(const FVector& V) const { return X * V.X + Y * V.Y + Z * V.Z; }
    FVector operator^(const FVector& V) const {
        return {Y * V.Z - Z * V.Y, Z * V.X - X * V.Z, X * V.Y - Y * V.X};
    }

    double SizeSquared() const { return X * X + Y * Y + Z * Z; }
    double Size() const { return std::sqrt(SizeSquared()); }
    double Size2D() const { return std::sqrt(X * X + Y * Y); }
    double SizeSquared2D() const { return X * X + Y * Y; }
    bool IsNearlyZero(double Tol = UE_DOUBLE_KINDA_SMALL_NUMBER) const {
        return std::fabs(X) <= Tol && std::fabs(Y) <= Tol && std::fabs(Z) <= Tol;
    }
    FVector GetSafeNormal(double Tol = UE_DOUBLE_SMALL_NUMBER, const FVector& ResultIfZero = {0.0, 0.0, 0.0}) const {
        double S = SizeSquared();
        if (S <= Tol * Tol) return ResultIfZero;
        double Inv = 1.0 / std::sqrt(S);
        return {X * Inv, Y * Inv, Z * Inv};
    }
    FVector2D XY() const { return {X, Y}; }
    FString ToString() const { return FString::Printf("X=%.3f Y=%.3f Z=%.3f", X, Y, Z); }
    static double Dist(const FVector& A, const FVector& B) { return (A - B).Size(); }
    static double Distance(const FVector& A, const FVector& B) { return (A - B).Size(); }
    static double DistSquared(const FVector& A, const FVector& B) { return (A - B).SizeSquared(); }
    static double Dist2D(const FVector& A, const FVector& B) { return (A - B).Size2D(); }
    static double DotProduct(const FVector& A, const FVector& B) { return A | B; }
    static FVector CrossProduct(const FVector& A, const FVector& B) { return A ^ B; }
    static FVector VectorPlaneProject(const FVector& V, const FVector& PlaneNormal) {
        return V - PlaneNormal * (V | PlaneNormal);
    }
};
inline FVector2D::FVector2D(const FVector& V) : X(V.X), Y(V.Y) {}
inline const FVector FVector::ZeroVector{0.0, 0.0, 0.0};
inline const FVector FVector::UpVector{0.0, 0.0, 1.0};

struct FQuat {
    double X = 0, Y = 0, Z = 0, W = 1;
    static const FQuat Identity;
    constexpr FQuat() = default;
    constexpr FQuat(double InX, double InY, double InZ, double InW) : X(InX), Y(InY), Z(InZ), W(InW) {}
    FQuat(const FVector& Axis, double AngleRad) {
        double Half = AngleRad * 0.5;
        double S = std::sin(Half);
        X = Axis.X * S; Y = Axis.Y * S; Z = Axis.Z * S; W = std::cos(Half);
    }
    static FQuat FindBetweenNormals(const FVector& A, const FVector& B) {
        double Dot = A | B;
        if (Dot > 0.999999) return Identity;
        if (Dot < -0.999999) {
            FVector Ortho = std::fabs(A.X) < 0.9 ? FVector(1,0,0) : FVector(0,1,0);
            FVector Axis = (A ^ Ortho).GetSafeNormal();
            return FQuat(Axis.X, Axis.Y, Axis.Z, 0.0);
        }
        FVector C = A ^ B;
        double Wv = 1.0 + Dot;
        double Len = std::sqrt(C.SizeSquared() + Wv * Wv);
        return FQuat(C.X / Len, C.Y / Len, C.Z / Len, Wv / Len);
    }
    static FQuat FindBetweenVectors(const FVector& A, const FVector& B) {
        return FindBetweenNormals(A.GetSafeNormal(), B.GetSafeNormal());
    }
    FQuat operator*(const FQuat& Q) const {
        return {
            W * Q.X + X * Q.W + Y * Q.Z - Z * Q.Y,
            W * Q.Y - X * Q.Z + Y * Q.W + Z * Q.X,
            W * Q.Z + X * Q.Y - Y * Q.X + Z * Q.W,
            W * Q.W - X * Q.X - Y * Q.Y - Z * Q.Z
        };
    }
    FVector RotateVector(const FVector& V) const {
        FVector Q(X, Y, Z);
        FVector T = (Q ^ V) * 2.0;
        return V + T * W + (Q ^ T);
    }
    FQuat Inverse() const { return {-X, -Y, -Z, W}; }
    void Normalize() {
        double L = std::sqrt(X*X + Y*Y + Z*Z + W*W);
        if (L > 1e-12) { X /= L; Y /= L; Z /= L; W /= L; }
    }
};
inline const FQuat FQuat::Identity{0, 0, 0, 1};

struct FRotator {
    double Pitch = 0, Yaw = 0, Roll = 0;
    constexpr FRotator() = default;
    constexpr FRotator(double InPitch, double InYaw, double InRoll) : Pitch(InPitch), Yaw(InYaw), Roll(InRoll) {}
    FQuat Quaternion() const {
        double P = FMath::DegreesToRadians(Pitch) * 0.5;
        double Y = FMath::DegreesToRadians(Yaw) * 0.5;
        double R = FMath::DegreesToRadians(Roll) * 0.5;
        double SP = std::sin(P), CP = std::cos(P);
        double SY = std::sin(Y), CY = std::cos(Y);
        double SR = std::sin(R), CR = std::cos(R);
        return FQuat(
            CR * SP * SY - SR * CP * CY,
            -CR * SP * CY - SR * CP * SY,
            CR * CP * SY - SR * SP * CY,
            CR * CP * CY + SR * SP * SY
        );
    }
    FVector Vector() const {
        double CP = std::cos(FMath::DegreesToRadians(Pitch));
        double SP = std::sin(FMath::DegreesToRadians(Pitch));
        double CY = std::cos(FMath::DegreesToRadians(Yaw));
        double SY = std::sin(FMath::DegreesToRadians(Yaw));
        return {CP * CY, CP * SY, SP};
    }
    FVector RotateVector(const FVector& V) const { return Quaternion().RotateVector(V); }
    FVector UnrotateVector(const FVector& V) const { return Quaternion().Inverse().RotateVector(V); }
};

struct FTransform {
    FQuat Rotation = FQuat::Identity;
    FVector Translation = FVector::ZeroVector;
    FVector Scale3D{1.0, 1.0, 1.0};
    FTransform() = default;
    FTransform(const FQuat& R, const FVector& T, const FVector& S = {1,1,1}) : Rotation(R), Translation(T), Scale3D(S) {}
    FVector GetLocation() const { return Translation; }
    void SetLocation(const FVector& L) { Translation = L; }
    void AddToTranslation(const FVector& Delta) { Translation += Delta; }
    FQuat GetRotation() const { return Rotation; }
    void SetRotation(const FQuat& R) { Rotation = R; }
    FVector TransformPosition(const FVector& V) const {
        return Translation + Rotation.RotateVector({V.X * Scale3D.X, V.Y * Scale3D.Y, V.Z * Scale3D.Z});
    }
    FVector TransformVectorNoScale(const FVector& V) const { return Rotation.RotateVector(V); }
    FVector InverseTransformVectorNoScale(const FVector& V) const { return Rotation.Inverse().RotateVector(V); }
    FVector InverseTransformPosition(const FVector& V) const {
        FVector U = Rotation.Inverse().RotateVector(V - Translation);
        return {U.X / Scale3D.X, U.Y / Scale3D.Y, U.Z / Scale3D.Z};
    }
};

inline float FMath::GetRangePct(const FVector2D& Range, float Val) {
    double Span = Range.Y - Range.X;
    return std::fabs(Span) <= 1.e-8 ? 0.f : static_cast<float>((Val - Range.X) / Span);
}
inline float FMath::GetMappedRangeValueClamped(const FVector2D& InRange, const FVector2D& OutRange, float Value) {
    double Span = InRange.Y - InRange.X;
    double Pct = (std::fabs(Span) <= 1.e-8) ? 0.0 : Clamp((Value - InRange.X) / Span, 0.0, 1.0);
    return static_cast<float>(OutRange.X + (OutRange.Y - OutRange.X) * Pct);
}
inline FVector FMath::ClosestPointOnSegment(const FVector& Point, const FVector& StartPoint, const FVector& EndPoint) {
    FVector Seg = EndPoint - StartPoint;
    double LenSq = Seg.SizeSquared();
    if (LenSq <= 1.e-12) return StartPoint;
    double T = Clamp(((Point - StartPoint) | Seg) / LenSq, 0.0, 1.0);
    return StartPoint + Seg * T;
}
inline FVector2D FMath::ClosestPointOnSegment2D(const FVector2D& Point, const FVector2D& StartPoint, const FVector2D& EndPoint) {
    FVector2D Seg = EndPoint - StartPoint;
    double LenSq = Seg.SizeSquared();
    if (LenSq <= 1.e-12) return StartPoint;
    double T = Clamp(((Point - StartPoint) | Seg) / LenSq, 0.0, 1.0);
    return StartPoint + Seg * T;
}
inline float FMath::PointDistToSegment(const FVector& Point, const FVector& StartPoint, const FVector& EndPoint) {
    return static_cast<float>((Point - ClosestPointOnSegment(Point, StartPoint, EndPoint)).Size());
}
inline double FMath::PointDistToSegment2D(const FVector2D& Point, const FVector2D& StartPoint, const FVector2D& EndPoint) {
    return (Point - ClosestPointOnSegment2D(Point, StartPoint, EndPoint)).Size();
}

// ==================== FColor / FLinearColor ====================
struct FLinearColor {
    float R = 0, G = 0, B = 0, A = 1;
    constexpr FLinearColor() = default;
    constexpr FLinearColor(float InR, float InG, float InB, float InA = 1.f) : R(InR), G(InG), B(InB), A(InA) {}
};
struct FColor {
    uint8 B = 0, G = 0, R = 0, A = 255;
    constexpr FColor() = default;
    constexpr FColor(uint8 InR, uint8 InG, uint8 InB, uint8 InA = 255) : B(InB), G(InG), R(InR), A(InA) {}
    FLinearColor ReinterpretAsLinear() const { return {R / 255.f, G / 255.f, B / 255.f, A / 255.f}; }
    static FColor FromHex(const FString& Hex) {
        std::string S = Hex.Data;
        if (!S.empty() && S[0] == '#') S.erase(0, 1);
        uint32 V = static_cast<uint32>(std::strtoul(S.c_str(), nullptr, 16));
        if (S.size() == 6) return FColor((V >> 16) & 0xFF, (V >> 8) & 0xFF, V & 0xFF, 255);
        return FColor((V >> 24) & 0xFF, (V >> 16) & 0xFF, (V >> 8) & 0xFF, V & 0xFF);
    }
};

// ==================== FRandomStream (exact UE LCG) ====================
struct FRandomStream {
    mutable uint32 InitialSeed = 0;
    mutable uint32 Seed = 0;
    FRandomStream() = default;
    explicit FRandomStream(int32 InSeed) : InitialSeed(static_cast<uint32>(InSeed)), Seed(static_cast<uint32>(InSeed)) {}
    explicit FRandomStream(uint32 InSeed) : InitialSeed(InSeed), Seed(InSeed) {}
    void Initialize(int32 InSeed) { InitialSeed = static_cast<uint32>(InSeed); Seed = InitialSeed; }
    void Reset() const { Seed = InitialSeed; }
    int32 GetInitialSeed() const { return static_cast<int32>(InitialSeed); }
    int32 GetCurrentSeed() const { return static_cast<int32>(Seed); }
    void MutateSeed() const { Seed = (Seed * 196314165u) + 907633515u; }
    float GetFraction() const {
        MutateSeed();
        float Result;
        uint32 Bits = 0x3F800000u | (Seed >> 9);
        std::memcpy(&Result, &Bits, sizeof(float));
        return Result - 1.0f;
    }
    float FRand() const { return GetFraction(); }
    uint32 GetUnsignedInt() const { MutateSeed(); return Seed; }
    int32 RandHelper(int32 A) const { return A > 0 ? static_cast<int32>(GetFraction() * A) : 0; }
    int32 RandRange(int32 MinV, int32 MaxV) const {
        const int32 Range = (MaxV - MinV) + 1;
        return MinV + RandHelper(Range);
    }
    float FRandRange(float MinV, float MaxV) const { return MinV + (MaxV - MinV) * FRand(); }
    double FRandRange(double MinV, double MaxV) const { return MinV + (MaxV - MinV) * static_cast<double>(FRand()); }
};

// ==================== TArrayView / TConstArrayView ====================
template <typename T>
class TArrayView {
    T* Ptr = nullptr;
    int32 Count = 0;
public:
    constexpr TArrayView() = default;
    constexpr TArrayView(T* InPtr, int32 InCount) : Ptr(InPtr), Count(InCount) {}
    template <size_t N> constexpr TArrayView(T (&Arr)[N]) : Ptr(Arr), Count(static_cast<int32>(N)) {}
    template <typename U, typename = std::enable_if_t<std::is_same_v<std::remove_const_t<T>, U> && std::is_const_v<T>>>
    constexpr TArrayView(const TArrayView<U>& Other) : Ptr(Other.GetData()), Count(Other.Num()) {}

    T* GetData() const { return Ptr; }
    int32 Num() const { return Count; }
    bool IsEmpty() const { return Count <= 0; }
    T& operator[](int32 i) const { return Ptr[i]; }
    T* begin() const { return Ptr; }
    T* end() const { return Ptr + Count; }
    TArrayView<T> Slice(int32 Index, int32 InNum) const { return TArrayView<T>(Ptr + Index, InNum); }
    bool Contains(const std::remove_const_t<T>& Val) const {
        for (int32 i = 0; i < Count; ++i) if (Ptr[i] == Val) return true;
        return false;
    }
};

template <typename T>
using TConstArrayView = TArrayView<const T>;

template <typename T>
inline TArrayView<T> MakeArrayView(T* Ptr, int32 Count) { return TArrayView<T>(Ptr, Count); }
template <typename T>
inline TConstArrayView<T> MakeArrayView(const T* Ptr, int32 Count) { return TConstArrayView<T>(Ptr, Count); }
template <typename T, size_t N>
inline TArrayView<T> MakeArrayView(T (&Arr)[N]) { return TArrayView<T>(Arr, static_cast<int32>(N)); }
template <typename T, size_t N>
inline TConstArrayView<T> MakeArrayView(const T (&Arr)[N]) { return TConstArrayView<T>(Arr, static_cast<int32>(N)); }

// ==================== TArray ====================
template <typename T, typename Allocator = void>
class TArray {
    std::vector<T> Vec;
public:
    TArray() = default;
    TArray(std::initializer_list<T> Init) : Vec(Init) {}
    TArray(const T* Ptr, int32 Count) : Vec(Ptr, Ptr + Count) {}

    int32 Num() const { return static_cast<int32>(Vec.size()); }
    bool IsEmpty() const { return Vec.empty(); }
    bool IsValidIndex(int32 i) const { return i >= 0 && i < Num(); }
    T* GetData() { return Vec.data(); }
    const T* GetData() const { return Vec.data(); }
    void Reserve(int32 N) { if (N > 0) Vec.reserve(static_cast<size_t>(N)); }
    void Empty(int32 Slack = 0) { Vec.clear(); if (Slack > 0) Vec.reserve(static_cast<size_t>(Slack)); }
    void Reset(int32 NewSize = 0) { Vec.clear(); if (NewSize > 0) Vec.reserve(static_cast<size_t>(NewSize)); }
    void SetNum(int32 N) { Vec.resize(static_cast<size_t>(N)); }
    void SetNumZeroed(int32 N) { Vec.assign(static_cast<size_t>(N), T{}); }

    int32 Add(const T& Val) { Vec.push_back(Val); return Num() - 1; }
    int32 Add(T&& Val) { Vec.push_back(std::move(Val)); return Num() - 1; }
    int32 Insert(const T& Val, int32 Index) { Vec.insert(Vec.begin() + Index, Val); return Index; }
    template <typename Pred>
    TArray<T> FilterByPredicate(Pred P) const {
        TArray<T> Out;
        for (const auto& Item : Vec) if (P(Item)) Out.Add(Item);
        return Out;
    }
    template <typename... ArgsT>
    int32 Emplace(ArgsT&&... Args) { Vec.emplace_back(std::forward<ArgsT>(Args)...); return Num() - 1; }
    int32 AddUnique(const T& Val) {
        int32 Idx = Find(Val);
        return Idx != INDEX_NONE ? Idx : Add(Val);
    }
    T& AddDefaulted_GetRef() { Vec.emplace_back(); return Vec.back(); }
    T& AddZeroed_GetRef() { Vec.emplace_back(); return Vec.back(); }
    void Append(const TArray<T>& Other) { Vec.insert(Vec.end(), Other.Vec.begin(), Other.Vec.end()); }
    template <typename OtherAlloc>
    void Append(const TArray<T, OtherAlloc>& Other) { Vec.insert(Vec.end(), Other.begin(), Other.end()); }
    void Append(TConstArrayView<T> Other) { Vec.insert(Vec.end(), Other.begin(), Other.end()); }
    void Push(const T& Val) { Vec.push_back(Val); }
    T Pop() { T V = std::move(Vec.back()); Vec.pop_back(); return V; }
    T& Last(int32 FromEnd = 0) { return Vec[Vec.size() - 1 - static_cast<size_t>(FromEnd)]; }
    const T& Last(int32 FromEnd = 0) const { return Vec[Vec.size() - 1 - static_cast<size_t>(FromEnd)]; }
    T& Top() { return Vec.back(); }
    const T& Top() const { return Vec.back(); }

    int32 Find(const T& Val) const {
        for (int32 i = 0; i < Num(); ++i) if (Vec[static_cast<size_t>(i)] == Val) return i;
        return INDEX_NONE;
    }
    bool Contains(const T& Val) const { return Find(Val) != INDEX_NONE; }
    template <typename Pred>
    bool ContainsByPredicate(Pred P) const { return IndexOfByPredicate(P) != INDEX_NONE; }
    template <typename Pred>
    int32 IndexOfByPredicate(Pred P) const {
        for (int32 i = 0; i < Num(); ++i) if (P(Vec[static_cast<size_t>(i)])) return i;
        return INDEX_NONE;
    }
    template <typename Pred>
    T* FindByPredicate(Pred P) {
        int32 i = IndexOfByPredicate(P);
        return i != INDEX_NONE ? &Vec[static_cast<size_t>(i)] : nullptr;
    }
    template <typename Pred>
    const T* FindByPredicate(Pred P) const {
        int32 i = IndexOfByPredicate(P);
        return i != INDEX_NONE ? &Vec[static_cast<size_t>(i)] : nullptr;
    }
    void RemoveAt(int32 i, int32 Count = 1, EAllowShrinking = EAllowShrinking::Yes) {
        Vec.erase(Vec.begin() + i, Vec.begin() + i + Count);
    }
    void RemoveAtSwap(int32 i) {
        if (i != Num() - 1) Vec[static_cast<size_t>(i)] = std::move(Vec.back());
        Vec.pop_back();
    }
    int32 Remove(const T& Val) {
        size_t Old = Vec.size();
        Vec.erase(std::remove(Vec.begin(), Vec.end(), Val), Vec.end());
        return static_cast<int32>(Old - Vec.size());
    }
    template <typename Pred>
    int32 RemoveAll(Pred P) {
        size_t Old = Vec.size();
        Vec.erase(std::remove_if(Vec.begin(), Vec.end(), P), Vec.end());
        return static_cast<int32>(Old - Vec.size());
    }
    void Swap(int32 A, int32 B) { std::swap(Vec[static_cast<size_t>(A)], Vec[static_cast<size_t>(B)]); }
    void Sort() { std::sort(Vec.begin(), Vec.end()); }
    template <typename Pred> void Sort(Pred P) { std::sort(Vec.begin(), Vec.end(), P); }

    T& operator[](int32 i) { return Vec[static_cast<size_t>(i)]; }
    const T& operator[](int32 i) const { return Vec[static_cast<size_t>(i)]; }
    auto begin() { return Vec.begin(); }
    auto end() { return Vec.end(); }
    auto begin() const { return Vec.begin(); }
    auto end() const { return Vec.end(); }

    operator TArrayView<T>() { return TArrayView<T>(GetData(), Num()); }
    operator TConstArrayView<T>() const { return TConstArrayView<T>(GetData(), Num()); }
};

template <int32 N>
struct TInlineAllocator {};

// ==================== TMap / TSet ====================
template <typename K, typename V>
struct TPair {
    K Key;
    V Value;
};

template <typename K, typename V>
class TMap {
    std::vector<TPair<K, V>> Entries;
public:
    TMap() = default;
    TMap(std::initializer_list<TPair<K, V>> Init) : Entries(Init) {}
    int32 Num() const { return static_cast<int32>(Entries.size()); }
    bool IsEmpty() const { return Entries.empty(); }
    void Empty() { Entries.clear(); }
    void Reset() { Entries.clear(); }
    V* Find(const K& Key) {
        for (auto& E : Entries) if (E.Key == Key) return &E.Value;
        return nullptr;
    }
    const V* Find(const K& Key) const {
        for (const auto& E : Entries) if (E.Key == Key) return &E.Value;
        return nullptr;
    }
    V& FindChecked(const K& Key) {
        V* P = Find(Key);
        check(P != nullptr);
        return *P;
    }
    const V& FindChecked(const K& Key) const {
        const V* P = Find(Key);
        check(P != nullptr);
        return *P;
    }
    V FindRef(const K& Key) const {
        const V* P = Find(Key);
        return P ? *P : V{};
    }
    bool Contains(const K& Key) const { return Find(Key) != nullptr; }
    V& FindOrAdd(const K& Key) {
        if (V* P = Find(Key)) return *P;
        Entries.push_back({Key, V{}});
        return Entries.back().Value;
    }
    V& Add(const K& Key, const V& Val) {
        if (V* P = Find(Key)) { *P = Val; return *P; }
        Entries.push_back({Key, Val});
        return Entries.back().Value;
    }
    V& Add(const K& Key, V&& Val) {
        if (V* P = Find(Key)) { *P = std::move(Val); return *P; }
        Entries.push_back({Key, std::move(Val)});
        return Entries.back().Value;
    }
    V& Emplace(const K& Key, V Val = V{}) { return Add(Key, std::move(Val)); }
    int32 Remove(const K& Key) {
        for (size_t i = 0; i < Entries.size(); ++i) {
            if (Entries[i].Key == Key) {
                Entries.erase(Entries.begin() + static_cast<ptrdiff_t>(i));
                return 1;
            }
        }
        return 0;
    }
    V& operator[](const K& Key) { return FindOrAdd(Key); }
    auto begin() { return Entries.begin(); }
    auto end() { return Entries.end(); }
    auto begin() const { return Entries.begin(); }
    auto end() const { return Entries.end(); }
};

template <typename T>
class TSet {
    std::vector<T> Items;
public:
    int32 Num() const { return static_cast<int32>(Items.size()); }
    bool IsEmpty() const { return Items.empty(); }
    void Empty() { Items.clear(); }
    void Reset() { Items.clear(); }
    bool Contains(const T& V) const {
        for (const auto& X : Items) if (X == V) return true;
        return false;
    }
    void Add(const T& V) { if (!Contains(V)) Items.push_back(V); }
    void Emplace(T&& V) { if (!Contains(V)) Items.push_back(std::move(V)); }
    int32 Remove(const T& V) {
        size_t Old = Items.size();
        Items.erase(std::remove(Items.begin(), Items.end(), V), Items.end());
        return static_cast<int32>(Old - Items.size());
    }
    auto begin() { return Items.begin(); }
    auto end() { return Items.end(); }
    auto begin() const { return Items.begin(); }
    auto end() const { return Items.end(); }
};

// ==================== TOptional / TSharedPtr / TObjectPtr / TFunction ====================
template <typename T>
class TOptional {
    std::optional<T> Opt;
public:
    TOptional() = default;
    TOptional(const T& V) : Opt(V) {}
    TOptional(T&& V) : Opt(std::move(V)) {}
    bool IsSet() const { return Opt.has_value(); }
    explicit operator bool() const { return Opt.has_value(); }
    T& GetValue() { return *Opt; }
    const T& GetValue() const { return *Opt; }
    T Get(const T& Default) const { return Opt.value_or(Default); }
    T& operator*() { return *Opt; }
    const T& operator*() const { return *Opt; }
    T* operator->() { return &(*Opt); }
    const T* operator->() const { return &(*Opt); }
    template <typename... ArgsT> T& Emplace(ArgsT&&... Args) { return Opt.emplace(std::forward<ArgsT>(Args)...); }
    void Reset() { Opt.reset(); }
};

template <typename T>
using TSharedPtr = std::shared_ptr<T>;

template <typename T, typename... ArgsT>
inline TSharedPtr<T> MakeShared(ArgsT&&... Args) { return std::make_shared<T>(std::forward<ArgsT>(Args)...); }

template <typename T>
using TFunction = std::function<T>;

template <typename T>
using TFunctionRef = std::function<T>;

struct FDelegateHandle {
    uint64 Id = 0;
    bool IsValid() const { return Id != 0; }
    void Reset() { Id = 0; }
};

template <typename Sig> class TMulticastDelegate;
template <typename... ArgsT>
class TMulticastDelegate<void(ArgsT...)> {
    struct FSlot { uint64 Id; std::function<void(ArgsT...)> Fn; };
    std::vector<FSlot> Slots;
    uint64 NextId = 1;
public:
    FDelegateHandle AddLambda(std::function<void(ArgsT...)> Fn) {
        uint64 Id = NextId++;
        Slots.push_back({Id, std::move(Fn)});
        return {Id};
    }
    void Remove(FDelegateHandle Handle) {
        Slots.erase(std::remove_if(Slots.begin(), Slots.end(), [&](const FSlot& S){ return S.Id == Handle.Id; }), Slots.end());
    }
    void Clear() { Slots.clear(); }
    bool IsBound() const { return !Slots.empty(); }
    void Broadcast(ArgsT... Args) const {
        auto Copy = Slots;
        for (const auto& S : Copy) if (S.Fn) S.Fn(Args...);
    }
};

#define DECLARE_MULTICAST_DELEGATE(Name) using Name = TMulticastDelegate<void()>;
#define DECLARE_MULTICAST_DELEGATE_OneParam(Name, P1) using Name = TMulticastDelegate<void(P1)>;
#define DECLARE_MULTICAST_DELEGATE_TwoParams(Name, P1, P2) using Name = TMulticastDelegate<void(P1, P2)>;
#define DECLARE_MULTICAST_DELEGATE_ThreeParams(Name, P1, P2, P3) using Name = TMulticastDelegate<void(P1, P2, P3)>;
#define DECLARE_MULTICAST_DELEGATE_FourParams(Name, P1, P2, P3, P4) using Name = TMulticastDelegate<void(P1, P2, P3, P4)>;
#define DECLARE_MULTICAST_DELEGATE_FiveParams(Name, P1, P2, P3, P4, P5) using Name = TMulticastDelegate<void(P1, P2, P3, P4, P5)>;

template <typename T>
class TObjectPtr {
    T* Ptr = nullptr;
public:
    TObjectPtr() = default;
    TObjectPtr(T* P) : Ptr(P) {}
    TObjectPtr(std::nullptr_t) : Ptr(nullptr) {}
    T* Get() const { return Ptr; }
    operator T*() const { return Ptr; }
    T* operator->() const { return Ptr; }
    explicit operator bool() const { return Ptr != nullptr; }
};

// Minimal UObject / Cast / LoadObject stubs
class UObject {
public:
    virtual ~UObject() = default;
};
class UTexture2D : public UObject {};

template <typename To, typename From>
inline To* Cast(From* Src) { return dynamic_cast<To*>(Src); }
template <typename To, typename From>
inline const To* Cast(const From* Src) { return dynamic_cast<const To*>(Src); }

// Asset registry for UDataTable & stubs for UAnimSequence
inline std::unordered_map<std::string, UObject*>& RimAssetRegistry() {
    static std::unordered_map<std::string, UObject*> Reg;
    return Reg;
}

template <typename T>
inline T* LoadObject(UObject* /*Outer*/, const char* Name) {
    if (!Name) return nullptr;
    auto& Reg = RimAssetRegistry();
    auto It = Reg.find(Name);
    if (It != Reg.end()) return dynamic_cast<T*>(It->second);
    return nullptr;
}

// Config stub (reads Game/Config/DefaultGame.ini)
class FConfigCacheIni {
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> Sections;
    std::unordered_map<std::string, std::unordered_map<std::string, std::vector<std::string>>> Arrays;
    static std::string Low(std::string S) {
        for (char& C : S) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
        return S;
    }
public:
    void LoadIniString(const std::string& Text) {
        std::istringstream In(Text);
        std::string Line, Sec;
        while (std::getline(In, Line)) {
            if (!Line.empty() && Line.back() == '\r') Line.pop_back();
            size_t Start = Line.find_first_not_of(" \t");
            if (Start == std::string::npos) continue;
            Line = Line.substr(Start);
            if (Line[0] == ';' || Line[0] == '#') continue;
            if (Line[0] == '[') {
                size_t End = Line.find(']');
                if (End != std::string::npos) Sec = Low(Line.substr(1, End - 1));
                continue;
            }
            bool IsAdd = false;
            if (Line[0] == '+') { IsAdd = true; Line.erase(0, 1); }
            else if (Line[0] == '-' || Line[0] == '!') { continue; }
            size_t Eq = Line.find('=');
            if (Eq != std::string::npos) {
                std::string K = Low(Line.substr(0, Eq));
                std::string V = Line.substr(Eq + 1);
                while (!K.empty() && (K.back() == ' ' || K.back() == '\t')) K.pop_back();
                size_t VStart = V.find_first_not_of(" \t");
                if (VStart != std::string::npos) V = V.substr(VStart);
                if (IsAdd) Arrays[Sec][K].push_back(V);
                else Sections[Sec][K] = V;
            }
        }
    }
    bool GetArray(const char* Section, const char* Key, TArray<FString>& Out, const FString&) const {
        Out.Empty();
        auto SIt = Arrays.find(Low(Section ? Section : ""));
        if (SIt == Arrays.end()) return false;
        auto KIt = SIt->second.find(Low(Key ? Key : ""));
        if (KIt == SIt->second.end()) return false;
        for (const auto& S : KIt->second) Out.Add(FString(S));
        return !Out.IsEmpty();
    }
    bool GetString(const char* Section, const char* Key, FString& Value, const FString&) const {
        auto SIt = Sections.find(Low(Section ? Section : ""));
        if (SIt == Sections.end()) return false;
        auto KIt = SIt->second.find(Low(Key ? Key : ""));
        if (KIt == SIt->second.end()) return false;
        Value = FString(KIt->second);
        return true;
    }
    bool GetFloat(const char* Section, const char* Key, float& Value, const FString& Ini) const {
        FString S;
        if (!GetString(Section, Key, S, Ini)) return false;
        Value = FCString::Atof(*S);
        return true;
    }
    bool GetInt(const char* Section, const char* Key, int32& Value, const FString& Ini) const {
        FString S;
        if (!GetString(Section, Key, S, Ini)) return false;
        Value = FCString::Atoi(*S);
        return true;
    }
    bool GetBool(const char* Section, const char* Key, bool& Value, const FString& Ini) const {
        FString S;
        if (!GetString(Section, Key, S, Ini)) return false;
        Value = S.Equals("true", ESearchCase::IgnoreCase) || S == "1";
        return true;
    }
    void SetBool(const char* Section, const char* Key, bool Value, const FString&) {
        Sections[Low(Section ? Section : "")][Low(Key ? Key : "")] = Value ? "true" : "false";
    }
};

inline FConfigCacheIni GConfigInstance;
inline FConfigCacheIni* GConfig = &GConfigInstance;
inline FString GGameIni = TEXT("DefaultGame.ini");
inline FString GEngineIni = TEXT("DefaultEngine.ini");
inline FString GGameUserSettingsIni = TEXT("GameUserSettings.ini");

// StaticStruct dummy
struct UScriptStruct {};

struct FCommandLine {
    static const char* Get() { return ""; }
};
struct FParse {
    static bool Param(const char*, const char*) { return false; }
    static bool Value(const char*, const char*, FString&) { return false; }
    static bool Value(const char*, const char*, int32&) { return false; }
    static bool Value(const char* Text, const char* Key, float& Out) {
        if (!Text || !Key || !*Key) return false;
        // INI tuples use (Key=Value,...) and may contain overlapping field names.
        const char* Field = Text;
        while ((Field = std::strstr(Field, Key))) {
            if (Field == Text || std::strchr("(, \t", Field[-1])) {
                const char* Start = Field + std::strlen(Key);
                char* End;
                const float Parsed = std::strtof(Start, &End);
                if (End == Start || !std::isfinite(Parsed)) return false;
                if (*End && !std::strchr(",) \t\r\n", *End)) return false;
                Out = Parsed;
                return true;
            }
            ++Field;
        }
        return false;
    }
};
