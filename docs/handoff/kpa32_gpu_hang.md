# kpa_32 GPU hang (N3DS, build 8080, commit 9eef9ce13b)

Tree read: /home/andrew/Documents/GitHub/papermario-3ds-port-ctrdk. ELF: scratchpad console/pushed_9eef9ce13b.elf. Log: scratchpad lag/walk_p90.log.
Hang: f1839, first frames of kpa_32. 3D on, 60 FPS on. Watchdog: `gx n 20 cur 9 last 6`, e6 list 1e988660 size 0xf90, e7 list 1e9895f0 size 0xa30, e8 list 1e98a0d0 size 0xb0, `stereo 1 sr_on 0 sr_n 8 sr_fbn 2`.

## Decode of the watchdog gx entries
- FACT (ELF disasm, gxCmdQueueDoCommands 0x422128): libctru submits entries while cur < last + 3. "cur" is the count of entries sent to the GSP.
- FACT (ELF disasm, gxCmdQueueInterrupt 0x42218c): each completion interrupt adds 1 to "last". PSC1, VBlank0 and VBlank1 do not count. "last" is the count of finished entries.
- FACT: e0..e5 are finished. e6, e7 and e8 are in flight. e9..e19 are not yet sent.
- GUESS: entries finish in order, so the GPU stopped in e6.
- FACT: e6 + 0xf90 = e7 start. The gap from e7 end to e8 start is 0xb0, which is also the size of e8. This is the bind_main shape (3ds/src/pm_gpu.c:2735-2753): split list (e7), the targetR list `ra` that is built but not queued (the gap), then the target bind list (e8). So e6 is the list closed just before a stereo bind_main.
- GUESS (strong): e6 is the flame pass list. The queue holds 20 entries = left eye (at most sr_n 8 recorded, plus entries outside the record) + replay (at most 8) + C3D_FrameEnd (2-3). So at least 1 left-eye entry is outside the record. Only pm_gpu_side_pass makes such entries (pm_gpu.c:2839 sets sr_from past the pass). The first step also queues the fresh clear fill (3ds/src/pm_flame.c:108).

## Proven
- FACT: kpa_32_shape has 16 models with MODEL_PROP_KEY_SPECIAL 0x10. src/model.c:2071-2084 replaces each one with fx_flame(0, ...). Source: shape parse of assets/us/mapfs/geom/kpa_32_shape.bin.
- FACT: the tour maps before kpa_32 have no such models (sbk_40, kpa_10..kpa_17). So f1839 is the first flame pass on hardware in this run.
- FACT: the flame shader has no flow fault. picasso puts a padding NOP at each proc end that ends in a call (instr 137 and 165). The call depth is 2. There is 1 `end` (instr 68). Source: shbin read from the ELF.
- FACT: GPUCMD_Add splits the 292-word uniform write into chunks of 256 words (ELF disasm 0x106524).
- FACT: vmain and idx come from pm_linear_alloc (FCRAM linear memory) and are flushed (pm_flame.c:56-64).
- FACT: all three list sizes and addresses are 16-byte aligned.
- FACT: the fill and the pass list are outside the stereo record and are not replayed (pm_gpu.c:2836-2839).

## Guess (the rule is OPEN)
- pm_flame.c:96 `BufInfo_Add(&bi, mask_tex[cur].data, 1, 1, 0x0)`: attribute buffer 0 is 1 unsigned byte, stride 1, read from VRAM render-target memory. GPUREG_ATTRIBBUFFER0_CONFIG2 = 0x10010000.
- GUESS: no other port draw uses a stride below 4. OPEN: whether the hardware rule is "stride below 4" or "attribute data in VRAM". No hardware document was checked. Azahar does not model vertex-loader hangs.

## Fix option A: one console split (cheap)
1. Before the pass, queue GX_TextureCopy of mask_tex[cur] (VRAM) to a linear FCRAM buffer of 8192 bytes. The GPU does the copy. The CPU computes nothing.
2. In mesh_bind (pm_flame.c:93-99), bind that FCRAM buffer as buffer 0. Keep stride 1.
3. The math does not change, so the Azahar byte compare stays equal.
4. Result on the console: no hang means the rule is "VRAM attribute data". A hang means the rule is "stride 1".

## Fix option B: stride-4 design (costs more)
1. Draw the step into a 64x128 RGBA8 target (8192 texels). Write each mask value to the 4 texels whose memory indices are the 4 vertex ids of that mask texel.
2. Bind buffer 0 as UBYTE x1 with stride 4.
3. Make a 32x64 copy (one more pass or GX_TextureCopy) for the flame draws to sample.
4. The shader math does not change. The CPU computes nothing.

## Files and lines read
3ds/src/pm_gpu.c:2523-2830 (stereo record, bind_main, sr_replay), 2832-2845 (pm_gpu_side_pass), 2877-2925 (pm_gx_room, pm_gx_drain, hang dump), 3508-3570 (pm_gpu_end_w), 3895-3907 (pm_fl_dc); 3ds/src/pm_flame.c:1-204; 3ds/shaders/flame.v.pica; 3ds/include/nd_flame.h; 3ds/src/pm_linear.c:1-75; src/model.c:2060-2100.
