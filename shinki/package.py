"""Stage the x64 Windows desktop candidate. Requires pefile and MSYS2 UCRT64."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import sys
import tempfile
import zipfile
import pefile

build, prefix, out = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True, parents=True)
root = Path(__file__).resolve().parents[1]
library = 'shinki_emu_xsystem35.dll'
plugin = 'shinki-emu-xsystem35'
runtime = dict(display_name='xsystem35-sdl2', target='x86_64-pc-windows-msvc',
               android_context='optional', implementations=[
                   dict(plugin_id=plugin, family_id='system35')])
manifest = dict(schema='shinki.emu.core_package.v2', plugin_id=plugin,
                library=library, version='0.1.0', abi='shinki.emu.native.c.v4',
                runtime=runtime, files=[])
system = Path(os.environ['SystemRoot']) / 'System32'
with tempfile.TemporaryDirectory(dir=out) as tmp:
    stage = Path(tmp)
    binaries = [build/'shinki'/library, build/'src/xsystem35.exe']
    while binaries:
        src = binaries.pop()
        dst = stage/src.name
        if dst.exists():
            continue
        shutil.copyfile(src, dst)
        with pefile.PE(str(src), fast_load=True) as pe:
            assert pe.FILE_HEADER.Machine == 0x8664
            pe.parse_data_directories(directories=[1, 13])
            for name in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
                for entry in getattr(pe, name, []):
                    dll = entry.dll.decode('ascii')
                    if (prefix/'bin'/dll).exists():
                        binaries.append(prefix/'bin'/dll)
                    elif not dll.lower().startswith(('api-ms-', 'ext-ms-')) and not (system/dll).exists():
                        raise RuntimeError(f'{src.name} requires {dll}')
    shutil.copytree(prefix/'share/licenses', stage/'licenses/msys2')
    shutil.copytree(root/'licenses', stage/'licenses/upstream')
    shutil.copyfile(root/'COPYING', stage/'licenses/COPYING')
    files = sorted(f for f in stage.rglob('*') if f.is_file())
    for f in files:
        manifest['files'].append(dict(path=f.relative_to(stage).as_posix(),
                                      sha256=hashlib.sha256(f.read_bytes()).hexdigest()))
    (out/'core.json').write_text(json.dumps(manifest, indent=2), encoding='utf8')
    with zipfile.ZipFile(out/'xsystem35-win64.zip', 'w', zipfile.ZIP_DEFLATED) as z:
        z.write(out/'core.json', 'core.json')
        for f in files:
            z.write(f, f.relative_to(stage))
    print(len(files), 'verified payload files')
