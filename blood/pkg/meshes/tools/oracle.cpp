#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include "Code/BF2/Geom/StaticMeshTemplate.h"
#include "Code/BF2/Geom/BundledMeshTemplate.h"
#include "Code/BF2/Geom/BundledMeshMaterial.h"
#include "Code/BF2/Geom/BundledMeshStateManager.h"
#include "Code/BF2/RendDX9/RendDX9Base.h"
#include "Code/BF2/RendDX9/Texture.h"
#include "Code/BF2/IO/Stream/IStream.h"
using namespace dice::hfe;
using namespace dice::hfe::geom;
using namespace dice::hfe::io;
extern "C" char* _strlwr(char* s){ for(char*p=s;*p;++p) if(*p>='A'&&*p<='Z') *p+=32; return s; }
namespace renddx9abi {
void* engineAlloc(unsigned int n){ return std::calloc(1,n?n:1); }
void engineFree(void* p){ std::free(p); }
void logf(const char* fmt, ...){ va_list a; va_start(a,fmt); if(getenv("ORACLE_LOG")){ vfprintf(stderr,fmt,a); fputc('\n',stderr);} va_end(a); }
}
namespace dice { namespace hfe { namespace dx9rend {
IBase* g_Renderer = 0;
void* g_renderQueues = 0;
void* g_deviceCaps = 0;
void* g_bufferManager = 0;
float g_materialCapScale=1, g_materialCapBias=0, g_materialCapC=1, g_materialCapD=0;
int textureManagerDefaultMipClass(){ return 3; }
int textureManagerSwapDefaultMipClass(int){ return 3; }
struct TexEnt { std::string name; };
static void** texvt(); static std::map<std::string, EngineTexture*>& texmap(){ static std::map<std::string,EngineTexture*> m; return m; }
static std::map<EngineTexture*,std::string>& revmap(){ static std::map<EngineTexture*,std::string> m; return m; }
void* textureManagerGetTexture(const std::string& name){
    auto& m=texmap(); auto it=m.find(name);
    if(it==m.end()){ EngineTexture* p=(EngineTexture*)std::calloc(1,sizeof(EngineTexture)); p->vptr=texvt(); p->refCount=1000000; m[name]=p; revmap()[p]=name; return (void*)p; }
    return (void*)it->second;
}
const char* texName(void* p){ auto it=revmap().find((EngineTexture*)p); return it!=revmap().end()?it->second.c_str():"?"; }
int& rendererTailInt(unsigned int){ static int z=0; return z; }
unsigned int rendererRaPath(){ return 0; }
unsigned int rendererFrameOrdinal(){ return 0; }
bool readBoolSetting(const char*, bool d){ return d; }
void textureAddRef(::dice::hfe::dx9rend::EngineTexture* t){ if(t) ++t->refCount; }
void textureReleaseRef(::dice::hfe::dx9rend::EngineTexture*& t){ if(t) --t->refCount; }
static void texAddRefThunk(void* t){ ((::dice::hfe::dx9rend::EngineTexture*)t)->refCount++; }
static void** texvt(){ static void* vt[4]={0,0,(void*)&texAddRefThunk,0}; return vt; }
void pathToLower(std::string& v){ for(auto& c: v) if(c>='A'&&c<='Z') c+=32; }
struct FakeDecl { void** vptr; unsigned char elems[128]; unsigned int count; };
static void getDecl(void* self, unsigned short* out, unsigned int* n){
    FakeDecl* d=(FakeDecl*)self;
    unsigned int c=*n; if(c>d->count) c=d->count;
    std::memcpy(out,d->elems,c*8);
    *n=d->count;
}
static void fakeNoop(){}
static unsigned char g_attrs[32][8]; static unsigned g_attr_count=0;
void* vertexDeclarationCreate(const void* elements){
    FakeDecl* d=(FakeDecl*)std::calloc(1,sizeof(FakeDecl));
    { const unsigned char* e=(const unsigned char*)elements; unsigned n=0;
      while(n<32 && e[n*8]!=255){ std::memcpy(g_attrs[n],e+n*8,8); n++; }
      g_attr_count=n;
    }
    static void** vt=0;
    if(!vt){ vt=(void**)std::calloc(8,sizeof(void*)); vt[4]=(void*)&getDecl; for(int i=0;i<8;i++) if(!vt[i]) vt[i]=(void*)&fakeNoop; }
    d->vptr=vt;
    const unsigned char* e=(const unsigned char*)elements; unsigned int n=0;
    for(;n<16;n++){ if(e[n*8]==255){n++;break;} }
    if(n>16)n=16;
    d->count=n; std::memcpy(d->elems,e,(size_t)n*8);
    return d;
}
void vertexDeclarationRelease(void*){}
IDirect3DVertexDeclaration9* vertexDeclarationD3D(void* wrapper){ return (IDirect3DVertexDeclaration9*)wrapper; }
void* createVertexBuffer(void*,unsigned int,unsigned int,const std::string&,unsigned int){ return 0; }
void* vertexBufferLock(void*,unsigned int,unsigned int,unsigned int){ return 0; }
bool vertexBufferUnlock(void*){ return true; }
void vertexBufferRelease(void*){}
void* bufferManagerCreateIndexBuffer(unsigned int,unsigned int,unsigned int){ return 0; }
void* indexBufferLock(void*,unsigned int,unsigned int,unsigned int){ return 0; }
bool indexBufferUnlock(void*){ return true; }
void indexBufferRelease(void*){}
unsigned int vertexBufferStride(void*){ return 0; }
unsigned int vertexBufferByteSize(void*){ return 0; }
void textureDtor(::dice::hfe::dx9rend::EngineTexture*){}
} } }
namespace dice { namespace hfe { namespace geom {
dx9rend::Effect* g_bundledShadowEffect = 0;
unsigned char g_bundledMeshTechniquesPending = 1;
} } }
namespace dice { namespace hfe { namespace dx9rend { namespace Ra {
static int dummyHolder;
void* raHolderInt(){ return &dummyHolder; } void* raHolderBool(){ return &dummyHolder; }
void* raHolderVec2(){ return &dummyHolder; } void* raHolderVec4(){ return &dummyHolder; }
void* raHolderFloat(){ return &dummyHolder; } void* raHolderFloatSplat(){ return &dummyHolder; }
void* raHolderEngineTexture(){ return &dummyHolder; } void* raHolderVtable(){ return &dummyHolder; }
} } } }
namespace dice { namespace hfe { namespace dx9rend {
Ra::MetaFx* effectManagerGetMetaFx(const std::string&){ return 0; }
} } }
struct MemStream : public INonlinearStream {
    std::vector<unsigned char> data; size_t pos; int refs;
    MemStream(const std::vector<unsigned char>& d):data(d),pos(0),refs(1){}
    void addRef() override { ++refs; }
    int getRef() override { return refs; }
    int release() override { --refs; if(refs==0){ delete this; return 0;} return refs; }
    void* queryInterface(unsigned int iid) const override { return iid==1?(void*)this:0; }
    unsigned int read(void* b, unsigned int n) override { size_t avail=data.size()>pos?data.size()-pos:0; size_t c=n<avail?n:avail; if(c) std::memcpy(b,data.data()+pos,c); pos+=c; return (unsigned int)c; }
    unsigned int write(const void*, unsigned int){ return 0; }
    int skip(unsigned int off) override { pos+=off; if(pos>data.size()) pos=data.size(); return 0; }
    int getAvailableBytes() override { return (int)(data.size()-pos); }
    IStream* clone() override { return 0; }
    bool canRead() override { return true; }
    bool canWrite() override { return false; }
    int seek(SeekOrigin o, int off) override { long long np=0; if(o==SEEKORIGIN_BEGIN) np=off; else if(o==SEEKORIGIN_CURRENT) np=(long long)pos+off; else np=(long long)data.size()+off; if(np<0) np=0; pos=(size_t)np; return 0; }
    int getPosition() override { return (int)pos; }
    int getSize() override { return (int)data.size(); }
};
static uint32_t bits(float f){ uint32_t u; std::memcpy(&u,&f,4); return u; }
static void printBounds(const MeshBounds& b){
    printf(" %08x %08x %08x %08x %08x %08x", bits(b.min.x),bits(b.min.y),bits(b.min.z), bits(b.max.x),bits(b.max.y),bits(b.max.z));
}
int main(int argc, char** argv){
    if(argc<3){ fprintf(stderr,"usage: oracle S|B file...\n"); return 2; }
    // setup static state manager
    static unsigned char smstorage[sizeof(StaticMeshStateManager)];
    g_staticMeshStateManager = staticMeshStateManagerConstruct(smstorage);
    g_staticMeshQualityMasks.clear(); for(int i=0;i<4;i++) g_staticMeshQualityMasks.push_back(0xFFFFFFFFu);
    bundledMeshStateManagerRetain();
    for(int ai=2; ai<argc; ++ai){
        FILE* f=fopen(argv[ai],"rb"); if(!f){ fprintf(stderr,"open fail %s\n",argv[ai]); return 3; }
        fseek(f,0,SEEK_END); long len=ftell(f); fseek(f,0,SEEK_SET);
        std::vector<unsigned char> buf((size_t)len); if(len>0 && fread(buf.data(),1,(size_t)len,f)!=(size_t)len){ fprintf(stderr,"read fail\n"); return 3;} fclose(f);
        MemStream* ms=new MemStream(buf);
        if(argv[1][0]=='S'){
            static unsigned char storage[sizeof(StaticMeshTemplate)];
            StaticMeshTemplate* t = new(storage) StaticMeshTemplate();
            t->m_path=""; t->m_name="test";
            bool hdr = t->readHeader(ms);
            if(!hdr){ printf("ERR header %s\n",argv[ai]); continue; }
            t->readGeometry(ms); t->readTrailer(ms); t->readLods(ms); t->readMaterials(ms);
            printf("S %s head=%u ver=%u vc=%u ic=%u stride=%u prim=%u bounds=",argv[ai],t->m_head,t->m_version,t->m_vertexCount,t->m_indexCount,t->m_vertexStride,t->m_primitiveType);
            printBounds(t->m_bounds);
            printf(" attrs=%u\n", dx9rend::g_attr_count);
            for(unsigned ai=0; ai<dx9rend::g_attr_count; ++ai){
                unsigned char* a=dx9rend::g_attrs[ai];
                printf(" A %u %u %u %u %u %u\n", (unsigned)(a[0]|(a[1]<<8)), (unsigned)(a[2]|(a[3]<<8)), (unsigned)a[4],(unsigned)a[5],(unsigned)a[6],(unsigned)a[7]);
            }
            printf(" geoms=%zu\n", t->m_geoms.size());
            for(size_t g=0; g<t->m_geoms.size(); ++g){
                printf(" G%zu lods=%zu\n", g, t->m_geoms[g].lods.size());
                for(size_t l=0; l<t->m_geoms[g].lods.size(); ++l){
                    const StaticMeshLod& lod=t->m_geoms[g].lods[l];
                    printf("  L%zu", l); printBounds(lod.bounds);
                    printf(" vc=%u pc=%u\n", lod.vertexCount, lod.primitiveCount);
                    if(g<t->m_materials.size() && l<t->m_materials[g].size()){
                        const StaticMeshMaterialList& ms2=t->m_materials[g][l];
                        printf("  D=%zu\n", ms2.size());
                        for(const auto& m: ms2){
                            printf("   M alpha=%u vs=%u is=%u pc=%u vc=%u u4=%u u5=%u shader=%s combo=%u tex=", m.m_alphaMode,m.m_vertexStart,m.m_indexStart,m.m_primitiveCount,m.m_vertexCount,m.m_u4,m.m_u5u6, m.m_shaderMaterial?m.m_shaderMaterial->name.c_str():"(null)", m.m_shaderMaterial?m.m_shaderMaterial->shaderCombo:99u);
                            if(m.m_shaderMaterial){ for(int k=1;k<8;k++){ void* p=m.m_shaderMaterial->textures[k]; if(p){ printf("[%s]", dx9rend::texName(p)); } } }
                            printf("\n");
                        }
                    } else printf("  D=0\n");
                }
            }
            t->destroyMembers();
        } else {
            static unsigned char storage[sizeof(BundledMeshTemplate)];
            BundledMeshTemplate* t = new(storage) BundledMeshTemplate();
            t->m_path=""; t->m_name="test";
            bool hdr = t->readHeader(ms);
            if(!hdr){ printf("ERR header %s\n",argv[ai]); continue; }
            t->readGeometry(ms); t->readTrailer(ms); t->readLods(ms); t->readMaterials(ms);
            printf("B %s head=%u ver=%u vc=%u ic=%u stride=%u prim=%u bounds=",argv[ai],t->m_head,t->m_version,t->m_vertexCount,t->m_indexCount,t->m_vertexStride,t->m_primitiveType);
            printBounds(t->m_bounds);
            printf(" attrs=%u\n", dx9rend::g_attr_count);
            for(unsigned ai=0; ai<dx9rend::g_attr_count; ++ai){
                unsigned char* a=dx9rend::g_attrs[ai];
                printf(" A %u %u %u %u %u %u\n", (unsigned)(a[0]|(a[1]<<8)), (unsigned)(a[2]|(a[3]<<8)), (unsigned)a[4],(unsigned)a[5],(unsigned)a[6],(unsigned)a[7]);
            }
            printf(" geoms=%zu\n", t->m_geoms.size());
            for(size_t g=0; g<t->m_geoms.size(); ++g){
                printf(" G%zu lods=%zu\n", g, t->m_geoms[g].lods.size());
                for(size_t l=0; l<t->m_geoms[g].lods.size(); ++l){
                    const BundledMeshLod& lod=t->m_geoms[g].lods[l];
                    printf("  L%zu", l); printBounds(lod.bounds);
                    printf(" partCount=%u\n", lod.partCount);
                    if(g<t->m_materials.size() && l<t->m_materials[g].size()){
                        const auto& ms2=t->m_materials[g][l];
                        printf("  D=%zu\n", ms2.size());
                        for(auto* m: ms2){
                            printf("   M kind=%d vs=%u is=%u pc=%u vc=%u u4=%u u5=%u name=%s alphaTest=%u tex=", m->m_kind,m->m_vertexStart,m->m_indexStart,m->m_primitiveCount,m->m_vertexCount,0u,0u, m->m_state?m->m_state->m_name.c_str():"(null)", m->m_state?(unsigned)m->m_state->m_alphaTest:0u);
                            if(m->m_state){ for(auto* p: m->m_state->m_textures){ if(p){ printf("[%s]", dx9rend::texName(p)); } else printf("[-]"); } }
                            printf("\n");
                        }
                    } else printf("  D=0\n");
                }
            }
            t->destroyMembers();
        }
        delete ms;
    }
    return 0;
}
