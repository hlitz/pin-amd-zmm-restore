# PIN_ExecuteAt does not restore AVX-512 state on AMD Zen4/Zen5

## Bug

A tool saves the CONTEXT with `PIN_SaveContext` and resumes the app with
`PIN_ExecuteAt`. On AMD Zen4/Zen5 CPUs, the app afterwards sees wrong values
in some zmm registers:

- zmm0-7, bytes 32-63 (ZMM_Hi256 state); bytes 0-31 are correct
- zmm16-19, all 64 bytes (Hi16_ZMM state)

The saved CONTEXT holds the correct app values. `PIN_GetContextRegval` returns
them just before `PIN_ExecuteAt`, so the error is in the restore. The wrong
values are not what the tool wrote (all 0xff bytes): zmm0-7 bytes 32-63 are
mostly zero, and zmm16-19 hold app data from other zmm registers. The same 12
registers are wrong on every run.

On Intel CPUs, all 32 registers are restored correctly.

In practice, glibc's AVX-512 `memset`/`memcpy` in the app then write those
leftover bytes to memory.

## Results

| CPU | PIN 4.3 (pin-4.3-99850, from SDE 10.13.1) | PIN 4.4 (pin-4.4-99977) |
|---|---|---|
| AMD EPYC 9V74 (Zen4) | FAIL (6/6 runs) | FAIL (8/8 runs) |
| AMD EPYC 9V45 (Zen5) | FAIL (2/2 runs) | FAIL (2/2 runs) |
| Intel Xeon 6975P-C / 6973P-C | PASS | PASS |
| Intel Xeon Gold 6242R | PASS | PASS |
| AMD EPYC 7763 (Zen3, no AVX-512) | n/a (test skipped) | n/a (test skipped) |

All machines except the 6242R were GitHub Actions `ubuntu-latest` runners
(Ubuntu 26.04.1 LTS). Some 9V74 runners do not expose AVX-512 to the VM;
there the test is skipped. `PIN_SupportsProcessorState(PROCESSOR_STATE_ZMM)`
returns 1 on all AVX-512 machines.

## Files

- `zmm_app.c`: loads a distinct pattern into zmm0-31, calls an empty function
  `zmm_marker`, stores zmm0-31, and reports every register that changed.
- `zmm_restore_tool.cpp`: on the first call to `zmm_marker`, does
  `PIN_SaveContext`, overwrites zmm0-31 in the tool, then calls
  `PIN_ExecuteAt` on the saved CONTEXT.
- `run.sh`: builds both and runs the app natively, then under PIN.
- `.github/workflows/repro.yml`: runs `run.sh` with PIN 4.4 on 12 GitHub
  `ubuntu-latest` runners. The runner pool mixes Intel, AMD Zen3, and AMD
  Zen4/Zen5 machines, so some jobs land on an affected CPU. A job fails
  when the zmm check fails; see the Actions tab for logs.

## Reproduce

Requirements: x86-64 Linux, gcc, a PIN kit, and an AMD CPU with AVX-512
(Zen4 or Zen5).

```
./run.sh /path/to/pin-external-4.4-99977-g54fbb8814-gcc-linux
```

Expected output (as seen on Intel):

```
PASS: zmm0-31 preserved                      <- native run
tool: PIN_SupportsProcessorState(ZMM)=1
tool: instrumenting zmm_marker
tool: CONTEXT zmm31 byte32=0xe1 (app value)
PASS: zmm0-31 preserved                      <- under PIN
```

Actual output on AMD EPYC 9V74 / 9V45:

```
PASS: zmm0-31 preserved                      <- native run
tool: PIN_SupportsProcessorState(ZMM)=1
tool: instrumenting zmm_marker
tool: CONTEXT zmm31 byte32=0xe1 (app value)
zmm0  corrupted: bytes 0-31 ok, bytes 32-63 BAD (got 0x00.. at byte 32)
...
zmm7  corrupted: bytes 0-31 ok, bytes 32-63 BAD (got 0x00.. at byte 32)
zmm16 corrupted: bytes 0-31 BAD, bytes 32-63 BAD (got 0x61.. at byte 32)
zmm17 corrupted: bytes 0-31 BAD, bytes 32-63 BAD (got 0xe1.. at byte 32)
zmm18 corrupted: bytes 0-31 BAD, bytes 32-63 BAD (got 0x61.. at byte 32)
zmm19 corrupted: bytes 0-31 BAD, bytes 32-63 ok (got 0xe1.. at byte 32)
FAIL: 12 of 32 zmm registers not restored
```

The test checks that it can detect corruption. If the tool writes zeros into
zmm31 of the CONTEXT (`PIN_SetContextRegval`) before `PIN_ExecuteAt`, the app
reports zmm31 as corrupted on Intel too.

## Reporting to Intel

Pin bugs go to the Pinheads mailing list. Intel's Pin FAQ asks for a bug
report that lets them reproduce the problem. Include the command line, the
system, and the full name of the Pin kit.

1. Search the archives first: https://groups.io/g/pinheads
2. Join the group on groups.io, then post to `pinheads@groups.io`.
3. In the post, include:
   - a one-line summary, e.g. "PIN_ExecuteAt does not restore zmm0-7 upper
     halves and zmm16-19 on AMD Zen4/Zen5"
   - the Pin kit names: `pin-external-4.4-99977-g54fbb8814-gcc-linux` and the
     PIN 4.3 kit from `sde-external-10.13.1-2026-07-28-lin`
   - the OS (Ubuntu 26.04.1 LTS on the runners), gcc version (`gcc --version`), and CPU models
     from the Results table
   - the command line (`./run.sh <kit>`) with expected and actual output, as
     above
   - the three files, attached or linked

Pin's README says: "Pin is supported on systems with Intel processors.
Incompatible or proprietary instructions in non-Intel processors may cause
Pin to function incorrectly." So Intel may treat an AMD-only bug as out of
scope.

References:
- Pin FAQ: https://www.intel.com/content/www/us/en/developer/articles/troubleshooting/pin-a-binary-instrumentation-tool-faq.html
- Pin home page: https://www.intel.com/content/www/us/en/developer/articles/tool/pin-a-dynamic-binary-instrumentation-tool.html
