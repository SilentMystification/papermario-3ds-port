# ws_KPAFIX: kpa_32 GPU hang, option A (Haiku)
Worktree build3ds/wt/KPAFIX, branch KPAFIX (from QTMBUF). Read CLAUDE.md, then docs/handoff/kpa32_gpu_hang.md (in the main tree: /home/andrew/Documents/GitHub/papermario-3ds-port/docs/handoff/kpa32_gpu_hang.md). Read 3ds/src/pm_flame.c fully and 3ds/src/pm_linear.c.
## Fact
The GPU flame pass binds the previous mask render target (VRAM, mask_tex[cur].data) as attribute buffer 0 (1 byte, stride 1) at pm_flame.c:96. GUESS: the console GPU stops on that. Option A of the page: copy the mask with the GPU into a linear FCRAM buffer and bind that buffer instead. The shader math stays the same.
## Task
1. Allocate one linear buffer (8192 bytes, pm_linear_alloc, 16-byte aligned) once at init, next to the other flame buffers.
2. Before the pass draw that reads the mask, queue a GX texture copy (GX_TextureCopy, libctru gx.h) of mask_tex[cur] (VRAM) to the linear buffer, size 8192 bytes. Flush/invalidate as the other pm_flame.c buffers do. Queue it with the same ordering rules as the existing fill (pm_flame.c:108) so it is outside the stereo record like the fill (pm_gpu.c:2836-2839). Read how pm_gpu_side_pass queues entries.
3. In mesh_bind (pm_flame.c:93-99) bind the linear buffer as buffer 0, same attribute format.
4. Check the queue size limit: the watchdog showed 20 entries; the new copy adds 1 per pass. Read pm_gx_room (pm_gpu.c:2877) and state in the hand-back if the count can pass the queue limit.
5. Build in your worktree: `PM_ROW=KPAFIX PM_LANE=KPAFIX sh 3ds/build.sh > build3ds/out/b.log` (put a python -> python3 link on PATH first), then `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh` and `python3 3ds/tools/c0gate.py build3ds/lane-KPAFIX/pm_3ds.elf`. Read the last 20 lines of each.
6. No emulator run needed unless the page of a gate asks. No console. Commit changed files only. Hand back: commit hash, build/host/c0gate result, the queue count note.
If the copy call needs a fact you cannot read in the code, stop and hand back the question.
