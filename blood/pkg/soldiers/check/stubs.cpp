// Engine globals the animation code only registers with; every call on them does nothing.
#include <string>
static long nothing(){return 0;}
#define F4 (void*)nothing,(void*)nothing,(void*)nothing,(void*)nothing
static void* table[64]={F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4,F4};
static void* object[64]={(void*)table};
namespace dice{namespace hfe{
struct EventManager;struct ISystem;struct Mat4;namespace Math{struct Vec3;}
void* eventManager=object;void* g_system=object;
void setLowerCase(std::string&s){for(char&c:s)c=tolower((unsigned char)c);}
namespace io{void* fileChangeManager=object;void* mainConsole=object;struct Console{static std::string ignoredString_;};std::string Console::ignoredString_;}}}
namespace maya{using namespace dice::hfe;void applyIK2BoneSolver(const Math::Vec3&,const Math::Vec3&,const Math::Vec3&,const Math::Vec3&,const Math::Vec3&,Mat4&,Mat4&){__builtin_trap();}}
