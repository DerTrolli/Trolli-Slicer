#!/usr/bin/env python3
"""make_kit.py <lab folder> <output folder>: collects all test projects and results of the build server into the test kit.
Every model is stored once, folder names of the build machine are taken out. Result: <output>/trolli-testkit/ and trolli-testkit.zip"""
import collections, csv, glob, gzip, hashlib, json, os, re, shutil, sqlite3, sys, zipfile
R, O = map(os.path.abspath, sys.argv[1:3]); HERE = os.path.dirname(os.path.abspath(__file__)); K = O + '/trolli-testkit'
os.makedirs(K + '/parts', exist_ok=True); os.makedirs(K + '/settings', exist_ok=True); os.makedirs(K + '/results', exist_ok=True)
SETS = [('comparison', 'show/grid', 'grid.json'), ('showcase', 'show/proj', 'tests.json'), ('difficult', 'bench/proj', 'tests.json'), ('development', 'slicetest/proj', None)]
CLEAN = [(re.compile(rb'/(?:var/)?home/[A-Za-z0-9_.-]+'), b'/home/user')]
index = {}; known = {}; raw = 0
for name, folder, tests in SETS:
    T = {t['name']: t for t in json.load(open('%s/%s/%s' % (R, folder, tests)))} if tests else {}
    for f in sorted(glob.glob('%s/%s/*.3mf' % (R, folder))):
        n = os.path.basename(f)[:-4]; z = zipfile.ZipFile(f); files = []
        for i in z.infolist():
            k = (i.CRC, i.file_size)
            if k not in known:
                d = z.read(i)
                if i.filename.endswith(('.config', '.xml', '.rels', '.json')) or len(d) < 200000:
                    for a, b in CLEAN: d = a.sub(b, d)
                h = hashlib.sha256(d).hexdigest()[:24]; known[k] = h; p = K + '/parts/' + h
                if not os.path.exists(p): open(p, 'wb').write(d); raw += len(d)
            files.append((i.filename, known[k]))
        t = T.get(re.sub(r'\.(orca|bambu)$', '', n), {})
        index['%s/%s' % (name, n)] = dict(files=files, triangles=t.get('triangles'), about=' '.join(str(q) for q in (t.get('group'), t.get('note'), json.dumps(t['cfg']) if t.get('cfg') else '') if q))
    print(name, sum(k.startswith(name + '/') for k in index), 'projects,', len(set(known.values())), 'parts,', raw // 10**6, 'MB', flush=True)
json.dump(index, open(K + '/index.json', 'w'), separators=(',', ':'))
for f in glob.glob(R + '/show/set/*'):
    if os.path.isfile(f) and f.endswith(('.ini', '.json')): shutil.copy(f, K + '/settings/')
# ---- all results in one database, and as tables
new = K + '/results/trolli-results.sqlite'
if os.path.exists(new): os.remove(new)
db = sqlite3.connect(new)
def take(src, table, name, extra=''):
    c = sqlite3.connect('file:%s?mode=ro' % (R + '/' + src), uri=True); q = c.execute('select * from ' + table); cols = [d[0] for d in q.description]
    if not db.execute('select 1 from sqlite_master where name=?', (name,)).fetchone(): db.execute('create table %s(%s)' % (name, ','.join(cols + ['series'])))
    db.executemany('insert into %s values(%s)' % (name, ','.join('?' * (len(cols) + 1))), [tuple(r) + (extra,) for r in q])
take('bench/results.db', 'tests', 'difficult_tests'); take('bench/results.db', 'runs', 'difficult_runs', '0.5.0 to 0.5.2'); take('bench/results.db', 'steps', 'difficult_steps')
take('show/results.db', 'runs', 'showcase_runs', 'original and 0.5.2'); take('show/results.db', 'steps', 'showcase_steps')
take('show/grid.db', 'runs', 'comparison_runs', 'six slicers, 0.5.2'); take('show53/grid.db', 'runs', 'comparison_runs', '0.5.3 (trolli053) and 0.5.2 again as a check')
if os.path.exists(R + '/show53/versions.json'):
    db.execute('create table version_runs(test,version,round,seconds,ram_mb)'); v = json.load(open(R + '/show53/versions.json'))
    db.executemany('insert into version_runs values(?,?,?,?,?)', [(t, n, i + 1, x[0], x[1]) for t, d in v['raw'].items() for n, q in d.items() for i, x in enumerate(q)])
home = re.compile(r'/(?:var/)?home/[A-Za-z0-9_.-]+')
for t in ('difficult_runs', 'showcase_runs', 'comparison_runs'):
    for i, m in db.execute('select rowid,message from %s where message like "%%/home/%%"' % t).fetchall(): db.execute('update %s set message=? where rowid=?' % t, (home.sub('/home/user', m), i))
db.commit(); db.execute('vacuum'); total = 0
for t, in db.execute('select name from sqlite_master where type="table"').fetchall():
    q = db.execute('select * from ' + t); cols = [d[0] for d in q.description]; rows = q.fetchall(); total += len(rows) if t.endswith('_runs') else 0
    with open(K + '/results/%s.csv' % t.replace('_', '-'), 'w', newline='', encoding='utf-8') as f: w = csv.writer(f); w.writerow(cols); w.writerows(rows)
    print('%-18s %6d rows' % (t, len(rows)))
print(total, 'measured runs')
# ---- the numbers kit.py compares with: project -> cores -> slicer -> [best seconds, least memory, fingerprint of the commands]
ref = collections.defaultdict(lambda: collections.defaultdict(dict))
for l, c, k, s, n, sec, ram, md in db.execute('select level,copies,kind,slicer,cores,min(seconds),min(ram_mb),min(md5) from comparison_runs where layers>0 group by level,copies,kind,slicer,cores'):
    s = {'trolli': 'trolli 0.5.2', 'trolli053': 'trolli'}.get(s, s); ref['comparison/g-%d-%d-%s' % (l, c, k)][n][s] = [sec, ram, md if s in ('trolli', 'original', 'trolli 0.5.2') else None]
for t, v, sec, ram, md, x in db.execute('select test,version,min(seconds),min(ram_mb),min(md5_moves),count(distinct md5_moves) from showcase_runs where phase="timed" and layers>0 group by test,version'):
    ref['showcase/' + t][8]['trolli' if v == '0.5.2' else v] = [sec, ram, md if x == 1 else None]
for t, v, sec, ram, md, x in db.execute('select test,version,min(seconds),min(ram_mb),min(md5_moves),count(distinct md5_moves) from difficult_runs where layers>0 and version in ("0.5.0","0.5.2","original") group by test,version'):
    ref['difficult/' + t][8]['trolli' if v == '0.5.2' else v] = [sec, ram, md if x == 1 else None]
json.dump(ref, open(K + '/reference.json', 'w'), separators=(',', ':'))
for f in ('kit.py', 'README.md', 'LICENSES.md'):
    if os.path.exists(HERE + '/' + f): shutil.copy(HERE + '/' + f, K)
z = O + '/trolli-testkit.zip'
with zipfile.ZipFile(z + '.part', 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as q:
    for d, _, F in sorted(os.walk(K)):
        for f in sorted(F): q.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), O))
os.replace(z + '.part', z); print(z, os.path.getsize(z) // 10**6, 'MB, unpacked', sum(os.path.getsize(os.path.join(d, f)) for d, _, F in os.walk(K) for f in F) // 10**6, 'MB')
