# prints both sides of some cases around the first difference
import sys, pathlib, os
sys.dont_write_bytecode=True
repo=pathlib.Path(os.environ["REPO"]); sys.path.insert(0,str(repo/"blood/checks"))
import common; from parts import flash_script as f
w=pathlib.Path(sys.argv[1]); (w/"show").mkdir(exist_ok=True)
cases=[]
for n in sys.argv[2:]: cases+=f.random_cases(int(n),int(n)+1)
cpp=f.run_cpp(w/"flash-script-oracle",cases,w/"show/c.txt"); kept,_,_=f.without_skipped(cases,cpp)
bl=f.run_blood(w/"port-run",kept,w/"show/b.txt",20)
for n,_,_ in kept:
    a,b=cpp[n],bl[n]; at=next((i for i,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
    print("####",n,at); print("\n".join("C "+x[:700] for x in a[max(0,at-6):at+3])); print("\n".join("B "+x[:700] for x in b[at:at+3]))
print((w/"show/b.err").read_text()[:3000])
