#pragma once
#include "CoreMinimal.h"

enum class EJson { None, Null, String, Number, Boolean, Array, Object };

class FJsonObject;

class FJsonValue {
public:
    EJson Type = EJson::Null;
    FString StrVal;
    double NumVal = 0.0;
    bool BoolVal = false;
    TArray<TSharedPtr<FJsonValue>> ArrVal;
    TSharedPtr<FJsonObject> ObjVal;

    double AsNumber() const { return NumVal; }
    bool AsBool() const { return BoolVal; }
    FString AsString() const { return StrVal; }
    const TArray<TSharedPtr<FJsonValue>>& AsArray() const { return ArrVal; }
    const TSharedPtr<FJsonObject>& AsObject() const { return ObjVal; }
    bool TryGetNumber(double& Out) const { if (Type != EJson::Number) return false; Out = NumVal; return true; }
    bool TryGetNumber(float& Out) const { if (Type != EJson::Number) return false; Out = static_cast<float>(NumVal); return true; }
    bool TryGetNumber(int32& Out) const { if (Type != EJson::Number) return false; Out = static_cast<int32>(NumVal); return true; }
    bool TryGetString(FString& Out) const { if (Type != EJson::String) return false; Out = StrVal; return true; }
    bool TryGetBool(bool& Out) const { if (Type != EJson::Boolean) return false; Out = BoolVal; return true; }
};

class FJsonObject {
public:
    TMap<FString, TSharedPtr<FJsonValue>> Values;

    TSharedPtr<FJsonValue> TryGetField(const FString& Name) const {
        if (const auto* P = Values.Find(Name)) return *P;
        return nullptr;
    }
    bool HasField(const FString& Name) const { return TryGetField(Name) != nullptr; }

    bool TryGetNumberField(const FString& Name, double& Out) const {
        auto V = TryGetField(Name);
        return V && V->TryGetNumber(Out);
    }
    bool TryGetNumberField(const FString& Name, float& Out) const {
        auto V = TryGetField(Name);
        return V && V->TryGetNumber(Out);
    }
    bool TryGetNumberField(const FString& Name, int32& Out) const {
        auto V = TryGetField(Name);
        return V && V->TryGetNumber(Out);
    }
    bool TryGetStringField(const FString& Name, FString& Out) const {
        auto V = TryGetField(Name);
        return V && V->TryGetString(Out);
    }
    bool TryGetBoolField(const FString& Name, bool& Out) const {
        auto V = TryGetField(Name);
        return V && V->TryGetBool(Out);
    }
    bool TryGetArrayField(const FString& Name, const TArray<TSharedPtr<FJsonValue>>*& Out) const {
        auto V = TryGetField(Name);
        if (!V || V->Type != EJson::Array) return false;
        Out = &V->ArrVal;
        return true;
    }
    bool TryGetObjectField(const FString& Name, const TSharedPtr<FJsonObject>*& Out) const {
        auto V = TryGetField(Name);
        if (!V || V->Type != EJson::Object) return false;
        Out = &V->ObjVal;
        return true;
    }
    bool TryGetStringArrayField(const FString& Name, TArray<FString>& Out) const {
        const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
        if (!TryGetArrayField(Name, Arr)) return false;
        Out.Empty();
        for (const auto& Item : *Arr) {
            if (!Item || Item->Type != EJson::String) return false;
            Out.Add(Item->StrVal);
        }
        return true;
    }

    double GetNumberField(const FString& Name) const {
        double Out = 0.0;
        TryGetNumberField(Name, Out);
        return Out;
    }
    FString GetStringField(const FString& Name) const {
        FString Out;
        TryGetStringField(Name, Out);
        return Out;
    }
    bool GetBoolField(const FString& Name) const {
        bool Out = false;
        TryGetBoolField(Name, Out);
        return Out;
    }
    const TArray<TSharedPtr<FJsonValue>>& GetArrayField(const FString& Name) const {
        static const TArray<TSharedPtr<FJsonValue>> Empty;
        const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
        return TryGetArrayField(Name, Arr) ? *Arr : Empty;
    }
    TSharedPtr<FJsonObject> GetObjectField(const FString& Name) const {
        const TSharedPtr<FJsonObject>* Obj = nullptr;
        return TryGetObjectField(Name, Obj) ? *Obj : nullptr;
    }
};

struct FJsonReader {
    std::string Text;
    size_t Pos = 0;

    void SkipWS() {
        while (Pos < Text.size() && std::isspace(static_cast<unsigned char>(Text[Pos]))) ++Pos;
    }
    bool ParseString(FString& Out) {
        SkipWS();
        if (Pos >= Text.size() || Text[Pos] != '"') return false;
        ++Pos;
        std::string S;
        while (Pos < Text.size()) {
            char C = Text[Pos++];
            if (C == '"') { Out = FString(std::move(S)); return true; }
            if (C == '\\' && Pos < Text.size()) {
                char E = Text[Pos++];
                switch (E) {
                    case '"': S.push_back('"'); break;
                    case '\\': S.push_back('\\'); break;
                    case '/': S.push_back('/'); break;
                    case 'n': S.push_back('\n'); break;
                    case 'r': S.push_back('\r'); break;
                    case 't': S.push_back('\t'); break;
                    case 'u': {
                        if (Pos + 4 <= Text.size()) {
                            unsigned int Code = static_cast<unsigned int>(std::strtoul(Text.substr(Pos, 4).c_str(), nullptr, 16));
                            Pos += 4;
                            if (Code < 0x80) S.push_back(static_cast<char>(Code));
                            else if (Code < 0x800) {
                                S.push_back(static_cast<char>(0xC0 | (Code >> 6)));
                                S.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
                            } else {
                                S.push_back(static_cast<char>(0xE0 | (Code >> 12)));
                                S.push_back(static_cast<char>(0x80 | ((Code >> 6) & 0x3F)));
                                S.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
                            }
                        }
                        break;
                    }
                    default: S.push_back(E); break;
                }
            } else {
                S.push_back(C);
            }
        }
        return false;
    }
    TSharedPtr<FJsonValue> ParseValue() {
        SkipWS();
        if (Pos >= Text.size()) return nullptr;
        char C = Text[Pos];
        if (C == '{') {
            ++Pos;
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::Object;
            V->ObjVal = MakeShared<FJsonObject>();
            SkipWS();
            if (Pos < Text.size() && Text[Pos] == '}') { ++Pos; return V; }
            while (Pos < Text.size()) {
                FString Key;
                if (!ParseString(Key)) return nullptr;
                SkipWS();
                if (Pos >= Text.size() || Text[Pos] != ':') return nullptr;
                ++Pos;
                auto Val = ParseValue();
                if (!Val) return nullptr;
                V->ObjVal->Values.Add(Key, Val);
                SkipWS();
                if (Pos < Text.size() && Text[Pos] == ',') { ++Pos; continue; }
                if (Pos < Text.size() && Text[Pos] == '}') { ++Pos; return V; }
                return nullptr;
            }
            return nullptr;
        }
        if (C == '[') {
            ++Pos;
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::Array;
            SkipWS();
            if (Pos < Text.size() && Text[Pos] == ']') { ++Pos; return V; }
            while (Pos < Text.size()) {
                auto Item = ParseValue();
                if (!Item) return nullptr;
                V->ArrVal.Add(Item);
                SkipWS();
                if (Pos < Text.size() && Text[Pos] == ',') { ++Pos; continue; }
                if (Pos < Text.size() && Text[Pos] == ']') { ++Pos; return V; }
                return nullptr;
            }
            return nullptr;
        }
        if (C == '"') {
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::String;
            if (!ParseString(V->StrVal)) return nullptr;
            return V;
        }
        if (Text.compare(Pos, 4, "true") == 0) {
            Pos += 4;
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::Boolean;
            V->BoolVal = true;
            return V;
        }
        if (Text.compare(Pos, 5, "false") == 0) {
            Pos += 5;
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::Boolean;
            V->BoolVal = false;
            return V;
        }
        if (Text.compare(Pos, 4, "null") == 0) {
            Pos += 4;
            auto V = MakeShared<FJsonValue>();
            V->Type = EJson::Null;
            return V;
        }
        // Number
        const char* Start = Text.c_str() + Pos;
        char* End = nullptr;
        double Num = std::strtod(Start, &End);
        if (End == Start) return nullptr;
        Pos = static_cast<size_t>(End - Text.c_str());
        auto V = MakeShared<FJsonValue>();
        V->Type = EJson::Number;
        V->NumVal = Num;
        return V;
    }
};

template <typename CharT = TCHAR>
struct TJsonReaderFactory {
    static TSharedPtr<FJsonReader> Create(const FString& Str) {
        auto R = MakeShared<FJsonReader>();
        R->Text = Str.Data;
        return R;
    }
};

struct FJsonSerializer {
    static bool Deserialize(const TSharedPtr<FJsonReader>& Reader, TSharedPtr<FJsonObject>& OutObj) {
        if (!Reader) return false;
        auto Val = Reader->ParseValue();
        if (!Val || Val->Type != EJson::Object) return false;
        OutObj = Val->ObjVal;
        return true;
    }
    static bool Deserialize(const TSharedPtr<FJsonReader>& Reader, TArray<TSharedPtr<FJsonValue>>& OutArr) {
        if (!Reader) return false;
        auto Val = Reader->ParseValue();
        if (!Val || Val->Type != EJson::Array) return false;
        OutArr = Val->ArrVal;
        return true;
    }
};
