# Browser tests

These open the web build in real headless browsers that play together through the real public
Nostr relays and WebRTC, the same way people play on the website. They check that:

- players who open the same room end up in one world, and the oldest world wins,
- the game carries on (same world, same score) when the host leaves, hides its tab or freezes,
  and a host that comes back steps down instead of bringing back an old copy of the world,
- coins, red knights, shooting, losing health, game over and respawning all work for a guest,
  over the network,
- collecting a level's coins opens its door, and walking through it takes the whole team to the
  next level (everybody starting on the new map's floor, not on top of each other), where the
  guest sees its scouts for what they are,
- the lobby offers ten distinct portraits, players see one another's selections after a host
  change, and entering the level-one codes on the keyboard or left thumb stick takes the team to level 15,
  or halfway, to level 8,
- touch controls work (drag your knight, tap to shoot),
- on a phone held upright and sideways, the lobby fits on the screen, the game takes the whole
  screen (and follows when the phone turns), the thumb sticks walk and fire, also both at once,
  and the menu has the invite link,
- on an iPhone, where no browser can go full screen, the page asks for a swipe up while the
  browser's bars are showing, the swipe scrolls the page and not the game, and the request goes
  away (and comes back) with the bars,
- on a connection so fast that it opens before the browser shows the other player's answer, players
  still get together,
- players whose networks don't let them connect directly play over the backup connection, together
  with players who can: they get into one world, their coins count, a direct connection that breaks
  is replaced without losing the game, and one that opens after all takes over,
- when the backup doesn't get through either, both players are told they can't connect, with a tip
  what to try, and once they get through they end up in one world and the tip goes away (and a
  player that's gone is forgotten after 2.5 minutes),
- the landing page loads cleanly and private-room invite links work.

They need Node.js and an internet connection (the relays are public servers on the internet).

```sh
# 1. From the top folder: build the web version and serve it
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release && cmake --build build-web
python3 -m http.server -d build-web/site 8080 &

# 2. Run the tests
cd tests/browser
npm install
npx playwright install chromium     # or point CHROME=/path/to/chrome at a browser you have
npm test
```

Each test also runs on its own and can save screenshots:
`node multiplayer.mjs http://localhost:8080/ /tmp/screenshots`

To play a whole test on the backup connection, name the players who can't connect directly:
`BACKUP=all node gameplay.mjs`, or `BACKUP=B,C node multiplayer.mjs`.

The tests peek into the game with `Module.ccall('knight_debug_state', 'string')`, which returns
what that browser's game thinks is going on (see `debugJson` in `src/session_web.cpp`).
