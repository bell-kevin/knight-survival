// The backup connection, for players whose networks won't let their browsers connect directly:
// they play through public relays instead (web/backup.js, src/backup.h). Two players get together
// that way, a guest's shots and coins count, players on both kinds of connection share a world,
// a direct connection that breaks in the middle of a game is replaced, and one that opens after
// all takes over. For whole games on the backup, run the other tests with BACKUP set, for example:
// BACKUP=all node gameplay.mjs   or   BACKUP=B node multiplayer.mjs
// Usage: node backup.mjs [site-url] [screenshot-folder]
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {blockedNetwork, check, finish, launch, log, openPlayer, randomRoom, screenshot, sleep, state, states, together, waitFor, wayFinder} from './common.mjs'

const browser = await launch()
const canBeCut = {content: `(${blockedNetwork})(false)`}

// Walks a player to the nearest coin
async function fetchCoin(p) {
  const before = (await state(p)).score, held = new Set(), end = Date.now() + 20000
  await p.page.click('#canvas', {position: {x: 2, y: 2}})
  while (Date.now() < end) {
    const s = await state(p)
    if (s.score > before) break
    const want = new Set()
    if (s.me[0] < 0) {
      await sleep(900)
      await p.page.keyboard.press('Space')
    } else {
      const far = ([x, y]) => Math.hypot(x - s.me[0] - 12, y - s.me[1] - 12)
      const [x, y] = s.coins.sort((a, b) => far(a) - far(b))[0]
      const [wx, wy] = wayFinder(s).next(s.me, [x - 12, y - 12])
      if (wx - s.me[0] > 6) want.add('d')
      if (wx - s.me[0] < -6) want.add('a')
      if (wy - s.me[1] > 6) want.add('s')
      if (wy - s.me[1] < -6) want.add('w')
    }
    for (const key of held) if (!want.has(key)) { await p.page.keyboard.up(key); held.delete(key) }
    for (const key of want) if (!held.has(key)) { await p.page.keyboard.down(key); held.add(key) }
    await sleep(50)
  }
  for (const key of held) await p.page.keyboard.up(key)
  return (await state(p)).score - before
}

// 1. Two players who can't connect directly
const room = randomRoom('backup')
const A = await openPlayer(browser, 'A', room, {}, [canBeCut])
await waitFor('A hosts', async () => (await state(A)).role === 'host')
const t = Date.now()
const B = await openPlayer(browser, 'B', room, {character: 3}, [blockedNetwork])
check(await waitFor('together', () => together([A, B]), 30000), `players who can't connect directly get together anyway (${((Date.now() - t) / 1000).toFixed(1)} s)`)
let [a, b] = await states([A, B])
check(a.role === 'host' && b.role === 'guest' && b.backup, 'the newcomer is a guest on the backup connection')
check(b.status.endsWith('\n2 PLAYERS\nBACKUP CONNECTION') && a.status.endsWith('\n2 PLAYERS'), 'and its screen says so')
check(await waitFor('its character', async () => new Map((await state(A)).characters).get(b.myId) === 3, 5000), 'the host sees the character it picked')
const coins = await fetchCoin(B)
check(coins > 0, 'a coin counts at once on its own screen')
await sleep(1500)
;[a, b] = await states([A, B])
check(a.score === b.score && a.score >= coins, `and for the whole team (${a.score})`)
await screenshot(B.page, 'backup-guest')
log(`round trip ${b.roundTrip} ms, playing ${b.ahead} ms ahead of the last note`)

// 2. A third player, connected directly to the host
const C = await openPlayer(browser, 'C', room, {}, [canBeCut])
check(await waitFor('three together', () => together([A, B, C]), 45000), 'a player on a direct connection joins them')
check(await waitFor('C is direct', async () => !(await state(C)).backup && (await state(B)).backup, 20000), 'and doesn\'t need the backup')
await fetchCoin(C)
await fetchCoin(B)
await sleep(1500)
const scores = (await states([A, B, C])).map(s => s.score)
check(new Set(scores).size === 1, `everybody has the same score (${scores})`)

// 3. C leaves its Wi-Fi: the direct connection breaks, and the game goes on over the backup
const {epoch, score} = await state(A)
await C.page.evaluate(() => window.cut())
await sleep(500)
check(await waitFor('C is back', async () => (await together([A, B, C])) && (await state(C)).epoch === epoch, 45000), 'a player whose direct connection breaks comes back over the backup')
check((await states([A, B, C])).every(s => s.score >= score), 'in the same world, with its score')

// 4. The host leaves
const last = (await state(B)).score
await A.context.close()
check(await waitFor('B and C carry on', () => together([B, C]), 45000), 'when the host leaves, the others carry on over the backup')
check((await states([B, C])).every(s => s.epoch === epoch && s.score >= last), 'still in the same world')

// 5. Both get networks that work: the direct way takes over
await Promise.all([B, C].map(p => p.page.evaluate(() => (window.blocked = false))))
check(await waitFor('direct', async () => (await together([B, C])) && (await states([B, C])).every(s => !s.backup && s.farGuests === 0), 240000),
  'once a direct connection gets through, it takes over')
check((await states([B, C])).every(s => s.epoch === epoch), 'without leaving the world')

await browser.close()
finish()
