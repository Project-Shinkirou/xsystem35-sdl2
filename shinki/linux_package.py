"""Package the Linux desktop module and executable with system SDL2 dependencies."""
import hashlib
import json
from pathlib import Path
import sys
import zipfile

build, out = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True, parents=True)
root = Path(__file__).resolve().parents[1]
library = 'shinki_emu_xsystem35.so'
plugin = 'shinki-emu-xsystem35'
runtime = dict(display_name='xsystem35-sdl2', target='x86_64-unknown-linux-gnu',
               android_context='optional', implementations=[
                   dict(plugin_id=plugin, family_id='system35')])
manifest = dict(schema='shinki.emu.core_package.v2', plugin_id=plugin,
                library=library, version='0.1.0', abi='shinki.emu.native.c.v4',
                runtime=runtime, files=[])
files = {library: build/'shinki'/library, 'xsystem35': build/'src/xsystem35',
         'licenses/COPYING': root/'COPYING'}
for name in ['fonts/MTLc3m.ttf', 'fonts/mincho.ttf']:
    files[name] = root/name
for path in sorted((root/'licenses').glob('*.txt')):
    files['licenses/upstream/'+path.name] = path
archive = out/'xsystem35-linux-x64.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for name, path in files.items():
        data = path.read_bytes()
        if name in (library, 'xsystem35'):
            assert data[:5] == b'\x7fELF\x02' and data[18:20] == b'\x3e\x00'
        manifest['files'].append(dict(path=name, sha256=hashlib.sha256(data).hexdigest()))
        z.write(path, name)
    (out/'core.json').write_text(json.dumps(manifest, indent=2), encoding='utf8')
    z.write(out/'core.json', 'core.json')
with zipfile.ZipFile(archive) as z:
    assert z.getinfo('xsystem35').external_attr >> 16 & 0o100
    for item in json.loads(z.read('core.json'))['files']:
        assert hashlib.sha256(z.read(item['path'])).hexdigest() == item['sha256']
print(len(files), 'verified Linux payload files')
