#!/usr/bin/env python3
"""The Trolli Slicer test kit: every project of our speed tests, and a program that slices them with YOUR slicer.
Needs Python 3.8 or newer and nothing else. Works on Linux, Windows and macOS.

  kit.py list [words]                      which projects are there
  kit.py get  <words> [--out folder]       write projects as .3mf files, to open them in a slicer
  kit.py run  --slicer "<program>" [...]   slice, measure, compare with our numbers, write results.csv
  kit.py stl  <level 0-3> [--out folder]   the bunny as STL, for slicers that read no 3MF

Examples
  kit.py run --slicer "C:/Program Files/OrcaSlicer/orca-slicer.exe"
  kit.py run --slicer mine=./snapmaker-orca --slicer other=./prusa-slicer --set all --cores 4
  kit.py run --slicer "flatpak run --command=snapmaker-orca io.github.Snapmaker.Snapmaker_Orca" --set showcase --only t-

Sets: quick (4 projects, about a minute), comparison (36, all slicers), showcase (every setting, Trolli and Snapmaker Orca),
difficult (the first series), development (small projects used to check changes), all.
"""
import argparse, csv, fnmatch, hashlib, json, os, re, shlex, shutil, subprocess, sys, tempfile, time, zipfile, struct
HERE = os.path.dirname(os.path.abspath(__file__))
DOWNLOAD = 'https://github.com/DerTrolli/Trolli-Slicer/releases/tag/testkit-1'
QUICK = ['g-0-1-standard', 'g-1-5-standard', 'g-2-1-strong', 'g-1-1-supports']


def load():
    p = os.path.join(HERE, 'index.json')
    if not os.path.exists(p):
        sys.exit('The projects are not here. Download trolli-testkit.zip, unpack it and start the kit.py inside:\n' + DOWNLOAD)
    return json.load(open(p, encoding='utf-8')), json.load(open(os.path.join(HERE, 'reference.json'), encoding='utf-8'))


def assemble(index, key, folder):
    """Every model is stored once; a project is a list of (name inside the .3mf, stored part)."""
    out = os.path.join(folder, key.split('/')[1] + '.3mf')
    with zipfile.ZipFile(out + '.part', 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
        for name, part in index[key]['files']:
            z.write(os.path.join(HERE, 'parts', part), name)
    os.replace(out + '.part', out)
    return out


def choose(index, words):
    keys = []
    for w in words:
        hit = [k for k in index if fnmatch.fnmatch(k, w) or fnmatch.fnmatch(k.split('/')[1], w)] or [k for k in index if w in k]
        if not hit:
            print('no project fits', w)
        keys += [k for k in hit if k not in keys]
    return keys


def digest(path):
    """Fingerprint of the printer commands. 'lines' = the commands with their short remarks, 'moves' = without them."""
    a, b, layers = hashlib.md5(), hashlib.md5(), 0
    with open(path, 'rb') as f:
        for l in f:
            if l[:1] == b';':
                layers += l.startswith((b';LAYER_CHANGE', b'; CHANGE_LAYER', b';LAYER:'))
                continue
            a.update(l); b.update(l.split(b';')[0])
    return a.hexdigest(), b.hexdigest(), layers


def measure(cmd, folder, cores, limit):
    """Time until the G-code file is finished, and the highest memory use."""
    log = open(os.path.join(folder, 'log.txt'), 'wb'); start = time.time(); extra = {}
    if cores and hasattr(os, 'sched_setaffinity'):
        use = sorted(os.sched_getaffinity(0))[:cores]; extra['preexec_fn'] = lambda: os.sched_setaffinity(0, use)
    p = subprocess.Popen(cmd, stdout=log, stderr=log, **extra)
    if os.name == 'nt':
        import ctypes
        from ctypes import wintypes as w
        class Mem(ctypes.Structure):
            _fields_ = [('cb', w.DWORD), ('faults', w.DWORD)] + [(n, ctypes.c_size_t) for n in ('peak', 'now', 'a', 'b', 'c', 'd', 'page', 'pagepeak')]
        k = ctypes.WinDLL('kernel32'); h = w.HANDLE(int(p._handle))
        if cores: k.SetProcessAffinityMask(h, ctypes.c_size_t((1 << cores) - 1))
        try: code = p.wait(limit)
        except subprocess.TimeoutExpired: p.kill(); p.wait(); code = -99
        m = Mem(); m.cb = ctypes.sizeof(m); k.K32GetProcessMemoryInfo(h, ctypes.byref(m), m.cb); ram = m.peak / 1048576
    else:
        code = None
        while code is None:
            pid, status, use = os.wait4(p.pid, os.WNOHANG)
            if pid: code = os.WEXITSTATUS(status) if os.WIFEXITED(status) else -os.WTERMSIG(status)
            elif time.time() - start > limit: p.kill(); _, status, use = os.wait4(p.pid, 0); code = -99
            else: time.sleep(.01)
        p.returncode = code; ram = use.ru_maxrss / (1048576 if sys.platform == 'darwin' else 1024)
    end = time.time(); log.close()
    g = sorted(os.path.join(folder, f) for f in os.listdir(folder) if f.endswith('.gcode'))
    if not g or not os.path.getsize(g[0]):
        return None, None, ram, (None, None, 0), code
    return max(os.path.getmtime(f) for f in g) - start, g[0], ram, digest(g[0]), code


def kind_of(text):
    t = os.path.basename(text.split()[0]).lower() + ' ' + ' '.join(text.lower().split()[1:])
    return 'prusa' if 'prusa' in t else 'bambu' if 'bambu' in t else 'trolli' if 'snapmaker' in t or 'trolli' in t else 'orca'


def command(kind, program, index, key, work, out, cores):
    name = key.split('/')[1]; data = os.path.join(work, 'settings-' + kind)
    if kind == 'prusa':
        m = re.match(r'g-(\d)-(\d+)-(\w+)$', name)
        if not m: return None
        return program + ['-g', '--datadir', data, '--load', os.path.join(HERE, 'settings', 'prusa-%s.ini' % m[3])] + (['--threads', str(cores)] if cores else []) + \
            ['--dont-arrange', '--output', os.path.join(out, 'a.gcode'), assemble(index, 'comparison/g-%s-%s' % (m[1], m[2]), work)]
    if kind != 'trolli':
        key += '.' + kind
        if key not in index: return None     # only the comparison has versions for the other slicers
    return program + ['--datadir', data, '--slice', '0', '--outputdir', out, '--debug', '2', assemble(index, key, work)]


def ours(ref, key, cores):
    r = ref.get(key, {}); n = min((8, 4, 2, 1), key=lambda q: abs(q - (cores or 8)))
    return r.get(str(n)) or r.get('8') or {}


def run(a, index, ref):
    slicers = []
    for i, s in enumerate(a.slicer):
        m = re.match(r'([\w.\- ]+)=(.+)$', s); label, prog = (m[1], m[2]) if m else ('slicer %d' % (i + 1) if len(a.slicer) > 1 else 'yours', s)
        words = [prog] if os.path.exists(prog) or shutil.which(prog) else shlex.split(prog, posix=os.name != 'nt')
        if not (os.path.exists(words[0]) or shutil.which(words[0])): sys.exit('not found: ' + words[0])
        slicers.append((label, words, a.kind or kind_of(prog)))
    plain = [k for k in index if not re.search(r'\.(orca|bambu)$', k) and not re.match(r'comparison/g-\d-\d+$', k)]
    keys = ['comparison/' + q for q in QUICK] if a.set == 'quick' else [k for k in plain if a.set == 'all' or k.startswith(a.set + '/')]
    if a.only: keys = [k for k in keys if any(k.split('/')[1].startswith(w) or fnmatch.fnmatch(k.split('/')[1], w) for w in a.only)]
    print('%d projects, %d rounds, %s\nOur numbers: laptop with an i9-9880H, %s\n' % (len(keys), a.rounds, 'all cores' if not a.cores else '%d cores' % a.cores, '8 cores' if not a.cores else 'the nearest of 1, 2, 4 or 8 cores'))
    print('%-34s %-12s %9s %8s   %-24s %s' % ('project', 'slicer', 'time', 'memory', 'Trolli Slicer (ours)', 'G-code'))
    new = not os.path.exists(a.csv); f = open(a.csv, 'a', newline='', encoding='utf-8'); w = csv.writer(f)
    if new: w.writerow('project,slicer,kind,round,cores,seconds,ram_mb,layers,exit,md5_moves,at'.split(','))
    kinds = {q[0]: q[2] for q in slicers}
    for key in keys:
        best = {}
        for r in range(1, a.rounds + 1):
            for label, words, kind in (slicers if r % 2 else slicers[::-1]):     # in turns, so a warm computer is fair to all
                work = tempfile.mkdtemp(prefix='trolli-kit-', dir=a.temp); out = os.path.join(work, 'out'); os.mkdir(out)
                try:
                    cmd = command(kind, words, index, key, work, out, a.cores)
                    if not cmd: continue
                    s, g, ram, d, code = measure(cmd, out, a.cores, a.limit)
                    w.writerow([key, label, kind, r, a.cores or '', '' if s is None else '%.3f' % s, round(ram), d[2], code, d[1] or '', time.strftime('%Y-%m-%d %H:%M:%S')]); f.flush()
                    if s is None:
                        t = open(os.path.join(out, 'log.txt'), errors='replace').read().strip().split('\n'); best.setdefault(label, (None, code, t[-1][:90])); continue
                    if best.get(label, (None,))[0] is None or s < best[label][0]: best[label] = (s, ram, d)
                finally: shutil.rmtree(work, ignore_errors=True)
        o = ours(ref, key, a.cores).get('trolli')
        for label, b in best.items():
            if b[0] is None: print('%-34s %-12s no G-code (exit %s) %s' % (key.split('/')[1], label, b[1], b[2])); continue
            same = '' if not o or not o[2] or kinds[label] != 'trolli' else 'same as ours' if o[2] in b[2][:2] else 'different from ours'
            print('%-34s %-12s %7.2f s %5d MB   %-24s %s' % (key.split('/')[1], label, b[0], b[1], '%.2f s, %d MB' % (o[0], o[1]) if o else '', same), flush=True)
    f.close(); print('\nEvery single run is in', a.csv)


def stl(a, index):
    z = open(os.path.join(HERE, 'parts', dict(map(reversed, [(p, n) for n, p in index['comparison/g-%d-1' % a.level]['files']]))['3D/3dmodel.model']), encoding='utf-8').read()
    v = [tuple(map(float, q)) for q in re.findall(r'<vertex x="([^"]*)" y="([^"]*)" z="([^"]*)"', z)]
    t = [tuple(map(int, q)) for q in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"', z)]; p = os.path.join(a.out, 'bunny%d.stl' % a.level)
    with open(p, 'wb') as f:
        f.write(b'\0' * 80 + struct.pack('<I', len(t))); f.write(b''.join(struct.pack('<12fH', 0, 0, 0, *v[i], *v[j], *v[k], 0) for i, j, k in t))
    print(p, len(t), 'triangles')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); s = p.add_subparsers(dest='do', required=True)
    q = s.add_parser('list'); q.add_argument('words', nargs='*', default=['*'])
    q = s.add_parser('get'); q.add_argument('words', nargs='+'); q.add_argument('--out', default='.')
    q = s.add_parser('stl'); q.add_argument('level', type=int, choices=range(4)); q.add_argument('--out', default='.')
    q = s.add_parser('run'); q.add_argument('--slicer', action='append', required=True, help='program, or name=program; more than one is possible')
    q.add_argument('--kind', choices=['trolli', 'orca', 'bambu', 'prusa'], help='which projects and options the slicer needs (else guessed from its name; trolli also means Snapmaker Orca)')
    q.add_argument('--set', default='quick', choices=['quick', 'comparison', 'showcase', 'difficult', 'development', 'all']); q.add_argument('--only', nargs='*', help='names, or how they begin')
    q.add_argument('--rounds', type=int, default=2); q.add_argument('--cores', type=int, default=0); q.add_argument('--limit', type=int, default=300, help='seconds per run')
    q.add_argument('--csv', default='results.csv'); q.add_argument('--temp', help='folder for the short-lived files (a Flatpak program needs one it may read, such as your home folder)')
    a = p.parse_args(); index, ref = load()
    if a.do == 'list':
        for k in choose(index, a.words): i = index[k]; print('%-52s %9s triangles  %s' % (k, '{:,}'.format(i['triangles']) if i.get('triangles') else '?', i.get('about', '')))
    elif a.do == 'get':
        os.makedirs(a.out, exist_ok=True)
        for k in choose(index, a.words): print(assemble(index, k, a.out))
    elif a.do == 'stl': stl(a, index)
    else: run(a, index, ref)


if __name__ == '__main__':
    main()
