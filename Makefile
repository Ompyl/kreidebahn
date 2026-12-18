# make            builds build/boot.dol
# make TIMING=1   also reports frame times to the Dolphin log
include $(DEVKITPPC)/wii_rules

# make UPDATE_URL=http://...  asks another server for updates
UPDATE_URL ?= https://github.com/Ompyl/kreidebahn/releases/latest/download/
VERSION := $(shell sed -n 's/.*<version>\(.*\)<.*/\1/p' meta/meta.xml)

SRC     := $(wildcard src/*.cpp) $(wildcard wii/*.cpp)
OBJ     := $(SRC:%.cpp=build/%.o)
CXXFLAGS := -std=gnu++17 -O2 -g -Wall -Wextra $(MACHDEP) -I$(LIBOGC_INC) -DVERSION='"$(VERSION)"' -DUPDATE_URL='"$(UPDATE_URL)"' -fno-rtti -fno-exceptions -MMD -MP $(if $(TIMING),-DTIMING)
LDFLAGS  := -g $(MACHDEP) -L$(LIBOGC_LIB) -Llib/wolfssl -Wl,-Map,build/kreidebahn.map -Wl,-wrap,parse_event

build/boot.dol: build/boot.elf
	elf2dol $< $@

build/boot.elf: $(OBJ)
	$(CXX) $^ $(LDFLAGS) -lwolfssl -lasnd -lwiiuse -lbte -lfat -logc -lm -o $@

build/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf build
-include $(OBJ:.o=.d)
.PHONY: clean
