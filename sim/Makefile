# Run from the Core root. Each ABI has its own object and dependency cache.
SRC := Game/Source/T3Hoops
UNITS := $(shell python3 -c 'import json; print(" ".join(json.load(open("sim/sources.json"))))')
FLAGS := -std=c++20 -O2 -Isim/ue_shim -I$(SRC) -Isim -Iexamples -MMD -MP
ifeq ($(ENGINE),wasm)
OUT := build/sim-wasm
CXX := em++
FLAGS += -fno-exceptions
PCH := $(OUT)/CoreMinimal.pch
INCLUDE := -include-pch $(PCH)
LINK := -O2 -fno-exceptions -sNODERAWFS=1 -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH=1 \
        -sINITIAL_MEMORY=67108864 -sSTACK_SIZE=4194304
TARGET := $(OUT)/match.js
ifeq ($(wildcard $(OUT)/match.wasm),)
.PHONY: $(TARGET)
endif
else
OUT := build/sim
FLAGS += -ffp-contract=off
PCH := $(OUT)/CoreMinimal.h.gch
INCLUDE := -include $(OUT)/CoreMinimal.h
TARGET := $(OUT)/match
endif
OBJECTS := $(patsubst %.cpp,$(OUT)/%.o,$(UNITS)) $(OUT)/runner.o

.DELETE_ON_ERROR:
$(TARGET): $(OBJECTS) sim/sources.json
	$(CXX) $(OBJECTS) $(LINK) -o $@

$(OUT):
	mkdir -p $@

$(PCH): sim/ue_shim/CoreMinimal.h sim/Makefile | $(OUT)
	$(CXX) $(FLAGS) -x c++-header $< -o $@

$(OUT)/%.o: $(SRC)/%.cpp $(PCH)
	$(CXX) $(FLAGS) $(INCLUDE) -c $< -o $@

$(OUT)/generated_data_loader.inl: sim/gen_data_loader.py $(SRC)/HoopsData.h $(SRC)/HeroStyle.h $(SRC)/HiddenRatings.h design/LEAGUE_TEAMS.json | $(OUT)
	python3 $< $@

$(OUT)/runner.o: sim/runner.cpp $(PCH) $(OUT)/generated_data_loader.inl
	$(CXX) $(FLAGS) -I$(OUT) $(INCLUDE) -c $< -o $@

-include $(OBJECTS:.o=.d)
