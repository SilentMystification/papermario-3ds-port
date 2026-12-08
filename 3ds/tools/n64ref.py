#!/usr/bin/env python3
# n64ref.py ROM SECONDS OUT.csv : N64 reference of the attract loop. Runs the US ROM in gopher64 (flatpak) on a hidden
# kwin_wayland display and samples gRandSeed, the player, the map and the background flags from the emulated RAM.
# ROM must be in its own folder (the flatpak gets read access to it). A full demo loop is done after about 290 s.
import os, re, struct, subprocess, sys, time
rom, secs, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]
D = ':97'
x = subprocess.Popen(['kwin_wayland', '--virtual', '--width', '1280', '--height', '960', '--socket', 'pm-n64', '--no-lockscreen'],
    stdout=open('/tmp/claude-1000/kwin_n64.txt', 'w'), stderr=subprocess.STDOUT)
time.sleep(3)
g = subprocess.Popen(['flatpak', 'run', '--nosocket=pulseaudio', '--env=SDL_AUDIODRIVER=dummy', '--env=SDL_AUDIO_DRIVER=dummy',
    '--filesystem=%s:ro' % os.path.dirname(rom), 'io.github.gopher64.gopher64', rom],
    stdout=open(out + '.emu', 'w'), stderr=subprocess.STDOUT, start_new_session=True,
    env={k: v for k, v in dict(os.environ, WAYLAND_DISPLAY='pm-n64').items() if k != 'DISPLAY'})
head = open(rom, 'rb').read()[0x1000:0x1040]
swap = b''.join(head[i:i+4][::-1] for i in range(0, len(head), 4))
ENTRY = 0x25C00
def kids(p):
    t = {}
    for d in os.listdir('/proc'):
        if d.isdigit():
            try: t.setdefault(int(open('/proc/%s/stat' % d).read().rsplit(')', 1)[1].split()[1]), []).append(int(d))
            except OSError: pass
    r, q = [], [p]
    while q:
        c = q.pop(); r.append(c); q += t.get(c, [])
    return r
def find():
    for pid in kids(g.pid):
        try:
            maps = open('/proc/%d/maps' % pid).read().splitlines(); mem = os.open('/proc/%d/mem' % pid, os.O_RDONLY)
        except OSError: continue
        for line in maps:
            f = line.split(); lo, hi = [int(v, 16) for v in f[0].split('-')]
            if 'rw' not in f[1] or not 0x400000 <= hi - lo <= 0x40000000 or (len(f) > 5 and f[5].startswith('/')): continue
            for at in range(lo, hi, 0x1000000):
                try: b = os.pread(mem, min(0x1000040, hi - at), at)
                except OSError: break
                for pat, sw in ((head, False), (swap, True)):
                    i = b.find(pat)
                    while i >= 0:
                        hdr = os.pread(mem, 4, at + i - 0x1000) if at + i - 0x1000 >= lo else b''
                        is_rom = hdr in (bytes.fromhex('80371240'), bytes.fromhex('40123780'))
                        if not is_rom and at + i - ENTRY >= lo and at + i - ENTRY + 0x800000 <= hi:
                            return mem, at + i - ENTRY, sw
                        i = b.find(pat, i + 4)
        os.close(mem)
t0 = time.time(); hit = None
try:
    while time.time() - t0 < min(secs, 40) and not hit:
        time.sleep(15); hit = find()
    if not hit:
        print('RDRAM not found; emulator alive:', g.poll() is None); sys.exit(1)
    mem, base, sw = hit
    print('RDRAM found after %.0f s, word swapped: %s' % (time.time() - t0, sw))
    def rd(off, n):
        a = off & ~3; e = (off + n + 3) & ~3; b = os.pread(mem, e - a, base + a)
        if len(b) < e - a: print('short read %d at %x after %.1f s, emulator alive %s' % (len(b), off, time.time() - t0, g.poll() is None)); sys.exit(1)
        if sw: b = b''.join(b[i:i+4][::-1] for i in range(0, len(b), 4))
        return b[off - a:off - a + n]
    GS, SEED, PS = 0x74024, 0x74410, 0x10EFC8
    last = None; shots = set(); seen = {}
    with open(out, 'w') as f:
        f.write('t,context,demoState,demoScene,area,map,seed,x,y,z,yaw,action,bgflags\n')
        while time.time() - t0 < secs and g.poll() is None:
            ctx, ds, scene = struct.unpack('>bbb', rd(GS + 0x70, 3))
            area, = struct.unpack('>h', rd(GS + 0x86, 2)); mp, = struct.unpack('>h', rd(GS + 0x8C, 2))
            bg, = struct.unpack('>H', rd(GS + 0x148, 2))
            seed, = struct.unpack('>I', rd(SEED, 4))
            px, py, pz = struct.unpack('>fff', rd(PS + 0x28, 12)); yaw, = struct.unpack('>f', rd(PS + 0x84, 4)); act = rd(PS + 0xB4, 1)[0]
            row = (ctx, ds, scene, area, mp, '%08x' % seed, '%.4f' % px, '%.4f' % py, '%.4f' % pz, '%.3f' % yaw, act, '%04x' % bg)
            if row != last:
                f.write('%.3f,' % (time.time() - t0) + ','.join(map(str, row)) + '\n'); last = row
            seen.setdefault((ds != 0, area, mp), 1)
            time.sleep(0.004)
    print('maps seen (demo, area, map):', sorted(seen))
finally:
    subprocess.run(['flatpak', 'kill', 'io.github.gopher64.gopher64'], stderr=subprocess.DEVNULL)
    x.terminate()
