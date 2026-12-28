# Builds the C++ side of compare.py: `make -f oracle.mk ROOT=<repository> oracle`, in a folder of its own.
CODE := $(ROOT)/Code/BF2
EXT := $(CODE)/External
SOURCES := IO/BitStream.cpp IO/ZUtil.cpp IO/Stream/MemStream.cpp IO/Stream/SafeStreamUtil.cpp IO/Stream/ZStream.cpp \
	IO/Network/PacketFilter.cpp IO/Network/SocketManager.cpp IO/Network/NetworkLayer/Socket/UDPSocket.cpp \
	IO/Network/ProtocolLayer/NetClient.cpp IO/Network/ProtocolLayer/NetServer.cpp IO/Network/ProtocolLayer/PacketBuffer.cpp \
	IO/Network/ProtocolLayer/PacketQueue.cpp IO/Network/ProtocolLayer/SWConnection.cpp \
	Game/Common/PlayerAction.cpp Game/Common/PlayerActionManager.cpp Game/Common/ClientConnection.cpp \
	Game/GameClient/GameClient.cpp Game/GameLogic/ActionBuffer.cpp \
	Core/Globals.cpp Core/Mutex.cpp Core/Thread.cpp Core/SettingsRepostitory.cpp Core/StringUtil.cpp Core/Debug.cpp Core/System.cpp
ZLIB := inflate inftrees inffast deflate trees adler32 crc32 zutil
OBJECTS := oracle.o $(SOURCES:%.cpp=o/%.o) $(ZLIB:%=o/z/%.o)
CXXFLAGS := -std=gnu++14 -O1 -w -fno-devirtualize -fno-devirtualize-speculatively -fno-strict-aliasing \
	-fwrapv -fno-delete-null-pointer-checks -ffp-contract=off -fno-omit-frame-pointer -fms-extensions \
	-fpermissive -ffunction-sections -fdata-sections -pthread \
	-include$(CODE)/Core/PlatformCompat.h -include$(CODE)/Core/BuildConfig.h \
	-DDEDICATED=0 -DBF2_PLATFORM_POSIX -D_LINUX -D_ITERATOR_DEBUG_LEVEL=0 -DBF2_STATIC_PLUGINS=1 \
	-DBF2_NATIVE_X87=1 -DBF2_LINUX_CLIENT=1 -DBF2_GFX_DXVK=1 \
	-I$(CODE) -I$(EXT)/python-embedded/linux -I$(EXT)/python-embedded/py-src-2.3.4/Include \
	-I$(EXT)/zlib-1.2.3 -I$(EXT)/zlib-1.2.3/contrib/minizip
oracle: $(OBJECTS)
	g++ -o $@ $^ -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -Wl,-z,lazy -no-pie -pthread
oracle.o: $(ROOT)/blood/pkg/net/check/oracle.cpp
	g++ $(CXXFLAGS) -c $< -o $@
o/%.o: $(CODE)/%.cpp
	@mkdir -p $(@D)
	g++ $(CXXFLAGS) -c $< -o $@
o/z/%.o: $(EXT)/zlib-1.2.3/%.c
	@mkdir -p $(@D)
	gcc -std=gnu89 -O2 -w -c $< -o $@
