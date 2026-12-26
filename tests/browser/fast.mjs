// A connection so fast that the data channel opens before the browser shows the answer to an
// offer (two players on one computer or a fast wired network see this now and then, by a
// millisecond or two). Here the browser is always half a second late: the players must wait for
// it and get together, not give up on each other.
// Usage: node fast.mjs [site-url]
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {check, finish, launch, openPlayer, randomRoom, state, together, waitFor} from './common.mjs'

function lateAnswers() {
  const {prototype} = RTCPeerConnection
  const {get} = Object.getOwnPropertyDescriptor(prototype, 'remoteDescription')
  const setRemote = prototype.setRemoteDescription
  const late = new WeakSet()
  window.lateAnswers = 0
  Object.defineProperty(prototype, 'remoteDescription', {
    configurable: true,
    get() { return late.has(this) ? null : get.call(this) },
  })
  prototype.setRemoteDescription = async function (description) {
    if (description?.type !== 'answer') return setRemote.call(this, description)
    window.lateAnswers++
    late.add(this)
    await setRemote.call(this, description)
    await new Promise(resolve => setTimeout(resolve, 500))
    late.delete(this)
  }
}

const browser = await launch()
const room = randomRoom('fast')
const players = [await openPlayer(browser, 'A', room, {}, [lateAnswers])]
await waitFor('A hosts', async () => (await state(players[0])).role === 'host')
for (const name of ['B', 'C']) {
  players.push(await openPlayer(browser, name, room, {}, [lateAnswers]))
  check(await waitFor(`${players.length} players share one world`, () => together(players), 30000), `${name} gets in`)
}
const answers = await Promise.all(players.map(p => p.page.evaluate(() => window.lateAnswers)))
check(answers.reduce((a, b) => a + b) >= 3, `every connection had a late answer (${answers.join(' + ')})`)
await browser.close()
finish()
