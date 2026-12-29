import sys, pathlib, os, collections, subprocess, re
sys.dont_write_bytecode=True
repo=pathlib.Path(os.environ["REPO"]).resolve(); sys.path.insert(0,str(repo/"blood/checks"))
import common; from parts import flash_script as f
w=pathlib.Path(sys.argv[1]).resolve(); w.mkdir(parents=True,exist_ok=True)
ctx=common.Ctx(work=w,data=pathlib.Path("/none"),blood=os.environ["BLOOD"])
(w/"h.h").write_text('''
#ifdef __cplusplus
#include <execinfo.h>
#include <ucontext.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
static void on_bad(int s, siginfo_t* i, void* c){ greg_t* g=((ucontext_t*)c)->uc_mcontext.gregs; char*lo=(char*)g[REG_RSP]; void** q=(void**)g[REG_RSP];
 dprintf(2,"BT %d",s); dprintf(2," %p",(void*)g[REG_RIP]);
 int f=open("/proc/self/mem",0); for(int k=0,n=0;k<4000&&n<9;k++){ void* v=0; if(pread(f,&v,8,(off_t)(size_t)(q+k))!=8)break; if((size_t)v>0x401000&&(size_t)v<0x600000){dprintf(2," %p",(void*)((char*)v-1));n++;} }
 dprintf(2," rsp%lx\\n",(long)g[REG_RSP]&0xfffffff); signal(s,SIG_DFL); raise(s);}
struct put_bad{ put_bad(){ static char st[65536]; stack_t k={}; k.ss_sp=st; k.ss_size=sizeof st; sigaltstack(&k,0); struct sigaction a={}; a.sa_sigaction=on_bad; a.sa_flags=SA_ONSTACK|SA_SIGINFO; sigaction(SIGSEGV,&a,0); sigaction(SIGABRT,&a,0); sigaction(SIGILL,&a,0); sigaction(SIGTRAP,&a,0); sigaction(SIGFPE,&a,0); sigaction(SIGBUS,&a,0); sigaction(SIGALRM,&a,0);} };
static put_bad put_bad_now;
#endif
''')
o=w/"dbg"
if not o.exists():
    f.FLAGS+= ["-g"]
    (w/"d.cpp").write_text(f'#include "{w}/h.h"\n#include "{repo}/blood/checks/cpp/flash_script.cpp"\n')
    ctx.cxx_compile([w/"d.cpp",*[f.EXT/s for s in f.ENGINE]],f.FLAGS,o,includes=[f.EXT,f.EXT/"gameswf",f.CODE],link=f.LINK)
cases=f.random_cases(0,int(sys.argv[2])); f.write_cases(w/"c.txt",cases)
r=subprocess.run([str(o),str(w/"c.txt")],capture_output=True,text=True,errors="replace")
raw=[l.split()[1:] for l in r.stderr.split("\n") if l.startswith("BT")]
print(collections.Counter(b[0] for b in raw)); bts=[[a for a in b[1:] if not a.startswith('rsp') and a!='(nil)'] for b in raw]; print([b[-1] for b in raw][:8])
print(len(bts),"stopped", collections.Counter(re.findall(r"\n(crash|endless|refused)\n",r.stdout)))
alla=sorted({a for b in bts for a in b[:9]})
s=subprocess.run(["addr2line","-e",str(o),"-f","-s",*alla],capture_output=True,text=True).stdout.split("\n")
m={a:s[2*i][:44]+" "+s[2*i+1] for i,a in enumerate(alla)}
c=collections.Counter(" < ".join(m[a].replace("(discriminator 1)","").replace("gameswf_action.cpp","A").replace("_ZN7gameswf","") for a in b[:8]) for b in bts)
for k,n in c.most_common(16): print(n,k)
print("\n".join([l for l in r.stderr.split("\n") if "lib" in l][:12]))
