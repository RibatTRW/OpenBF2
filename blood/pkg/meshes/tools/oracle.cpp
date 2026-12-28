#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <chrono>
#include <algorithm>
#include "Code/BF2/Geom/StaticMeshTemplate.h"
#include "Code/BF2/Geom/BundledMeshTemplate.h"
#include "Code/BF2/Geom/BundledMeshMaterial.h"
#include "Code/BF2/Geom/BundledMeshStateManager.h"
#include "Code/BF2/RendDX9/RendDX9Base.h"
#include "Code/BF2/RendDX9/Texture.h"
#include "Code/BF2/GeomMisc/FSQuadDrawer.h"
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
struct OracleBuffer { std::vector<unsigned char> data; unsigned int stride; };
static void* newBuffer(size_t bytes, unsigned int stride){ OracleBuffer* b=new OracleBuffer; b->data.assign(bytes,0); b->stride=stride; return b; }
static void* lockBuffer(void* w, size_t offset){ OracleBuffer* b=static_cast<OracleBuffer*>(w); return b&&offset*b->stride<b->data.size()?b->data.data()+offset*b->stride:0; }
void* createVertexBuffer(void*,unsigned int count,unsigned int stride,const std::string&,unsigned int){ return newBuffer((size_t)count*stride,stride); }
void* vertexBufferLock(void* w,unsigned int offset,unsigned int,unsigned int){ return lockBuffer(w,offset); }
bool vertexBufferUnlock(void*){ return true; }
void vertexBufferRelease(void* w){ delete static_cast<OracleBuffer*>(w); }
// D3DFMT_INDEX16 is 101; the only other index format D3D9 has is INDEX32.
void* bufferManagerCreateIndexBuffer(unsigned int count,unsigned int,unsigned int format){ const unsigned int size=format==101?2:4; return newBuffer((size_t)count*size,size); }
void* indexBufferLock(void* w,unsigned int offset,unsigned int,unsigned int){ return lockBuffer(w,offset); }
bool indexBufferUnlock(void*){ return true; }
void indexBufferRelease(void* w){ delete static_cast<OracleBuffer*>(w); }
unsigned int vertexBufferStride(void* w){ return static_cast<OracleBuffer*>(w)->stride; }
unsigned int vertexBufferByteSize(void* w){ return (unsigned int)static_cast<OracleBuffer*>(w)->data.size(); }
IDirect3DVertexBuffer9* vertexBufferD3D(void* w){ return static_cast<IDirect3DVertexBuffer9*>(w); }
IDirect3DIndexBuffer9* indexBufferD3D(void* w){ return static_cast<IDirect3DIndexBuffer9*>(w); }
void textureDtor(::dice::hfe::dx9rend::EngineTexture*){}
} } }
namespace dice { namespace hfe { namespace geom {
dx9rend::Effect* g_bundledShadowEffect = 0;
Math::Vec2 textureReciprocalSize(const dx9rend::EngineTexture*){ return Math::Vec2(); }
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

// The C++ loader hands vertex bytes to the GPU and never decodes them, so the values compared are
// these D3D9 declaration-type rules applied to what the loader put in its vertex buffer. They are
// written from the D3D9 definitions, not from the Blood reader: a shared mistake would hide itself.
static const unsigned int kTypeBytes[17]  = {4,8,12,16,4,4,4,8,4,4,8,4,8,4,4,4,8};
static const unsigned int kTypeFloats[17] = {1,2,3,4,4,4,2,4,4,2,4,2,4,3,3,2,4};
static uint32_t halfBits(unsigned int h){
    const uint32_t sign=(h&0x8000u)<<16; int exponent=(h>>10)&31; uint32_t mantissa=h&1023u;
    if(exponent==31) return sign|0x7f800000u|(mantissa<<13);
    if(exponent==0){
        if(!mantissa) return sign;
        exponent=1; while(!(mantissa&1024u)){ mantissa<<=1; --exponent; } mantissa&=1023u;
    }
    return sign|((uint32_t)(exponent+112)<<23)|(mantissa<<13);
}
static unsigned int u16at(const unsigned char* p){ return p[0]|(p[1]<<8); }
static int s16at(const unsigned char* p){ const int v=(int)u16at(p); return v>=32768?v-65536:v; }
static void decode(std::vector<uint32_t>& out, const unsigned char* p, unsigned int type){
    const unsigned int n=kTypeFloats[type];
    uint32_t packed=0; if(type==13||type==14) std::memcpy(&packed,p,4);
    for(unsigned int i=0;i<n;++i){
        float f=0;
        switch(type){
            case 0: case 1: case 2: case 3: { uint32_t raw; std::memcpy(&raw,p+4*i,4); out.push_back(raw); continue; }
            case 4: f=(float)p[i<3?2-i:3]/255.0f; break;
            case 5: f=(float)p[i]; break;
            case 6: case 7: f=(float)s16at(p+2*i); break;
            case 8: f=(float)p[i]/255.0f; break;
            case 9: case 10: f=(float)s16at(p+2*i)/32767.0f; break;
            case 11: case 12: f=(float)u16at(p+2*i)/65535.0f; break;
            case 13: f=(float)((packed>>(10*i))&1023u); break;
            case 14: { const int v=(int)((packed>>(10*i))&1023u); f=(float)(v>=512?v-1024:v)/511.0f; break; }
            case 15: case 16: out.push_back(halfBits(u16at(p+2*i))); continue;
        }
        out.push_back(bits(f));
    }
}

struct Attr { unsigned int stream, offset, type, method, usage, usageIndex, floatOffset, floatCount; };
static std::vector<Attr> declaredAttributes(){
    std::vector<Attr> out; unsigned int floats=0;
    for(unsigned int i=0;i<dx9rend::g_attr_count;++i){
        const unsigned char* a=dx9rend::g_attrs[i];
        Attr x={u16at(a),u16at(a+2),a[4],a[5],a[6],a[7],floats,0};
        if(x.type>16){ fprintf(stderr,"attribute type %u is not a D3D9 declaration type\n",x.type); exit(4); }
        x.floatCount=kTypeFloats[x.type]; floats+=x.floatCount; out.push_back(x);
    }
    return out;
}
static void writeU64(FILE* f, uint64_t v){ fwrite(&v,8,1,f); }

// Runs the loader's own two upload steps and writes what they left in the buffers: the decoded
// vertex values, then the indices widened to u32. The base steps are called by name because the
// static and bundled overrides repack vertices for the GPU, losing the values the file holds.
static void writeBuffers(FILE* blob, MeshTemplate* t, const std::vector<Attr>& attrs){
    t->MeshTemplate::buildVertexBuffers();
    t->MeshTemplate::buildIndexBuffer();
    const dx9rend::OracleBuffer* vb=static_cast<dx9rend::OracleBuffer*>(t->m_vertexBuffer);
    const dx9rend::OracleBuffer* ib=static_cast<dx9rend::OracleBuffer*>(t->m_indexBuffer);
    const size_t stride=t->m_vertexStride;
    std::vector<uint32_t> values;
    for(size_t v=0;v<t->m_vertexCount;++v)
        for(const Attr& a: attrs){
            if(a.offset+kTypeBytes[a.type]>stride){ fprintf(stderr,"attribute past the vertex stride\n"); exit(4); }
            decode(values,vb->data.data()+v*stride+a.offset,a.type);
        }
    writeU64(blob,values.size());
    if(!values.empty()) fwrite(values.data(),4,values.size(),blob);
    std::vector<uint32_t> indices(ib->data.size()/2);
    for(size_t i=0;i<indices.size();++i) indices[i]=u16at(ib->data.data()+2*i);
    writeU64(blob,indices.size());
    if(!indices.empty()) fwrite(indices.data(),4,indices.size(),blob);
}

static void printHead(const char* kind, const char* path, MeshTemplate* t, const MeshBounds& bounds, const std::vector<Attr>& attrs){
    unsigned int floats=0; for(const Attr& a: attrs) floats+=a.floatCount;
    printf("%s %s head=%u ver=%u vc=%u ic=%u stride=%u prim=%u bounds=",kind,path,t->m_head,t->m_version,t->m_vertexCount,t->m_indexCount,t->m_vertexStride,t->m_primitiveType);
    printBounds(bounds);
    printf(" attrs=%zu trailer=%u floats=%u\n", attrs.size(), t->m_u2, floats);
    for(const Attr& a: attrs)
        printf(" A %u %u %u %u %u %u %u %u\n",a.stream,a.offset,a.type,a.method,a.usage,a.usageIndex,a.floatOffset,a.floatCount);
}

// What the loader put in the material's parameter block: cull mode 1 is D3DCULL_NONE.
static void printState(const RaMaterialParameters& p){
    printf("   M two=%d test=%d ref=%d", p.cullMode.value==1?1:0, p.alphaTest.value?1:0, p.alphaTestRef.value);
}

int main(int argc, char** argv){
    if(argc<4){ fprintf(stderr,"usage: oracle S|B values.out file...\n"); return 2; }
    FILE* blob=fopen(argv[2],"wb"); if(!blob){ fprintf(stderr,"cannot write %s\n",argv[2]); return 3; }
    // setup static state manager
    static unsigned char smstorage[sizeof(StaticMeshStateManager)];
    g_staticMeshStateManager = staticMeshStateManagerConstruct(smstorage);
    g_staticMeshQualityMasks.clear(); for(int i=0;i<4;i++) g_staticMeshQualityMasks.push_back(0xFFFFFFFFu);
    bundledMeshStateManagerRetain();
    // finalizeMaterials reads one capability word, to pick unpack constants nothing here compares.
    static uint32_t deviceCaps[128]; dx9rend::g_deviceCaps=deviceCaps;
    const bool isStatic=argv[1][0]=='S';
    long long parseNs=0; unsigned int parsed=0;
    for(int ai=3; ai<argc; ++ai){
        FILE* f=fopen(argv[ai],"rb"); if(!f){ fprintf(stderr,"open fail %s\n",argv[ai]); return 3; }
        fseek(f,0,SEEK_END); long len=ftell(f); fseek(f,0,SEEK_SET);
        std::vector<unsigned char> buf((size_t)len); if(len>0 && fread(buf.data(),1,(size_t)len,f)!=(size_t)len){ fprintf(stderr,"read fail\n"); return 3;} fclose(f);
        MemStream* ms=new MemStream(buf);
        if(isStatic){
            static unsigned char storage[sizeof(StaticMeshTemplate)];
            StaticMeshTemplate* t = new(storage) StaticMeshTemplate();
            t->m_path=""; t->m_name="test";
            const auto start=std::chrono::steady_clock::now();
            bool hdr = t->readHeader(ms);
            if(!hdr){ printf("ERR header %s\n",argv[ai]); continue; }
            t->readGeometry(ms); t->readTrailer(ms); t->readLods(ms); t->readMaterials(ms);
            parseNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count(); ++parsed;
            const std::vector<Attr> attrs=declaredAttributes();
            writeBuffers(blob,t,attrs);
            // Lightmap stream setup needs a live renderer and decides neither cull nor alpha test.
            t->m_finished=0;
            t->finalizeMaterials();
            printHead("S",argv[ai],t,t->m_bounds,attrs);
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
                            printState(*reinterpret_cast<const RaMaterialParameters*>(m.m_parameters));
                            printf(" alpha=%u vs=%u is=%u pc=%u vc=%u u4=%u u5=%u box=",m.m_alphaMode,m.m_vertexStart,m.m_indexStart,m.m_primitiveCount,m.m_vertexCount,m.m_u4,m.m_u5u6);
                            printBounds(m.m_bounds);
                            printf(" shader=%s combo=%u tex=", m.m_shaderMaterial?m.m_shaderMaterial->name.c_str():"(null)", m.m_shaderMaterial?m.m_shaderMaterial->shaderCombo:99u);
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
            const auto start=std::chrono::steady_clock::now();
            bool hdr = t->readHeader(ms);
            if(!hdr){ printf("ERR header %s\n",argv[ai]); continue; }
            t->readGeometry(ms); t->readTrailer(ms); t->readLods(ms); t->readMaterials(ms);
            parseNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count(); ++parsed;
            const std::vector<Attr> attrs=declaredAttributes();
            writeBuffers(blob,t,attrs);
            t->finalizeMaterials();
            printHead("B",argv[ai],t,t->m_bounds,attrs);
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
                            printState(bundledMeshMaterialParameters(m));
                            printf(" kind=%d vs=%u is=%u pc=%u vc=%u name=%s tex=", m->m_kind,m->m_vertexStart,m->m_indexStart,m->m_primitiveCount,m->m_vertexCount, m->m_state?m->m_state->m_name.c_str():"(null)");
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
    if(fclose(blob)!=0){ fprintf(stderr,"write fail %s\n",argv[2]); return 3; }
    printf("PARSE ns=%lld files=%u\n", parseNs, parsed);
    return 0;
}
