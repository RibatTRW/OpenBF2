# Builds the C++ SwiffHost oracle in the current folder. Run from the check folder:
# make -f engine.mk WORK=<scratch folder>
CHECK := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
CODE := $(abspath $(CHECK)/../../../../../Code/BF2)
WORK ?= work
SRC := Menu/SwiffHost.cpp Menu/SwiffHostEndOfRound.cpp Game/MapList.cpp
OBJECTS := $(addprefix $(WORK)/o/,$(SRC:.cpp=.o))
CXXFLAGS := -std=gnu++14 -O1 -g -w -fno-devirtualize -fno-devirtualize-speculatively \
	-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -ffp-contract=off \
	-fno-omit-frame-pointer -fms-extensions -fpermissive -ffunction-sections -fdata-sections \
	-pthread -include$(CODE)/Core/PlatformCompat.h -include$(CODE)/Core/BuildConfig.h \
	-DDEDICATED=0 -DBF2_PLATFORM_POSIX -D_LINUX -D_ITERATOR_DEBUG_LEVEL=0 -DBF2_LINUX_CLIENT=1 \
	-DBF2_STATIC_PLUGINS=1 -DBF2_GFX_DXVK=1 -DBF2_NATIVE_X87=1 \
	-I$(CODE) -I$(CODE)/External/zlib-1.2.3 -I$(CODE)/External/zlib-1.2.3/contrib/minizip \
	-I$(CODE)/External/python-embedded/linux -I$(CODE)/External/python-embedded/py-src-2.3.4/Include

$(WORK)/oracle: $(WORK)/o/oracle.o $(OBJECTS)
	@printf '%s\n' $^ > $(WORK)/objects.txt
	g++ -o $@ @$(WORK)/objects.txt -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all \
		-Wl,-z,lazy -no-pie -pthread

$(WORK)/o/oracle.o: $(CHECK)oracle.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@

$(WORK)/o/%.o: $(CODE)/%.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@
