# The player functions the menus call

This folder ports the functions `Code/BF2/External/gameswf/SwiffPlayer/SwiffPlayer.cpp` defines
from its start through line 4,522 (`as_profile_createOnlineAccount`) that the seven BF2 and
PR menu movies call. Every offered function is listed in `state.blood`; the tests in
`player_tests.blood` call each with 100 deterministic pseudo-random argument lists against a
recorder host.

## Movie-called functions implemented

- Cursor: `getCursor`, `setCursor`, `enableCursor`.
- Client: `getCommandlineOption`, `setCommandlineOption`, `getPlayerName`, `setPlayerName`,
  `hasUserEscapedFromGame`, `getLoadProgress`, `getEORType`, `getTimeUntilRestart`,
  `getTotalTimeUntilRestart`, `getCurrentLoadFile`.
- General: `getHostVersion`, `flushList`, `setFilter`, `setSortOrder`, `getListRevision`,
  `cacheExtendedServerInfo`, `getListEntries`. `getListEntries` serves `localProfiles`, `country`,
  `teamScore`, `ticketHistory`, `players`, `videoSettings`, `audioSettings`, `serverExtendedInfo`,
  `staticExtendedServerInfo`, `topPlayers`, `topSquads`, `hscoreKits`, `hscoreVehicles`,
  `hscores`, `serverList`, `serverListLAN`, `favouriteServers`, `installedMaps`, `eorsinfo`,
  `demobm`, `demos`, `gender`, `modfilter`, `age`, `ranklist`, `suggestNicks`, `missionList`,
  `profileSearch`, `mods`, `teamSummary`, `credits`, `teams`, `kits`, `equipments`,
  `equipslots`, `mapList`, `gmodes`, `sfgmodes`, `lboardcat`, `lctop`, `weaponselect`,
  `thresholdselect`, `tempList`, and the shared empty answer; it returns no result for `serverHistory`, as the shipped branch does.
  The arms whose helpers live after line 4,522 in `SwiffPlayer.cpp` or in
  `SwiffNativesRecovered.inl` (`dateOfBirth`, `playerStats`, `wpstats`, `profileSelection`,
  `unlockeq`, awards, the remaining leaderboards and the profile edit arms), remain for later
  pieces. `weaponselect` reads the haptic page from `State`, which the page setter outside this
  folder fills; the default page 0 is tested, and the state test covers pages -1 and 0..5.
- Logic: `isGameRunning`, `getActivateReason`, `getFrameLabel`, `getModVersion`, `active`,
  `setAsync`, `setDecimals`, `disconnectGame`, `setIsLoading`, `getIsLoading`,
  `isFirstTimeLoading`, `isAbortLoadLevel`, `getNumRoundsLeft`, `isLoadingDemo`, `readyToPlay`,
  `joinCommandlineServer`, `isCapsLockPressed`, `getStorageString`, `setStorageString`,
  `eraseStorageString`, `getDefaultLevel`, `setFrameLabel`, `enableScroller`.
- Locale and MessageHandler: `getString`, `getNumMessages`.
- Sound: `playSound`, `voipStopTest`.
- VideoSettings: `apply`, `cancel`, `canApply`, `reset`, every quality setter,
  `setResolution`, `setAntialiasing`, `setViewDistanceScale`, `getViewDistanceScale`,
  `setVideoOptionScheme`, `getVideoOptionScheme`, `detectVideoScheme`,
  `setTextureFilteringQuality`, `getSelectedResolution`, `getSelectedOverallQuality`,
  `getSelectedTerrainQuality`, `getSelectedEffectsQuality`, `getSelectedGeometryQuality`,
  `getSelectedTexturequality`, `getSelectedLightingQuality`, `getSelectedDynamicShadowsQuality`,
  `getSelectedDynamicLightingQuality`, `getSelectedVideoOptionScheme`,
  `getSelectedAntialias`, `getSelectedTextureFiltering`, `needsReboot`,
  `isRunningWithUnsupportedDrivers`, `isOptimzingShaders`, `getLCDDisplayModes`,
  `setLCDDisplayModes`.
- Multiplay: `isGameSpyAvailable`, `getConnectToIpPort`, `getConnectToIpHost`,
  `setConnectToIpPort`, `setConnectToIpHost`, `stopBrowser`, `browse`.
- Profile: `getLoginStatus`, `getNumLocalProfiles`, `getNamePrefix`, `logout`,
  `loginOnlineAccount`, `loginOnlineAccountWithEmail`, `loginOnlineAccountWithNick`,
  `createOfflineAccount`, `createOnlineAccount`, `loginOfflineAccount`, `getFirstCountry`,
  `getCurrentRankId`.
- EndOfRound: `getMapPath`, `hasMap`, `getMapName`, `getMapSize`, `getMapMaxPlayers`,
  `getMapDescription`, `getMapGameMode`, `getMapGameModeDescription`, `getMapGameModeName`,
  `getPreviousMapPath`, `getPreviousMapName`, `getPreviousMapSize`,
  `getPreviousMapMaxPlayers`, `getPreviousMapDescription`, `getPreviousMapGameMode`,
  `getPreviousMapGameModeDescription`, `getPreviousMapGameModeName`, `getTeamName`,
  `getNumVictories`, `getWinningTeam`, `getTicketHistorySum`, `getMyTeam`,
  `getPreviousTeamName`, `getSquadTeamName`, `getKitNameFromId`,
  `getTeamNameOfPlayerAtPosition`.
- ServerInfo: `getWelcomeMessage`, `getCommunityLogo`, `getSponsorLogo`, `getServerName`.
- PlayerStats: `getRankString`, `getPromotedRank`, `getDemotedRank`, `getNextPromotionRank`,
  `getNextDemomotionRank`.

## Functions in the same range that no menu movie calls

These are named but not written: `Logic.getCommandLine`, the raw video getters
`VideoSettings.getTerrainQuality`, `getGeometryQuality`, `getLightingQuality`,
`getDynamicLightingQuality`, `getDynamicShadowsQuality`, `getEffectsQuality`,
`getTextureQuality`, `getTextureFilteringQuality`, `getResolution`, `getAntialiasing` (the movies
read the `getSelected*` rows instead), and `VideoSettings.needsRestart` (the movies call
`needsReboot`). Functions the movies call from later parts of `SwiffPlayer.cpp` and from
`SwiffNativesRecovered.inl` belong to the other swarm pieces.
