// SPDX-License-Identifier: GPL-2.0-or-later
// Worker file bootstrap for the upstream ES-module factory. No DOM or IDBFS.
// Mirrors kichikuou/web shell/moduleloader.ts and shell/loader.ts. The Manager
// owns save persistence. The adapter supplies the bundled Gothic font.
export function gameFiles({ entries, readAt, saves, write, remove, gothic }) {
  const clean = path => {
    if (typeof path !== 'string' || path.split('/').some(
      s => !s || s === '.' || s === '..' || /[\\:\0]/.test(s)
    )) throw Error('Invalid game-relative path')
    return path
  }
  let FS
  const prior = new Map(saves)
  const install = (path, bytes) => {
    FS.mkdirTree(path.slice(0, path.lastIndexOf('/')))
    FS.writeFile(path, bytes)
  }
  function installFiles(m) {
    FS = m.FS

    for (const dir of ['/game', '/fonts', '/save', '/patton']) FS.mkdirTree(dir)
    if (!gothic?.length) throw Error('Missing Gothic font')
    install('/fonts/MTLc3m.ttf', gothic)
    for (const [name, bytes] of prior) {
      if (!/^(save|patton)\//.test(clean(name))) throw Error('Invalid save path')
      install('/' + name, bytes)
    }
    for (const { path, id, size } of entries) {
      if (!Number.isSafeInteger(size) || size < 0) throw Error('Invalid game file size')
      const target = '/game/' + clean(path)
      FS.mkdirTree(target.slice(0, target.lastIndexOf('/')))
      const stream = FS.open(target, 'wx')
      try {
        const buf = new Uint8Array(Math.min(1048576, size))
        for (let offset = 0; offset < size;) {
          const n = Math.min(buf.length, size - offset)
          if (readAt(id, offset, buf.subarray(0, n)) !== n ||
              FS.write(stream, buf, 0, n) !== n) throw Error('Short game file')
          offset += n
        }
      } finally { FS.close(stream) }
      FS.chmod(target, 0o444)
    }
    FS.chdir('/game')
  }
  function preRun(m) {
    m.addRunDependency('gameFiles')
    installFiles(m)
    m.arguments.push('-savedir', '/save', '-fm')
    m.removeRunDependency('gameFiles')
  }
  function sync() {
    const remaining = new Set(prior.keys())
    function scan(dir) {
      for (const name of FS.readdir('/' + dir)) {
        if (name === '.' || name === '..') continue
        const key = dir + '/' + clean(name)
        const path = '/' + key
        const mode = FS.lstat(path).mode
        if (FS.isDir(mode)) scan(key)
        else if (FS.isFile(mode)) {
          remaining.delete(key)
          const bytes = FS.readFile(path)
          const old = prior.get(key)
          if (old?.length === bytes.length && old.every((v, i) => bytes[i] === v)) continue
          write(key, bytes)
          prior.set(key, bytes.slice())
        }
      }
    }
    scan('save')
    scan('patton')
    for (const key of remaining) { remove(key); prior.delete(key) }
  }
  return { preRun, installFiles, sync }
}

// Each new game gets its own Worker instance.
export function open(module, query, host) {
  const m = module.instance()
  if (!m || typeof query !== 'function') throw Error('Missing CoreKit instance')
  const mount = gameFiles({
    entries: host.paths.map((path, id) => ({ path, id, size: host.files[id].size })),
    readAt: host.readAt, saves: host.saves, write: host.write, remove: host.remove,
    gothic: m.FS.readFile('/bundled/MTLc3m.ttf'),
  })
  mount.installFiles(m)
  m.FS.writeFile('/fonts/mincho.ttf', m.FS.readFile('/bundled/mincho.ttf'))
  return module.openPortableSession(host, {
    userFiles: ['save/', 'patton/'], audio: true, periodic: true, flush: mount.sync,
  })
}
