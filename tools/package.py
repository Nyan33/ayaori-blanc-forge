"""Verify the runtime-only payload and package the public notices."""
import hashlib
import json
from pathlib import Path
import re
import stat
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"\bproject\(BlancForge VERSION ([0-9]+\.[0-9]+\.[0-9]+) ", (ROOT / 'CMakeLists.txt').read_text(encoding="utf-8")).group(1)
if sys.argv[1:] == ["--version"]:
    print(VERSION)
    raise SystemExit(0)

src, target = map(Path, sys.argv[1:])
def check(valid, error):
    if not valid:
        raise ValueError(error)
def sha(b):
    return hashlib.sha256(b).hexdigest()
check(src.is_dir() and not src.is_symlink() and src.name == 'BlancForge.ayplug', 'not a bundle')
def read(name):
    file = src / name
    check(not file.is_symlink() and file.is_file(), f'not a regular package file: {name}')
    return file.read_bytes()
m = json.loads(read('manifest.json'))
ed = json.loads(read('editor.json'))
check(m['id'] == ed['id'] == 'org.ayaori.blanc-forge' and m['abi'] == 2 and ed['abi'] == 1, 'identity failed')
check(m['version'] == VERSION and m['role'] == 'instrument' and m['midi'] and not m['inputs'] and m['outputs'] == 2, 'metadata')
suffix = {'windows-x86_64':'.dll', 'linux-x86_64':'.so', 'linux-arm64':'.so'}[m['target']]
check(m['module'] == 'BlancForge'+suffix and ed['module'] == 'ForgePanel'+suffix, 'wrong platform')
check(sha(read(m['module'])) == m['sha256'] == ed['processorSha256'], 'bad DSP pin')
check(sha(read(ed['module'])) == ed['sha256'], 'bad UI pin')
paths = {'manifest.json','editor.json',m['module'],ed['module']}
expected = ROOT / 'presets'
patches = sorted(expected.glob('*.aypreset'))
check(len(patches) == 9, 'factory count')
for f in patches:
    name = 'Presets/' + f.name
    check(read(name) == f.read_bytes() and read(name)[:4] == b'AYP3',name)
    paths.add(name)
for p in src.rglob('*'):
    check(not p.is_symlink(), 'link in package')
    check((p.is_dir() and p == src/'Presets') or (p.is_file() and p.relative_to(src).as_posix() in paths),
          'unexpected file: ' + p.name)
notices = ['INSTALL.txt','CREDITS.md','LICENSE','LICENSES/GPL-3.0-only.txt','LICENSES/CC-BY-SA-4.0.txt']
contents = {f'{src.name}/{name}':read(name) for name in paths}
contents.update({n:(ROOT/n).read_bytes() for n in notices})
with zipfile.ZipFile(target,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for name,payload in sorted(contents.items()):
        member = zipfile.ZipInfo(name,date_time=(2026,1,1,0,0,0))
        member.create_system = 3
        member.external_attr = (stat.S_IFREG | (0o755 if name.endswith(suffix) else 0o644)) << 16
        z.writestr(member,payload,compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
with zipfile.ZipFile(target) as z:
    check(z.testzip() is None and len(z.namelist()) == len(contents),'CRC/count mismatch')
    for name,payload in contents.items():
        check(z.read(name) == payload,'archive mismatch')
print(m['target'],len(paths),'runtime files, verified SHA256',sha(target.read_bytes()))

