"""Generate the Core table reader from native row definitions at build time."""
import json
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
hoops_data = (root / "Game/Source/T3Hoops/HoopsData.h").read_text(encoding="utf-8")

# Read top-level data structs and their single-line member declarations
structs = {}
lines = hoops_data.splitlines()
i = 0
while i < len(lines):
    m = re.match(r"^\s*struct\s+(\w+)\b", lines[i])
    if m:
        name = m.group(1)
        fields = []
        depth = 0
        started = False
        while i < len(lines):
            line = lines[i]
            depth += line.count("{") - line.count("}")
            if "{" in line:
                started = True
            pm = re.search(r"^\s*([\w:<>]+(?:\s*<\s*[\w:\s,*<>]+\s*>)?)\s+(\w+)\s*(?=[;={])", line)
            if pm and depth == 1:
                ftype = re.sub(r"\s+", " ", pm.group(1).strip())
                fname = pm.group(2).strip()
                fields.append((ftype, fname))
            if started and depth == 0:
                break
            i += 1
        structs[name] = fields
    i += 1

out = []
out.append("// Auto-generated from Game/Source/T3Hoops/HoopsData.h by gen_data_loader.py")
out.append("#pragma once")
out.append("")

def emit_field_assign(var, ftype, fname, obj_expr="Obj"):
    if ftype in ("float", "double", "int32", "int"):
        return f'    if (auto V = {obj_expr}->TryGetField(TEXT("{fname}"))) {{ double N=0; if (V->TryGetNumber(N)) {var}.{fname} = static_cast<{ftype}>(N); }}'
    if ftype == "bool":
        return f'    if (auto V = {obj_expr}->TryGetField(TEXT("{fname}"))) {{ bool B=false; double N=0; if (V->TryGetBool(B)) {var}.{fname} = B; else if (V->TryGetNumber(N)) {var}.{fname} = (N != 0.0); }}'
    if ftype == "FString":
        return f'    if (auto V = {obj_expr}->TryGetField(TEXT("{fname}"))) {{ FString S; if (V->TryGetString(S)) {var}.{fname} = S; }}'
    if ftype == "FName":
        return f'    if (auto V = {obj_expr}->TryGetField(TEXT("{fname}"))) {{ FString S; if (V->TryGetString(S)) {var}.{fname} = FName(S); }}'
    if ftype in ("FAbilityCopy", "FBlockOverride"):
        return f'    if (auto V = {obj_expr}->TryGetField(TEXT("{fname}"))) {{ if (V->Type == EJson::Object && V->ObjVal) Load{ftype}({var}.{fname}, *V->ObjVal); }}'
    return None

for sname in ("FBlockOverride", "FAbilityCopy", "FAthleteRow"):
    out.append(f"inline void Load{sname}({sname}& Out, const FJsonObject& Obj) {{")
    for ftype, fname in structs.get(sname, []):
        stmt = emit_field_assign("Out", ftype, fname, "(&Obj)")
        if stmt:
            out.append(stmt)
    out.append("}")
    out.append("")

# Flat section loader for AI_TUNING.json
section_structs = [
    "FHoopsDecision", "FHoopsDrive", "FHoopsShot", "FHoopsPass",
    "FHoopsPartner", "FHoopsDefense", "FHoopsAbility", "FHoopsVerification",
    "FHoopsSharedReference"
]
out.append("""
inline bool ReadRule(const TArray<float>* Values, float& Out) {
    if (!Values || Values->Num() != 1) return false;
    Out = (*Values)[0];
    return true;
}
inline bool ReadRule(const TArray<float>* Values, TArray<float>& Out, bool Paired = true) {
    if (!Values || !Values->Num() || (Paired && Values->Num() % 2)) return false;
    Out = *Values;
    return true;
}
""")
for sname in section_structs:
    out.append(f"inline bool LoadSection_{sname}(const TMap<FName, TArray<float>>& Values, {sname}& Out) {{")
    checks = []
    for ftype, fname in structs[sname]:
        if fname == "Lineup":
            continue
        assert ftype in ("float", "TArray<float>"), (sname, fname)
        option = ", false" if fname == "AnglesDeg" else ""
        checks.append(f'ReadRule(Values.Find(FName("{fname}")), Out.{fname}{option})')
    out.append("    return " + " &&\n           ".join(checks) + ";")
    out.append("}")
    out.append("")

# Flat float setter for FCourtRules (for ROUND3_TUNING.json Crossover fields)
out.append("inline bool SetCourtRuleFloat(FCourtRules& Rules, const FName& Name, float Value) {")
for ftype, fname in structs.get("FCourtRules", []):
    if ftype == "float":
        out.append(f'    if (Name == FName("{fname}")) {{ Rules.{fname} = Value; return true; }}')
out.append("    return false;")
out.append("}")
out.append("")

# League guests inherit a kit, but own their identities and visible ratings.
teams = json.loads((root / "design/LEAGUE_TEAMS.json").read_text(encoding="utf-8-sig"))
guests = {p["id"]: p for team in teams for p in team["players"] if "ratings" in p}
if set(guests) != {"kira", "roxy"}:
    raise ValueError("Update the guest kit mappings in sim/host.h")
out.append("inline void LoadGuestProfile(FAthleteRow& row) {")
for key, guest in guests.items():
    out.append(f'    if (row.Id == "{key}") {{')
    out.append(f'        row.DisplayName = row.FullName = {json.dumps(guest["name"])};')
    out.append(f'        row.UltimateName = {json.dumps(guest["ult"])};')
    out.append(f'        row.JerseyNumber = {json.dumps(str(guest["number"]))};')
    for field in ("Pace", "Handle", "Finish", "Range", "Steal", "Block", "Power"):
        value = guest["ratings"][field]
        if type(value) is not int or not 0 <= value <= 100:
            raise ValueError(f"Invalid {field} for {key}")
        out.append(f'        row.{field} = {value};')
    out.append("    }")
out.append("}")

dest = Path(sys.argv[1])
dest.write_text("\n".join(out), encoding="utf-8")
print(f"Generated {dest} ({len(out)} lines, {len(structs)} structs parsed)")
