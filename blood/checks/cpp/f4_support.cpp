// [TEMP] Link-time stand-ins for the F4 C++ comparison: memory, logging, crash-log hook, settings
// globals and the few host/XML symbols a constructor references but a native call never uses.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "Core/SettingsRepostitory.h"
#include "Game/DemoRecorder/DemoLibrary.h"
#include "Platform/Host/ClientHost.h"

extern "C" {
typedef void* XML_Parser;
typedef void (*XML_StartElementHandler)(void*, const char*, const char**);
typedef void (*XML_EndElementHandler)(void*, const char*);
typedef void (*XML_CharacterDataHandler)(void*, const char*, int);
XML_Parser XML_ParserCreate(const char*) { return nullptr; }
void XML_ParserFree(XML_Parser) {}
void XML_SetElementHandler(XML_Parser, XML_StartElementHandler, XML_EndElementHandler) {}
void XML_SetCharacterDataHandler(XML_Parser, XML_CharacterDataHandler) {}
void XML_SetUserData(XML_Parser, void*) {}
int XML_Parse(XML_Parser, const char*, int, int) { return 0; }
}
void swiffCrashLogInstall() {}
namespace swiffplayer { namespace mem {
void* tuMalloc(unsigned int n) { return std::malloc(n ? n : 1u); }
void* tuRealloc(void* old, unsigned int n, unsigned int) { return std::realloc(old, n ? n : 1u); }
void tuFree(void* p) { std::free(p); }
}}
namespace dice { namespace hfe {
SettingsRepostitory* settings = nullptr;
void* playerManager = nullptr;
void* fileManager = nullptr;
DemoLibraryEntry::DemoLibraryEntry() : version(0) {}
namespace host {
ClientHost& ClientHost::instance() { static ClientHost* h = nullptr; if (!h) h = (ClientHost*)std::calloc(1, 4096); return *h; }
unsigned short ClientHost::consumeAsyncEnterState() { return 0; }
unsigned int ClientHost::modifierFlags() const { return 0; }
void ClientHost::setCursor(void*) {}
}
}}
namespace renddx9abi {
void* engineAlloc(unsigned int n) { return std::malloc(n ? n : 1u); }
void engineFree(void* p) { std::free(p); }
void logf(const char*, ...) {}
void logClose() {}
void frontier(const char*, const void*, unsigned int) { std::abort(); }
void trace(const char*, const void*, unsigned int) {}
}
