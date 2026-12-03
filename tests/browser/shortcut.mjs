// Exercise the lobby and the finale code through the same inputs a player uses.
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {SITE, check, finish, launch, randomRoom, screenToPage, state, waitFor} from './common.mjs'

const browser = await launch()
const code = ['Up', 'Up', 'Down', 'Down', 'Left', 'Right', 'Left', 'Right']
for (const touch of [false, true]) {
  const context = await browser.newContext(touch
    ? {isMobile: true, hasTouch: true, viewport: {width: 844, height: 390}}
    : {viewport: {width: 1000, height: 860}})
  const page = await context.newPage()
  const player = {page}
  await page.goto(SITE + '#room=' + randomRoom('shortcut'))
  await page.waitForFunction(() => !document.getElementById('play').disabled)
  const picker = page.getByLabel('Your character')
  if (!touch) {
    const options = picker.locator('option')
    check(await options.count() === 10, 'the lobby offers ten characters')
    const portraits = new Set()
    for (const value of await options.evaluateAll(list => list.map(option => option.value))) {
      await picker.selectOption(value)
      portraits.add(await page.locator('#portrait').evaluate(canvas => canvas.toDataURL()))
    }
    check(portraits.size === 10, 'each choice has its own portrait')
  }
  const choice = touch ? '7' : '5'
  await picker.selectOption(choice)
  if (touch) await page.tap('#play')
  else await page.click('#play')
  check(await waitFor('selected character in the world', async () => {
    const s = await state(player)
    return s.alive === 1 && s.level === 1 && s.characters.some(([id, look]) => id === s.myId && look === Number(choice))
  }), 'the character selected in the lobby spawns in level one')

  if (touch) {
    const s = await state(player)
    const cdp = await context.newCDPSession(page)
    const delta = {Up: [0, -1], Down: [0, 1], Left: [-1, 0], Right: [1, 0]}
    const [x, y] = await screenToPage(player, ...s.move, s)
    for (const direction of code) {
      const [dx, dy] = delta[direction]
      const [toX, toY] = await screenToPage(player, s.move[0] + dx * s.radius * 0.9, s.move[1] + dy * s.radius * 0.9, s)
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [{x, y}]})
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchMove', touchPoints: [{x: toX, y: toY}]})
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []})
    }
  } else {
    // Holding Up generates repeat events. It must count as a single press.
    await page.keyboard.down('ArrowUp')
    await page.keyboard.down('ArrowUp')
    await page.keyboard.up('ArrowUp')
    for (const direction of code.slice(2)) await page.keyboard.press('Arrow' + direction)
    await page.waitForTimeout(150)
    check((await state(player)).level === 1, 'a held direction cannot complete the code')
    for (const direction of [...code.slice(0, -1), 'Left']) await page.keyboard.press('Arrow' + direction)
    await page.waitForTimeout(150)
    check((await state(player)).level === 1, 'a wrong final direction leaves the team in level one')
    for (const key of 'wwssadad') await page.keyboard.press(key)
  }
  check(await waitFor('arrived at the last map', async () => {
    const s = await state(player)
    return s.level === 15 && s.map === 14 && s.coinsLeft > 0 && s.enemies.length > 0
  }, 5000), (touch ? 'thumb stick' : 'keyboard') + ' code takes the player to the playable finale')
  await context.close()
}
await browser.close()
finish()
