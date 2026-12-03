// Three browsers join one room, then we check who hosts, host hand-over when the host leaves,
// hidden tabs (the browser pauses the game) and frozen tabs (no JavaScript runs at all).
// Usage: node multiplayer.mjs [site-url] [screenshot-folder]
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {check, finish, launch, log, openPlayer, randomRoom, screenshot, sleep, state, states, together, waitFor} from './common.mjs'

const browser = await launch()
const room = randomRoom('test')

const A = await openPlayer(browser, 'A', room)
await sleep(1500)
const first = await state(A)
check(first.role === 'host' && first.players === 1, 'A starts out hosting its own world')

const B = await openPlayer(browser, 'B', room, {character: 3})
check(await waitFor('A and B share one world', () => together([A, B])), 'A and B end up in one world')
const C = await openPlayer(browser, 'C', room, {character: 9})
check(await waitFor('A, B and C share one world', () => together([A, B, C])), 'three players end up in one world')
let all = await states([A, B, C])
const epoch = all[0].epoch
check(all[0].role === 'host', 'the oldest world (A) won')
const bId = all[1].myId, cId = all[2].myId
const hasPicks = s => {
  const choices = new Map(s.characters)
  return choices.get(bId) === 3 && choices.get(cId) === 9
}
check(await waitFor('everyone sees B and C in character', async () => (await states([A, B, C])).every(hasPicks), 5000),
  'guests can join as different characters')

// B walks diagonally toward the middle of the level for a second; everybody should see it
await B.page.click('#canvas', {position: {x: 5, y: 5}})
const before = (await state(B)).me
const keys = [before[0] < 380 ? 'd' : 'a', before[1] < 280 ? 's' : 'w']
for (const key of keys) await B.page.keyboard.down(key)
await sleep(1000)
for (const key of keys) await B.page.keyboard.up(key)
const after = (await state(B)).me
const went = (from, to, key) => (key === 'd' || key === 's' ? to > from : to < from)
check(went(before[0], after[0], keys[0]) && went(before[1], after[1], keys[1]), `B moved (${before} -> ${after})`)
await sleep(500)
await screenshot(A.page, 'multiplayer-host-view')
await screenshot(B.page, 'multiplayer-guest-view')

// The host closes its tab: someone else takes over the same world
log('closing host A')
await A.context.close()
check(await waitFor('B and C carry on without A', () => together([B, C]), 30000), 'host hand-over after the host left')
all = await states([B, C])
check(all.every(x => x.epoch === epoch), 'the world survived the hand-over')
check(all.every(hasPicks), 'the new host kept both character choices')

// A hidden tab: the browser stops the game loop (but keeps the connection), like pauseMainLoop()
const newHost = all[0].role === 'host' ? B : C
const other = newHost === B ? C : B
log(`hiding the host ${newHost.name}`)
await newHost.page.evaluate(() => Module.pauseMainLoop())
check(await waitFor(`${other.name} takes over`, async () => (await state(other)).role === 'host', 15000),
  'the other player takes over while the host tab is hidden')
const generation = (await state(other)).gen
await newHost.page.evaluate(() => Module.resumeMainLoop())
check(await waitFor('back together', () => together([B, C]), 15000), 'the returning host joins the game that moved on')
all = await states([B, C])
check(all.every(x => x.epoch === epoch && x.gen === generation), 'same world, still run by the newer host')
check((await state(newHost)).role === 'guest', 'the returning host stepped down')

// A hidden guest: its knight leaves the field (no frozen decoys) and comes back with the tab
const guest = (await state(B)).role === 'guest' ? B : C
const host = guest === B ? C : B
log(`hiding guest ${guest.name}`)
await guest.page.evaluate(() => Module.pauseMainLoop())
check(await waitFor('the hidden guest leaves the field', async () => (await state(host)).alive === 1, 10000),
  'a hidden guest is taken out of the world')
await guest.page.evaluate(() => Module.resumeMainLoop())
check(await waitFor('the guest is back', async () => (await state(host)).alive === 2, 10000), 'and comes back with the tab')

// A frozen tab (a phone in a pocket): pausing the debugger stops all JavaScript on the page
log(`freezing the host ${host.name}`)
const cdp = await host.context.newCDPSession(host.page)
await cdp.send('Debugger.enable')
await cdp.send('Debugger.pause')
check(await waitFor('the frozen host is replaced', async () => (await state(guest)).role === 'host', 15000),
  'a frozen host is replaced')
await cdp.send('Debugger.resume')
check(await waitFor('together after unfreezing', () => together([B, C]), 30000), 'the unfrozen player rejoins')
check((await states([B, C])).every(x => x.epoch === epoch), 'still the same world at the end')

// The code goes through the active guest's keyboard; the host advances the shared campaign.
const codePlayer = (await state(B)).role === 'guest' ? B : C
await codePlayer.page.focus('#canvas')
if ((await state(codePlayer)).me[0] < 0) {
  await sleep(1000)
  await codePlayer.page.keyboard.press('Space')
  await waitFor('code player has respawned', async () => (await state(codePlayer)).me[0] >= 0, 3000)
}
for (const key of ['ArrowUp', 'ArrowUp', 'ArrowDown', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'ArrowLeft', 'ArrowRight'])
  await codePlayer.page.keyboard.press(key)
check(await waitFor('host and guest reach the finale', async () => (await states([B, C])).every(s => s.level === 15 && s.map === 14), 5000),
  'a guest entering the level-one code advances both players to level 15')

await browser.close()
finish()
