# Pipeline env vars (PIPE8, census of the tracked files)

Census: each name read by a pipeline script (3ds/*.sh, 3ds/tools, 3ds/tests). A name is FACT when grep finds it in a tracked file.
Set = assigned or exported by a tracked script or by bench.py (env dict). Doc = a code comment next to the read, or a docs/handoff page.

## Removed in PIPE8

| Name | Why |
|---|---|
| PM_SHAPE_SEED | Read at build.sh (shape gen), no setter, no doc, no test. Its only use was a seeded hook. Removed. |
| PM_SMOKE_E2E | Written at kit.sh only, no reader. Removed. |

## Not in code (already gone, listed in ws_PIPE3.md:78)

POSTMERGE_BG, POST_MERGE, PM_STEP_GEN, PM_STEP_PREBUILD, PM_STEP_CHECK, PM_STEP_HOST, PM_SMOKE_FAIL, PM_POSTMERGE_FAIL. FACT: grep gives 0 hits in tracked code.

## Kept: read by code that still runs (ws_PIPE3.md S8 wants these gone after S1-S7 land)

| Name | Read at | Set at | Doc |
|---|---|---|---|
| PM_HOSTSEL | nd_host_test.sh:27,188 | nd_host_test.sh:28 (--all) | nd_host_test.sh:17 |
| PM_HOST_SLOTS | nd_host_test.sh:112 | none (default 4) | build_pipeline.md:40 |
| PM_BUILD_SLOTS | build_slot.sh:7 | buildlock/run.sh:7,138,170; nd_host_test.sh:112 | build_pipeline.md:10 |
| PM_JOB_CPUS | cpu_pool.sh:24,25,77; build_slot.sh:81 | cpu_pool.sh:108 | cpu_pool.sh:8,12 |
| PM_CPU_LOW_CAP | cpu_pool.sh:22 | cpupool/run.sh:11,65,74 | cpu_pool.sh:9 |
| PM_GEN_JOBS | none (cpu_pool.sh:108 exports it) | cpu_pool.sh:108 | cpu_pool.sh:12 |
| PM_BUILD_JOBS | build.sh:376,377 | cpu_pool.sh:108 | cpu_pool.sh:12 |

## Kept: user or tool knobs with a default (read, no setter in tracked code; the code comment is the doc)

| Name | Read at | Doc |
|---|---|---|
| PM_O3DS_IP | push_3ds.sh:306 | push_3ds.sh (push runbook) |
| PM_BENCH | push_3ds.sh:297 | push_3ds.sh:295 |
| PM_RUNS_FILE | bench.py:1256 | bench.py:1255 |
| PM_LOG_MAX | push_3ds.sh:214 | push_3ds.sh:211 |
| PM_BOOT_S | run_azahar.sh:133 | run_azahar.sh:133 (message names it) |
| PM_SILENT_S | run_azahar.sh:121 | run_azahar.sh:121 |
| PM_MEMCHECK_MAP | push_3ds.sh:111 | push_3ds.sh:15 |
| PM_MIPS_IMAGE | decomp_extract.sh:13 | decomp_extract.sh:7 |
| PM_BUILD_MEM | build.sh:376,377; nd_host_test.sh:211 | none (defaults 6g/8g/4g) |
| PM_GEN_MEM | build.sh:143,173 | none (default 6g) |
| PM_HOST_CPUS | nd_host_test.sh:211 | none (default 8) |
| PM_CCACHE_MAX | build.sh:401 | none (default 4G) |
| PM_POOL_CLASS | build_slot.sh:80 | build_slot.sh:79 |
| PM_STALE_DIR | bench.py:1407 | host.d/stalekeep.sh:36 |
| PM_LOGO | tests/banner3/test_make_banner.py:22 | the test (line 21) |
| PM_AZ_WANT_SLOT | az_slot.sh:36,37 | set by bench.py:1084 (BASESLOT) |
| PM_BENCH_NAMES, PM_BENCH_LABEL, PM_BENCH_BUILD, PM_BENCH_COMMIT | bench.py (env dict) | bench.py:1199-1201, 1467-1469 |
| PT_RKDIR, GT_RKDIR | build.sh:218,237 | set by build_key.py:459,471 |
| DEVLINK_SECONDS | devlink.py:12 | devlink.py:4 |
| SEND_SECS | push_3ds.sh:370 | push_3ds.sh:351,365 |
| GSET_T | host.d/gset.sh:6 | none (default /tmp/gsetcase) |
| GCONV_OBJ_KEEP | gconv_objcache.py:27 | none (default 3000) |
| AUDIT_CMD_<STEP> | pm.d/audit.sh:48 | host.d/audit.sh:3 |

## Shell-local names

Names such as OUT, T, JOBS in scripts are local variables, not env. They are not in this table.

## Not checked

Names that are read only through `${VAR}` in a heredoc inside a docker command (build.sh) and names in .ps1 tools were checked by grep only. OPEN: a dynamic name built at run time (eval, `$(echo ...)`) is not in this census.
