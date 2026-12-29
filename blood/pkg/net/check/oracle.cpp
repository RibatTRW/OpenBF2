// Runs the game's own network classes from a script on standard input and prints every field after each
// call. `blood run net script` prints the same lines from the Blood classes; compare.py compares them.
// The system calls below stand in for the network and the clock, so UDPSocket.cpp runs as it is.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <vector>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#define private public
#define protected public
#include "Core/Debug.h"
#include "IO/BitStream.h"
#include "IO/Network/ProtocolLayer/NetClient.h"
#include "IO/Network/ProtocolLayer/PacketBuffer.h"
#include "IO/Network/ProtocolLayer/PacketQueue.h"
#include "IO/Network/ProtocolLayer/SWConnection.h"
#include "IO/Network/NetworkLayer/Socket/UDPSocket.h"
#include "IO/Network/NetworkManager.h"
#include "IO/Network/SocketManager.h"
#include "IO/Stream/MemStream.h"
#include "IO/Stream/SafeStreamUtil.h"
#include "IO/Stream/ZStream.h"
#include "Core/SettingsRepostitory.h"
#include "Core/System.h"
#include "Game/Common/ClientConnection.h"
#include "Game/Common/DataBlockManager.h"
#include "Game/Common/GameEvent.h"
#include "Game/Common/GameEventManager.h"
#include "Game/GameEvents/ConnectionTypeEvent.h"
#include "Game/Common/PlayerAction.h"
#include "Game/Common/PlayerActionManager.h"
#include "Game/Common/StringManager.h"
#include "Game/GameClient/GameClient.h"
#include "Game/GameLogic/ActionBuffer.h"
#include "IO/Input/PlayerInput.h"
#undef private
#undef protected

using namespace dice::hfe;
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;

// What the game never set reads as 0, on both sides.
void* operator new(size_t n) { return calloc(1, n ? n : 1); }
void* operator new[](size_t n) { return calloc(1, n ? n : 1); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return calloc(1, n ? n : 1); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return calloc(1, n ? n : 1); }
void operator delete(void* p) noexcept { free(p); }
void operator delete[](void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

namespace {
struct Datagram { sockaddr_in from; std::string bytes; };
std::deque<Datagram> arriving;
long long nowUs = 1000000;
bool sendFails;
u64 sentHash;
u32 sentCount;
u64 fnv(u64 h, const void* p, size_t n)
{
    const u8* b = static_cast<const u8*>(p);
    while (n--) { h ^= *b++; h *= 1099511628211ull; }
    return h;
}
const u64 kStart = 14695981039346656037ull;
u64 fnv32(u64 h, u32 v) { return fnv(h, &v, 4); }
}

extern "C" {
int socket(int, int, int) noexcept { return 77; }
int bind(int, const struct sockaddr*, socklen_t) noexcept { return 0; }
int fcntl(int, int, ...) { return 0; }
int close(int) { return 0; }
int gettimeofday(struct timeval* t, void*) noexcept { t->tv_sec = nowUs / 1000000; t->tv_usec = nowUs % 1000000; return 0; }
ssize_t sendto(int, const void* p, size_t n, int, const struct sockaddr* to, socklen_t)
{
    if (sendFails) return -1;
    const sockaddr_in* a = reinterpret_cast<const sockaddr_in*>(to);
    sentHash = fnv32(sentHash, a->sin_addr.s_addr);
    sentHash = fnv32(sentHash, ntohs(a->sin_port));
    sentHash = fnv32(sentHash, static_cast<u32>(n));
    sentHash = fnv(sentHash, p, n);
    ++sentCount;
    return n;
}
ssize_t recvfrom(int, void* p, size_t n, int, struct sockaddr* from, socklen_t*)
{
    if (arriving.empty()) return -1;
    const Datagram d = arriving.front();
    arriving.pop_front();
    if (from) memcpy(from, &d.from, 16);
    n = std::min(n, d.bytes.size());
    memcpy(p, d.bytes.data(), n);
    return n;
}
ssize_t recv(int fd, void* p, size_t n, int flags) { return recvfrom(fd, p, n, flags, 0, 0); }
}

// The anti-cheat program is not there. The parts of a packet for events and objects have nothing to say.
void PbClientInitialize(void*) {}
void PbClientConnect() {}
namespace dice { namespace hfe {
void DataBlockManager::update() {}
void StringManager::update() {}
bool GameEventManager::addEvent(GameEvent*) { return true; }
GameEvent::GameEvent() {}
ConnectionTypeEvent::ConnectionTypeEvent(ConnectionType) {}
} }

namespace {
struct Nothing : IStreamManager
{
    int id;
    void addRef() override {}
    int getRef() override { return 1; }
    int release() override { return 1; }
    void* queryInterface(unsigned int) const override { return 0; }
    int getStreamManagerId() const override { return id; }
    void setStreamManagerId(int i) override { id = i; }
    bool processReceivedPacket(io::BitStream*) override { return true; }
    void handlePacketStatus(PacketStatus&, bool&) override {}
    unsigned int transmit(io::BitStream* s, PacketStatus&, unsigned int) override
    {
        unsigned int none = 0;
        s->writeBits(&none, 1);
        return 1;
    }
    void setConnectionId(int) override {}
    int getConnectionId() override { return 0; }
    int getError() override { return 0; }
};

// A player of whom only the queue of actions is asked: every virtual call answers with it. Its address
// is odd in the lowest byte, so "is remote" reads as yes, as for any player without local prediction.
struct Player { void** table; };
alignas(16) char queueMemory[sizeof(ActionBuffer) + 16];
ActionBuffer* actionQueue;
void* anyCall() { return actionQueue; }
void* table[256];
Player player;

std::string unhex(const std::string& s)
{
    std::string out;
    if (s == "-") return out;
    for (size_t i = 0; i + 1 < s.size(); i += 2) out += static_cast<char>(strtoul(s.substr(i, 2).c_str(), 0, 16));
    return out;
}
void out(u32 v) { printf(" %x", v); }
void out(float v) { u32 b; memcpy(&b, &v, 4); out(b); }
void outd(double v) { u64 b; memcpy(&b, &v, 8); printf(" %llx", b); }
void outh(u64 v) { printf(" %llx", v); }
float number(std::istream& in) { u32 b; in >> std::hex >> b >> std::dec; float f; memcpy(&f, &b, 4); return f; }

io::BitStream* bits;
u8* bitBytes;

void showStream(io::BitStream* s, u32 bytes)
{
    out(s->m_sizeBytes); out(s->m_bitLimit); out(s->m_readBitPos); out(s->m_bitPos); out(s->m_highWaterBits);
    out(u32(s->m_error)); out(u32(s->m_errorCode)); out(s->m_writePosition); out(u32(s->m_readWriteSwitch2));
    out(u32(s->m_readWriteSwitch)); out(u32(s->m_canResetWritePosition)); out(u32(s->m_hasCompressionVector)); out(s->getRemainingBitCapacity());
    for (int i = 0; i < 3; ++i) out(s->m_compressionVector[i]);
    outh(fnv(kStart, s->m_buffer, bytes));
}

void showAction(const PlayerAction& a)
{
    out(u32(a.m_inputIndex));
    for (int i = 0; i < 6; ++i) out(u32(int(a.m_axis[i])));
    out(a.m_buttonMaskLow); out(a.m_buttonMaskHigh); out(u32(a.m_flag));
}

void doBits(std::istream& in)
{
    std::string op;
    in >> op;
    u32 r = 0;
    if (op == "start") {
        u32 size, limit; in >> size >> limit;
        bits->setBuffer(bitBytes, size); bits->m_bitLimit = limit; bits->setBitSize(0);
    } else if (op == "open") {
        std::string b; in >> b; b = unhex(b);
        memcpy(bitBytes, b.data(), b.size());
        bits->setBuffer(bitBytes, b.size()); bits->setReadMode();
    } else if (op == "data") {
        std::string b; in >> b; b = unhex(b); r = bits->setData(reinterpret_cast<u8*>(&b[0]), b.size());
    } else if (op == "size") { u32 n; in >> n; bits->setBitSize(n);
    } else if (op == "limit") { in >> bits->m_bitLimit;
    } else if (op == "put") { u32 v, n; in >> v >> n; r = bits->writeBits(&v, n);
    } else if (op == "take") { u32 n, v = 0; in >> n; bits->readBits(&v, n); r = v;
    } else if (op == "puts") { std::string b; u32 n; in >> b >> n; b = unhex(b); r = bits->writeBits(&b[0], n);
    } else if (op == "takes") {
        u32 n; in >> n; u8 b[256] = {}; r = bits->readBits(b, n); outh(fnv(kStart, b, 256));
    } else if (op == "skip") { u32 n; in >> n; r = bits->skipBits(n);
    } else if (op == "read") { bits->setReadMode();
    } else if (op == "write") { bits->setWriteMode();
    } else if (op == "go") { io::BSPosition p; in >> p.m_position >> p.m_readWriteSwitch; r = bits->setPosition(p);
    } else if (op == "back") { io::BSPosition p; in >> p.m_position >> p.m_readWriteSwitch; r = bits->setWritePosition(p);
    } else if (op == "return") { r = bits->m_canResetWritePosition; if (r) bits->resetWritePosition();
    } else if (op == "forget") { bits->clearError();
    } else if (op == "clear") { bits->clear();
    } else if (op == "origin") { Vec3 v; v.x = number(in); v.y = number(in); v.z = number(in); bits->setCompressionVector(v);
    } else if (op == "noorigin") { bits->resetCompressionVector();
    } else if (op == "vec" || op == "getvec") {
        u32 kind; in >> kind;
        float scale = number(in);
        Vec3 from; from.x = number(in); from.y = number(in); from.z = number(in);
        if (op == "vec") {
            Vec3 v; v.x = number(in); v.y = number(in); v.z = number(in);
            if (kind == 0) bits->writeCompressedVector(v, from, scale);
            else if (kind == 1) bits->writeHighCompressedVector(v, from, scale);
            else bits->writeCompressedVector2(v, from, scale);
        } else {
            Vec3 v;
            if (kind == 0) v = bits->readCompressedVector(from, scale);
            else if (kind == 1) v = bits->readHighCompressedVector(from, scale);
            else v = bits->readCompressedVector2(from, scale);
            out(v.x); out(v.y); out(v.z);
        }
    } else if (op == "dir") { u32 n; in >> n; Vec3 v; v.x = number(in); v.y = number(in); v.z = number(in); bits->writeNormalVector(v, n);
    } else if (op == "getdir") { u32 n; in >> n; Vec3 v = bits->readNormalVector(n); out(v.x); out(v.y); out(v.z);
    } else if (op == "shrink") {
        u32 n; in >> n; Vec3 v; v.x = number(in); v.y = number(in); v.z = number(in);
        v = bits->shrinkNormalVector(v, n); out(v.x); out(v.y); out(v.z);
    } else if (op == "turn" || op == "turn3") {
        u32 n; in >> n; Quat q; q.x = number(in); q.y = number(in); q.z = number(in); q.w = number(in);
        if (op == "turn") bits->writeUnitQuaternion(q, n); else bits->writeUnitQuaternion3Comp(q, n);
    } else if (op == "getturn" || op == "getturn3") {
        u32 n; in >> n;
        Quat q = op == "getturn" ? bits->readUnitQuaternion(n) : bits->readUnitQuaternion3Comp(n);
        out(q.x); out(q.y); out(q.z); out(q.w);
    } else abort();
    out(r);
    showStream(bits, 512);
}

PlayerActionManager* manager;
io::PlayerInput input;
PlayerAction action;

void newManager()
{
    // Room behind it for the actions it writes past its six when a message brings more.
    manager = new (calloc(1, sizeof(PlayerActionManager) + 9 * sizeof(PlayerAction))) PlayerActionManager;
    manager->setStreamManagerId(0);
    manager->m_player = reinterpret_cast<world::IPlayer*>(&player);
}

void doActions(std::istream& in)
{
    std::string op;
    in >> op;
    u32 r = 0;
    if (op == "new") { newManager();
    } else if (op == "input") {
        std::string mapped; u32 flag, n; in >> mapped >> flag >> n;
        input.mappingFlags = strtoull(mapped.c_str(), 0, 16); input.flag = flag;
        while (n--) { u32 i; in >> i; input.inputs[i] = number(in); }
    } else if (op == "set") { in >> action.m_inputIndex; action.set(input);
    } else if (op == "add") { manager->add(action);
    } else if (op == "get") {
        io::PlayerInput back; memset(&back, 0, sizeof back); back.mappingFlags = input.mappingFlags;
        action.get(back); outh(fnv(kStart, back.inputs, 256)); outh(back.mappingFlags); out(u32(back.flag));
    } else if (op == "player") { u32 on; in >> on; manager->m_player = on ? reinterpret_cast<world::IPlayer*>(&player) : 0;
    } else if (op == "behind") { in >> manager->m_playerInterpolationTime;
    } else if (op == "write") {
        u32 budget; in >> budget; PacketStatus status; memset(&status, 0, sizeof status);
        r = manager->transmit(bits, status, budget); out(status.m_streamManagerMask);
    } else if (op == "read") {
        actionQueue->m_entries.clear();
        r = manager->processReceivedPacket(bits);
        out(u32(actionQueue->m_entries.size()));
        for (std::list<ActionBufferEntry>::iterator i = actionQueue->m_entries.begin(); i != actionQueue->m_entries.end(); ++i)
            showAction(i->m_action);
    } else if (op == "send") { r = action.writeToStream(bits);
    } else if (op == "take") { PlayerAction a; memset(&a, 0, sizeof a); r = a.readFromStream(bits); if (r) showAction(a);
    } else abort();
    out(r);
    showAction(action);
    for (int i = 0; i < 3; ++i) showAction(manager->m_sendActions[i]);
    out(u32(manager->m_sendActionCount)); out(u32(manager->m_playerInterpolationTime)); out(u32(manager->m_error));
    out(u32(manager->m_recvActionHighWater));
    showStream(bits, 512);
}

template <class Ring> void showRing(Ring* r, bool whole)
{
    out(r->m_count); out(r->m_tail); out(r->m_head);
    u64 h = kStart;
    for (u32 i = 0; i < r->m_capacity; ++i) {
        const io::Packet& p = r->m_packets[i];
        h = fnv32(h, p.size); h = fnv32(h, p.currBytePositionBitStream); h = fnv32(h, p.dword8);
        h = fnv32(h, p.connectionEventType); h = fnv32(h, p.dword10);
    }
    outh(h);
    if (whole) outh(fnv(kStart, r->m_payload, r->m_capacity * 1472));
}

io::NetClient* client;
io::BitStream* message;
ClientConnection* sender;
GameClient* game;
double statsZero[8];
u32 line;

void showClient()
{
    io::NetClient& c = *client;
    io::SWConnection& k = *c.m_connection;
    out(u32(k.m_handshakeState)); out(u32(k.m_connectionId));
    if (k.m_address.sockaddr[0]) outh(fnv(kStart, k.m_address.sockaddr + 2, 6)); else outh(0);
    out(k.m_dword48); out(k.m_remotePacketCounter); out(k.m_delayScaleFactor); out(k.m_dword50); out(u32(k.m_localPacketCounter));
    out(k.m_dword58); out(k.m_dword5C); out(k.m_dword60); out(k.m_dword64); out(k.m_dword68); out(k.m_dword6C);
    out(k.m_dword70); out(k.m_dword74); out(k.m_dword78); out(k.m_handshakeStampMs); out(k.m_lastPingSentMs);
    out(k.m_dword88); out(k.m_dword8C); out(k.m_dword90); out(k.m_dword94); out(k.m_dword98);
    out(u32(k.m_byte30)); out(k.m_dword2C); out(k.m_dword34);
    out(u32(k.m_ackWindow.size()));
    u64 h = kStart;
    for (size_t i = 0; i < k.m_ackWindow.size(); ++i) h = fnv32(h, k.m_ackWindow[i]);
    outh(h);
    showRing(k.m_recvBuffer, line % 256 == 0);
    showRing(k.m_sendBuffer, line % 32 == 0);
    out(u32(c.m_connectionId)); out(u32(c.m_timeBase)); out(c.m_requestSentMs); out(u32(c.m_mustSendRequest)); out(u32(c.m_connectAttemptsLeft));
    out(u32(c.m_syncClock)); out(u32(c.m_pingRingFull)); out(u32(c.m_pingSampleIndex)); out(u32(c.m_pingLow)); out(u32(c.m_pingMedian));
    out(u32(c.m_pingHigh)); out(u32(c.m_clockAdjustThreshold)); out(c.m_pingInterval);
    outh(fnv(kStart, c.m_pingSamples, 128));
    out(c.m_dataPacket.size); out(c.m_dataPacket.currBytePositionBitStream); out(c.m_dataPacket.dword8);
    out(c.m_dataPacket.connectionEventType); out(c.m_dataPacket.dword10);
    outh(fnv(kStart, c.m_dataPacket.pvoid14, 1473)); outh(fnv(kStart, c.m_packetOutBuffer, 1473));
    outh(fnv(kStart, c.m_disconnectText.data(), c.m_disconnectText.size()));
    out(u32(c.m_packetFilter.m_agents[0]->m_packetList.size()));
    h = kStart;
    for (std::list<io::StoredPacket>::iterator i = c.m_packetFilter.m_agents[0]->m_packetList.begin(); i != c.m_packetFilter.m_agents[0]->m_packetList.end(); ++i) {
        h = fnv(h, i->data, i->size); h = fnv(h, i->name, strlen(i->name));
    }
    outh(h);
    out(u32(c.m_socket != 0)); out(c.m_socket ? c.m_socket->m_packetsSent : 0u);
    out(sentCount); outh(sentHash);
    out(c.elapsedMs()); out(u32(c.getTime()));
}

void newClient()
{
    client = new io::NetClient;
    client->init(false);
}

void doClient(std::istream& in)
{
    std::string op;
    in >> op;
    u32 r = 0;
    if (op == "new") { newClient(); arriving.clear();
    } else if (op == "connect") {
        u32 wait, version; std::string password, again; in >> wait >> version >> password >> again;
        client->setVersion(version);
        r = client->connect("127.0.0.1", 16697, false, password == "-" ? "" : password, wait, again == "-" ? "" : again, false);
    } else if (op == "time") { long long us; in >> us; nowUs += us;
    } else if (op == "in") {
        std::string b; u32 port; in >> port >> b; Datagram d; memset(&d.from, 0, 16);
        d.from.sin_family = AF_INET; d.from.sin_port = htons(port); d.from.sin_addr.s_addr = htonl(0x7F000001);
        d.bytes = unhex(b); arriving.push_back(d);
    } else if (op == "update") { r = client->_update(0);
    } else if (op == "pump") { do r = client->_update(0); while (r != 8 && r != 14); r = 0;
    } else if (op == "receive") {
        // The rule both sides follow for a payload said to be longer than its packet is that Blood
        // refuses it; what C++ hands out then lies behind the packet.
        io::Packet* p = client->m_connection->m_recvBuffer->getFront();
        bool beyond = false;
        if (p && p->connectionEventType == 0 && p->size) {
            const u8* at = static_cast<const u8*>(p->pvoid14) + p->currBytePositionBitStream;
            beyond = p->currBytePositionBitStream + 2 > p->size
                || p->currBytePositionBitStream + 2 + (at[0] | at[1] << 8) > p->size;
        }
        r = client->receive(message);
        if (beyond) { printf(" beyond"); r = 9; message->setBuffer(bitBytes, 0); }
        else if (r) message->setBuffer(bitBytes, 0);
        out(message->m_sizeBytes); outh(fnv(kStart, message->m_buffer, message->m_sizeBytes));
    } else if (op == "queue") { std::string b; in >> b; b = unhex(b); r = client->bufferPacket(reinterpret_cast<u8*>(&b[0]), b.size(), 0);
    } else if (op == "send") { r = client->send();
    } else if (op == "close") { u32 reason; in >> reason; r = client->closeConnection(reason);
    } else if (op == "delivery") { bool d = false; r = client->getPacketDeliveryStatus(d); out(u32(d));
    } else if (op == "traffic") {
        io::ConnectionStatus s; memset(&s, 0, sizeof s);
        r = client->getConnectionStatus(s);
        out(s.bytesSentPerSecond); out(s.bytesReceivedPerSecond); out(s.packetsSentPerSecond); out(s.packetsReceivedPerSecond);
        out(s.packetsLostReceivePerSecond); out(s.packetsLostSendPerSecond); out(u32(s.ping));
    } else if (op == "sendfails") { u32 on; in >> on; sendFails = on;
    } else if (op == "measure") { u32 on; in >> on; client->setStatsGatheringEnabled(on);
    } else if (op == "speed") { u32 t; in >> t; game->setConnectionType(t);
    } else if (op == "step") {
        u32 steps; in >> steps; float dt = number(in); game->m_netClient = client; game->transmit(steps, dt);
    } else if (op == "newsender") {
        sender->m_sentData = false; sender->m_packetStatuses.clear(); sender->m_dword78 = 0; sender->m_timer1C = 0;
        sender->m_dword14 = 20; sender->m_packetSizeOverride = 1400; sender->m_curPingIndex = 0; sender->m_pingValue = 0; sender->m_connectionType = 0;
    } else abort();
    out(r);
    showClient();
    out(u32(sender->m_connectionType)); out(u32(sender->m_dword14)); out(u32(sender->m_packetSizeOverride)); out(sender->m_timer1C);
    out(u32(sender->m_sentData)); out(u32(sender->m_dword78)); out(u32(sender->m_packetStatuses.size())); out(u32(sender->m_curPingIndex));
    outh(fnv(kStart, sender->m_pingSamples, 128)); outd(sender->m_pingValue);
    showStream(sender->m_bitStream, 1024);
}

io::MemStream* memory;

// MemStream has IStream twice.
io::IStream* face() { return static_cast<io::IMemStream*>(memory); }

void doMemory(std::istream& in)
{
    std::string op;
    in >> op;
    u32 r = 0;
    if (op == "new") { memory = new io::MemStream;
    } else if (op == "write") { std::string b; in >> b; b = unhex(b); r = memory->write(b.data(), b.size());
    } else if (op == "read") { u32 n; in >> n; std::string b(n, '\0'); r = memory->read(&b[0], n); outh(fnv(kStart, b.data(), n));
    } else if (op == "skip") { u32 n; in >> n; r = memory->skip(n);
    } else if (op == "seek") { int from, by; in >> from >> by; r = memory->seek(static_cast<io::SeekOrigin>(from), by);
    } else if (op == "size") { u32 n; in >> n; memory->setSize(n);
    } else if (op == "room") { u32 n; in >> n; memory->setMaxSize(n);
    } else if (op == "limit") { u32 n; in >> n; memory->setSizeLimit(n);
    } else if (op == "clear") { memory->clear();
    } else if (op == "number") {
        u32 bytes; u64 v; in >> bytes >> std::hex >> v >> std::dec;
        r = bytes == 1 ? io::safeWrite(face(), static_cast<u8>(v)) : bytes == 2 ? io::safeWrite(face(), static_cast<unsigned short>(v))
            : bytes == 4 ? io::safeWrite(face(), static_cast<u32>(v)) : io::safeWrite(face(), v);
    } else if (op == "getnumber") {
        u32 bytes; in >> bytes; u8 a = 0; unsigned short b = 0; u32 c = 0; u64 d = 0;
        r = bytes == 1 ? io::safeRead(face(), a) : bytes == 2 ? io::safeRead(face(), b) : bytes == 4 ? io::safeRead(face(), c) : io::safeRead(face(), d);
        outh(r ? a + b + c + d : 0);
    } else if (op == "text") { std::string b; in >> b; r = io::safeWrite(face(), unhex(b));
    } else if (op == "gettext") { std::string s; r = io::safeRead(face(), s); outh(r ? fnv(kStart, s.data(), s.size()) : 0);
    } else if (op == "pack") {
        std::string b; in >> b; b = unhex(b);
        io::MemStream* packed = new io::MemStream;
        packed->setMaxSize(b.size() * 2 + 100);
        {
            io::ZStream z(static_cast<io::IMemStream*>(packed), static_cast<io::ZStream::ZStreamMode>(0));
            z.write(b.data(), b.size());
        }
        out(packed->m_size); outh(fnv(kStart, packed->m_buffer, packed->m_size));
    } else if (op == "unpack") {
        // The script's bytes are packed; print what a reader gets out of them.
        std::string b; in >> b; b = unhex(b);
        io::MemStream* source = new io::MemStream;
        source->setMaxSize(b.size() + 1); source->write(b.data(), b.size()); source->seek(io::SEEKORIGIN_BEGIN, 0);
        io::ZStream z(static_cast<io::IMemStream*>(source), static_cast<io::ZStream::ZStreamMode>(1));
        std::string all; char part[100]; unsigned int n;
        while ((n = z.read(part, 100)) != 0) all.append(part, n);
        out(u32(all.size())); outh(fnv(kStart, all.data(), all.size()));
    } else abort();
    out(r);
    out(memory->m_size); out(memory->m_maxSize); out(memory->m_position); out(memory->m_sizeLimit); out(u32(memory->getAvailableBytes()));
    outh(fnv(kStart, memory->m_buffer, memory->m_size));
}

void setUp()
{
    // The debug build stops the game with a message for a packet that cannot be written; go on as the
    // shipped one does after it.
    for (int i = 0; i < DebugTypeCount; ++i) turnOffAllDebug(i);
    settings = new SettingsRepostitory;
    settings->stringSet("GSModDirectory", "mods/toy_mod");
    settings->boolSet("GSDebugNetwork", false);
    io::setSocketManager();
    io::networkManager = static_cast<io::NetworkManager*>(calloc(1, sizeof(io::NetworkManager)));
    bitBytes = new u8[4096];
    bits = new io::BitStream(0, 0);
    bits->setBuffer(bitBytes, 512);
    bits->setBitSize(0);
    message = new io::BitStream(0, 0);
    actionQueue = new (queueMemory + 8) ActionBuffer;
    for (int i = 0; i < 256; ++i) table[i] = reinterpret_cast<void*>(&anyCall);
    player.table = table;
    newManager();
    memset(&input, 0, sizeof input);
    memset(&action, 0, sizeof action);
    memory = new io::MemStream;
    newClient();
    sender = static_cast<ClientConnection*>(calloc(1, sizeof(ClientConnection)));
    new (&sender->m_packetStatuses) std::deque<PacketStatus>;
    new (&sender->m_streamManagers) std::vector<IStreamManager*>;
    new (&sender->m_streamManagerStats) std::vector<ClientConnection::StreamManagerStats>(3);
    sender->m_streamManagers.push_back(manager);
    for (int i = 1; i < 3; ++i) { Nothing* n = new Nothing; n->id = i; sender->m_streamManagers.push_back(n); }
    sender->m_playerActionManager = manager;
    // Only virtual calls reach these three: ones that do nothing.
    sender->m_gameEventManager = reinterpret_cast<GameEventManager*>(&player);
    sender->m_dataBlockManager = reinterpret_cast<DataBlockManager*>(&player);
    sender->m_stringManager = reinterpret_cast<StringManager*>(&player);
    sender->m_bitStream = new io::BitStream(0x400u);
    sender->m_dword14 = 20;
    sender->m_packetSizeOverride = 1400;
    game = static_cast<GameClient*>(calloc(1, sizeof(GameClient)));
    game->m_connection = sender;
    static Player clock;
    clock.table = table;
    g_system = reinterpret_cast<System*>(&clock);
    sentHash = kStart;
}
}

int main()
{
    std::ios::sync_with_stdio(false);
    setUp();
    static char buffer[1 << 20];
    setvbuf(stdout, buffer, _IOFBF, sizeof buffer);
    std::string text;
    while (std::getline(std::cin, text)) {
        std::istringstream in(text);
        std::string part;
        in >> part;
        printf("%u", ++line);
        if (part == "b") doBits(in);
        else if (part == "a") doActions(in);
        else if (part == "c") doClient(in);
        else if (part == "m") doMemory(in);
        else abort();
        putchar('\n');
    }
    fflush(stdout);
    std::_Exit(0);
}
