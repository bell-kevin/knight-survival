# Knight Survival

A small multiplayer survival shooter for **up to 8 players**, written in C++ with SDL2. Play it in
your browser with friends: no sign-up, no download, no game server.

### ▶ [Play now: bell-kevin.github.io/knight-survival](https://bell-kevin.github.io/knight-survival/)

![Three knights on the first level, The Mossy Cellar: a bullet flies at a red knight, and the open door glows on the right](screenshotsGIFS/web-multiplayer.png)

Collect the gold coins, shoot the bad knights, and stay alive. Every coin is a point for the
whole team, and every 5 coins another bad guy shows up. Collect enough coins and the level's
door opens: walk through it and the whole team goes on to the next level. Every touch from a bad
guy takes some of your health, and when it's gone you're out until you jump back in. You get all
your health back when you do, and at the start of every level. If everybody is out, the world
starts over at level 1.

There are fifteen levels. Beyond the Crown Vault, weave through the shelves of **The Scriptorium**,
cross the casting floor in **The Bell Foundry**, and reach **The Last Beacon** through either side
gate. The beacon's door takes you back to the first map with one more bad guy on each map.
They are maps made with the free [Tiled](https://www.mapeditor.org/) editor, and you can
[make your own](maps/README.md).

## The bad guys

| Bad guy | What it's like | Shots to beat it | A touch takes | Points |
| ------- | -------------- | :--------------: | :-----------: | -----: |
| Red knight | The original | 1 | 30 health | 10 |
| Green scout | Small and quick | 1 | 15 health | 15 |
| Purple champion | A little quicker than a red knight | 3 | 40 health | 30 |
| Bronze brute | Big and slow | 8 | 60 health | 60 |
| Teal lancer | Stops to aim. Sidestep the arrows, then shoot while it recovers | 4 | 35 health | 40 |
| Burgundy captain | Carries a flag and calls up to two scouts when its health reaches the mark on its bar | 8 | 35 health | 75 |
| The warlord | Huge and crowned, guarding the Warlord's Hall, the Crown Vault, and The Last Beacon | 25 | all of it | 250 |

You have 100 health. A bad guy that touches you pushes you back, and you blink for a moment
while nothing can hurt you again. The ones that take more than one shot carry a health bar, and
flash when a bullet hits them. They are all the red knight, recolored by the game, and how strong
each kind is lives in [`src/enemies.h`](src/enemies.h).

![Level 8, The Warlord's Hall, with the crowned warlord on the carpet before the door, two purple champions, a bronze brute, a green scout and a red knight, and three knights shooting at them](screenshotsGIFS/warlords-hall.png)

## How to play

Choose your character before you join a room or start solo. The browser lobby shows a portrait
and the character's background as you browse. In the native game, use the arrow keys to pick a
portrait and press Enter to play, or click a portrait and then Play.

Play as the White Knight, beekeeper Bea Bell, or firefighter Rosa Vale. The roster also includes
Tux from *SuperTux*, Konrad from *The Battle for Wesnoth*, and literary characters Dorothy Gale,
Captain Nemo, and Sherlock Holmes. Robot Maria from *Metropolis* and Count Orlok
from *Nosferatu* round out the cast. All ten use the same health, movement, and shots.

![The ten playable characters in the native character picker](screenshotsGIFS/character-picker.png)

|         | Keyboard and mouse        | Phone or tablet                  |
| ------- | ------------------------- | -------------------------------- |
| Move    | `WASD` or the arrow keys  | Left thumb stick (or drag your knight) |
| Shoot   | Left click (aims at the pointer) | Right thumb stick: push it to aim and keep firing, tap it to hit the nearest bad guy (or tap the field) |
| Respawn | Any key                   | Tap                              |

<details>
<summary>Level 1 shortcuts to The Last Beacon, or halfway there</summary>

While playing the first level, press **↑ ↑ ↓ ↓ ← → ← →**. WASD works too
(**W W S S A D A D**). On touch screens, push the left thumb stick in those directions,
releasing it or returning to the center after each push. The last input takes the whole team
straight to level 15 with its score intact. You can try again immediately after a mistake.

To start halfway instead, press the code that's half as long: **← ← → →** (**A A D D**). It
takes the team to level 8, The Warlord's Hall.

</details>

**On a phone or tablet** the game gets the whole screen, with a thumb stick on each side; hold
it sideways for the biggest view. The menu button has the invite link and the way back to the
lobby. On Android, pressing Play goes full screen. iPhones don't let web pages go full screen,
in any browser, so there the game asks you to swipe up when you hold the phone sideways: the
browser's bars slide out of the way. For a full-screen game every time, open it in Safari and add
it to your home screen (Share, then Add to Home Screen).

**Playing together:** press **Play now** to join the public lobby, or **Create private room** and
send the invite link to your friends. Up to 8 knights can play in a room. If it's full, you can
watch until a spot opens up. Nobody needs an account, and nothing is installed.

**On mobile data** two phones often can't connect to each other directly. The game then connects
them another way by itself, still free and without an account, a few seconds later than usual. The
top right corner says **BACKUP CONNECTION** while it does.

If the corner says **CAN'T CONNECT TO A PLAYER**, neither way gets through. Reload the page on both
sides, in case one of them is from before the backup connection was added, or try another network.
The game keeps trying, and puts you together as soon as it gets through.

## How it works

GitHub Pages can only host files, so there is no game server. Instead:

1. The C++ game is compiled to WebAssembly with [Emscripten](https://emscripten.org/).
2. Browsers in the same room find each other through public [Nostr](https://nostr.com/) relays
   (an open, decentralized protocol), then connect directly to each other with WebRTC.
3. One player's browser, the **host**, runs the same world simulation as the native server
   ([`src/world.cpp`](src/world.cpp)). Everyone else sends the host their position and shots,
   and the host sends the whole world back 30 times a second, using the same text protocol as
   the original TCP server.
4. When the host leaves, or its tab is hidden and the browser pauses it, another player takes
   over from the last snapshot, so the game and the score carry on. A host that comes back
   just joins in as a guest.
5. When two players' networks won't allow a direct connection, they play over the **backup**:
   the same kind of public relays pass on their messages, locked with a key made from the room's
   name. Relays are meant for short notes, so instead of 30 updates a second, each player sends
   about 3, well within what the relays allow. In between, a guest's browser runs the same rules
   on its own copy of the world, a moment ahead of the last update, so everything keeps moving,
   and its own shots and coins count at once ([`src/backup.h`](src/backup.h)). One room
   can have players on both kinds of connection, and as soon as a direct one opens, it takes over.

All the game logic, including who hosts and how worlds merge, is C++
([`src/session_web.cpp`](src/session_web.cpp)). The only JavaScript is the page itself,
[`web/net.js`](web/net.js), which just passes text messages between browsers using
[Trystero](https://github.com/dmotz/trystero), and [`web/backup.js`](web/backup.js), which does the
same through the relays.

**Privacy:** no cookies, no analytics, no accounts, nothing stored. Like in any peer-to-peer
game, the players in your room (and the relays that introduce you) can see your IP address. The
relays can't read what goes over the backup, unless they know the room's name, as everybody does for
the public lobby.

## Building it yourself

You need CMake and a C++20 compiler.

**Web version** (what the site runs), with [Emscripten](https://emscripten.org/docs/getting_started/downloads.html):

```sh
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
python3 -m http.server -d build-web/site 8080   # then open http://localhost:8080
```

**Native version** (Linux, macOS, or WSL on Windows), with SDL2 (for example `sudo apt install libsdl2-dev`):

```sh
cmake -B build
cmake --build build
./build/knight-survival              # plays solo when no server answers
```

To play on a local network, start the server on one computer and point every game at it:

```sh
./build/knight-server                # listens on TCP port 9000
./build/knight-survival 192.168.1.20 # the server's IP address
```

Run the tests with `ctest --test-dir build`. Every push to `main` is built and tested by
[GitHub Actions](.github/workflows/pages.yml), which also publishes the web version.
[`tests/browser`](tests/browser) has tests where real browsers play the web version together.

## What's where

| Path | What it is |
| ---- | ---------- |
| [`src/main.cpp`](src/main.cpp) | The game: input, movement, drawing |
| [`src/world.cpp`](src/world.cpp) | The rules: coins, bad guys, bullets, score, doors and levels |
| [`src/enemies.h`](src/enemies.h) | The kinds of bad guys: how big, fast, tough and strong each one is |
| [`src/level.cpp`](src/level.cpp) | Reads the level maps, and finds the way around their walls |
| [`maps/`](maps/) | The levels, made with Tiled ([how to make one](maps/README.md)) |
| [`src/session_web.cpp`](src/session_web.cpp) | Online play in the browser: hosting, joining, host hand-over |
| [`src/backup.cpp`](src/backup.cpp) | Playing on smoothly between the few updates of the backup connection |
| [`src/session_native.cpp`](src/session_native.cpp), [`src/net.h`](src/net.h) | Native play: TCP client, or solo |
| [`server/server.cpp`](server/server.cpp) | LAN server for the native game |
| [`client/client.cpp`](client/client.cpp) | Terminal client for poking at the server |
| [`src/font.h`](src/font.h) | The tiny pixel font for the score and labels |
| [`web/`](web/) | The web page (and what makes it a home-screen app), the scripts that carry the messages and the vendored Trystero library |
| [`assets/`](assets/) | The knight sprites (8 directions each) and the tiles the levels are made of |
| [`tests/`](tests/) | Tests for the rules, the message format and the backup connection, and browsers playing together |

## Free software

Knight Survival is free software: you can use, study, share and change it under the terms of
the [GNU General Public License, version 3 or later](LICENSE). That covers the code, the art and
the levels in this repository, except for the files in [`web/vendor`](web/vendor), which keep
their own MIT licenses.

Everything it is built with is free software too: SDL2 (zlib), Emscripten (MIT/NCSA),
Trystero and noble-secp256k1 (MIT), CMake (BSD), and the levels are drawn with Tiled (GPL). The page loads nothing from other websites:
everything comes from this repository, apart from the connections to other players, the Nostr
relays that introduce them and carry the backup, and the STUN servers that help them connect
through home routers.

## History

The game started as a desktop SDL2 game with a TCP server for playing over a LAN:

![The original desktop version with two players](screenshotsGIFS/original-two-players.gif)

## Author

Kevin Bell · kevinBell@Linux.com · [bell-kevin.github.io](https://bell-kevin.github.io/)
