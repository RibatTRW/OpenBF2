# Builds `engine`, the program that walks the C++ engine's soldier, in the current folder.
# usage: make -j8 -f <this file>
# The client's code (DEDICATED=0) in plain 32-bit floats, with no fused multiply-add, as the Blood port computes.
# The engine names functions this program never reaches and does not build, so the linker leaves
# them out; reaching one ends the program.
CHECK := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
CODE := $(abspath $(CHECK)/../../../../Code/BF2)
EXT := $(CODE)/External
WHOLE := Animation/BoneAnimation Game/GameLogic Game/Objects Physics Scene/Object
FLAT := Core Game/Utility IO IO/File IO/Stream Math
SOURCES := $(shell cd $(CODE) && find $(WHOLE) -name '*.cpp' ! -name SoldierHapticProfile.cpp; cd $(CODE) && find $(FLAT) -maxdepth 1 -name '*.cpp' ! -name 'Dll*' ! -name 'Win32*') \
	Sound/BfSound.cpp IO/Network/NetworkableBase.cpp IO/Network/INetworkable.cpp IO/Network/NetworkManager.cpp Game/Common/PlayerAction.cpp
OBJECTS := $(SOURCES:%.cpp=o/%.o)
CXXFLAGS := -std=gnu++14 -O1 -w -fno-devirtualize -fno-devirtualize-speculatively -fno-strict-aliasing \
	-fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fno-omit-frame-pointer -fms-extensions \
	-fpermissive -ffunction-sections -fdata-sections -pthread \
	-include$(CODE)/Core/PlatformCompat.h -include$(CODE)/Core/BuildConfig.h \
	-DDEDICATED=0 -DBF2_PLATFORM_POSIX -D_LINUX -D_ITERATOR_DEBUG_LEVEL=0 -DBF2_LINUX_CLIENT=1 \
	-DBF2_STATIC_PLUGINS=1 -DBF2_GFX_DXVK=1 -DBF2_NATIVE_X87=1 \
	-I$(CODE) -I$(EXT)/python-embedded/linux -I$(EXT)/python-embedded/py-src-2.3.4/Include \
	-I$(EXT)/zlib-1.2.3 -I$(EXT)/zlib-1.2.3/contrib/minizip

engine: o/engine.o o/absent.o $(OBJECTS)
	$(file >objects.txt,$^)
	g++ -o $@ @objects.txt -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -Wl,-z,lazy \
		-no-pie -pthread -lz

o/engine.o o/absent.o: o/%.o: $(CHECK)%.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@

o/%.o: $(CODE)/%.cpp
	@mkdir -p $(@D)
	@g++ $(CXXFLAGS) -c $< -o $@
