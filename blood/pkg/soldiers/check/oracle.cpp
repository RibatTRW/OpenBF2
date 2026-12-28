// Replays a script of animation calls through the client's own C++ and writes every bone matrix.
#include "Animation/BoneAnimation/BoneAnimation.h"
#include "Animation/BoneAnimation/Skeleton.h"
#include "Animation/BoneAnimation/AnimationSystem.h"
#include "Animation/BoneAnimation/AnimationManager.h"
#include "Animation/BoneAnimation/Bundle.h"
#include "Animation/BoneAnimation/BundlePlayer.h"
#include "Animation/BoneAnimation/Trigger.h"
#include "Animation/BoneAnimation/TriggerManager.h"
#include "Animation/BoneAnimation/ValueHolder.h"
#include "Animation/BoneAnimation/CameraSpring.h"
#include "IO/File/File.h"
#include "IO/Stream/IStream.h"
#include "Core/Debug.h"
#include "Game/Utility/Vars.h"
#include "Math/Vec3.h"
#include "Math/Mat4.h"
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include <string>
using namespace dice;
using namespace dice::hfe;
static std::string root;
static std::string lower(std::string s){for(char&c:s){c=tolower((unsigned char)c);if(c=='\\')c='/';}return s;}
static std::vector<char> slurp(const std::string&p,bool&ok){std::ifstream f(root+"/"+lower(p),std::ios::binary);ok=(bool)f;return std::vector<char>((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());}
struct Mem:io::IStream{std::vector<char>d;size_t at=0;
 void addRef(){}int getRef(){return 1;}int release(){return 1;}void*queryInterface(unsigned)const{return 0;}
 unsigned read(void*b,unsigned n){if(n>d.size()-at)n=d.size()-at;memcpy(b,&d[at],n);at+=n;return n;}
 unsigned write(const void*,unsigned){return 0;}int skip(unsigned n){at+=n;return 0;}int getAvailableBytes(){return d.size()-at;}
 io::IStream*clone(){return 0;}bool canRead(){return true;}bool canWrite(){return false;}};
static Mem current;
int missing=0;
namespace dice{namespace hfe{
 bool Debug_quiet=true;
 float*Vars::getFloat(const char*,float v){return new float(v);}
 int*Vars::getInt(const char*,int v){return new int(v);}
 Debug::Debug(DebugType t,const std::string&f,int l,const std::string&fn):m_type(t),m_file(f),m_func(fn),m_line(l){}
 Debug::~Debug(){std::cerr<<"debug: "<<m_stream.str()<<"\n";}
 int compareIgnoreCase(const char*a,const char*b){return strcasecmp(a,b);}
 class ISystem;
 namespace io{
  File::File(){}File::~File(){}void File::close(){}
  bool File::open(const std::string&p,IFileSystem::FileMode,IFileSystem::FileAccess,unsigned){bool ok;current.d=slurp(p,ok);current.at=0;if(!ok)missing++;return ok;}
  IStream*File::getStream(){return &current;}
  int File::getSize(){return current.d.size();}
 }}}
static void script(anim::AnimationSystemTemplate*t,const std::string&path){
 bool ok;std::vector<char>d=slurp(path,ok);if(!ok){fprintf(stderr,"no %s\n",path.c_str());exit(3);}
 std::istringstream in(std::string(d.begin(),d.end()));std::string line;bool remark=false;
 anim::Bundle*b=0;
 while(std::getline(in,line)){std::istringstream w(line);std::string k,a,c;w>>k>>a>>c;k=lower(k);
  if(k=="beginrem")remark=true;if(k=="endrem"){remark=false;continue;}if(remark||k=="rem"||a.empty())continue;
  double v=atof(a.c_str());
  #define K(s) else if(k==s)
  if(k=="animationsystem.createvalueholder")anim::valueHolderManager->createValueHolder(a);
  K("animationvalueholder.values"){float n,x;std::istringstream q(line);q>>k>>v>>n>>x;anim::ValueHolder*h=anim::valueHolderManager->getActive();h->min=v;h->normal=fabsf(n);h->max=x;}
  K("animationvalueholder.stoponmessage")anim::valueHolderManager->getActive()->stopOnMessage=v;
  K("animationvalueholder.passonmessage")anim::valueHolderManager->getActive()->passOnMessage=v;
  if(!t)continue;
  anim::BundleManager*bm=t->m_bundleManager;anim::TriggerManager*tm=t->m_triggerManager;b=bm->getActiveBundlePtr();
  if(k=="animationsystem.createanimation")anim::animationManager->getAnimation(a);
  K("animationsystem.createbundle")bm->createBundle(a);
  K("animationsystem.createtrigger")tm->createTrigger(a,c);
  K("animationmanager.looping")anim::animationManager->getActiveAnimation()->looping=v!=0;
  K("animationmanager.length")anim::animationManager->getActiveAnimation()->setLength(v);
  K("animationmanager.fadeintime")anim::animationManager->getActiveAnimation()->m_blendInTime=v;
  K("animationmanager.ignoremotherorientation")anim::animationManager->getActiveAnimation()->m_baseBone=v;
  else if(k.compare(0,16,"animationbundle.")==0&&b){k=k.substr(16);
   if(k=="addanimation")b->addAnimation(a);K("setanimationstarttime")b->setAnimationStartTime(a,atof(c.c_str()));K("setanimationlength")b->setAnimationLength(a,atof(c.c_str()));
   K("addevent")b->addEvent(a);K("seteventstarttime")b->setEventStartTime(a,atof(c.c_str()));K("length")b->length=v;K("fadeintime")b->fadeInTime=v;K("fadeouttime")b->fadeOutTime=v;
   K("islooping")b->isLooping=v!=0;K("abruptplayback")b->abruptPlayback=v!=0;K("jumptolastanimationatstop")b->jumpToLastAnimationAtStop=v!=0;K("usespeedastime")b->useSpeedAsTime=v!=0;K("playbackward")b->playBackward=v!=0;K("playforever")b->playForever=v!=0;}
  else if(k.compare(0,17,"animationtrigger.")==0&&tm->m_activeTrigger){k=k.substr(17);anim::Trigger*g=tm->m_activeTrigger;
   if(k=="addchild")g->addChild(a);K("addbundle")g->addBundle(a);K("fadeintime")g->fadeInTime=v;K("valueholder")static_cast<anim::MovementTrigger*>(g)->setValueHolder(a);
   K("message")static_cast<anim::MessageTrigger*>(g)->m_message=v;K("usedirection")static_cast<anim::MovementTrigger*>(g)->setUseDirection(v!=0);K("triggeronacceleration")static_cast<anim::MovementTrigger*>(g)->setTriggerOnAcceleration(v!=0);
   K("idletime"){hfe::Vec2 r;sscanf(a.c_str(),"%f/%f",&r.x,&r.y);static_cast<anim::IdleTrigger*>(g)->setIdleTime(r);}}
 }
}
bool followAim(anim::Skeleton*,float,int);
int main(int n,char**v){
 root=v[1];std::ifstream in(v[2]);FILE*out=fopen(v[3],"wb");
 anim::animationManager=new anim::AnimationManager;anim::animationManager->m_deferLoading=false;anim::valueHolderManager=new anim::ValueHolderManager;
 anim::animationSystemTemplateManager=new anim::AnimationSystemTemplateManager;
 anim::Skeleton*ske=0;std::vector<Mat4>rest;std::vector<anim::BoneAnimation*>anims;std::vector<anim::AnimationSystemTemplate*>tmpl;std::vector<anim::AnimationSystem*>sys;
 std::string line;unsigned outs=0;
 while(std::getline(in,line)){std::istringstream w(line);std::string k,p;w>>k;
  if(k=="ske"){w>>p;bool ok;ske=new anim::Skeleton(p,&ok,0);if(!ok){fprintf(stderr,"skeleton %s refused\n",p.c_str());return 3;}rest.clear();for(int i=0;i<ske->m_boneCount;i++)rest.push_back(ske->m_bones[i].m_transform);}
  else if(k=="holders"){w>>p;script(0,p);}
  else if(k=="anim"){float len;int loop,base;w>>p>>loop>>base>>len;anim::BoneAnimation*a=new anim::BoneAnimation;if(!a->load(p))return 3;a->looping=loop;a->m_baseBone=base;if(len>0)a->setLength(len);anims.push_back(a);}
  else if(k=="system"){w>>p;anim::AnimationSystemTemplate*t=new anim::AnimationSystemTemplate;t->m_bundleManager=new anim::BundleManager(t);t->m_triggerManager=new anim::TriggerManager(t);anim::animationSystemTemplateManager->setActive(t);script(t,p);t->m_triggerManager->setPriosForTriggers();tmpl.push_back(t);}
  else if(k=="ready"){for(auto t:tmpl){t->m_bundleManager->postLoad();sys.push_back(new anim::AnimationSystem(*t));}}
  else if(k=="rest"){for(size_t i=0;i<rest.size();i++)ske->m_bones[i].m_transform=rest[i];}
  else if(k=="stage"){float we,ta,bl,fa,tb;int a,b;w>>we>>a>>ta>>bl>>fa>>b>>tb;if(b<0)ske->applyAnimation(anims[a],ta,we,fa);else ske->applyAnimations(anims[a],anims[b],ta,tb,bl,we,fa);}
  else if(k=="settle"){w>>ske->m_float00;}
  else if(k=="step"){int i;float dt;w>>i>>dt;sys[i]->update(0,dt);}
  else if(k=="pose"){int i,q;w>>i>>q;sys[i]->setTriggerPose(q);}
  else if(k=="once"){int i,q;w>>i>>q;sys[i]->setTriggerOnceMessage(q);}
  else if(k=="hold"){int i,q;w>>i>>q;sys[i]->setTriggerMessage(q);}
  else if(k=="release"){int i,q;w>>i>>q;sys[i]->clearTriggerMessage(q);}
  else if(k=="move"){int i;float dt,s;hfe::Vec3 d,l;w>>i>>dt>>d.x>>d.y>>d.z>>s>>l.x>>l.y>>l.z;sys[i]->setTriggerMovement(dt,d,s,l);}
  else if(k=="lead"){int i,j,q;w>>i>>j>>q;sys[i]->copyStateToSystem(sys[j],q);}
  else if(k=="sync"){int i,j;w>>i>>j;sys[i]->syncMovementAnimations(sys[j]);}
  else if(k=="play"){int i,q;w>>i>>p>>q;sys[i]->playTrigger(p,q);}
  else if(k=="apply"){int i,q;w>>i>>q;sys[i]->applyOnSkeleton(ske,q);}
  else if(k=="out"){ske->transform(0,-1);for(int i=0;i<ske->m_boneCount;i++)fwrite(ske->m_transforms[i].m,4,16,out);outs++;}
  else if(k=="aim"){unsigned b;float a;int q;w>>b>>q;memcpy(&a,&b,4);if(!followAim(ske,a,q)){fprintf(stderr,"no view has this pitch: %s\n",line.c_str());return 4;}for(int i=0;i<ske->m_boneCount;i++)fwrite(ske->m_transforms[i].m,4,16,out);outs++;}
  else if(!k.empty()){fprintf(stderr,"? %s\n",line.c_str());return 3;}
 }
 fclose(out);printf("%u poses, %d missing files\n",outs,missing);return 0;}
