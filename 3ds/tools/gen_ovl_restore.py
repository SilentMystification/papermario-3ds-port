#!/usr/bin/env python3
"""BEHAVFIX: which static data of a code overlay must get its initial value again when the overlay is loaded.
The N64 copies the overlay from the ROM on each load, so its .data is new again (nuPiReadRomOverlay also clears .bss). Here the
overlays are linked in. A copy of all overlay .data does not fit the Old 3DS heap, so only the symbols that change are kept.

  python3 3ds/tools/gen_ovl_restore.py            analyse the overlay sources, write 3ds/ovl_restore.txt and
                                                  3ds/stub_include/ovl_tags.h (both committed)
  python3 3ds/tools/gen_ovl_restore.py check <link map>   every row of ovl_restore.txt is in a restore block of the build

The analysis needs devkitARM on this PC (DEVKITARM) and the assets of the main worktree. A symbol is a row when the compiler
reports a write to it (varpool references of -fdump-ipa-cgraph), or when it is in EXTRA/EXTRA_TYPES (written through a pointer).
tools/gen_map_restore.py turns the rows into linker blocks and a table at each build.
ovl_restore.txt: "<segment> <object path from src/, no .o> <input section>". ".data.x" = copy the initial value back,
".bss.x" = write zero (an initial value of zero is .bss here), "*bss" = zero all .bss of the object (pause and file menu)."""
import collections, concurrent.futures, glob, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
LIST = os.path.join(ROOT, '3ds', 'ovl_restore.txt')
TAGS = os.path.join(ROOT, '3ds', 'stub_include', 'ovl_tags.h')
TAG_BASE = 0x71000000
SEG_PAT = re.compile(r'^(battle_|action_cmd_|btl_states_menus$|pause$|filemenu$|effect_|world_partner_|world_action_|'
                     r'entity_default$|entity_jan_iwa$|entity_sbk_omo$|i_spy$|pulse_stone$|speech_bubble$|inspect_icon$|'
                     r'level_up$|starpoint$)')
SEG_CLASSES = {'battle_code', 'battle_move', 'action_cmd', 'battle_partner', 'battle_area'}
# nuPiReadRomOverlay segments: the load clears .bss
BSS_SEGS = ('pause', 'filemenu')
# ranges set by --defsym in CMakeLists.txt, not by a macro of ld_addrs.h
DEFSYM_SEGS = re.compile(r'^(world_partner_\w+|pause|filemenu)$')
# structs that the code writes through a pointer taken from another initialiser
EXTRA_TYPES = {'MenuPanel', 'TweesterPhysics'}
# (object, symbol regex): written through a pointer in a function
EXTRA = [
    (r'battle/area/\w+/actor/(duplighost|lee)', r'b_area_\w+Formation'),  # AdjustFormationPriority: formation->priority
    (r'battle/area/omo2_2/actor/stilt_guy', r'b_area_omo2_2_stilt_guy$'),  # actorBlueprint->level = 0
    (r'battle/area/sam2/actor/monstar', r'\w+MonstarDetailTexture'),  # imgfx writes the overlay texture state
    (r'filemenu/filemenu_styles', r'filemenu_windowStyles'),  # filemenu_init: customStyle->background.imgData
    (r'filemenu/filemenu_common', r'filemenu_common_windowBPs'),
    (r'pause/pause_main', r'gPauseCommonWindowsBPs'),
]
# written, but not to be reset: a switch cache of a debug tool
SKIP = {'cplx_sw'}


def segments():
    import yaml
    y = yaml.load(open(os.path.join(ROOT, 'ver/us/splat.yaml'), encoding='utf-8'), Loader=yaml.CSafeLoader)
    segs = {}
    for s in y['segments']:
        if not isinstance(s, dict) or s.get('type') != 'code':
            continue
        d = s.get('dir', '')
        n = s.get('name') or d.replace('/', '_')
        if n.endswith('_obfuscated') or not (SEG_PAT.match(n) or s.get('vram_class') in SEG_CLASSES):
            continue
        files = []
        for ss in s.get('subsegments', []):
            if isinstance(ss, list) and len(ss) > 1:
                t, f = ss[1], ss[2] if len(ss) > 2 else n
            elif isinstance(ss, dict):
                t, f = ss.get('type'), ss.get('name')
            else:
                continue
            f = (d + '/' if d else '') + str(f)
            if t == 'c' and os.path.exists(os.path.join(ROOT, 'src', f + '.c')):
                files.append(f)
        segs[n] = files
    for n in BSS_SEGS:  # a port file of these folders (filemenu_options.c) is not in splat.yaml
        segs[n] = sorted(set(segs.get(n, [])) |
                         {n + '/' + os.path.basename(p)[:-2] for p in glob.glob(os.path.join(ROOT, 'src', n, '*.c'))
                          if not re.search(r'(\.inc|_(jp|fr|es|de|pal|ique))\.c$', p)})
    # the options menu is a port page, not a N64 overlay: it keeps its tab and row between opens
    segs['filemenu'] = [f for f in segs['filemenu'] if f != 'filemenu/filemenu_options']
    return segs


def main_root():
    g = subprocess.check_output(['git', 'rev-parse', '--git-common-dir'], cwd=ROOT, text=True).strip()
    return os.path.dirname(os.path.abspath(os.path.join(ROOT, g)))


def analyse(args):
    """One source file: its .data/.bss symbols (type, initial value kind) and every reference the compiler sees."""
    f, tmp, main = args
    cc = os.path.join(os.environ.get('DEVKITARM', '/opt/devkitpro/devkitARM'), 'bin', 'arm-none-eabi-')
    obj = os.path.join(tmp, f.replace('/', '__'))
    inc = ['3ds/include', '3ds/stub_include', 'include', 'src', main + '/assets/us', main + '/ver/us/build/include',
           os.path.join(os.environ.get('DEVKITPRO', '/opt/devkitpro'), 'libctru/include'), '.']
    flags = ('-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -O0 -g -fsigned-char -fno-strict-aliasing -fwrapv '
             '-ffunction-sections -fdata-sections -fno-toplevel-reorder -fno-zero-initialized-in-bss -w -Dnullptr=NULL '
             '-DTARGET_3DS -DVERSION_US -DVERSION=us -DF3DEX_GBI_2 -D_LANGUAGE_C -D_MIPS_SZLONG=32 -D__3DS__ '
             '-Wno-error=implicit-function-declaration -Wno-return-mismatch -Wno-int-conversion '
             '-Wno-incompatible-pointer-types').split()
    if f.startswith('pause/'):
        flags += ['-include', 'common.h']
    run = lambda c: subprocess.run(c, cwd=ROOT, capture_output=True, text=True, check=True).stdout
    run([cc + 'gcc', '-c', 'src/%s.c' % f, '-o', obj + '.o', '-fdump-ipa-cgraph=' + obj + '.cg',
         '-Wa,-I' + ROOT, '-Wa,-I' + main] + flags + ['-I' + i for i in inc])
    elf = run([cc + 'readelf', '-sSrW', obj + '.o'])
    secs = {int(m.group(1)): m.group(2)
            for m in re.finditer(r'^\s*\[\s*(\d+)\]\s+(\S+)\s+(?:PROGBITS|NOBITS)\s', elf, re.M)}
    relocated = set(re.findall(r"Relocation section '\.rel(\.\S+?)' at", elf))
    nonzero, cur = set(), None
    for ln in run([cc + 'objdump', '-s', obj + '.o']).splitlines():
        if ln.startswith('Contents of section '):
            cur = ln[20:-1]
        elif cur and ln.startswith(' ') and ln[1:].split(' ', 1)[1][:35].replace(' ', '').strip('0'):
            nonzero.add(cur)
    syms = {}
    for m in re.finditer(r'^\s*\d+:\s+\w+\s+(?:\d+|0x\w+)\s+OBJECT\s+(\w+)\s+\w+\s+(\d+)\s+(\S+)', elf, re.M):
        bind, ndx, name = m.groups()
        sec = secs.get(int(ndx), '')
        if sec.startswith('.data.'):
            init = 'data' if sec in nonzero or sec in relocated else 'zero'
            syms[name] = dict(init=init, local=bind == 'LOCAL', type='')
    die, cur = {}, None
    for ln in run([cc + 'objdump', '--dwarf=info', obj + '.o']).splitlines():
        m = re.match(r'^\s*<\d+><(\w+)>: Abbrev Number: \d+ \((\w+)\)', ln)
        if m:
            cur = die[int(m.group(1), 16)] = {'tag': m.group(2)}
            continue
        m = re.match(r'^\s*<\w+>\s+DW_AT_(name|type|specification)\s*:\s*(.*)$', ln)
        if m and cur is not None:
            v = m.group(2).strip()
            cur[m.group(1)] = v.split('): ', 1)[1] if v.startswith('(indirect') else v

    def type_name(ref):
        if not ref:
            return ''
        x = die.get(int(ref.strip('<>'), 16), {})
        if x.get('tag') == 'DW_TAG_pointer_type':
            return ''
        if x.get('tag') in ('DW_TAG_typedef', 'DW_TAG_structure_type', 'DW_TAG_base_type'):
            return x.get('name', '')
        return type_name(x.get('type'))
    for x in die.values():
        if x['tag'] != 'DW_TAG_variable':
            continue
        if 'specification' in x:
            x = die.get(int(x['specification'].strip('<>'), 16), {})
        if x.get('name') in syms:
            syms[x['name']]['type'] = type_name(x.get('type'))
    written = set()
    with open(obj + '.cg', encoding='utf-8', errors='replace') as fh:
        for ln in fh:
            if ln.startswith('  References: '):
                written.update(re.findall(r'(\S+?)/\d+ \(write\)', ln))
    return f, syms, written


def learn():
    segs = segments()
    seg_of = {f: s for s, files in segs.items() for f in files}
    with tempfile.TemporaryDirectory() as tmp:
        main = main_root()
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
            res = list(ex.map(analyse, [(f, tmp, main) for f in sorted(seg_of)]))
    gwritten = set().union(*[w for _, _, w in res])
    rows = set()
    for f, syms, written in res:
        seg = seg_of[f]
        for name, s in syms.items():
            base = name.split('.')[0]
            if base in SKIP:
                continue
            hit = name in (written if s['local'] else gwritten) or s['type'] in EXTRA_TYPES or any(
                re.fullmatch(o, f) and re.match(p, name) for o, p in EXTRA)
            if not hit or (s['init'] == 'zero' and seg in BSS_SEGS):
                continue
            sec = ('.bss.' if s['init'] == 'zero' else '.data.') + (base + '.*' if '.' in name else name)
            rows.add((seg, f, sec))
        if seg in BSS_SEGS:
            rows.add((seg, f, '*bss'))
    with open(LIST, 'w', newline='\n') as fh:
        fh.write('# BEHAVFIX: overlay statics that get the initial value at each load (tools/gen_ovl_restore.py). '
                 'segment, object, section\n')
        for r in sorted(rows):
            fh.write(' '.join(r) + '\n')
    names = sorted({r[0] for r in rows})
    h = ['/* Generated by 3ds/tools/gen_ovl_restore.py. An overlay with statics to reset has its own empty ROM range:',
         ' * START == END, so nothing is copied, and the value tells __wrap_dma_copy which overlay is loaded.',
         ' * A range that is a --defsym symbol (PM_OVL_DEFSYM lines, read by CMakeLists.txt) is the address of the zeroed block',
         ' * of the overlay instead: the 3dsx relocates every symbol address, so such a symbol must be inside the image. */',
         '#ifndef OVL_TAGS_H', '#define OVL_TAGS_H']
    macro = [n for n in names if not DEFSYM_SEGS.match(n)]
    h += ['#define PM_OVL_TAG_%s 0x%08X' % (n, TAG_BASE + 4 * (i + 1)) for i, n in enumerate(macro)]
    for n in macro:
        for end in ('START', 'END'):
            h += ['#undef %s_ROM_%s' % (n, end), '#define %s_ROM_%s ((u8*)PM_OVL_TAG_%s)' % (n, end, n)]
    for n in names:
        if DEFSYM_SEGS.match(n):
            assert any(r[0] == n and (r[2] == '*bss' or r[2].startswith('.bss')) for r in rows), 'empty block ' + n
            h += ['/* PM_OVL_DEFSYM %s */' % n]
    h += ['#endif']
    with open(TAGS, 'w', newline='\n') as fh:
        fh.write('\n'.join(h) + '\n')
    print('segments', len(names), 'rows', len(rows), 'sources', len(res))


def check(mapfile):
    """Each row must name an input section that the linker put into a restore block (a stale row resets nothing)."""
    placed = collections.defaultdict(set)  # object -> sections between __ov_ symbols, or dropped by --gc-sections
    inside, pend, dropped = False, None, False
    for ln in open(mapfile, encoding='utf-8', errors='replace'):
        if ln.startswith('Discarded input sections'):
            dropped = True
        elif ln.startswith('Memory Configuration'):
            dropped = False
        elif re.search(r'__ov\w*_(d0|b0) = \.', ln):
            inside = True
        elif re.search(r'__ov\w*_(d1|b1) = \.', ln):
            inside = False
        if not inside and not dropped:
            continue
        m = re.match(r'^ (\.(?:data|bss)\S*)(.*)$', ln.rstrip())
        if m:
            pend, rest = m.group(1), m.group(2)
        else:
            rest = ln
        m = re.search(r'0x\w+\s+0x\w+\s+\S*?/src/src/(\S+)\.o$', rest.rstrip())
        if m and pend:
            placed[m.group(1)].add(pend)
            pend = None
    rows = [ln.split() for ln in open(LIST) if ln.strip() and not ln.startswith('#')]
    bad = []
    for seg, f, sec in rows:
        if sec == '*bss':
            continue
        pat = re.escape(sec).replace(r'\*', r'\d+')
        if not any(re.fullmatch(pat, s) for s in placed.get(f, ())):
            bad.append((seg, f, sec))
    for b in bad:
        print('MISSING', *b)
    print('ovl_restore check: rows %d missing %d' % (len(rows), len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == 'check':
        sys.exit(check(sys.argv[2]))
    learn()
