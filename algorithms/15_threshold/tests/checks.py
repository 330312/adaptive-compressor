"""Compile and run v15 safety checks; historical source files remain unchanged."""
import hashlib
import json
import re
import subprocess
import time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
HERE=Path(__file__).resolve().parent
VERSION=HERE.parent
LOCAL=VERSION/"local"

def main():
    LOCAL.mkdir(parents=True,exist_ok=True)
    adapter=(ROOT/"contestant_v1_2_r1/src/strategy.cpp").read_text(encoding="utf-8")
    adapter,count=re.subn(r'#include "../../algorithms/[^"]+"',
                          lambda _: '#include "'+(VERSION/"15.cpp").as_posix()+'"',adapter)
    if count!=1:raise ValueError("expected exactly one shared solver include")
    (LOCAL/"v15_strategy.cpp").write_text(adapter,encoding="utf-8",newline="\n")
    names=["price_refine","contracts","core_bounds_cache","residue_bounds","narrow_residue",
           "incumbent_search","extra_schedule","fallback_interface","contestant_api","pair_exchange"]
    rows=[]
    for name in names:
        if name in ("price_refine","contracts"):
            source=HERE/(name+".cpp")
        else:
            text=(ROOT/"algorithms/10_profit/tests"/(name+".cpp")).read_text(encoding="utf-8")
            text=text.replace("../10.cpp",(VERSION/"15.cpp").as_posix())
            text=text.replace("../../../contestant_v1_2_r1/src/strategy.cpp",(LOCAL/"v15_strategy.cpp").as_posix())
            source=LOCAL/(name+".cpp")
            source.write_text(text,encoding="utf-8",newline="\n")
        exe=LOCAL/(name+".exe")
        command=["g++","-std=c++17","-O2","-Wall","-Wextra",
                 "-I"+str(ROOT/"contestant_v1_2_r1/include"),str(source)]
        if name=="contestant_api":command.append(str(LOCAL/"v15_strategy.cpp"))
        subprocess.run(command+["-o",str(exe)],cwd=ROOT,check=True)
        start=time.perf_counter()
        run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=180)
        rows.append(dict(test=name,passed=run.returncode==0,seconds=time.perf_counter()-start,
                         output=run.stdout+run.stderr))
        report=dict(source_sha256=hashlib.sha256((VERSION/"15.cpp").read_bytes()).hexdigest(),
                    compiler=subprocess.check_output(["g++","-dumpfullversion"],text=True).strip(),
                    checks=rows)
        (VERSION/"results/15_checks.json").write_text(
            json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
        print(name+": "+("PASS" if run.returncode==0 else "FAIL")+"\n"+rows[-1]["output"],flush=True)
        if run.returncode:raise RuntimeError("check failed: "+name)
    return 0

if __name__=="__main__":raise SystemExit(main())
