// Bundled after web-files.mjs. Each new game gets its own Worker instance.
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
