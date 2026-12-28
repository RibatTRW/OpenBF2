// The engine's global variables for parts `engine` does not build: rendering, menus, settings, bots, network.
// They are null, as before those parts start. This file includes no engine header, because the names are
// enough for the linker and the real types would bring their parts along.
namespace dice { namespace hfe {
#define NONE(name) void* name = 0;
NONE(g_renderer) NONE(hudManager) NONE(serverInfo) NONE(serverSettings) NONE(g_autoPatch) NONE(g_bf2Render)
NONE(g_nullSound) NONE(g_swiffHost) NONE(bf2VoipClient) NONE(g_clanManager) NONE(g_demoLibrary)
NONE(g_newsManager) NONE(g_persistence) NONE(g_rankManager) NONE(reservedSlots)
NONE(g_audioSettings) NONE(g_videoSettings) NONE(g_globalSettings) NONE(g_hapticSettings) NONE(g_profileManager)
NONE(g_controlSettings) NONE(g_generalSettings) NONE(g_menuTeamManager) NONE(g_nullSoundEngine)
NONE(g_serverLogoManager) NONE(g_gameServerSettings) NONE(g_hudInformationLayer) NONE(g_localProfileManager)
NONE(g_serverBrowserManager) NONE(g_geometryTemplateManager) NONE(g_distributedLightRenderer) NONE(mapList)
NONE(menuLogic)
struct SingletonServer { static void* m_iNametagManager; };
void* SingletonServer::m_iNametagManager = 0;
namespace console { NONE(manager) }
namespace io { NONE(mainConsole) NONE(g_executingConsole) NONE(inputSampleLatency) }
namespace ai {
struct AITemplateManager { static void* m_instance; };
struct KitTemplateManager { static void* m_instance; };
struct WeaponTemplateManager { static void* m_instance; };
struct BFConsole { static void* m_instance; };
struct BFSingletonServer { static void *m_iaiEventCourier, *m_iaiPlayerCourier; };
struct CommonSingletonServer
{
    static void *m_iBFModuleCourier, *m_iDPStaticCreator, *m_iBFCollisionHandler, *m_iaiPathfindingCourier;
};
void* AITemplateManager::m_instance = 0;
void* KitTemplateManager::m_instance = 0;
void* WeaponTemplateManager::m_instance = 0;
void* BFConsole::m_instance = 0;
void* BFSingletonServer::m_iaiEventCourier = 0;
void* BFSingletonServer::m_iaiPlayerCourier = 0;
void* CommonSingletonServer::m_iBFModuleCourier = 0;
void* CommonSingletonServer::m_iDPStaticCreator = 0;
void* CommonSingletonServer::m_iBFCollisionHandler = 0;
void* CommonSingletonServer::m_iaiPathfindingCourier = 0;
}
} }
