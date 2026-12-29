// backup.js - The backup connection, for players whose networks won't let their browsers connect
// directly (common on mobile data).
//
// Short notes go through public Nostr relays, which anyone may use without an account and which
// many different people run. The same kind of relays introduce the players to each other in the
// first place. Every note is locked (AES-GCM) with a key made from the room's name, and is of a
// kind that relays pass on but don't keep. Relays want every note signed, so each page makes up a
// key for that, which says nothing about who it is.
// https://github.com/nostr-protocol/nips/blob/master/01.md
//
// Notes can get lost, come twice or come late: src/backup.h copes with that, and keeps them down
// to about three a second. To go easy on the relays, each of those goes to just one of them,
// taking turns between the two that answer quickest. Only a knock, which has to find somebody we
// know nothing about yet, goes to all of them.
//
// This runs in a worker (net.js starts it), so that locking and signing never hold up a frame of
// the game. Where that's not possible, net.js runs it on the page itself.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {schnorr} from './vendor/trystero.js'

const KIND = 24446 // between 20000 and 30000: passed on, not kept
const ROUNDS = 150000 // makes guessing the names of private rooms slow
const DEAF_MS = 4000 // a relay that owes us an answer for this long gets a new connection
const PROBE_MS = 25000 // ask a quiet relay something this often, to find out if it's still there
const PROBE_BUSY_MS = 5000 // ...and this often while we're playing over the backup
const LONGEST = 60000 // characters in a locked note

const utf8 = text => new TextEncoder().encode(text)
const hex = bytes => Array.from(bytes, b => b.toString(16).padStart(2, '0')).join('')
const sha256 = async text => hex(new Uint8Array(await crypto.subtle.digest('SHA-256', utf8(text))))

async function keysFor(room, app) {
  const secret = await crypto.subtle.importKey('raw', utf8(room), 'PBKDF2', false, ['deriveBits'])
  const how = {name: 'PBKDF2', hash: 'SHA-256', salt: utf8(app + '/backup'), iterations: ROUNDS}
  const bits = new Uint8Array(await crypto.subtle.deriveBits(how, secret, 384))
  const key = await crypto.subtle.importKey('raw', bits.slice(0, 32), 'AES-GCM', false, ['encrypt', 'decrypt'])
  return {key, topic: hex(bits.slice(32))}
}

async function lock(key, value) {
  const iv = crypto.getRandomValues(new Uint8Array(12))
  const locked = new Uint8Array(await crypto.subtle.encrypt({name: 'AES-GCM', iv}, key, utf8(JSON.stringify(value))))
  let text = ''
  for (const b of iv) text += String.fromCharCode(b)
  for (const b of locked) text += String.fromCharCode(b)
  return btoa(text)
}

// Opens a locked note, or returns null when it isn't one of this room's
async function unlock(key, text) {
  try {
    if (typeof text !== 'string' || text.length > LONGEST) return null
    const bytes = Uint8Array.from(atob(text), c => c.charCodeAt(0))
    const plain = await crypto.subtle.decrypt({name: 'AES-GCM', iv: bytes.slice(0, 12)}, key, bytes.slice(12))
    return JSON.parse(new TextDecoder().decode(plain))
  } catch {
    return null
  }
}

// Joins the room `room` as `me`. on.note(from, text) gets every note that's for us, and on.up()
// tells when there's a new relay to be heard on.
export function openBackup({room, app, me, relays}, on) {
  // One for each relay: its socket, when it last said something, since when it owes us an answer
  // (0: it doesn't), how long its answers take, and until when we leave it alone.
  const lines = relays.map((url, number) => ({
    url, number, socket: null, synced: false, heardAt: 0, askedAt: 0, ms: 150, restUntil: 0, retryAt: 0, fails: 0, sent: new Map(),
  }))
  const seen = new Set() // ids of notes that have arrived
  const reach = new Map() // player -> which relays they can hear (one bit each)
  const topics = new Map() // player -> the name notes for them are left under
  let ready = null, turn = 0, busyAt = 0, stopped = false

  const isUp = line => line.socket?.readyState === 1 && line.synced
  const mask = () => lines.reduce((bits, line) => bits | (isUp(line) ? 1 << line.number : 0), 0)
  const topicOf = async player => {
    if (!topics.has(player)) topics.set(player, (await sha256(`${ready.topic}/${player}`)).slice(0, 32))
    return topics.get(player)
  }

  const say = (line, message) => {
    line.socket.send(JSON.stringify(message))
    line.askedAt ||= Date.now()
  }

  const read = async (line, data) => {
    const now = Date.now()
    line.heardAt = now
    line.askedAt = 0
    let parts
    try {
      parts = JSON.parse(data)
    } catch {
      return
    }
    if (!Array.isArray(parts)) return
    if (parts[0] === 'EOSE' && parts[1] === 'room' && !line.synced) {
      if (!line.known || !mask()) on.up() // not every time one of several reconnects
      line.synced = line.known = true
      line.fails = 0
    } else if (parts[0] === 'OK') {
      const sentAt = line.sent.get(parts[1])
      line.sent.delete(parts[1])
      if (parts[2]) {
        if (sentAt) line.ms += (now - sentAt - line.ms) * 0.2
      } else if (!String(parts[3]).startsWith('duplicate')) {
        line.restUntil = now + 60000 // it turned a note down (too many?): leave it alone for a while
      }
    } else if (parts[0] === 'CLOSED' && parts[1] === 'room') {
      line.synced = false
      line.retryAt = now + 60000
      line.socket.close()
    } else if (parts[0] === 'EVENT') {
      const event = parts[2]
      if (typeof event?.id !== 'string' || seen.has(event.id)) return // the same note can come from every relay
      seen.add(event.id)
      if (seen.size > 2000) for (const id of [...seen].slice(0, 1000)) seen.delete(id)
      const note = await unlock(ready.key, event.content)
      if (stopped || !Array.isArray(note) || typeof note[0] !== 'string' || typeof note[2] !== 'string') return
      const [from, bits, text] = note
      if (from === me || !/^[\w-]{4,64}$/.test(from)) return
      if (reach.size > 200) reach.clear()
      reach.set(from, bits)
      on.note(from, text)
    }
  }

  const connect = line => {
    line.socket?.close()
    line.synced = false
    const now = Date.now()
    Object.assign(line, {heardAt: now, askedAt: 0, retryAt: now + Math.min(600 * 2 ** line.fails, 60000)})
    line.fails++
    line.sent.clear()
    let socket
    try {
      socket = line.socket = new WebSocket(line.url)
    } catch {
      return
    }
    socket.onopen = async () => {
      const names = [ready.topic, await topicOf(me)]
      if (line.socket !== socket || socket.readyState !== 1) return
      // Phones' clocks can be a little apart, so look back further than needed.
      say(line, ['REQ', 'room', {kinds: [KIND], '#x': names, since: Math.floor(Date.now() / 1000) - 600, limit: 10}])
    }
    socket.onmessage = e => line.socket === socket && void read(line, e.data)
  }

  // Which relays get this note: the two quickest that everybody it's for can hear, by turns.
  // Somebody who can't hear either of them gets one of their own.
  const pick = to => {
    const now = Date.now()
    const up = lines.filter(line => isUp(line))
    if (to.length === 0) return up
    const good = up.filter(line => line.restUntil < now).sort((a, b) => a.ms - b.ms)
    const hears = (player, line) => !reach.has(player) || reach.get(player) & (1 << line.number)
    const best = (good.length ? good : up).filter(line => to.every(player => hears(player, line)))
    if (best.length) return [best[turn++ % Math.min(2, best.length)]]
    const picks = new Set()
    for (const player of to) picks.add((good.length ? good : up).find(line => hears(player, line)) ?? up[0])
    return [...picks].filter(Boolean)
  }

  // Leaves a note for these players, or for everybody in the room ([])
  const post = async (to, text) => {
    if (!ready || stopped) return
    if (to.length) busyAt = Date.now()
    const {key, secretKey, pubkey} = ready
    const content = await lock(key, [me, mask(), text])
    const tags = (to.length ? await Promise.all(to.map(topicOf)) : [ready.topic]).map(topic => ['x', topic])
    const created_at = Math.floor(Date.now() / 1000)
    const id = await sha256(JSON.stringify([0, pubkey, created_at, KIND, tags, content]))
    const sig = hex(await schnorr.signAsync(Uint8Array.from(id.match(/../g), h => parseInt(h, 16)), secretKey))
    if (stopped) return
    for (const line of pick(to)) {
      say(line, ['EVENT', {id, pubkey, created_at, kind: KIND, tags, content, sig}])
      line.sent.set(id, Date.now())
      if (line.sent.size > 100) line.sent.clear()
    }
  }

  const tick = setInterval(() => {
    if (!ready) return
    const now = Date.now()
    for (const line of lines) {
      const state = line.socket?.readyState ?? 3
      const deaf = line.askedAt > 0 && now - line.askedAt > DEAF_MS
      if (state > 1 || (state === 1 && deaf) || (state === 0 && now - line.retryAt > DEAF_MS)) {
        if (now >= line.retryAt) connect(line)
        else if (state === 1) line.synced = false // no more notes this way
      } else if (state === 1 && !line.askedAt && now - line.heardAt > (now - busyAt < 10000 ? PROBE_BUSY_MS : PROBE_MS)) {
        // Asks for a note that doesn't exist. A relay that's there answers that it has none.
        say(line, ['REQ', 'probe', {ids: ['0'.repeat(64)], limit: 1}])
      }
    }
  }, 500)

  const begin = async () => {
    const {secretKey, publicKey} = schnorr.keygen()
    ready = {...(await keysFor(room, app)), secretKey, pubkey: hex(publicKey)}
    if (!stopped) for (const line of lines) connect(line)
  }
  begin().catch(() => {}) // an old browser without what this needs: direct connections are all there is

  return {
    post: (to, text) => void post(to, text).catch(() => {}),
    // The page is back after being away, or on another network: the old connections may be dead
    wake: () => ready && lines.forEach(connect),
    stop: () => {
      stopped = true
      clearInterval(tick)
      for (const line of lines) line.socket?.close()
    },
  }
}

// In a worker: the page starts us with a first message, and then sends its notes.
if (typeof WorkerGlobalScope !== 'undefined' && self instanceof WorkerGlobalScope) {
  let backup = null
  self.onmessage = ({data}) => {
    if (data.start) {
      backup = openBackup(data.start, {
        note: (from, text) => self.postMessage({from, text}),
        up: () => self.postMessage({up: true}),
      })
    } else if (data.wake) backup?.wake()
    else backup?.post(data.to, data.text)
  }
  self.postMessage({loaded: true})
}
