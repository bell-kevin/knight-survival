// net.js - Carries the game's text messages between browsers.
//
// This file only moves strings around. The game itself, including who hosts the world and what
// the messages mean, is C++: see src/session_web.cpp, which calls the functions at the bottom.
//
// Players in the same room find each other through public Nostr relays (an open, decentralized
// protocol: no accounts, no sign-up) and then talk directly, browser to browser, over WebRTC
// data channels. Trystero (MIT licensed, vendored in ./vendor) does the WebRTC and relay work.
//
// Two players whose networks won't let them connect directly play over the backup instead: short,
// locked notes that public relays pass on. See ./backup.js for how, and src/backup.h for how a few
// notes a second are enough. The C++ side decides who needs it.
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
import {joinRoom} from './vendor/trystero.js'

// Every room name is namespaced by this, so other apps using the same relays never mix with us.
// The number changes with the game's messages so everyone in a room understands the same enemies
// and plays the same maps. Version 5 adds selectable characters and the extended campaign.
const APP_ID = 'github.com/bell-kevin/knight-survival/5'

// Public Nostr relays that introduce players to each other (everyone must use the same ones).
// Picked from Trystero's own default list, keeping well-established relays that were answering
// when this was written. If players stop finding each other, check these still work.
const RELAYS = [
  'wss://relay.primal.net',
  'wss://relay.snort.social',
  'wss://relay.nostr.net',
  'wss://bucket.coracle.social',
  'wss://relay.ditto.pub',
  'wss://nostr.overmind.lol',
]

// STUN servers tell each browser its public address so that peers behind home routers can
// reach each other. Community and free-software projects first, big providers as fallbacks.
const ICE_SERVERS = [
  {urls: 'stun:stun.nextcloud.com:443'},
  {urls: 'stun:stun.freeswitch.org:3478'},
  {urls: 'stun:stun.l.google.com:19302'},
  {urls: 'stun:stun.cloudflare.com:3478'},
]

// The relays that carry the backup's notes (everyone must use the same ones, in this order). They
// answered within 0.2 seconds and took a steady stream of notes when this was written, in December
// 2026. The game stays far below the limit that nos.lol publishes, 100 notes in 10 seconds.
const BACKUP_RELAYS = ['wss://relay.ditto.pub', 'wss://relay.snort.social', 'wss://relay.primal.net', 'wss://nos.lol']

const MAX_QUEUE = 5000 // events waiting for the game (it pauses in hidden tabs)
const MAX_MESSAGE = 32768 // longest message we accept from a peer, in characters

const queue = []
let room = null
let channel = null
let selfPeerId = ''
let backup = null

// Past MAX_QUEUE, the oldest message is dropped (the game only needs the latest world anyway),
// but never any other event.
const push = event => {
  if (queue.length >= MAX_QUEUE) {
    const oldest = queue.findIndex(e => e[0] === 'M' || e[0] === 'N')
    if (oldest < 0) return
    queue.splice(oldest, 1)
  }
  queue.push(event)
}

function connect(roomName) {
  try {
    room = joinRoom(
      {appId: APP_ID, identity: 'none', relayConfig: {urls: RELAYS}, rtcConfig: {iceServers: ICE_SERVERS}},
      roomName,
    )
  } catch (err) {
    console.warn('[net] could not join room:', err)
    room = null
    startBackup(roomName, crypto.randomUUID().replaceAll('-', '').slice(0, 20))
    return
  }
  channel = room.makeAction('msg')
  channel.onMessage((data, {peerId}) => {
    if (typeof data === 'string' && data.length <= MAX_MESSAGE)
      push(`M ${peerId} ${data.replace(/[\r\n]/g, ' ')}`)
  })
  room.onPeerJoin(({peerId}) => push(`J ${peerId}`))
  room.onPeerLeave(({peerId}) => push(`L ${peerId}`))
  room.onError(err => {
    console.warn('[net]', err.code, err.message)
    // The relays found us a peer, but our networks won't let us connect (Trystero tries again)
    if (err.code === 'peer-connect-failed' && err.peerId) push(`F ${err.peerId}`)
  })
  room.getSelf().then(self => startBackup(roomName, self.peerId), () => {})
}

// Runs backup.js in a worker, or on this page where a worker can't start.
function startBackup(roomName, me) {
  selfPeerId = me
  const start = {room: roomName, app: APP_ID, me, relays: BACKUP_RELAYS}
  const on = {
    note: (from, text) => text.length <= MAX_MESSAGE && push(`N ${from} ${text.replace(/[\r\n]/g, ' ')}`),
    up: () => push('U relay'),
  }
  const onThisPage = () => {
    if (backup) return
    backup = {post: () => {}, wake: () => {}}
    import('./backup.js').then(
      ({openBackup}) => (backup = openBackup(start, on)),
      err => console.warn('[net] no backup connection:', err),
    )
  }
  let worker
  try {
    worker = new Worker(new URL('./backup.js', import.meta.url), {type: 'module'})
  } catch {
    return onThisPage()
  }
  worker.onerror = onThisPage // too old for workers like this (does nothing once it has loaded)
  worker.onmessage = ({data}) => {
    if (data.loaded) {
      worker.postMessage({start})
      backup = {post: (to, text) => worker.postMessage({to, text}), wake: () => worker.postMessage({wake: true})}
    } else if (data.up) on.up()
    else on.note(data.from, data.text)
  }
}

// Phones drop connections without a word when they sleep or change networks. The relays are the
// quickest way back to the others, so connect to them again right away.
let hiddenAt = 0
document.addEventListener('visibilitychange', () => {
  if (document.visibilityState !== 'visible') hiddenAt ||= Date.now()
  else {
    if (hiddenAt && Date.now() - hiddenAt > 3000) backup?.wake()
    hiddenAt = 0
  }
})
window.addEventListener('pageshow', e => e.persisted && backup?.wake())
window.addEventListener('online', () => backup?.wake())
let network = navigator.connection?.type // Wi-Fi, mobile data... (only Android tells)
navigator.connection?.addEventListener?.('change', () => {
  if (navigator.connection.type === network) return
  network = navigator.connection.type
  backup?.wake()
})

// Note: when the tab is hidden the browser pauses the game but we stay connected. The others
// notice the silence and carry on without us; the C++ side sorts out who hosts when we're back.

// The interface the C++ code uses (see the EM_JS functions in src/session_web.cpp).
// Events handed to the game by poll():
//   "J <peer>"            a peer connected
//   "L <peer>"            a peer disconnected
//   "M <peer> <message>"  a peer sent us a message
//   "F <peer>"            found a peer, but couldn't connect to it (reported again on each retry)
//   "N <peer> <note>"     a note from a player, over the backup
//   "U relay"             one more of the backup's relays is listening
window.KnightNet = {
  join(name) {
    if (!room) connect(name)
  },
  poll() {
    return queue.shift()
  },
  send(peer, message) {
    channel?.send(message, {target: peer || null}).catch(() => {})
  },
  // Leaves a note over the backup for these players (ids with commas between them), or for
  // everybody in the room ("")
  post(peers, note) {
    backup?.post(peers ? peers.split(',') : [], note)
  },
  selfId() {
    return selfPeerId
  },
  peerCount() {
    return room ? Object.keys(room.getPeers()).length : 0
  },
}
window.dispatchEvent(new Event('knightnet-ready'))
