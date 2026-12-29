// [TEMP] Stand-in interfaces for the F4 C++ comparison; every method aborts until a mock overrides it.
#ifndef FLASH_MENUS_STUBS_H
#define FLASH_MENUS_STUBS_H
#include <cstdlib>
#include "Menu/IMenuTeamManager.h"
#include "Game/IModInfo.h"
#include "Game/DemoRecorder/DemoLibrary.h"
#include "Game/Persistence/PlayerAwards.h"
#include "Game/ControlSettings.h"
#include "Menu/IServerBrowser.h"
#include "Menu/ISwiffRender.h"
namespace flash_menus_check {
using namespace dice::hfe;
using namespace dice::hfe::ui;
struct StubIMenuTeamManager : IMenuTeamManager {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    bool init() override { std::abort(); }
    bool addTeam(const std::string& name, const std::string& path) override { std::abort(); }
    bool setTeamId(int id) override { std::abort(); }
    bool addKit(const std::string& file) override { std::abort(); }
    void addWeapon(const std::string& name, int, int, int) override { std::abort(); }
    void addEquipment(const MenuEquipment& equipment) override { std::abort(); }
    MenuEquipment* findEquipment(const std::string& name) override { std::abort(); }
    int getTeamCount() override { std::abort(); }
    MenuTeam* getTeam(unsigned int index) override { std::abort(); }
    MenuTeam* findTeamById(int id) override { std::abort(); }
    MenuTeam* findTeamByName(const std::string& name) override { std::abort(); }
    void visitEquipment() override { std::abort(); }
    bool getWeaponKitMap(std::vector<MenuEquipmentWithKits>& out) override { std::abort(); }
};

struct StubIModInfo : IModInfo {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    bool init() override { std::abort(); }
    std::vector<Mod>* getModList() override { std::abort(); }
    const Map* getMap(const std::string& map)const override { std::abort(); }
    const Mod* getCurrentMod()const override { std::abort(); }
    std::string getCurrentModPath() override { std::abort(); }
    const Map* findMapFromCurrentMod(const std::string& map) override { std::abort(); }
    const Map* findMapFromMod(const Mod* mod, const std::string& map) override { std::abort(); }
    const Mod* getModFromName(const std::string& name) override { std::abort(); }
    const Mod* getModFromPath(const std::string& path) override { std::abort(); }
    const Map* getMapFromGameSpyId(int id) override { std::abort(); }
    std::string getMapNameFromMap(const std::string& map) override { std::abort(); }
    std::string getMapPathFromMap(const std::string& map) override { std::abort(); }
    std::string getMapNameFromMap(const Mod* mod, const std::string& map) override { std::abort(); }
    std::string getMapPathFromMap(const Mod* mod, const std::string& map) override { std::abort(); }
    void addNameForGameMode(const std::string& gameMode, const std::string& name) override { std::abort(); }
    std::string getNameFromGameMode(const std::string& gameMode) override { std::abort(); }
};

struct StubIDemoLibrary : IDemoLibrary {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    bool refresh() override { std::abort(); }
    bool download(const std::string& name, const std::string& url, const std::string& description) override { std::abort(); }
    unsigned int getNumEntries() override { std::abort(); }
    DemoLibraryEntry* getEntry(unsigned int index) override { std::abort(); }
    bool removeEntry(unsigned int index) override { std::abort(); }
    int update() override { std::abort(); }
    bool isDownloading() override { std::abort(); }
    const std::string& getDownloadName() override { std::abort(); }
    const std::string& getDownloadUrl() override { std::abort(); }
    const std::string& getDownloadDescription() override { std::abort(); }
    float getDownloadProgress() override { std::abort(); }
    bool cancelDownload() override { std::abort(); }
    bool getFlagA4() override { std::abort(); }
    void setFlagA4(bool value) override { std::abort(); }
    void setPendingBookmark(int index) override { std::abort(); }
    bool hasDownloadFailed() override { std::abort(); }
};

struct StubIPlayerAwards : IPlayerAwards {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    bool getAwards(int, AwardList*, bool, bool) override { std::abort(); }
    void tick() override { std::abort(); }
    void getAwardInfoEx(Award&) override { std::abort(); }
    AwardList sortList(const AwardList&) override { std::abort(); }
    AwardList sortListDate(const AwardList&, bool) override { std::abort(); }
    void getAllAwards(AwardList&) override { std::abort(); }
    void addAward(int, int, int, int, std::string) override { std::abort(); }
    bool matchModAward(int, std::string) override { std::abort(); }
};

struct StubIControlSettings : IControlSettings {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    std::string getFileName() override { std::abort(); }
    std::string getSettingsScript() override { std::abort(); }
    bool restoreControlMaps() override { std::abort(); }
    void backupControlMaps() override { std::abort(); }
    void backupControlMapsByName() override { std::abort(); }
    bool setDefaults() override { std::abort(); }
    void resetControlMaps() override { std::abort(); }
    void updateInputDevices() override { std::abort(); }
    int mapNextInput(int input, bool alternate, int unused, bool second, bool gameInput) override { std::abort(); }
    bool selectControlMap(const std::string& name) override { std::abort(); }
    bool getBindingDescription(io::IControlMap* map, int input, bool alternate, bool second, bool gameInput, std::string& key, std::wstring& text) override { std::abort(); }
    std::string getActiveControlMapName() override { std::abort(); }
    float getMouseSensitivity() override { std::abort(); }
    void setMouseSensitivity(float) override { std::abort(); }
    float getSlot48() override { std::abort(); }
    void setSlot4C(float) override { std::abort(); }
    float getSlot50() override { std::abort(); }
    void setSlot54(float) override { std::abort(); }
    float getYawFactor() override { std::abort(); }
    void setYawFactor(float) override { std::abort(); }
    float getPitchFactor() override { std::abort(); }
    void setPitchFactor(float) override { std::abort(); }
    bool getInvertMouse() override { std::abort(); }
    void setInvertMouse(bool) override { std::abort(); }
    float getKeyboardSensitivity() override { std::abort(); }
    void setKeyboardSensitivity(float) override { std::abort(); }
    bool apply() override { std::abort(); }
    void deleteControlMapBackups() override { std::abort(); }
    void activateMouse() override { std::abort(); }
    void deactivateMouse() override { std::abort(); }
    bool isMappingInput() override { std::abort(); }
    void setMappingInput(bool) override { std::abort(); }
    std::string getMappedInputName() override { std::abort(); }
};

struct StubIServerBrowser : IServerBrowser {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    bool init(bool internet) override { std::abort(); }
    void shutdown() override { std::abort(); }
    void update() override { std::abort(); }
    bool isBrowsing() override { std::abort(); }
    ServerBrowserRecordList* getRecords() override { std::abort(); }
    void reset() override { std::abort(); }
    bool startUpdate(bool async) override { std::abort(); }
    bool requeueRecords() override { std::abort(); }
    void stopUpdate() override { std::abort(); }
    bool isInternet() override { std::abort(); }
    void sort(const std::string& key, bool ascending, int stringCompare) override { std::abort(); }
    ServerBrowserRecord* getRecord(const std::string& address, int port, bool full, bool useCached) override { std::abort(); }
    bool fillRecord(SBServer server, ServerBrowserRecord* out, bool full, bool useCached) override { std::abort(); }
    bool fillLocalRecord(ServerBrowserRecord* out) override { std::abort(); }
    bool queryAddress(const std::string& address, int port, bool viaMaster) override { std::abort(); }
    bool removeAddress(const std::string& address, int port) override { std::abort(); }
    std::string& getFilter() override { std::abort(); }
    void setFilter(const std::string& filter) override { std::abort(); }
    SBServer getServer(const std::string& address, int port) override { std::abort(); }
    void setMaxPing(int maxPing) override { std::abort(); }
    void setKeepUnansweredServers(bool keep) override { std::abort(); }
};

struct StubISwiffRender : ISwiffRender {
    void addRef() override {} int getRef() override { return 1; } int release() override { return 0; } void* queryInterface(unsigned int) const override { return nullptr; }
    int init() override { std::abort(); }
    int shutdown() override { std::abort(); }
    int slot6() override { std::abort(); }
    int uploadAlpha(unsigned int w, unsigned int h, const void* data) override { std::abort(); }
    int slot8(void* rgbImage) override { std::abort(); }
    int uploadRgba(unsigned int* desc) override { std::abort(); }
    int loadTexture(const char* name, unsigned int* outW, unsigned int* outH) override { std::abort(); }
    int releaseTexture(int id) override { std::abort(); }
    void beginDisplay(int bgUnused, int vpX, int vpY, int vpWidth, int vpHeight, float xMin, float xMax, float yMin, float yMax) override { std::abort(); }
    void endDisplay() override { std::abort(); }
    void setTransform(const float* m2x3) override { std::abort(); }
    void setCxform(const float* cx) override { std::abort(); }
    int recordStat(int value) override { std::abort(); }
    void drawVertices(const short* verts, unsigned int count) override { std::abort(); }
    void drawLineStrip(const short* verts, unsigned int count) override { std::abort(); }
    int fillStyleDisable(int index) override { std::abort(); }
    void fillStyleColor(int index, unsigned int rgba) override { std::abort(); }
    void setTexture(int index, int texId, int w, int h, const float* matrix, int clamp) override { std::abort(); }
    void lineStyleDisable() override { std::abort(); }
    int lineStyleColor(unsigned int rgba) override { std::abort(); }
    void lineStyleWidth(unsigned int widthAsDword) override { std::abort(); }
    void nullsub25(const void* a, int b, const void* c, const void* d, unsigned int e) override { std::abort(); }
    void* createFont(const char* name, int size) override { std::abort(); }
    void releaseFontHandle(void* font) override { std::abort(); }
    int fontForward16(void* font, const wchar_t* text) override { std::abort(); }
    int destroyFont(void* font) override { std::abort(); }
    void drawGlyphBitmap(void* font, const float* m2x3, unsigned int rgba, int unused) override { std::abort(); }
    char fontGetExtent(void* font, int arg, float* outW, float* outH) override { std::abort(); }
    char fontForward32(void* font, int* outPos, float x, float y) override { std::abort(); }
    char fontForward40(void* font, int* outA, int* outB) override { std::abort(); }
    char fontForward44(void* font, float x1, float y1, float x2, float y2) override { std::abort(); }
    int fontForward48(void* font) override { std::abort(); }
    int fontSetSize(void* font, float size, int flag) override { std::abort(); }
    int fontSetField104(void* font, int value) override { std::abort(); }
    void nullsub38(int a) override { std::abort(); }
    void beginMask() override { std::abort(); }
    void endMask() override { std::abort(); }
    void disableMask() override { std::abort(); }
    void setMovieWidth(unsigned int w) override { std::abort(); }
    void setMovieHeight(int h) override { std::abort(); }
    void setScale(float sx, float sy) override { std::abort(); }
    void setBackgroundColor(unsigned int rgb) override { std::abort(); }
    void setMouseState(int x, int y, int buttons) override { std::abort(); }
    int slot47(int a) override { std::abort(); }
    void nullsub48(int a) override { std::abort(); }
    char slot49(intptr_t a) override { std::abort(); }
    char slot50(intptr_t a) override { std::abort(); }
    int beginFrame() override { std::abort(); }
    int endFrame() override { std::abort(); }
    void* setTextureTechnique(const std::string& name, int index) override { std::abort(); }
    int updateTime(unsigned int t, float dt) override { std::abort(); }
    void* getTextureRegistry() override { std::abort(); }
    int uploadTexture(const std::string& name, unsigned int* outW, unsigned int* outH) override { std::abort(); }
    unsigned int* getDriverVersion(unsigned int* out) override { std::abort(); }
    char isNvidia() override { std::abort(); }
    char getFlag() override { std::abort(); }
    char setFlag(char v) override { std::abort(); }
    char preloadCredits() override { std::abort(); }
    int creditsCount() override { std::abort(); }
    std::string getCreditsName(unsigned int index) override { std::abort(); }
    std::string getRandomCreditsName() override { std::abort(); }
    char getWasDeviceLost() override { std::abort(); }
    void clearWasDeviceLost() override { std::abort(); }
};
}
#endif
