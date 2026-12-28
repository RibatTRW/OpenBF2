#pragma once
#include <string>
#include <vector>
#include <cstring>
#include "Menu/ISwiffHost.h"
#include "Game/ProfileManager.h"
#include "Game/LocalProfileManager.h"
#include "Menu/IMenuTeamManager.h"
#include "Game/IModInfo.h"
#include "Game/Persistence/PlayerUnlocks.h"
#include "Game/Persistence/PlayerUnlockInfo.h"
#include "Game/Persistence/PlayerRankInfo.h"
#include "Game/Persistence/SearchForPlayer.h"
#include "Game/GeneralSettings.h"
#include "Game/ControlSettings.h"
#include "Game/AudioSettings.h"
#include "Menu/ISwiffPlayer.h"
#include "Core/ClassManager.h"
using namespace dice::hfe;
using namespace dice::hfe::ui;

struct NullISwiffHost : public ISwiffHost {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool init () override { return {}; }
  bool loadCredits () override { return {}; }
  bool recreateControlMap (const std::string& name) override { return {}; }
  bool deleteControlMap (const std::string& name) override { return {}; }
  void update () override {}
  void onMenuActivated () override {}
  bool pollEvent (MenuEvent& out) override { return {}; }
  int pushEvent (MenuEvent& event) override { return {}; }
  IBase* getPlayerStats () override { return {}; }
  IBase* getPlayerAwards () override { return {}; }
  IBase* getPlayerUnlocks () override { return {}; }
  IBase* getSearchForPlayer () override { return {}; }
  IBase* getLeaderBoard () override { return {}; }
  IBase* getDemoLibrary () override { return {}; }
  IBase* getPlayerUnlockInfo () override { return {}; }
  IBase* getServerLogoManager () override { return {}; }
  IBase* getMenuTeamManager () override { return {}; }
  IBase* getPlayerRankInfo () override { return {}; }
  std::string getCurrentMapName () override { return {}; }
  std::string getCurrentMapGameMode () override { return {}; }
  int getCurrentMapMaxPlayers () override { return {}; }
  int getCurrentMapSize () override { return {}; }
  bool setPlayerRenderCapability0 (intptr_t value) override { return {}; }
  void* getCursor (int which) override { return {}; }
  bool setPlayerRenderCapability1 (intptr_t value) override { return {}; }
  void setFlag28 (bool value) override {}
  bool getFlag28 () override { return {}; }
  IServerBrowser* getServerList (const std::string& name) override { return {}; }
  bool getPlayerName (std::string& out, const std::string& fallback) override { return {}; }
  bool setPlayerName (const std::string& name) override { return {}; }
  bool getCommandLineFile (std::string& out) override { return {}; }
  bool setCommandLineFile (const std::string& commandLine) override { return {}; }
  void setLoadingProgress (float value) override {}
  float getLoadingProgress () override { return {}; }
  int getGameStatus () override { return {}; }
  float getTimeUntilRestartMap () override { return {}; }
  std::string getLoadingRecordString () override { return {}; }
  bool getSpStartupMap (std::string& out) override { return {}; }
  bool getLocalizedString (std::wstring& out, const std::string& key) override { return {}; }
  bool requestEvent1 () override { return {}; }
  bool requestQuit () override { return {}; }
  bool requestShutdownGame () override { return {}; }
  bool isGameRunning (bool* out) override { return {}; }
  int getMessageId () override { return {}; }
  void setMessageId (int id) override {}
  std::string getFrameLabel () override { return {}; }
  void setFrameLabel (const std::string& label) override {}
  bool getFlag7B8 () override { return {}; }
  void setFlag7B8 (bool value) override {}
  bool getGameStarting () override { return {}; }
  void setGameStarting (bool value) override {}
  std::string getJoinAddressSetting () override { return {}; }
  std::string getPasswordSetting () override { return {}; }
  int getPortSetting () override { return {}; }
  bool requestHostServer (const SwiffSinglePlayerLevel* level) override { return {}; }
  bool getSinglePlayerLevels (std::vector<SwiffSinglePlayerLevel>& out) override { return {}; }
  bool getMapListCount (int* out) override { return {}; }
  bool clearServerEntries () override { return {}; }
  bool setServerEntries (const std::vector<SwiffServerEntry>& entries) override { return {}; }
  bool getServerEntries (std::vector<SwiffServerEntry>& out) override { return {}; }
  bool joinServer (const std::string& address, int port, int queryPort) override { return {}; }
  bool hostServer () override { return {}; }
  bool isGameSpyAvailable () override { return {}; }
  void setSelectedServer (const std::string& address, int queryPort, int hostPort) override {}
  void getSelectedServer (std::string& address, int* queryPort, int* hostPort) override {}
  int getIndexedInt (int index) override { return {}; }
  void setIndexedInt (int index, int value) override {}
  bool getServerSettingsInfo (std::string& interfaceIP, int* queryPort, int* port) override { return {}; }
  IBase* getModInfo () override { return {}; }
  std::string getModDirectorySetting () override { return {}; }
  bool addServerEntry (const std::string& map, const std::string& gameMode, int size) override { return {}; }
  bool removeServerEntry (unsigned int index) override { return {}; }
  bool moveServerEntry (unsigned int index, bool up) override { return {}; }
  std::string getServerListKind () override { return {}; }
  void setServerListKind (const std::string& kind) override {}
  int getLeaderboardCategory () override { return {}; }
  void setLeaderboardCategory (int category) override {}
  int getLeaderboardId () override { return {}; }
  void setLeaderboardId (int id) override {}
  int getLeaderboardPosition () override { return {}; }
  void setLeaderboardPosition (int position) override {}
  void goLeaderboardPlayer (int playerId) override {}
  int getLeaderboardPlayerPosition (int playerId, int request) override { return {}; }
  void setIntE98 (int value) override {}
  int getIntE98 () override { return {}; }
  std::string getGameMode () override { return {}; }
  void setGameMode (const std::string& mode) override {}
  bool playNow () override { return {}; }
  bool setEndOfRoundInfo (const std::string& data, float delay) override { return {}; }
  int resetEndOfRoundInfo () override { return {}; }
  SwiffEndOfRoundInfo* getEndOfRoundInfo () override { return {}; }
  std::string getTeamName (int team) override { return {}; }
  std::string getJoinPassword () override { return {}; }
  void setJoinPassword (const std::string& password) override {}
  bool playSound (const std::string& name) override { return {}; }
  void slot18C (int a) override {}
  bool getModCount (int* out) override { return {}; }
  bool getModAt (int index, IModInfo::Mod* out) override { return {}; }
  bool requestActivateMod (const std::string* mod) override { return {}; }
  bool requestBrowseModHomepage (const IModInfo::Mod* mod) override { return {}; }
  bool getVersionString (std::string& out) override { return {}; }
  bool getEndOfRoundSummary (SwiffEndOfRoundSummary& out) override { return {}; }
  bool isGameLogicServer () override { return {}; }
  bool fetchPlayerStats (int playerId) override { return {}; }
  bool getPlayerStatsRecord (int playerId, SwiffPlayerStatsRecord& out) override { return {}; }
  std::string getRankName (int id) override { return {}; }
  int getRankB (int id) override { return {}; }
  int getRankC (int id) override { return {}; }
  int getRankCount () override { return {}; }
  bool getUnlocks (int playerId, IPlayerUnlocks::UnlockCache* out) override { return {}; }
  bool fetchUnlocks (int playerId) override { return {}; }
  bool getLeaderboard (SwiffLeaderboardCache* out, int request, int position) override { return {}; }
  bool getLeaderboardPlayer (int playerId, SwiffLeaderboardCache* out, int request) override { return {}; }
  bool fetchLeaderboard (int playerId, int request, int position) override { return {}; }
  void setViewportSize (int width, int height) override {}
  void getViewportSize (unsigned int* width, unsigned int* height) override {}
  bool getComputerName (std::string& out) override { return {}; }
  bool postMessage (const SwiffHostMessage& message) override { return {}; }
  int getMessageCount () override { return {}; }
  SwiffHostMessage* getMessageByType (int index, int type) override { return {}; }
  SwiffHostMessage* getMessage (int index) override { return {}; }
  bool removeMessageByType (int index, int type) override { return {}; }
  bool removeMessage (unsigned int index) override { return {}; }
  void clearMessages () override {}
  int countMessagesByType (int type) override { return {}; }
  bool popLastMessage (SwiffHostMessage& out, bool remove) override { return {}; }
  bool removeLastMessage () override { return {}; }
  bool setMessagesEnabled (bool enabled) override { return {}; }
  bool areMessagesEnabled () override { return {}; }
  bool getPendingRecord (int* outCode, std::string& outText) override { return {}; }
  void setPendingRecord (int code, const std::string& text) override {}
  int getSelectedPlayerId () override { return {}; }
  void setSelectedPlayerId (int id) override {}
  std::string getSelectedPlayerName () override { return {}; }
  bool getCachedAwards (int profileId, IPlayerAwards::AwardList* out) override { return {}; }
  std::string formatDate (const time_t* time) override { return {}; }
  std::string formatDuration (int seconds) override { return {}; }
  std::string resolveMenuPath (const std::string& path) override { return {}; }
  std::string getStorageString (const std::string& key, const std::string& fallback) override { return {}; }
  void setStorageString (const std::string& key, const std::string& value) override {}
  void removeStorageString (const std::string& key) override {}
  void handleProfileTransition (const std::string& name) override {}
  std::string resolveHostName (const std::string& name) override { return {}; }
  bool isPrivateAddress (const std::string& address) override { return {}; }
  bool isDottedQuad (const std::string& address) override { return {}; }
  void setJoinAddress (const std::string& address) override {}
  const std::string& getJoinAddress () override { static const std::string v{}; return v; }
  void setIntE58 (int value) override {}
  int getIntE58 () override { return {}; }
  void requestRestartMenu () override {}
  bool addServerToHistory (const std::string& address, int queryPort, const std::string& name) override { return {}; }
  bool validateProfileName (const std::string& name, std::string& error) override { return {}; }
  std::string getVersionStringValue () override { return {}; }
  void setFlagE80 (bool value) override {}
  bool getFlagE80OrNotE81 () override { return {}; }
  void setFlagE81 (bool value) override {}
  bool getFlagE81 () override { return {}; }
  bool getRankInfo (int id, IPlayerRankInfo::RankInfo* out) override { return {}; }
  bool clearRankNotification (int id) override { return {}; }
  void clearLastFetchId () override {}
  int getIntE94 () override { return {}; }
  void setIntE94 (int value) override {}
  bool requestBrowseUrl (const std::string& url) override { return {}; }
  void addRank (int id, int a, int b, int c, const std::string& name) override {}
  void slot2A0 (int a, int b, int c, int d, std::string mod) override {}
  void addGameMode (const std::string& gameMode, const std::string& name) override {}
  bool getFlagEA8 () override { return {}; }
  void setFlagEA8 (bool value) override {}
  bool setBusy (int busy) override { return {}; }
  void clearBusy () override {}
  int getBusy () override { return {}; }
  int getPage () override { return {}; }
  void setPage (int page) override {}
  bool getFlagEC4 () override { return {}; }
  void setFlagEC4 (bool value) override {}
  float getRankProgress () override { return {}; }
  bool checkDisc () override { return {}; }
  void reportNoDisc () override {}
  void addEntryEC8 (const std::string& text, int value) override {}
  std::vector<SwiffStringIntEntry>* getEntriesEC8 () override { return {}; }
  const std::string* getServerNameString () override { return {}; }
  void setStringED8 (const std::string& value) override {}
  bool isLocalPlayerName (const std::string& playerName) override { return {}; }
  void resetStatsCache () override {}
  bool getFlagF04 () override { return {}; }
  void setFlagF04 (bool value) override {}
  bool preloadTexture (const std::string& name) override { return {}; }
  void setStringE5C (const std::string& value) override {}
  const std::string& getStringE5C () override { static const std::string v{}; return v; }
  int getConnectToIpPort () override { return {}; }
  void setConnectToIpPort (int port) override {}
  std::string getConnectToIpHost () override { return {}; }
  void setConnectToIpHost (const std::string& host) override {}
  int getIntF08 () override { return {}; }
  void setIntF08 (int value) override {}
  bool getRenderFlag () override { return {}; }
  void setRenderFlag (bool value) override {}
  bool isRunningWithUnsupportedDrivers () override { return {}; }
  float getFloatF0C () override { return {}; }
  void setFloatF0C (float value) override {}
  void setFlagF10 (bool value) override {}
  bool getFlagF10 () override { return {}; }
  int getIntF14 () override { return {}; }
  void setIntF14 (int value) override {}
  void setFlagF18 (bool value) override {}
  bool getFlagF18 () override { return {}; }
  void getRect (int* out) override {}
  void setRect (int x, int y, int width, int height) override {}
  void setServerMod (const std::string& mod) override {}
  const std::string& getServerMod () override { static const std::string v{}; return v; }
  int getIntF4C () override { return {}; }
  void setIntF4C (int value) override {}
  bool isPlayingDemo () override { return {}; }
  std::string getModName () override { return {}; }
  bool slot368 (const std::string& modPath, const std::string& address, int port) override { return {}; }
  int getExpansionPack (const std::string& modName) override { return {}; }
  std::string getLanguageSetting () override { return {}; }
  void parseResolution (const std::string& text, int* width, int* height, int* hz) override {}
  bool getFlagF2C () override { return {}; }
  void setFlagF2C (bool value) override {}
  bool getServerInfoNoVehicles () override { return {}; }
  bool getServerInfoAlwaysTrue () override { return {}; }
  int getServerInfoRoundsPerMap () override { return {}; }
  int getServerInfoSpawnTime () override { return {}; }
  int getServerInfoTimeLimit () override { return {}; }
  int getServerInfoTicketRatio () override { return {}; }
  int getServerInfoTeamRatioPercent () override { return {}; }
  bool getServerInfoAutoBalanceTeam () override { return {}; }
  bool getServerInfoUseGlobalUnlocks () override { return {}; }
  float getServerInfoCoopBotRatio () override { return {}; }
  int getServerInfoCoopBotCount () override { return {}; }
  float getServerInfoCoopBotDifficulty () override { return {}; }
  bool checkGameConnected () override { return {}; }
  bool loadRanks () override { return {}; }
};
struct NullIProfileManager : public IProfileManager {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool createOnlineAccount (const std::string& nick, const std::string& email, const std::string& password, const std::string& country) override { return {}; }
  bool login (const std::string& uniqueNick, const std::string& password) override { return {}; }
  bool loginAccount (const std::string& email, const std::string& password, const std::string& selectedUniqueNick) override { return {}; }
  bool loginAlternate (const std::string& nick, const std::string& password) override { return {}; }
  bool createProfile (const std::string& uniqueNick, const std::string& country) override { return {}; }
  bool selectProfile (const std::string& name) override { return {}; }
  void logout () override {}
  OnlineProfile* getCurrentProfile () override { return {}; }
  bool getProfileId (int& output) override { return {}; }
  bool getUniqueNick (std::string& output) override { return {}; }
  bool deleteProfile () override { return {}; }
  bool getProfileInformation (int profileId, ProfileInformation& output) override { return {}; }
  bool setProfileInformation (const ProfileInformation& value) override { return {}; }
  bool isLoggedIn () override { return {}; }
  bool update () override { return {}; }
  bool requestNickSuggestions (const std::string& nick) override { return {}; }
  bool getNickSuggestions (std::vector<std::string>& output) override { return {}; }
  bool validateProfileName (const std::string& name, std::string& error) override { return {}; }
  bool hasPendingTransition (std::string& output) override { return {}; }
  void setPendingTransition (bool pending, const std::string& value) override {}
};
struct NullILocalProfileManager : public ILocalProfileManager {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool hasDefaultProfile () override { return {}; }
  bool createDefaultProfile () override { return {}; }
  bool init () override { return {}; }
  bool login (int profileIndex, const std::string& unusedName, const std::string& password) override { return {}; }
  void shutdown () override {}
  bool createProfile (const std::string& profileName, const std::string& nick) override { return {}; }
  bool deleteProfile (int profileIndex) override { return {}; }
  bool createOnlineAccount (const std::string& nick, const std::string& email, const std::string& password, const std::string& country) override { return {}; }
  bool hasCurrentProfile (int ignored) override { return {}; }
  bool slot34 (int ignored, int ignored2) override { return {}; }
  bool hasProfile (const std::string& profileName) override { return {}; }
  bool loadCurrentProfile () override { return {}; }
  bool saveCurrentProfile () override { return {}; }
  LocalProfile* getCurrentProfile () override { return {}; }
  bool getLocalProfiles (std::vector<LocalProfile>& output, bool validOnly) override { return {}; }
  std::string getProfilesPath () override { return {}; }
  bool findProfileDirectory (const std::string& profileName, std::string& directory) override { return {}; }
  bool loadProfileFile (const std::string& relativePath) override { return {}; }
  bool applySettings (bool audioOnly) override { return {}; }
  bool loginOnline (const std::string& name, const std::string& password, bool remember) override { return {}; }
  bool loginOnlineAlternate (const std::string& name, const std::string& password, bool remember) override { return {}; }
  void setName (const std::string& value) override {}
  void setGamespyNick (const std::string& value) override {}
  void setEmail (const std::string& value) override {}
  void setPassword (const std::string& value, bool encoded) override {}
  void setNick (const std::string& value) override {}
  void setNumTimesLoggedIn (int value) override {}
  std::string getName () override { return {}; }
  std::string getGamespyNick () override { return {}; }
  std::string getEmail () override { return {}; }
  std::string getPassword () override { return {}; }
  std::string getNick () override { return {}; }
  int getNumTimesLoggedIn () override { return {}; }
  bool hasDefaultVoiceSettings () override { return {}; }
  bool loadVoiceSettings () override { return {}; }
  bool saveVoiceSettings () override { return {}; }
  bool readVoiceSettings (float& playback, float& capture, float& threshold, bool& boost) override { return {}; }
  void addDemoBookmark (const std::string& field00, const std::string& field1c, const std::string& field38, const std::string& field54) override {}
  unsigned int getNumDemoBookmarks () override { return {}; }
  LocalDemoBookmark* getDemoBookmark (unsigned int index) override { return {}; }
  bool removeDemoBookmark (unsigned int index) override { return {}; }
  float getTotalPlayedTime () override { return {}; }
  void setTotalPlayedTime (float value) override {}
  bool validateProfileName (const std::string& name, std::string& error) override { return {}; }
  bool quickLogin (const std::string& name, const std::string& password) override { return {}; }
  bool saveGlobalSettings () override { return {}; }
  bool validateProfileFiles (const std::string& directory) override { return {}; }
  int getLoginProfileIndex () override { return {}; }
  std::string getLoginPassword () override { return {}; }
};
struct NullIMenuTeamManager : public IMenuTeamManager {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool init () override { return {}; }
  bool addTeam (const std::string& name, const std::string& path) override { return {}; }
  bool setTeamId (int id) override { return {}; }
  bool addKit (const std::string& file) override { return {}; }
  void addWeapon (const std::string& name, int, int, int) override {}
  void addEquipment (const MenuEquipment& equipment) override {}
  MenuEquipment* findEquipment (const std::string& name) override { return {}; }
  int getTeamCount () override { return {}; }
  MenuTeam* getTeam (unsigned int index) override { return {}; }
  MenuTeam* findTeamById (int id) override { return {}; }
  MenuTeam* findTeamByName (const std::string& name) override { return {}; }
  void visitEquipment () override {}
  bool getWeaponKitMap (std::vector<MenuEquipmentWithKits>& out) override { return {}; }
};
struct NullIModInfo : public IModInfo {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool init () override { return {}; }
  std::vector<Mod>* getModList () override { return {}; }
  const Map* getMap (const std::string& map) const override { return {}; }
  const Mod* getCurrentMod () const override { return {}; }
  std::string getCurrentModPath () override { return {}; }
  const Map* findMapFromCurrentMod (const std::string& map) override { return {}; }
  const Map* findMapFromMod (const Mod* mod, const std::string& map) override { return {}; }
  const Mod* getModFromName (const std::string& name) override { return {}; }
  const Mod* getModFromPath (const std::string& path) override { return {}; }
  const Map* getMapFromGameSpyId (int id) override { return {}; }
  std::string getMapNameFromMap (const std::string& map) override { return {}; }
  std::string getMapPathFromMap (const std::string& map) override { return {}; }
  std::string getMapNameFromMap (const Mod* mod, const std::string& map) override { return {}; }
  std::string getMapPathFromMap (const Mod* mod, const std::string& map) override { return {}; }
  void addNameForGameMode (const std::string& gameMode, const std::string& name) override {}
  std::string getNameFromGameMode (const std::string& gameMode) override { return {}; }
};
struct NullIPlayerUnlocks : public IPlayerUnlocks {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool getUnlocks (int, bool, std::vector<int>&) override { return {}; }
  bool setUnlocks (int, int) override { return {}; }
  bool getUnlocks (int, UnlockCache&) override { return {}; }
};
struct NullIPlayerUnlockInfo : public IPlayerUnlockInfo {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool init () override { return {}; }
  bool getItemsByKit (unsigned int, std::vector<Item>&) override { return {}; }
  bool getItemById (unsigned int, Item&) override { return {}; }
  bool getItems (std::vector<Item>&) override { return {}; }
  float getVersion () override { return {}; }
  void setVersion (float) override {}
  bool getRanked () override { return {}; }
  void setRanked (bool) override {}
};
struct NullIPlayerRankInfo : public IPlayerRankInfo {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool getRankInfo (int, RankInfo&) override { return {}; }
  bool clearRankNotification (int) override { return {}; }
  int getNumKeyMaps () override { return {}; }
  int getNumKeys () override { return {}; }
  std::string getKeyValue (unsigned int, const std::string&) override { return {}; }
  bool getKey (unsigned int, int, std::string&, std::string&) override { return {}; }
};
struct NullISearchForPlayer : public ISearchForPlayer {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  bool search (const std::string&, bool, bool) override { return {}; }
  void tick () override {}
  bool getPlayers (std::vector<Player>&) override { return {}; }
};
struct NullIGeneralSettings : public IGeneralSettings {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  std::string getFileName () override { return {}; }
  std::string getSettingsScript () override { return {}; }
  bool apply () override { return {}; }
  void setDefaults () override {}
  void setDefaultValues () override {}
  void cancel () override {}
  std::string getSortKey () const override { return {}; }
  void setSortKey (std::string value) override {}
  int getSortOrder () const override { return {}; }
  void setSortOrder (int value) override {}
  int getNumRoundsPlayed () const override { return {}; }
  void setNumRoundsPlayed (int value) override {}
  std::string getServerFilter () const override { return {}; }
  void setServerFilter (std::string value) override {}
  float getHUDTransparency () const override { return {}; }
  void setHUDTransparency (float value) override {}
  GeneralSettingsRgba getCrosshairColor () const override { return {}; }
  void setCrosshairColor (int red, int green, int blue, int alpha) override {}
  GeneralSettingsRgb getBuddytagColor () const override { return {}; }
  void setBuddytagColor (int red, int green, int blue) override {}
  GeneralSettingsRgb getSquadtagColor () const override { return {}; }
  void setSquadtagColor (int red, int green, int blue) override {}
  bool getMinimapRotate () const override { return {}; }
  void setMinimapRotate (bool value) override {}
  float getMinimapTransparency () const override { return {}; }
  void setMinimapTransparency (float value) override {}
  bool getViewIntroMovie () const override { return {}; }
  void setViewIntroMovie (bool value) override {}
  bool getOutOfVoting () const override { return {}; }
  void setOutOfVoting (bool value) override {}
  std::string getBFTVSaveDirectory () const override { return {}; }
  void setBFTVSaveDirectory (std::string value) override {}
  bool getConfirmQuit () const override { return {}; }
  void setConfirmQuit (bool value) override {}
  float getMapIconAlphaTransparency () const override { return {}; }
  void setMapIconAlphaTransparency (float value) override {}
  bool getUseAdvancedServerBrowser () const override { return {}; }
  void setUseAdvancedServerBrowser (bool value) override {}
  bool getUseBots () const override { return {}; }
  void setUseBots (bool value) override {}
  int getMaxBots () const override { return {}; }
  void setMaxBots (int value) override {}
  bool getMaxBotsIncludeHumans () const override { return {}; }
  void setMaxBotsIncludeHumans (bool value) override {}
  float getBotSkill () const override { return {}; }
  void setBotSkill (float value) override {}
  int getLastAwardsCheckDate () const override { return {}; }
  void setLastAwardsCheckDate (int value) override {}
  bool getAllowPunkBuster () const override { return {}; }
  void setAllowPunkBuster (bool value) override {}
  bool getItemSelectionReverseItems () const override { return {}; }
  void setItemSelectionReverseItems (bool value) override {}
  bool getAutoReload () const override { return {}; }
  void setAutoReload (bool value) override {}
  float getCoopBotRatio () const override { return {}; }
  void setCoopBotRatio (float value) override {}
  int getCoopBotCount () const override { return {}; }
  void setCoopBotCount (int value) override {}
  bool getAutoReady () const override { return {}; }
  void setAutoReady (bool value) override {}
  int getConnectionType () const override { return {}; }
  void setConnectionType (int value) override {}
  void setToggleFilters (int value) override {}
  bool getToggleFilter (int mask) const override { return {}; }
  void setToggleFilter (int mask, bool on) override {}
  void setPlayedVOHelp (const std::string& name) override {}
  bool checkPlayedVOHelp (const std::string& name) const override { return {}; }
  void addFavouriteServer (const std::string& address, int queryPort, const std::string& name) override {}
  int getNumFavouriteServers () const override { return {}; }
  GeneralServerEntry* getFavouriteServer (unsigned int index) override { return {}; }
  bool isFavouriteServer (const std::string& address, int queryPort) override { return {}; }
  bool removeFavouriteServerEntry (unsigned int index) override { return {}; }
  bool removeFavouriteServer (const std::string& address, int queryPort) override { return {}; }
  GeneralServerEntry* findFavouriteServer (const std::string& address, int queryPort) override { return {}; }
  void addServerHistory (const std::string& address, int queryPort, const std::string& name, int lastPlayed) override {}
  int getServerHistoryCount () const override { return {}; }
  GeneralServerEntry* getServerHistory (unsigned int index) override { return {}; }
  void sortServerHistory () override {}
  bool removeServerHistoryEntry (unsigned int index) override { return {}; }
  bool removeServerHistory (const std::string& address, int queryPort) override { return {}; }
  GeneralServerEntry* findServerHistory (const std::string& address, int queryPort) override { return {}; }
  void clearServerHistory () override {}
  void clearFavouriteServers () override {}
  bool getLCDDisplayModes () const override { return {}; }
  void setLCDDisplayModes (bool value) override {}
};
struct NullIControlSettings : public IControlSettings {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  std::string getFileName () override { return {}; }
  std::string getSettingsScript () override { return {}; }
  bool restoreControlMaps () override { return {}; }
  void backupControlMaps () override {}
  void backupControlMapsByName () override {}
  bool setDefaults () override { return {}; }
  void resetControlMaps () override {}
  void updateInputDevices () override {}
  int mapNextInput (int input, bool alternate, int unused, bool second, bool gameInput) override { return {}; }
  bool selectControlMap (const std::string& name) override { return {}; }
  bool getBindingDescription (io::IControlMap* map, int input, bool alternate, bool second, bool gameInput, std::string& key, std::wstring& text) override { return {}; }
  std::string getActiveControlMapName () override { return {}; }
  float getMouseSensitivity () override { return {}; }
  void setMouseSensitivity (float) override {}
  float getSlot48 () override { return {}; }
  void setSlot4C (float) override {}
  float getSlot50 () override { return {}; }
  void setSlot54 (float) override {}
  float getYawFactor () override { return {}; }
  void setYawFactor (float) override {}
  float getPitchFactor () override { return {}; }
  void setPitchFactor (float) override {}
  bool getInvertMouse () override { return {}; }
  void setInvertMouse (bool) override {}
  float getKeyboardSensitivity () override { return {}; }
  void setKeyboardSensitivity (float) override {}
  bool apply () override { return {}; }
  void deleteControlMapBackups () override {}
  void activateMouse () override {}
  void deactivateMouse () override {}
  bool isMappingInput () override { return {}; }
  void setMappingInput (bool) override {}
  std::string getMappedInputName () override { return {}; }
};
struct NullIAudioSettings : public IAudioSettings {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  std::string getFileName () override { return {}; }
  std::string getSettingsScript () override { return {}; }
  bool apply (bool reportErrors) override { return {}; }
  bool hasChanges () override { return {}; }
  void revertChanges () override {}
  void setDefaults () override {}
  bool needsRestart () override { return {}; }
  bool hasEax () override { return {}; }
  bool hasZenithBoard () override { return {}; }
  int getStatus () override { return {}; }
  bool getVoipEnabled () const override { return {}; }
  void setVoipEnabled (bool value) override {}
  float getVoipPlaybackVolume () const override { return {}; }
  void setVoipPlaybackVolume (float value) override {}
  float getVoipCaptureVolume () const override { return {}; }
  void setVoipCaptureVolume (float value) override {}
  float getVoipCaptureThreshold () const override { return {}; }
  void setVoipCaptureThreshold (float value) override {}
  bool getVoipBoostEnabled () const override { return {}; }
  void setVoipBoostEnabled (bool value) override {}
  bool getVoipUsePushToTalk () const override { return {}; }
  void setVoipUsePushToTalk (bool value) override {}
  std::string getProvider () const override { return {}; }
  void setProvider (std::string value) override {}
  std::string getSoundQuality () const override { return {}; }
  void setSoundQuality (std::string value) override {}
  float getEffectsVolume () const override { return {}; }
  void setEffectsVolume (float value) override {}
  float getMusicVolume () const override { return {}; }
  void setMusicVolume (float value) override {}
  float getHelpVoiceVolume () const override { return {}; }
  void setHelpVoiceVolume (float value) override {}
  bool getEnglishOnlyVoices () const override { return {}; }
  void setEnglishOnlyVoices (bool value) override {}
  bool getEnableEAX () const override { return {}; }
  void setEnableEAX (bool value) override {}
  std::vector<std::string> getProviderNames (int* count) override { return {}; }
  std::vector<std::string> getSoundQualityNames (int* count) override { return {}; }
  bool getAlwaysAllowSystemOpenAL () const override { return {}; }
  void setAlwaysAllowSystemOpenAL (bool value) override {}
  int getForceNumberOfVoices () const override { return {}; }
  void setForceNumberOfVoices (int value) override {}
};
struct NullISwiffPlayer : public ISwiffPlayer {
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  void setScale (float xScale, float yScale) override {}
  bool loadMovie (const char* movieName) override { return {}; }
  void update (float deltaTime) override {}
  void display () override {}
  bool isMovieLoaded () override { return {}; }
  void setRender (ISwiffRender* render) override {}
  ISwiffRender* getRender () override { return {}; }
  void setMousePositionDeferred (int x, int y) override {}
  void queueMouseState (int x, int y, int buttons) override {}
  void notifyKey (int code, int down) override {}
  void reserved14 (int a) override {}
  void reserved15 (int a) override {}
  void notifyChar (int character) override {}
  void notifyKeyState (int code, int down) override {}
  void resetModifierState () override {}
  void setTextInput (const char* text) override {}
  void getTextInput0 (std::string& out) override {}
  void getTextInput1 (std::string& out) override {}
  void setSwiffHost (ISwiffHost* host) override {}
  ISwiffHost* getSwiffHost () override { return {}; }
  char renderCapability0 (intptr_t a) override { return {}; }
  char renderCapability1 (intptr_t a) override { return {}; }
  int getMovieWidth () override { return {}; }
  int getMovieHeight () override { return {}; }

  void renderSetPairState (const std::string& textureName, int techniqueIndex) override {}
  void legacyModeOff () override {}
  void legacyModeOn () override {}
  char getModeFlag () override { return {}; }
  void setModeFlag (char v) override {}
  void notifyMouse (int x, int y, int buttons) override {}
  void processQueuedMouseState () override {}
  void* getBf2VoipClient () override { return {}; }
  void setVoipUpdateFlag (char v) override {}
};
struct NullIClassManager : public IClassManager {
  void registerServer(IClassServer*) override {}
  void addRef() override {} int getRef() override { return 1; } int release() override { return 1; } void* queryInterface(unsigned int) const override { return 0; }
  void unregisterServer (IClassServer*) override {}
  void setDefaultClass (unsigned int, unsigned int) override {}
  bool getDefaultClass (unsigned int, unsigned int&) override { return {}; }
  bool getClassName (unsigned int, std::string&) override { return {}; }
  bool getClassID (const std::string&, unsigned int&) override { return {}; }
  IBase* createInstance (unsigned int, IBase*) override { return {}; }
  IBase* createInstance (unsigned int, unsigned int, IBase*) override { return {}; }
  IBase* createInstance (std::string, unsigned int, IBase*) override { return {}; }
  bool setSingletonClass (const std::string&, unsigned int) override { return {}; }
  bool getSingletonClass (const std::string&, unsigned int&) override { return {}; }
  void registerSingleton (const SingletonRegInfo&) override {}
  void unregisterSingleton (const std::string&) override {}
  IBase* getSingleton (const std::string&) override { return {}; }
  void* getSingletonAs (const std::string&, unsigned int) override { return {}; }
  void registerSimpleSingleton (const std::string&, void*) override {}
  void unregisterSimpleSingleton (const std::string&) override {}
  void* getSimpleSingleton (const std::string&) const override { return {}; }
  std::string getPrintableSingletonList () const override { return {}; }
  void getAllClassIncludingSubstring (const std::string&, std::vector<std::string>&) const override {}
  void initSingletons () override {}
};
