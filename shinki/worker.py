"""Stage upstream sources and assemble Manager Web inputs, without editing dependencies."""
from pathlib import Path
import argparse
import os
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('kit', type=Path)
parser.add_argument('work', type=Path)
parser.add_argument('--manager',type=Path,help='ShinkiEMU checkout matching the Manager release')
parser.add_argument('--stage-only', action='store_true')
args = parser.parse_args()
kit = args.kit.resolve()
work = args.work.resolve()
if args.manager and not work.is_relative_to(root/'.local'):
    raise SystemExit('Manager packaging needs a repository-local .local work directory')
source = work/'source'
build = work/'build-static'
package = work/'package'
browser = kit/'Source/SDK/shinki-emu-browser'
if not (browser/'portable.js').is_file():
    raise SystemExit('Missing CoreKit portable Worker SDK')
if work == root or root in work.parents and work.relative_to(root).parts[0] != '.local':
    raise SystemExit('Use .local or a separate build directory')
for filename in subprocess.check_output(['git','ls-files','-z'],cwd=root).decode().split('\0'):
    if not filename or filename.startswith(('android/', '.github/')):
        continue
    dst = source/filename
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(root/filename, dst)

# Keep the original browser compiler, but select the existing native media
# and modal implementations so there are no DOM or Web Audio imports.
for folder in ['src','modules']:
    for path in (source/folder).rglob('*'):
        if path.suffix not in ('.c','.h'):
            continue
        data = path.read_bytes()
        data = data.replace(b'__EMSCRIPTEN__', b'XS35_DOM_SHELL')
        if path.name == 'xsystem35.c':
            data=data.replace(b'int main(int argc, char **argv)', b'int xs35_main(int argc, char **argv)')
        if path.name in ('system.c','bgm.sdlmixer.c'):
            data=b'extern void xs35_wait(unsigned);\n'+data.replace(b'SDL_Delay(',b'xs35_wait(')
        if path.name == 'system.c':
            data=b'extern void xs35_finish(int);\n'+data.replace(b'exit(code);',b'xs35_finish(code);').replace(b'exit(1);',b'xs35_finish(1);')
        if data != path.read_bytes():
            path.write_bytes(data)
top = source/'CMakeLists.txt'
s = top.read_text()
s = s.replace('project(xsystem35 LANGUAGES C)','project(xsystem35 LANGUAGES C CXX)')
s = s.replace('set(DEFAULT_FONT_PATH /fonts/)','set(DEFAULT_FONT_PATH /fonts/)\n  set(ENABLE_MIDI_SDLMIXER 1)')
top.write_text(s)
src = source/'src/CMakeLists.txt'
s=src.read_text()
i=s.index('if (EMSCRIPTEN)\n  target_link_libraries(xsystem35 PRIVATE idbfs.js)')
j=s.index('elseif (ANDROID)',i)
s=s[:i].replace('if (EMSCRIPTEN)','if (XS35_DOM_SHELL)')+'if (EMSCRIPTEN)\n  include(../shinki/worker.cmake)\n'+s[j:]
src.write_text(s)
# Use the Emscripten filesystem and never install native signal handlers.
s=top.read_text().replace('set(DEFAULT_FONT_PATH /fonts/)', 'set(HAVE_SIGACTION 0)\n  set(DEFAULT_FONT_PATH /fonts/)')
top.write_text(s)
if args.stage_only:
    raise SystemExit()
env = os.environ.copy()
jobs=env.get('CMAKE_BUILD_PARALLEL_LEVEL', '2')
env['EMCC_CORES']=env['BINARYEN_CORES']=jobs
env['EMCC_USE_NINJA']='1'
if not env.get('EM_CACHE') or not Path(env['EM_CACHE']).resolve().is_relative_to(work.parent):
    raise SystemExit('Use an isolated fresh EM_CACHE for the SDL dummy driver')
def run(cmd):
    subprocess.run(cmd,env=env,check=True)
if not (Path(env['EM_CACHE'])/'ports/sdl2/SDL-release-2.32.10/src/video/SDL_video.c').is_file():
    run(['embuilder','build','sdl2'])
webp = work.parent/'libwebp-1.5.0'
preseed = ['-DFETCHCONTENT_SOURCE_DIR_LIBWEBP='+str(webp)] if webp.is_dir() else []
if not preseed:
    webp = build/'_deps/libwebp-src'
run(['emcmake','cmake','-G','Ninja','-S',str(source),'-B',str(build),
     '-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY','-DCMAKE_BUILD_TYPE=MinSizeRel','-DXSYSTEM35_SDL_VERSION=2',
     '-DCOREKIT='+kit.as_posix(), *preseed])
run(['cmake','--build',str(build),'--target','xsystem35','--parallel',jobs])
package.mkdir(exist_ok=True)
shutil.copyfile(build/'src/xsystem35.wasm',package/'core_bg.wasm')
(package/'core.js').write_bytes(b'\n'.join(p.read_bytes() for p in
    [build/'src/xsystem35.js',browser/'bindings.js',browser/'portable.js']))
shutil.copyfile(root/'shinki/adapter.js',package/'adapter.js')
shutil.copyfile(root/'shinki/web.json',package/'web.json')

if args.manager:
    import runpy, json, zipfile, hashlib
    descriptor = package/'web.json'
    spec = json.loads(descriptor.read_bytes())
    ports = Path(env['EM_CACHE']).resolve()/'ports'
    notices = {
        'SDL2': ports/'sdl2/SDL-release-2.32.10/LICENSE.txt',
        'SDL2_mixer': ports/'sdl2_mixer/SDL_mixer-release-2.8.0/LICENSE.txt',
        'FreeType': ports/'freetype/freetype-VER-2-13-3/LICENSE.TXT',
        'FreeType-GPL': ports/'freetype/freetype-VER-2-13-3/docs/GPLv2.TXT',
        'mpg123': ports/'mpg123/mpg123-1.26.2/COPYING',
        'ogg': ports/'ogg/libogg-1.3.5/COPYING',
        'vorbis': ports/'vorbis/libvorbis-1.3.7/COPYING',
        'zlib': ports/'zlib/zlib-1.3.2/LICENSE',
        'WebP': webp/'COPYING',
        'WebP-patents': webp/'PATENTS',
    }
    for name, notice in notices.items():
        dest = package/(name+'.txt')
        shutil.copyfile(notice, dest)
        if dest.relative_to(root).as_posix() not in spec['licenses']:
            raise ValueError('Use the reviewed .local/corekit-web staging directory')
    web=runpy.run_path(str(args.manager/'Platforms/Web/web.py'))
    out=work/'dist'
    out.mkdir(exist_ok=True)
    entry=web['package_core'](root,package/'web.json',package,out,'https://localhost')
    archive=out/'v2'/(entry['plugin_id']+'-web.zip')
    with zipfile.ZipFile(archive) as z:
        manifest=z.read('core.json')
        for item in json.loads(manifest)['files']:
            if hashlib.sha256(z.read(item['path'])).hexdigest()!=item['sha256']:
                raise ValueError(item['path'])
        (out/'core.json').write_bytes(manifest)
    (out/'candidate.json').write_text(json.dumps(entry,indent=2))
