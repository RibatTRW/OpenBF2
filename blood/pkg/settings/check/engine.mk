# Builds `oracle`, the C++ client's own settings classes and console bindings, in the current
# folder. Run from blood/pkg/settings/check: make -f engine.mk WORK=<scratch folder>
# The client's code (DEDICATED=0) in plain 32-bit floats, with no fused multiply-add, as the
# Blood port computes. Symbols the settings paths never reach stay unresolved by design.
CHECK := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
CODE := $(abspath $(CHECK)/../../../../Code/BF2)
WORK ?= work
SRC := \
	Core/ClassManager.cpp Core/ConsoleObjects.cpp Core/ConsoleObjectBase.cpp Core/Debug.cpp \
	Core/Globals.cpp Core/LoadStat.cpp Core/ModuleRegistry.cpp Core/SettingsRepostitory.cpp \
	Core/StringUtil.cpp Core/System.cpp \
	IO/Console/Console.cpp IO/Console/ConsoleCompiler.cpp IO/Console/Manager.cpp \
	IO/File/File.cpp IO/File/FileManager.cpp IO/File/UnixFileSystem.cpp IO/File/UnixFileStream.cpp \
	IO/Stream/MemStream.cpp IO/Module.cpp IO/SettingsManager.cpp \
	Platform/macOS/ClientPaths.cpp \
	Game/AudioSettings.cpp Game/ControlSettings.cpp Game/GameServerSettings.cpp \
	Game/GeneralSettings.cpp Game/GlobalSettings.cpp Game/HapticSettings.cpp Game/MapList.cpp \
	Game/ModInfo.cpp Game/Utility/XMLDocument.cpp \
	Game/VideoSettings.cpp Game/Module.cpp Game/PasswordCodec.cpp \
	Game/GameServer/ServerSettings.cpp \
	Game/LocalProfileManager.cpp Game/LocalProfileManagerDiscovery.cpp Game/LocalProfileManagerFields.cpp \
	Game/LocalProfileManagerInit.cpp Game/LocalProfileManagerOperations.cpp \
	Game/LocalProfileManagerSelection.cpp Game/LocalProfileManagerSuffix.cpp \
	IO/Input/ControlMap.cpp IO/Input/ControlMapManager.cpp IO/Input/InputEnums.cpp IO/Input/InputMapStream.cpp \
	External/TinyXML/tinystr.cpp External/TinyXML/tinyxml.cpp External/TinyXML/tinyxmlerror.cpp \
	External/TinyXML/tinyxmlparser.cpp
OBJECTS := $(addprefix $(WORK)/o/,$(SRC:.cpp=.o))
CXXFLAGS := -std=gnu++14 -O1 -g -w -fno-devirtualize -fno-devirtualize-speculatively -fno-strict-aliasing \
	-fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fno-omit-frame-pointer -fms-extensions \
	-fpermissive -ffunction-sections -fdata-sections -pthread \
	-include$(CODE)/Core/PlatformCompat.h -include$(CODE)/Core/BuildConfig.h \
	-DDEDICATED=0 -DBF2_PLATFORM_POSIX -D_LINUX -D_ITERATOR_DEBUG_LEVEL=0 -DBF2_LINUX_CLIENT=1 \
	-DBF2_STATIC_PLUGINS=1 -DBF2_GFX_DXVK=1 -DBF2_NATIVE_X87=1 \
	-I$(CODE) -I$(CODE)/External/zlib-1.2.3 -I$(CODE)/External/zlib-1.2.3/contrib/minizip \
	-I$(CODE)/External/python-embedded/linux -I$(CODE)/External/python-embedded/py-src-2.3.4/Include

$(WORK)/oracle: $(WORK)/o/oracle.o $(OBJECTS)
	@printf '%s\n' $^ > $(WORK)/objects.txt
	g++ -o $@ @$(WORK)/objects.txt -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -Wl,-z,lazy \
		-no-pie -pthread -lcrypto

$(WORK)/o/oracle.o: $(CHECK)oracle.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@

$(WORK)/o/%.o: $(CODE)/%.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@
