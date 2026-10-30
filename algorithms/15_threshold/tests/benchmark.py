"""Serial rotating v12/v13/v15 comparisons; independently recompute all decisions."""
import argparse
import hashlib
import importlib.util
import json
import platform
import statistics
import subprocess
import sys
import time
from fractions import Fraction
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
VERSION=Path(__file__).resolve().parents[1]
LOCAL=VERSION/"local"
sys.path.insert(0,str(ROOT/"contestant_v1_2_r1/tools"))
from common import load_cases,parse_output,evaluate
from checker import score
SOURCES={"v12":ROOT/"algorithms/12_hybrid/12.cpp",
         "v13":ROOT/"algorithms/13_prices/13.cpp","v15":VERSION/"15.cpp"}

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def build():
    LOCAL.mkdir(parents=True,exist_ok=True)
    rows={}
    for label,source in SOURCES.items():
        exe=LOCAL/(label+".exe")
        result=subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(source),"-o",str(exe)],
                              check=True,capture_output=True,text=True,cwd=ROOT)
        rows[label]=dict(source_sha256=sha(source),binary_sha256=sha(exe),
                         compiler_output=result.stdout+result.stderr)
        print("built "+label,flush=True)
    (LOCAL/"build.json").write_text(json.dumps(rows,indent=2)+"\n",encoding="utf-8")
    return rows

def legacy(inp,out):
    p=subprocess.run(["node",str(ROOT/"generators/check.mjs"),str(inp),str(out)],
                     check=True,capture_output=True,text=True)
    result=json.loads(p.stdout)
    if not result["valid"]:raise ValueError("legacy output rejected")
    return [dict(J=c["cost"],capacity_slack=c["capacitySlack"],time_slack=c["timeSlack"])
            for c in result["cases"]]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--suite",choices=["data","holdout"],required=True)
    ap.add_argument("--runs",type=int,default=3)
    ap.add_argument("--seed",type=int,default=26301497)
    ap.add_argument("--skip-build",action="store_true")
    args=ap.parse_args()
    if args.runs<1:ap.error("runs must be positive")
    builds=json.loads((LOCAL/"build.json").read_text()) if args.skip_build else build()
    for label,path in SOURCES.items():
        assert builds[label]["source_sha256"]==sha(path),"stale build: "+label
    folder=ROOT/"data/local"/("v15_data_compare" if args.suite=="data" else f"v15_holdout_{args.seed}")
    folder.mkdir(parents=True,exist_ok=True)
    if args.suite=="data":
        inputs=sorted(p for p in (ROOT/"data").rglob("*.in") if "local" not in p.relative_to(ROOT/"data").parts)
    else:
        spec=importlib.util.spec_from_file_location("generator",ROOT/"algorithms/10_profit/tests/compare.py")
        generator=importlib.util.module_from_spec(spec);spec.loader.exec_module(generator)
        inputs=[]
        families=["independent","tradeoff","cross","cooperative","integral"]
        generated=[(family,n,args.seed+k*100+j) for k,family in enumerate(families)
                   for j,n in enumerate([96,768,6000])]
        generated.extend([("independent",100000,args.seed+10000),("cooperative",100000,args.seed+10001)])
        for family,n,seed in generated:
            path=folder/f"{family}_{n}.in";generator.generate(path,family,n,seed);inputs.append(path)
    weights={r["id"]:Fraction(r["quality_weight"]) for r in
             json.loads((ROOT/"data/official/public_weights.json").read_text())}
    report=dict(suite=args.suite,seed=args.seed if args.suite=="holdout" else None,
                runs=args.runs,compiler=subprocess.check_output(["g++","-dumpfullversion"],text=True).strip(),
                python=platform.python_version(),platform=platform.platform(),build=builds,
                flags=["--search-ms","1800","--beam-ms","400","--stats"],timeout_seconds=2,
                note="Serial rotating standalone programs; checking excluded from wall time. "
                     "No memory limit enforced. Public score is out of 15; no hidden estimate.",
                cases=[])
    destination=VERSION/"results"/("15_data_compare.json" if args.suite=="data" else f"15_holdout_s{args.seed}.json")
    for index,inp in enumerate(inputs):
        rel=inp.relative_to(ROOT).as_posix()
        official="official" in inp.relative_to(ROOT/"data").parts
        cohort=inp.parent.name=="cohort"
        optimization=official and inp.parent.name=="optimization"
        group=("holdout" if args.suite=="holdout" else "cohort" if cohort else
               "optimization" if optimization else "practice" if official and inp.parent.name=="practice"
               else "official_sample_copy" if official else "legacy")
        formal=group!="legacy"
        cases=list(load_cases(inp)) if formal else None
        metadata=json.loads(inp.with_suffix(".json").read_text()) if inp.with_suffix(".json").exists() else None
        row=dict(input=rel,group=group,input_sha256=sha(inp),executions=[])
        if metadata:row["metadata"]=metadata
        repetitions=args.runs if group in ("holdout","cohort","optimization") else 1
        for repeat in range(repetitions):
            order=list(SOURCES);shift=(index+repeat)%len(order);order=order[shift:]+order[:shift]
            for label in order:
                output=folder/(inp.stem+f"_{label}_r{repeat}.out")
                flags=report["flags"].copy()
                if formal:flags.insert(0,"--fallback-input")
                item=dict(variant=label,repetition=repeat,valid=False)
                started=time.perf_counter()
                try:
                    with inp.open("rb") as fi,output.open("wb") as fo:
                        p=subprocess.run([str(LOCAL/(label+".exe")),*flags],stdin=fi,stdout=fo,
                                         stderr=subprocess.PIPE,timeout=2)
                    item["seconds"]=time.perf_counter()-started
                    output.with_suffix(".stderr.txt").write_bytes(p.stderr)
                    if p.returncode:raise ValueError(f"exit {p.returncode}: "+p.stderr.decode(errors="replace"))
                    if formal:
                        values=[]
                        for c,x in parse_output(output,iter(cases)):
                            key=evaluate(c,x);fallback=evaluate(c,[o.fallback for o in c.objects])
                            if key>fallback:raise ValueError("worse than fallback under full tie order")
                            values.append(dict(J=str(key[0]),stored_bytes=str(key[1]),compress_ns=str(key[2]),
                                               restore_ns=str(key[3]),fallback_J=str(fallback[0])))
                    else:values=legacy(inp,output)
                    item.update(valid=True,values=values,J=values[0]["J"])
                    if metadata and group in ("cohort","optimization"):
                        j=int(item["J"]);ratio=score(j,int(metadata["Jbase"]),int(metadata["Jtarget"]))
                        item.update(target_reached=j<=int(metadata["Jtarget"]),ratio_exact=str(ratio))
                        if optimization:item["points_exact"]=str(50*weights[inp.stem]*ratio)
                except (OSError,ValueError,subprocess.SubprocessError) as error:
                    item.update(valid=False,error=str(error),seconds=time.perf_counter()-started)
                row["executions"].append(item)
            latest=row["executions"][-3:]
            print(f"{index+1}/{len(inputs)} {inp.stem} r{repeat+1}: "+
                  " ".join(f'{x["variant"]}={x.get("J","FAIL")}({x["seconds"]:.3f}s)' for x in latest),flush=True)
        report["cases"].append(row)
        destination.write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    summary={}
    for label in SOURCES:
        executions=[x for row in report["cases"] for x in row["executions"] if x["variant"]==label]
        entry=dict(runs=len(executions),valid=sum(x["valid"] for x in executions),
                   max_seconds=max(x["seconds"] for x in executions))
        if args.suite=="data":
            entry["public_scores"]=[float(sum((Fraction(x.get("points_exact","0")) for row in report["cases"]
                    if row["group"]=="optimization" for x in row["executions"]
                    if x["variant"]==label and x["repetition"]==repeat),Fraction()))
                    for repeat in range(args.runs)]
            entry["cohort_targets"]=sum(x.get("target_reached",False) for row in report["cases"]
                    if row["group"]=="cohort" for x in row["executions"] if x["variant"]==label)
        summary[label]=entry
    comparisons={}
    for label in ("v12","v13"):
        counts=dict(improved=0,equal=0,worse=0,incomplete=0)
        changes=[]
        for row in report["cases"]:
            a=[int(x["J"]) for x in row["executions"] if x["variant"]==label and x["valid"]]
            b=[int(x["J"]) for x in row["executions"] if x["variant"]=="v15" and x["valid"]]
            count=sum(x["variant"]==label for x in row["executions"])
            if len(a)!=count or len(b)!=count:counts["incomplete"]+=1;continue
            av=statistics.median(map(Fraction,a));bv=statistics.median(map(Fraction,b))
            counts["improved" if bv<av else "worse" if bv>av else "equal"]+=1
            if av:changes.append(float((bv-av)/av))
        counts.update(max_relative_improvement=max([0]+[-x for x in changes]),
                      max_relative_regression=max([0]+changes))
        comparisons[label]=counts
    report.update(summary=summary,comparisons_by_median_J=comparisons)
    destination.write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(dict(summary=summary,comparisons=comparisons),indent=2),flush=True)
    return int(any(not x["valid"] for row in report["cases"] for x in row["executions"]))

if __name__=="__main__":raise SystemExit(main())
