#!/usr/bin/env python3
"""run.py <tag> <spvdir> <csv> <runs> <variant>... : sequential measured compiles, one process each."""
import csv, os, subprocess, sys, time, fcntl
H = os.path.dirname(os.path.abspath(__file__))
tag, spv, out, runs, vs = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), sys.argv[5:]
env = dict(os.environ, VK_ICD_FILENAMES="/usr/share/vulkan/icd.d/radeon_icd.json", RADV_FORCE_FAMILY="rembrandt",
           RADV_DEBUG="nocache,shaderstats", MESA_SHADER_CACHE_DISABLE="true")
total = os.sysconf("SC_PHYS_PAGES") * os.sysconf("SC_PAGE_SIZE")
LIM, TMO = 0.85 * total, 1200
S = ["Instructions","Code size","SGPRs","VGPRs","Spilled SGPRs","Spilled VGPRs","Scratch size","Latency","Inverse Throughput"]
F = ["tag","variant","run","spv_bytes","outcome","exit","wall_s","elapsed_s","peak_rss_mb"] + S + ["raw"]
lock = open("/tmp/measure.lock", "w"); fcntl.flock(lock, fcntl.LOCK_EX)   # never two measured compiles at once
for v in vs:
    for r in range(1, runs + 1):
        fs = f"{spv}/{v}.spv"; t0 = time.time(); peak = 0; kill = None
        p = subprocess.Popen([H + "/compile_one", f"{H}/../spv/base/vert.spv", fs, v], env=env,
                             stdout=subprocess.PIPE, stderr=open("/tmp/last_stderr", "w"), text=True)
        while p.poll() is None:
            try:
                for l in open(f"/proc/{p.pid}/status"):
                    if l.startswith("VmRSS"): peak = max(peak, int(l.split()[1]) / 1024)
            except OSError: pass
            if peak * 2**20 > LIM: kill = "MEMKILL"; p.kill(); break
            if time.time() - t0 > TMO: kill = "TIMEOUT"; p.kill(); break
            time.sleep(0.05)
        o = p.stdout.read(); rc = p.wait(); d = dict(l.split("=", 1) for l in o.splitlines() if "=" in l)
        oc = kill or ("OK" if rc == 0 else "SEGFAULT" if rc == -11 else "ABORT")
        row = dict(tag=tag, variant=v, run=r, spv_bytes=os.path.getsize(fs), outcome=oc, exit=rc, wall_s=d.get("wall_s", ""),
                   elapsed_s=f"{time.time()-t0:.2f}", peak_rss_mb=d.get("rss_mb") or f"{peak:.0f}", raw=";".join(f"{a}={b}" for a, b in d.items()))
        row.update({s: d.get(s, "") for s in S})
        new = not os.path.exists(out)
        with open(out, "a", newline="") as f:
            w = csv.DictWriter(f, F); new and w.writeheader(); w.writerow(row)
        print(tag, v, r, oc, row["wall_s"] or row["elapsed_s"], "s", row["peak_rss_mb"], "MB", *[f"{s}={row[s]}" for s in S], flush=True)
