# ws_HANGDUMP: a GPU hang dump on the SD card and a host decoder

Worktree build3ds/wt/HANGDUMP, branch HANGDUMP. Owner of: 3ds/src/pm_wdog.c (the hook call only), a new 3ds/src/pm_hangdump.c/.h, 3ds/tools/hangdump.py,
3ds/tests/hangdump_test.py. Read CLAUDE.md first.

## Why
isk_03 hangs the N3DS GPU at frame 34 (watchdog: `gx n 7 cur 7 last 4 e4 id 01 <list> 00000f90`). The hang is the same with the pass list in
the frame list, in linear FCRAM (`flamelin`) and with a stride-4 attribute 0 (`flame4`). Guess and check does not find the cause. The
dump keeps the bytes of the stuck GPU command list, every buffer it can read and the GPU registers, so a host tool names the bad register or
address. FACT: Azahar does not model the hang. FACT: the CPU game thread is not the faulting side (phase 2, log poll), so no CPU stack dump helps.

## What the console writes (watchdog thread, once, at the line "GPU stuck, the process stays")
Directory `sdmc:/3ds/PaperMario/hang/` (create it; files are replaced at each hang). The watchdog thread only reads memory and writes files.
1. `queue.bin`: the gxCmdQueue_s entries from lastEntry to curEntry-1, 32 bytes each, plus a 16-byte header (numEntries, curEntry, lastEntry, frame).
2. `list_e<i>.bin`: for each entry with command id 01 (process command list): `size` bytes read from the virtual address in data[1]/data[2]. The GPU
   reads the same bytes. Invalidate nothing; read through the cached mapping and note it in the header of the file name table.
3. `regions.txt`: one line per region the list can touch: `name virt phys size`. Use osConvertVirtToPhys. Regions: the flame buffers (vmain+vrow0, idx,
   mask_lin, mask_x4 when set: add a function `pm_flame_dump_regions(callback)` to pm_flame.c), the colour and depth buffer of the main target and the flame
   mask targets (mask_tex[0], mask_tex[1] data), the shader binary of the flame program, the frame list region (the linear command buffer of citro3d).
4. `region_<name>.bin`: the bytes of the flame vmain+vrow0, idx and mask_lin regions (about 80 KB). The other regions are listed without bytes.
5. `hwregs.bin`: GSPGPU_ReadHWRegs over 0x1EF00000..0x1EF02000 in 0x80-byte chunks (a failed chunk writes zeros and notes the result code in
   `hwregs.txt`). Also 0x1EB00000..0x1EB00100 if the call allows it.
6. `state.txt`: the text of pm_gpu_hang_dump, the game phase, the build string, the switches line (pm_dl words).
The writing must not allocate large memory: use a 4 KB stack buffer and fwrite. The process stays up. `devupdate.py files get sdmc:/3ds/PaperMario/hang/<file>`
fetches a file (read devupdate.py line 847 and the `files` command; if `get` does not take an sdmc path, use the supported path form and note it).
A script `3ds/tools/hangpull.sh <ip>` fetches all files into build3ds/out/hang/ with `3ds/tools/devlink.py`.

## Host decoder 3ds/tools/hangdump.py <dir>
1. Decode each list_e*.bin: PICA command stream, little-endian word pairs (data word first, then header word). Header: bits 0-15 register id, 16-19
   byte mask, 20-30 extra data count, bit 31 consecutive (the register id grows by one per word). Print `offset reg_name(id) = value`. Register names:
   build a table from the libctru header `registers.h` (in the container pm3ds-ws1 under /opt/devkitpro/libctru/include/3ds/gpu/registers.h: copy the
   needed names into 3ds/tools/pica_regs.py once, do not read the header at run time).
2. Flag every register that holds an address (the buffer, colour, depth, texture, index, attribute buffer registers and the shader transfer): shift as the
   register defines, then check the physical address against regions.txt. Print `OK name+offset` or `BAD no region`.
3. For the draw (GPUREG_NUMVERTICES, GPUREG_INDEXBUFFER_CONFIG, ATTRIBBUFFERS formats and strides): compute the highest vertex index the index buffer holds
   (read idx from region_idx.bin), the highest attribute byte each attribute buffer reads (index max * stride + size) and compare with the region size. Print
   the margin per buffer.
4. Print the GPU busy and status registers of hwregs.bin by name where known (0x1EF01000.. PICA external registers) and the raw words of the rest.
5. A summary at the end: the first BAD line, or `no address or bound fault in the list`.
Test 3ds/tests/hangdump_test.py: a synthetic list with a good and a bad address; the tool names the bad one. The test runs without the console.

## Console proof
A hook in pm_wdog.c calls `pm_hangdump_write()` just before `wd_gpu_noted = 1`. Build main with the page branch, run `warp=isk_03:0` in Azahar once (no hang: the
dump does not run; assert that the log has no hangdump line), then hand back. The orchestrator pushes the build and runs the hang. Do not touch the console.
Tests: host tests, hangdump_test.py, build, c0gate. No bench compare is needed (the code runs only at a hang); state that in the hand-back.

## CHANGE (user word): the dump lives in ctr-devkit, so TTYD reuses it
The user asked for wider dumps for other crashes and for the code to sit in ctr-devkit. This section replaces the file split above.
Worktree kit: build3ds/wt/HANGDUMP/libs/ctr-devkit. Make one kit branch HANGDUMP from 39d33ec and commit there (local only, no git push). Then set the pointer in the PM64 branch.
KIT (new module `dump/dump.c`, header `include/ctrdk/dump.h`, linked into ctrdk_crash; no citro3d, no PM64 symbol):
- `ctrdk_dump_begin(const char* dir)`, `ctrdk_dump_region(name, const void* virt, size)` (writes bytes, notes virt, phys and size in regions.txt), `ctrdk_dump_note(name, virt, size)` (a region without bytes), `ctrdk_dump_hwregs(addr, len)`, `ctrdk_dump_gpu_list(tag, const void* list, size)`, `ctrdk_dump_end()`. The writer is safe in a watchdog or fault context: stack buffer, fwrite, no malloc.
- CPU crash dump, written by the kit crash handler into the same dir on every fatal: all registers and cpsr, 4 KB of raw stack around sp, 256 bytes of code around pc and lr, the memory map from a svcQueryMemory walk (address, size, perm, state), each registered thread's name and stack range, the heap and linear-heap usage. The hang path (watchdog) writes the same files for every thread it already walks.
- Kit hook for apps: `ctrdk_dump_add_provider(void (*fn)(void* user), void* user)`: the app writes its own regions at a dump (PM64 adds the flame regions; TTYD adds its own). The handler calls the providers.
- devupdate: the command `dump` lists and fetches the dump dir (reuse `files get`); a `devupdate.py dump pull <dir>` helper.
- Kit host tool `tools/ctrdk_dump.py`: the PICA decoder and address checker of the page above, plus a CPU part (symbolise pc, lr and the stack words with `arm-none-eabi-addr2line` and the ELF). Kit host tests for both.
PM64 side: pm_wdog.c and the flame regions call only the kit API. 3ds/tools/hangdump.py becomes a thin wrapper of the kit tool. Keep the console proof and test rules of the page.
Also hand back a 5-line note for the ttyd-3ds session: the API names and how to link (the user decides when TTYD takes the kit commit).

## CHANGE 2 (user word): any relevant memory, register or cache data
Add to the kit dump. FACT: ARM11 user mode cannot read CP15 (cache, MMU, TTBR) or the cache lines. What user mode can read is listed here. Each item is a kit API plus a file; a failed read writes its result code, never aborts.
1. Cache view check (the cache data): for each registered region, read it twice. View A: the CPU view (cached). View B: the RAM view, read by a GSP DMA copy
   (GX_RequestDma or GX_TextureCopy) into a scratch linear buffer, with no cache flush before it. Write both and a diff list (offset, length) to `cachecheck.txt`.
   Any difference is data the CPU wrote and did not flush (the GPU reads View B). If the GX queue is stuck and the DMA does not finish within 200 ms, write
   `cachecheck: queue stuck, no RAM view` and go on. Also write each region's flush state: the last GSPGPU_FlushDataCache call that covered it (the app adds a call to `ctrdk_dump_note_flush(ptr, size)` in pm_flame.c and pm_gpu.c at its flush sites; the kit keeps a ring of 64 entries).
2. GPU registers: GSPGPU_ReadHWRegs over 0x1EF00000..0x1EF02000 and the LCD and DMA ranges the call allows (0x1EB00000.., 0x1ED02000..) in chunks, with each chunk's result code in `hwregs.txt`. Decode known bits by name in the host tool (GPU busy, command processor state, the command list address and size the processor holds).
3. GSP shared memory: the GSP shared-memory block of the process (command queue, framebuffer info, interrupt queue): raw copy, `gspshared.bin`.
4. Kernel and system info: svcGetSystemTick, svcGetProcessInfo, svcGetSystemInfo (memory usage types), all handles' type counts if available, thread list with priority and core, the app memory region used and free, linear heap largest free block.
5. Raw memory: `ctrdk_dump_region` for any app region; the kit also dumps by default the 4 KB around every register that looks like a pointer (r0 to r12, lr) at a CPU fault, if the address is in a mapped, readable region (svcQueryMemory says so).
6. Triggers: a fatal, a watchdog hang, a GPU stuck, and on demand through `devupdate.py dump now` (a command that runs the same dump in a live game, so a dump can be taken before a crash).
7. Host tool: `ctrdk_dump.py report <dir>` prints one report: CPU part (faulting thread, registers, symbolised stack), GPU part (list decode, address checks), cache part (any View A and View B difference), hwregs by name.
Hand-back adds: the list of registers and ranges the console accepted (from the Azahar run, where reads may fail: state that Azahar does not model them) and one sample dump folder from Azahar in build3ds/out/hangdump_sample/.

## CHANGE 3 (user word): targeted grabs, for speed
A dump is a set of selectable parts. A full dump is only the default of a fault or a hang. A request names what it wants.
1. Parts (names): `cpu` (registers, stack, code, thread list), `maps` (memory map), `gpulist` (the in-flight command lists), `gpuregs` (hardware registers), `gsp` (GSP shared memory), `cache` (the two-view check), `sys` (system info), `app` (the app providers), `mem:<addr>:<len>` (raw memory), `phys:<addr>:<len>` (a physical range read by DMA), `region:<name>` (one registered region), `hw:<addr>:<len>` (a register range).
2. Command: `devupdate.py dump <part> [<part> ...]` (and `dump list` shows the parts and regions the running app has). It takes the parts in one request, writes only them and returns each part as it is ready, so the caller gets the first bytes at once. `dump now` is the same with the default set (cpu, gpulist, gpuregs, sys). Pulling goes straight to the host (no SD write): the bytes stream over the dev connection with a crc per part; a flag `--sd` writes to the SD card instead.
3. Speed rules: no part reads more than it names; `mem:` and `region:` accept a range (`region:vmain:0:4096`); a part answers in one round trip and the kit streams large parts in 64 KB chunks without stopping the game thread for longer than the copy itself (the copy is a memcpy into a kit buffer, then the stream runs from the buffer). A cap per request (default 4 MB, `--max`) stops a typo from freezing the game.
4. Safe read: before a `mem:` or `phys:` read the kit asks svcQueryMemory (virtual) or checks the known physical ranges (FCRAM, VRAM, the register ranges) and refuses an unmapped range with a result line, never a fault.
5. Host: `ctrdk_dump.py grab <ip> <part> ...` runs the request and writes `<part>.bin` plus a short text note (address, size, crc, time taken). `report` accepts a folder of grabs.
6. Test: kit host tests for the part parser and the range checks; an Azahar run that takes `dump list`, `dump region:vmain:0:256` and `dump mem:<a mapped address>:64` against the running game and shows the bytes (state that Azahar refuses some hardware ranges).

## CHANGE 4 (user word): a full dump on request
`devupdate.py dump full` takes every part of the list in CHANGE 3 plus every registered region with bytes, the whole memory map, every thread stack and the full hardware register ranges, in one request. It is never the default: a fault or hang writes the small set (cpu, maps, gpulist, gpuregs, sys, cache, and only the regions the stuck list names); `dump now` writes cpu, gpulist, gpuregs, sys. `dump full` streams to the host like any grab, with the 4 MB cap lifted (`--max 0` is implied, a size line comes first so the caller sees the total and can stop). A switch word `dumpfull` (and the config field `full_on_fault`) makes a fault or hang write the full set when the user wants it. `dump full` and the targeted parts share one code path: full is the list of all parts, nothing else.
