# Paired SH4 kernel checks

The [catalog](cases.txt) is the independent expectation table. The
[probe](probe.c) runs the same shared cases on two kernels compiled from
source. Each receives its own startup code, stacks and timer. Only the
test task and serial bootstrap replace the applications. Production
kernel sources are unchanged. The comparison runs on bare-metal ExQlem.
The separate cITRON terminal tests cover bare metal and HH3.

## Run or replay

CI uses [rush.sha](rush.sha) for reproducibility. The revision is an
ancestor of this branch. A full checkout includes it. If needed, fetch
the comparison branch first. Use a trusted revision because its source
will be compiled. From the repository root, run the following commands.

```sh
git fetch origin rush-7002
make check
make compare RUSH_REF=origin/rush-7002 QEMU=/path/to/qemu-system-sh4eb
```

Omit RUSH_REF to use the pin. The build needs the HollyHock 3 v2.2.2
SH4A toolchain and the ClassPad build of ExQlem. Alternatively run the
[workflow](../../.github/workflows/exqlem.yml) on citron with its Docker
images. The optional rush_ref input accepts a fetched commit or branch
where GitHub makes manual dispatch available. Each run records both
Git revisions. Local source edits are included in the cITRON build,
so use a clean checkout when publishing results.

To rescore a downloaded artifact with Python 3, use the matching checkout
and point --root at the directory containing both kit-*.serial files.
The artifact also bundles the original scorer and catalog. From the
extracted artifact directory use `python3 report.py --root .` for offline replay.

```sh
python3 tools/kit/report.py --root build
python3 tools/kit/test_report.py
```

The scorer writes comparison.md, comparison.json and comparison.xml
(JUnit). It exits nonzero for unexpected values, absent observations,
unknown or repeated IDs, malformed records and incomplete boots. In a
timeout, the other target still runs. Inspect the serial logs to find the
last completed step. Cases within a guest share state. A failed setup
can affect later observations in its group.

## Read the results

Every row has a stable ID, two expected signed integers, two source
anchors and a description. A dash excludes a row from that adapter.
Exclusion can mean a missing API, different model, or no probe yet.
It does not prove a kernel lacks the feature. Count shared passes for
direct comparison. The additional rows use different denominators.

- M numbers refer to calls in the [M6809 manual](../../specs/micro-c-m6809.md).
  The corresponding [declarations](../../specs/m6809.h) give native reasons.
- X names refer to [COSMOPOLITAN](../../specs/KR_MC.H) move and status calls.
- Numeric headings refer to the [English µITRON specification](../../specs/itron/mitron-400e.pdf).
  The section inventory follows the 20 leaf headings under chapter 4 in
  the table of contents. A mapped heading may have just one check.
- P marks a platform decision, fixture assumption or implementation detail.
  Those observations belong in regression results, outside the reference counts.

An observation is a native result, a measured value such as a flag pattern
or worker stage, or a predicate with 1 for true. Inspect OBS in probe.c for
the exact expression. The wire record is K, a space, case ID, a space and
eight hexadecimal digits encoding a signed 32-bit value. BEGIN and END
identify the kernel. Expected values live only on the host.

| Behavior | cITRON | rush-7002 |
|---|---|---|
| Pointer FIFO | LOCATE and REL_MSG | snd_mbx and trcv_mbx |
| Copy by value | MOVE and REM_MSG return status plus size | psnd_mbf and prcv_mbf return a receive length |
| Unsatisfied reset-mode flag poll | 6809-style reset clears the pattern | TA_CLR retains bits until success |
| Cancel blocked receive | WUP_TSK returns control with reason 50 | rel_wai causes E_RLWAI |
| Delete nonempty mailbox | Busy until drained | Delete immediately |
| Timed preemption | Six logical TMU ticks | Six times TICK_UNITS |

The captured elapsed time comes from the worker around its blocking call.
The low-priority task spins without yielding until the waiter resumes or
the watchdog expires. Timing checks use logical ticks, not physical latency.
The kit does not run the official certification suite or TTSP3. It tests
selected behaviors through these ports' APIs and cannot establish ABI
compatibility or full compliance.

## Extend

1. Choose a stable lowercase ID and add one OBS in the probe. Prefer shared
   inputs and explicit adapters. Preserve the native result when possible.
2. Add the expected values and references to cases.txt. Include a short
   description of the assertion. Give profile-specific checks a dash in
   both omitted columns. Do not copy an observed value into the expectation
   without checking the reference.
3. Run make check and make compare. Review any missing rows before comparing
   scores. Keep the report, serial logs, exact catalog, ELFs and image digest
   together to reproduce a result.
