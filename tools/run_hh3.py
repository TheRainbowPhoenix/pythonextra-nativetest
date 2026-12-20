#!/usr/bin/env python3
"""Autolaunch a ClassPad HH3 with the CI-built ROM-free firmware stub."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--firmware",required=True,type=Path,help="CI artifact firmware.elf")
    p.add_argument("--hh3",required=True,type=Path,help="Unmodified static ELF32 HH3")
    p.add_argument("--out",required=True,type=Path)
    p.add_argument("--root",type=Path,help="Optional readonly fixture directory")
    p.add_argument("--qemu",default="qemu-system-sh4eb")
    p.add_argument("--action",action="append",default=[])
    p.add_argument("--expect-log",action="append",default=[])
    p.add_argument("--expect-return",type=lambda s:int(s,0))
    p.add_argument("--startup",type=float,default=3)
    p.add_argument("--require-render",action="store_true")
    args=p.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    pack=[sys.executable,str(Path(__file__).with_name("pack.py")),
          "--firmware",str(args.firmware),"--hh3",str(args.hh3),
          "--out",str(args.out/"combined.elf")]
    if args.root:pack+=["--root",str(args.root)]
    subprocess.run(pack,check=True)
    binary=shutil.which(args.qemu) or args.qemu
    runner=[sys.executable,str(Path(__file__).with_name("app_run.py")),
            "--qemu",binary,"--kernel",str(args.out/"combined.elf"),
            "--out",str(args.out/"guest"),"--startup",str(args.startup)]
    for action in args.action:runner+=["--action",action]
    for needle in args.expect_log:runner+=["--expect-log",needle]
    if args.expect_return is not None:runner+=["--expect-return",str(args.expect_return)]
    if args.require_render:runner+=["--require-render"]
    return subprocess.call(runner)

if __name__=="__main__":
    raise SystemExit(main())
