# make            builds build/boot.dol
# make TIMING=1   also reports frame times to the Dolphin log
include $(DEVKITPPC)/wii_rules

SRC     := $(wildcard src/*.cpp) wii/main.cpp
OBJ     := $(SRC:%.cpp=build/%.o)
CXXFLAGS := -std=gnu++17 -O2 -g -Wall -Wextra $(MACHDEP) -I$(LIBOGC_INC) -fno-rtti -fno-exceptions -MMD -MP $(if $(TIMING),-DTIMING)
LDFLAGS  := -g $(MACHDEP) -L$(LIBOGC_LIB) -Wl,-Map,build/kreidebahn.map

build/boot.dol: build/boot.elf
	elf2dol $< $@

build/boot.elf: $(OBJ)
	$(CXX) $^ $(LDFLAGS) -lasnd -lwiiuse -lbte -lfat -logc -lm -o $@

build/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf build
-include $(OBJ:.o=.d)
.PHONY: clean
