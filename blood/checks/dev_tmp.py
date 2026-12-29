# dev.py WORK COUNT [first]: build and compare random cases; prints the first differences.
import sys, pathlib, os, collections, time
sys.dont_write_bytecode=True
repo=pathlib.Path(os.environ["REPO"]); sys.path.insert(0,str(repo/"blood/checks"))
import common; from parts import flash_script as f
w=pathlib.Path(sys.argv[1]); w.mkdir(parents=True,exist_ok=True)
ctx=common.Ctx(work=w,data=pathlib.Path("/none"),blood=os.environ["BLOOD"])
t=time.time(); o=f.build_oracle(ctx); print("oracle",round(time.time()-t)); t=time.time()
p=f.build_blood(ctx,"port"); print("port",round(time.time()-t)); t=time.time()
n,d,note=f.random_row(ctx,o,p,"",int(sys.argv[2])); print("ran",round(time.time()-t)); print(n,"compared",len(d),"different",note)
print(f.report(ctx,"","random",d))
seen=collections.Counter()
for name,at,a,b in d:
    k=(a[:14],b[:14]); seen[k]+=1
    if seen[k]<=2 and len(seen)<14:
        i=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b))); i=max(0,i-60)
        print(name,at); print("  C++  ",a[i:i+200]); print("  Blood",b[i:i+200])
print(seen.most_common(20))

t=time.time(); n,d,note=f.edge_row(ctx,o,p,""); print("edges",n,"compared",len(d),"different",note,round(time.time()-t),"s")
for name,at,a,b in d[:12]: print(name,at); print("  C++  ",a[:160]); print("  Blood",b[:160])
