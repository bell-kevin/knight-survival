// Exercise the lobby and the level-one codes through the same inputs a player uses.
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {SITE, check, finish, launch, randomRoom, screenToPage, state, waitFor} from './common.mjs'

const browser = await launch()
const code = ['Up', 'Up', 'Down', 'Down', 'Left', 'Right', 'Left', 'Right']
const halfwayCode = ['Left', 'Left', 'Right', 'Right']

// Push the left thumb stick once in each direction, lifting the thumb in between
async function pushMoveStick(context, player, directions) {
  const s = await state(player)
  const cdp = await context.newCDPSession(player.page)
  const delta = {Up: [0, -1], Down: [0, 1], Left: [-1, 0], Right: [1, 0]}
  const [x, y] = await screenToPage(player, ...s.move, s)
  for (const direction of directions) {
    const [dx, dy] = delta[direction]
    const [toX, toY] = await screenToPage(player, s.move[0] + dx * s.radius * 0.9, s.move[1] + dy * s.radius * 0.9, s)
    await cdp.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [{x, y}]})
    await cdp.send('Input.dispatchTouchEvent', {type: 'touchMove', touchPoints: [{x: toX, y: toY}]})
    await cdp.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []})
  }
}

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
    await pushMoveStick(context, player, code)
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
  await page.close()

  // The halfway code, half as long, in a room of its own
  const halfway = {page: await context.newPage()}
  await halfway.page.goto(SITE + '#room=' + randomRoom('halfway'))
  await halfway.page.waitForFunction(() => !document.getElementById('play').disabled)
  if (touch) await halfway.page.tap('#play')
  else await halfway.page.click('#play')
  check(await waitFor('playing level one', async () => {
    const s = await state(halfway)
    return s.alive === 1 && s.level === 1
  }), 'a new room starts in level one')
  if (touch) {
    await pushMoveStick(context, halfway, halfwayCode)
  } else {
    // Any other key starts the code over, so this last press doesn't complete it
    for (const direction of halfwayCode.slice(0, -1)) await halfway.page.keyboard.press('Arrow' + direction)
    await halfway.page.keyboard.press('Space')
    await halfway.page.keyboard.press('ArrowRight')
    await halfway.page.waitForTimeout(150)
    check((await state(halfway)).level === 1, 'another key in the middle starts the halfway code over')
    for (const key of 'aadd') await halfway.page.keyboard.press(key)
  }
  check(await waitFor('arrived halfway', async () => {
    const s = await state(halfway)
    return s.level === 8 && s.map === 7 && s.coinsLeft > 0 && s.enemies.length > 0
  }, 5000), (touch ? 'thumb stick' : 'keyboard') + ' halfway code takes the player to level 8')
  await context.close()
}
await browser.close()
finish()
