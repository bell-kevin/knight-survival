// session_web.cpp - Online play in the browser, peer to peer.
//
// GitHub Pages can only serve files, so it can't run server/server.cpp. Instead the players'
// browsers connect straight to each other (WebRTC, see web/net.js) and one of them, the host,
// runs the same World that the server runs. Everybody else does exactly what the native client
// does with the native server: send the host their position and bullets, and draw the whole
// world the host sends back (30 times a second).
//
// Who hosts?
//   * Everyone starts out hosting a brand-new world, so you can play the moment you arrive.
//   * When two hosts meet, the older world wins and the other host joins it as a guest. That's
//     how newcomers end up in the game that's already going.
//   * When the host goes quiet (it left, or its tab is hidden and the browser paused it), the
//     remaining player with the lowest id takes over, continuing the world from the last
//     snapshot, so the score survives. Each hand-over bumps the world's "generation".
//   * Within the same world the newest generation wins, so a host that comes back from a hidden
//     tab sees that the game moved on without it and simply joins as a guest.
//
// Can't get through? Often two networks won't let the browsers connect to each other (mobile
// data, some guest Wi-Fi). Those two play over the backup: a few notes a second that public relays
// pass on (web/backup.js), with both sides filling in what happens in between (backup.h).
//   * Everybody who hosts knocks now and then: a note to the whole room, saying which world it runs.
//   * Whoever hears a knock from a player it isn't connected to gives the direct way a few seconds.
//     Then the better host starts sending the other one its world, and the rules above do the rest.
//   * The direct way keeps being tried, and as soon as anything comes through it, it takes over.
// So a room can have guests of both kinds at once. If even the backup doesn't get through (or the
// other player has a page from before there was one), we say so instead of "waiting for players".
//
// Messages are text, like the original protocol:
//   guest -> host:  "x y character", "B x y vx vy" (I fired), "H <epoch> <id>" (hello),
//                   "F <epoch>" (I entered the finale code), "M <epoch>" (the halfway code)
//   host -> guest:  "ID n" (your player id), "FULL" (no room for you), "W ..." (the world)
// Notes over the backup:
//   guest -> host:  "G ...", host -> guests: "N ..." (see backup.h)
//   knocks:         "K <why> <epoch> <generation> <host id> <guests>", where <why> is H: I'm hosting
//                   this world, or S: send me yours
//
// Copyright (C) 2026 Kevin Bell. SPDX-License-Identifier: GPL-3.0-or-later
#include <emscripten.h>

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "backup.h"
#include "characters.h"
#include "session.h"
#include "text.h"

// ---- The bridge to web/net.js: the only places this game touches JavaScript ----------------
EM_JS(void, js_join, (const char *room), { KnightNet.join(UTF8ToString(room)); });
EM_JS(char *, js_poll, (), {
    const event = KnightNet.poll();
    return event === undefined ? 0 : stringToNewUTF8(event);
});
EM_JS(void, js_send, (const char *peer, const char *message), {
    KnightNet.send(UTF8ToString(peer), UTF8ToString(message));
});
EM_JS(void, js_post, (const char *peers, const char *note), { // over the backup; "" is the whole room
    if (KnightNet.post) // a browser can still have an older net.js for a few minutes after an update
        KnightNet.post(UTF8ToString(peers), UTF8ToString(note));
});
EM_JS(char *, js_self_id, (), { return stringToNewUTF8(KnightNet.selfId()); });
EM_JS(double, js_wall_clock, (), { return Date.now(); });

namespace
{
const float SEND_INTERVAL = 1.0f / 30;   // how often the host sends the world / guests their position
const double HOST_TIMEOUT_MS = 3000;     // no world from the host for this long: it's gone
const double SEARCH_TIMEOUT_MS = 2500;   // no new host showed up for this long: host it ourselves
const double RECLAIM_TIMEOUT_MS = 6000;  // players carried over to a new host must check in by then
const double AWAY_MS = 2000;             // a guest silent this long is away: take their knight out
const double GONE_MS = 60000;            // ...and this long: free their place in the world
// A player we couldn't connect to is retried at least once a minute, and each failed try is
// reported again; without any news for this long, they must have gone.
const double UNREACHABLE_MS = 150000;

// The backup connection
const double NOTE_MS = 330;           // how often a host and a guest write to each other...
const double CROWDED_NOTE_MS = 450;   // ...with 4 or more guests on the backup...
const double QUIET_NOTE_MS = 900;     // ...and a guest that isn't doing anything
const int CROWDED = 4;
const double DIRECT_FIRST_MS = 3000;  // how much of a head start the direct way gets
const double FAR_TIMEOUT_MS = 4000;   // HOST_TIMEOUT_MS and AWAY_MS, for notes that can be late or lost
const double FAR_SEARCH_MS = 4000;    // SEARCH_TIMEOUT_MS, when our host was on the backup
const double LISTENING_MS = 6000;     // keep sending somebody the world for this long after their last note
const double KNOCK_COUNTS_MS = 10000; // how long a knock is news
const double ASK_MS = 1000;           // how often we ask for the same thing
const double LIVELY_MS = 2500;        // a direct connection that was silent this long may be broken

double nowMs() { return emscripten_get_now(); }

std::string takeString(char *s) // copies a string made by stringToNewUTF8 and frees it
{
    std::string out = s ? s : "";
    std::free(s);
    return out;
}

void send(const std::string &peer, const std::string &message) { js_send(peer.c_str(), message.c_str()); }
void post(const std::string &peers, const std::string &note) { js_post(peers.c_str(), note.c_str()); }
std::string shortId(const std::string &peer) { return peer.substr(0, 8); } // enough to tell them apart in a note

// Who runs a world: when two hosts meet, the better one stays host.
struct Rank
{
    double epoch;
    int generation;
    int hostId;
    std::string peer;

    bool betterThan(const Rank &other) const
    {
        if (epoch != other.epoch)
            return epoch < other.epoch;           // the older world wins
        if (generation != other.generation)
            return generation > other.generation; // then its newest host
        if (hostId != other.hostId)
            return hostId < other.hostId;         // then the lower player id
        return peer < other.peer;                 // and as a last resort, any fixed order will do
    }
};

class P2PSession : public Session
{
public:
    explicit P2PSession(std::string roomName) : room(std::move(roomName))
    {
        js_join(room.c_str());
        hostNewWorld();
    }

    void update(float dt) override
    {
        pumpEvents();
        double now = nowMs();
        std::erase_if(unreachable, [now](const auto &u) { return now - u.second > UNREACHABLE_MS; });
        if (now - lastUpdate > 1000)
            backAt = now; // our tab was hidden, or the phone asleep
        lastUpdate = now;
        answerKnocks(now);
        if (hosting())
        {
            if (now >= nextKnock)
                knock("", 'H');
            accumulator += std::min(dt, 0.25f);
            while (accumulator >= TICK)
            {
                for (auto &[peer, guest] : far)
                {
                    if (auto g = guests.find(peer); g != guests.end())
                        guest.walkOn(*world_, g->second, TICK, now);
                }
                world_->step(TICK);
                accumulator -= TICK;
            }
            forgetQuietPlayers(now);
            snap = world_->snapshot(myPid);
            snap.generation = generation;
            snapTime = now;
            sendTimer += dt;
            if (sendTimer >= SEND_INTERVAL)
            {
                sendTimer = 0;
                if (!peers.empty())
                    send("", encodeSnapshot(snap)); // everyone in the room, guests or not
            }
            writeToGuests(now);
            return;
        }

        if (!hostPeer.empty() && now - lastFromHost > (guess ? FAR_TIMEOUT_MS : HOST_TIMEOUT_MS))
            hostLost();
        if (hostPeer.empty())
        {
            if (hosting())
                return;
            if (now - searchingSince > searchFor)
                takeOver();
            else if (now >= nextKnock)
                knock("", 'S');
            return;
        }
        if (guess)
        {
            myWalk.to(myX, myY, now);
            guess->update(myX, myY, dt, now);
            snap = guess->world();
            snapTime = now;
            writeToHost(now);
            return;
        }
        if (full)
        {
            if (now - lastHello > 3000)
                sayHello(); // maybe somebody left and there's room now
            return;
        }
        sendTimer += dt;
        if (sendTimer >= SEND_INTERVAL)
        {
            sendTimer = 0;
            char msg[64];
            std::snprintf(msg, sizeof(msg), "%.1f %.1f %d", myX, myY, myCharacter);
            send(hostPeer, msg);
        }
    }

    void sendPosition(float x, float y) override
    {
        myX = x;
        myY = y;
        if (hosting())
            world_->setPlayerPosition(myPid, x, y);
    }

    void sendBullet(float x, float y, float vx, float vy) override
    {
        shots++;
        if (hosting())
        {
            world_->addBullet(x, y, vx, vy);
        }
        else if (guess)
        {
            if (!full)
                guess->shoot(x, y, vx, vy, nowMs());
        }
        else if (!hostPeer.empty() && !full)
        {
            char msg[128];
            std::snprintf(msg, sizeof(msg), "B %.1f %.1f %.1f %.1f", x, y, vx, vy);
            send(hostPeer, msg);
        }
    }

    void setCharacter(int character) override
    {
        if (!validCharacter(character))
            return;
        myCharacter = character;
        if (hosting())
            world_->setCharacter(myPid, character);
    }

    void requestFinalLevel() override
    {
        if (hosting())
            world_->requestFinalLevel(myPid);
        else
            askHost("F");
    }

    void requestHalfwayLevel() override
    {
        if (hosting())
            world_->requestHalfwayLevel(myPid);
        else
            askHost("M");
    }

    const Snapshot &world() const override { return snap; }
    float worldAge() const override { return hosting() ? 0 : std::min((float)(nowMs() - snapTime) / 1000, 0.1f); }
    int myId() const override { return myPid; }
    bool spectating() const override { return full; }

    std::string status() const override
    {
        std::string lines = "ROOM " + room + "\n";
        if (!hosting() && hostPeer.empty())
            return lines + "HOST LEFT - RECONNECTING";
        if (full)
            return lines + "ROOM FULL - WATCHING";
        if (snap.players.size() <= 1)
        {
            if (unreachable.empty())
                return lines + "WAITING FOR PLAYERS";
            // Somebody is there, but neither way gets through. Most likely their page is an old one.
            std::string who = unreachable.size() == 1 ? "A PLAYER" : std::to_string(unreachable.size()) + " PLAYERS";
            return lines + "CAN'T CONNECT TO " + who + "\nBOTH RELOAD, OR TRY OTHER WI-FI";
        }
        return lines + std::to_string(snap.players.size()) + " PLAYERS" + (guess ? "\nBACKUP CONNECTION" : "");
    }

    // For tests and the curious: what this browser thinks is going on (see knight_debug_state in main.cpp).
    std::string debugJson() const override
    {
        auto points = [](const std::vector<Point> &list) {
            std::string out = "[";
            for (auto &p : list)
                out += (out.size() > 1 ? ",[" : "[") + std::to_string((int)p.x) + "," + std::to_string((int)p.y) + "]";
            return out + "]";
        };
        std::string enemies = "["; // [x, y, kind, health, size] each
        for (auto &e : snap.enemies)
        {
            enemies += (enemies.size() > 1 ? ",[" : "[") + std::to_string((int)e.x) + "," + std::to_string((int)e.y) + "," +
                       std::to_string(e.kind) + "," + std::to_string(e.health) + "," + std::to_string((int)enemyType(e.kind).size) + "]";
        }
        enemies += "]";
        std::string characters = "[";
        for (const auto &p : snap.players)
            characters += (characters.size() > 1 ? ",[" : "[") + std::to_string(p.id) + "," + std::to_string(p.character) + "]";
        characters += "]";
        int alive = (int)std::count_if(snap.players.begin(), snap.players.end(), [](const PlayerState &p) { return p.x >= 0; });
        char head[768];
        std::snprintf(head, sizeof(head),
                      "{\"role\":\"%s\",\"myId\":%d,\"epoch\":%.0f,\"gen\":%d,\"hostId\":%d,\"hostPeer\":\"%s\","
                      "\"peers\":%d,\"players\":%d,\"alive\":%d,\"score\":%d,\"bullets\":%d,\"shots\":%d,\"full\":%s,"
                      "\"me\":[%d,%d],\"level\":%d,\"map\":%d,\"coinsLeft\":%d,\"unreachable\":%d,"
                      "\"backup\":%s,\"farGuests\":%d,\"listeners\":%d,\"ahead\":%.0f,\"roundTrip\":%.0f,",
                      hosting() ? "host" : (hostPeer.empty() ? "searching" : "guest"), myPid, snap.epoch,
                      snap.generation, snap.hostId, hostPeer.c_str(), (int)peers.size(), (int)snap.players.size(),
                      alive, snap.score, (int)snap.bullets.size(), shots, full ? "true" : "false", (int)myX, (int)myY,
                      snap.level, snap.map, snap.coinsLeft, (int)unreachable.size(), guess ? "true" : "false",
                      (int)far.size(), (int)listeners.size(), guess ? guess->ahead() : 0.0, guess ? guess->roundTrip() : 0.0);

        // What the top right corner says (room names and the messages need no escaping but "\n")
        std::string said;
        for (char c : status())
            said += c == '\n' ? std::string("\\n") : std::string(1, c);

        // The map, so a test can find its way: one string per row, '#' for wall, '.' for floor
        const Level &level = builtInLevel(snap.map);
        std::string walls = "[", doors = "[";
        for (int row = 0; row < level.rows; row++)
        {
            walls += row ? ",\"" : "\"";
            for (int col = 0; col < level.cols; col++)
                walls += level.wall(col, row) ? '#' : '.';
            walls += '"';
        }
        for (const Door &d : level.doors)
        {
            doors += doors.size() > 1 ? ",[" : "[";
            doors += std::to_string((int)d.area.x) + "," + std::to_string((int)d.area.y) + "," + std::to_string((int)d.area.w) +
                     "," + std::to_string((int)d.area.h) + "]";
        }
        return std::string(head) + "\"status\":\"" + said + "\",\"characters\":" + characters +
               ",\"coins\":" + points(snap.coins) + ",\"enemies\":" + enemies +
               ",\"walls\":" + walls + "],\"doors\":" + doors + "]}";
    }

private:
    bool hosting() const { return world_ != nullptr; }

    // A level-one code ("F" finale, "M" halfway) entered by a guest: the host decides
    void askHost(const std::string &code)
    {
        if (myPid <= 0 || full || hostPeer.empty() || snap.level != 1 || snap.map != 0)
            return;
        if (guess)
            guess->enterCode(code[0], nowMs());
        else
            send(hostPeer, code + " " + std::to_string((long long)snap.epoch));
    }

    void pumpEvents()
    {
        while (char *raw = js_poll())
        {
            std::string event = takeString(raw);
            if (event.size() < 3)
                continue;
            size_t space = event.find(' ', 2);
            std::string peer = event.substr(2, space == std::string::npos ? std::string::npos : space - 2);
            if (peer.empty())
                continue;
            if (event[0] == 'J')
                connected(peer);
            else if (event[0] == 'L')
                peerLeft(peer);
            else if (event[0] == 'M' && space != std::string::npos)
                handleMessage(peer, event.substr(space + 1));
            else if (event[0] == 'N' && space != std::string::npos)
                handleNote(peer, event.substr(space + 1), nowMs());
            else if (event[0] == 'F' && !peers.count(peer) && !nearby.count(peer) && peer != hostPeer && !far.count(peer))
                unreachable[peer] = nowMs(); // found them, but couldn't connect (reported on every try)
            else if (event[0] == 'U')
                knockSoon(300); // one more relay that others may be listening to
        }
    }

    void connected(const std::string &peer)
    {
        peers.insert(peer);
        lastDirect[peer] = nowMs();
        unreachable.erase(peer); // a way through at last
    }

    void handleMessage(const std::string &peer, const std::string &msg)
    {
        if (msg.empty())
            return;
        connected(peer); // a message can beat the "connected" event
        // The direct way works, so there's no need for the backup between us
        far.erase(peer);
        listeners.erase(peer);
        nearby.erase(peer);
        if (msg[0] == 'W')
        {
            Snapshot s;
            if (decodeSnapshot(msg, s))
                worldArrived(peer, s);
            return;
        }

        if (!hosting())
        {
            if (peer != hostPeer)
                return;
            if (msg.rfind("ID ", 0) == 0)
            {
                myPid = std::atoi(msg.c_str() + 3);
                full = false;
            }
            else if (msg == "FULL")
            {
                full = true;
                myPid = 0;
            }
            return;
        }

        // We're the host: hellos, positions and bullets from our guests
        lastHeard[peer] = nowMs();
        if (msg[0] == 'H')
        {
            double epoch = 0;
            int pid = 0;
            if (std::sscanf(msg.c_str(), "H %lf %d", &epoch, &pid) == 2)
                welcome(peer, epoch, pid);
            return;
        }
        auto guest = guests.find(peer);
        if (guest == guests.end())
        {
            if (msg.starts_with("F ") || msg.starts_with("M "))
                return; // a level-one code must come from an already admitted player
            welcome(peer, 0, 0); // they said hello to a previous host, or were away a long time
            guest = guests.find(peer);
            if (guest == guests.end())
                return; // no room for them
        }
        world_->applyPlayerMessage(guest->second, msg);
    }

    Rank myRank() const { return {world_->epoch(), generation, myPid, takeString(js_self_id())}; }
    Rank hostRank() const { return {hostEpoch, snap.generation, snap.hostId, hostPeer}; }

    // A peer sent us its world. Is it a better one than ours?
    void worldArrived(const std::string &peer, const Snapshot &s)
    {
        Rank theirs{s.epoch, s.generation, s.hostId, peer};
        if (hosting())
        {
            if (theirs.betterThan(myRank()))
                joinHost(peer, s);
            return;
        }
        if (peer == hostPeer)
        {
            if (s.epoch == hostEpoch)
            {
                guess.reset(); // if we were on the backup, the direct way has opened
                accept(s);
                return;
            }
            hostLost(); // our host switched to some other world; we carry on with ours
            worldArrived(peer, s);
            return;
        }
        bool better = hostPeer.empty()
                          // looking for our world's next host: anyone running it (or an older world)
                          ? s.epoch < hostEpoch || (s.epoch == hostEpoch && s.generation >= snap.generation)
                          : theirs.betterThan(hostRank());
        if (better)
            joinHost(peer, s);
    }

    void joinHost(const std::string &peer, const Snapshot &s)
    {
        followHost(peer, s);
        sayHello();
    }

    void followHost(const std::string &peer, const Snapshot &s)
    {
        double currentEpoch = hosting() ? world_->epoch() : hostEpoch;
        if (s.epoch != currentEpoch)
            myPid = 0; // a different world: we'll get a new player id
        world_.reset();
        guests.clear();
        unclaimed.clear();
        lastHeard.clear();
        forgetFarGuests();
        guess.reset();
        hostPeer = peer;
        hostEpoch = s.epoch;
        full = false;
        accept(s);
    }

    void sayHello()
    {
        char msg[64];
        std::snprintf(msg, sizeof(msg), "H %.0f %d", hostEpoch, myPid);
        send(hostPeer, msg);
        lastHello = nowMs();
    }

    void accept(const Snapshot &s)
    {
        snap = s;
        snapTime = lastFromHost = nowMs();
    }

    // The host gives a guest a player id (their old one, if they're coming back after a host change).
    void welcome(const std::string &peer, double epoch, int pid)
    {
        int id = 0;
        auto known = guests.find(peer);
        if (known != guests.end())
        {
            id = known->second;
        }
        else
        {
            if (epoch == world_->epoch() && unclaimed.count(pid))
            {
                id = pid;
                unclaimed.erase(pid);
            }
            else
            {
                id = world_->addPlayer();
            }
            if (id == 0)
            {
                if (peers.count(peer))
                    send(peer, "FULL");
                return;
            }
            guests[peer] = id;
        }
        lastHeard[peer] = nowMs();
        if (peers.count(peer)) // guests on the backup read their id in our notes
            send(peer, "ID " + std::to_string(id));
    }

    // Guests we haven't heard from in a while (a hidden tab, a lost connection): take their knight
    // out of the world so it isn't a frozen target, and after a long time give their place away.
    // Players carried over from the previous host who never checked in are dropped too.
    void forgetQuietPlayers(double now)
    {
        for (auto it = guests.begin(); it != guests.end();)
        {
            double quiet = now - lastHeard[it->first];
            if (quiet > GONE_MS)
            {
                world_->removePlayer(it->second);
                lastHeard.erase(it->first);
                far.erase(it->first);
                it = guests.erase(it);
                continue;
            }
            if (quiet > (far.count(it->first) ? FAR_TIMEOUT_MS : AWAY_MS))
                world_->setPlayerPosition(it->second, DEAD, DEAD);
            ++it;
        }
        for (auto it = unclaimed.begin(); it != unclaimed.end();)
        {
            if (now > it->second)
            {
                world_->removePlayer(it->first);
                it = unclaimed.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    void peerLeft(const std::string &peer)
    {
        peers.erase(peer);
        lastDirect.erase(peer);
        if (far.count(peer) || (guess && peer == hostPeer))
            return; // we were on the backup anyway
        dropped[peer] = nowMs(); // did they leave, or did only the connection break? A knock will tell
        knockSoon();
        if (hosting())
        {
            auto guest = guests.find(peer);
            if (guest != guests.end())
            {
                world_->removePlayer(guest->second);
                guests.erase(guest);
            }
            lastHeard.erase(peer);
        }
        else if (peer == hostPeer)
        {
            hostLost();
        }
    }

    void hostLost()
    {
        hostPeer.clear();
        searchingSince = nowMs();
        searchFor = guess ? FAR_SEARCH_MS : SEARCH_TIMEOUT_MS;
        knockSoon();
        // Everyone who saw the same last snapshot picks the same successor: the remaining player
        // with the lowest id. Everybody else waits for the successor's world to show up.
        int next = INT_MAX;
        for (auto &p : snap.players)
        {
            if (p.id != snap.hostId)
                next = std::min(next, p.id);
        }
        if (myPid > 0 && myPid == next)
            takeOver();
        guess.reset();
    }

    // Become the host, continuing the world from the last snapshot we got.
    void takeOver()
    {
        world_ = std::make_unique<World>(snap.epoch);
        world_->seed(guess ? guess->unsmoothed() : snap);
        guess.reset();
        forgetFarGuests();
        knockSoon(); // guests on the backup have to hear who runs the world now
        world_->removePlayer(snap.hostId); // the old host is gone
        generation = snap.generation + 1;
        hostPeer.clear();
        guests.clear();
        unclaimed.clear();
        lastHeard.clear();
        full = false;
        if (myPid == 0 || !world_->hasPlayer(myPid))
            myPid = world_->addPlayer();
        world_->setCharacter(myPid, myCharacter);
        double deadline = nowMs() + RECLAIM_TIMEOUT_MS;
        for (auto &p : snap.players)
        {
            if (p.id != myPid && world_->hasPlayer(p.id))
                unclaimed[p.id] = deadline;
        }
        accumulator = 0;
        sendTimer = SEND_INTERVAL; // tell everyone right away
    }

    void hostNewWorld()
    {
        world_ = std::make_unique<World>(js_wall_clock());
        generation = 0;
        hostPeer.clear();
        guests.clear();
        unclaimed.clear();
        lastHeard.clear();
        full = false;
        myPid = world_->addPlayer();
        accumulator = 0;
        sendTimer = SEND_INTERVAL;
        snap = world_->snapshot(myPid);
        snapTime = nowMs();
    }

    // ---- The backup connection -----------------------------------------------------------------

    // Is there a direct connection to this player, and is it alive? Only hosts and their guests
    // talk all the time, so for others it's a matter of whether it's new.
    bool direct(const std::string &peer, double now) const
    {
        auto last = lastDirect.find(peer);
        return peers.count(peer) && last != lastDirect.end() && now - last->second < LIVELY_MS;
    }

    // Tells the whole room ("") or one player which world we run (H), or asks for theirs (S)
    void knock(const std::string &peer, char why)
    {
        double now = nowMs();
        int active = activeGuests(now);
        char note[128];
        std::snprintf(note, sizeof(note), "K %c %.0f %d %d %d", why, hosting() ? world_->epoch() : hostEpoch,
                      hosting() ? generation : snap.generation, hosting() ? myPid : snap.hostId, active);
        post(peer, note);
        if (!peer.empty())
            return;
        // A few times at first, for others may still be on their way in. Then rarely: others knock too.
        knocks++;
        nextKnock = now + (why == 'S' ? 800 : knocks == 1 ? 2000 : knocks == 2 ? 4000 : active == 0 ? 25000 : 60000);
    }

    void knockSoon(double ms = 50)
    {
        knocks = 0;
        nextKnock = std::min(nextKnock, nowMs() + ms);
    }

    void handleNote(const std::string &peer, const std::string &note, double now)
    {
        unreachable.erase(peer); // we can hear each other
        if (note.starts_with("K "))
        {
            Reader in{note.c_str() + 1};
            std::string why;
            Rank theirs{0, 0, 0, peer};
            int active = 0;
            if (in.word(why) && in.number(theirs.epoch) && in.count(theirs.generation, 1000000000) &&
                in.count(theirs.hostId, 1000000) && in.count(active, 1000) && in.end())
                knocked(peer, why, theirs, active, now);
            return;
        }
        if (note.starts_with("N "))
        {
            HostNote n;
            if (decodeHostNote(note, n))
                hostWrote(peer, n, now);
            return;
        }
        GuestNote n;
        if (hosting() && decodeGuestNote(note, n))
            guestWrote(peer, n, now);
    }

    void knocked(const std::string &peer, const std::string &why, const Rank &theirs, int active, double now)
    {
        if (nearby.size() > 100 && !nearby.count(peer))
            return;
        Nearby &n = nearby[peer];
        if (now - n.heardAt > UNREACHABLE_MS)
            n.since = now;
        // Somebody who's already in our world, or was connected to us until just now, had their time
        // to connect directly
        bool sameWorld = theirs.epoch == (hosting() ? world_->epoch() : hostEpoch);
        if (sameWorld || dropped.count(peer))
            n.since = now - DIRECT_FIRST_MS;
        if (sameWorld && why == "H" && !hosting() && hostPeer.empty())
            searchingSince = now; // our next host: wait for its world to arrive
        n.heardAt = now;
        n.rank = theirs;
        n.active = active;
        n.hosts = why == "H";
        if (why == "S" && hosting() && !direct(peer, now))
            listeners[peer] = now;
    }

    // Players we've heard knocking, who had their time to connect directly
    void answerKnocks(double now)
    {
        std::erase_if(nearby, [now](const auto &n) { return now - n.second.heardAt > UNREACHABLE_MS; });
        std::erase_if(dropped, [now](const auto &d) { return now - d.second > KNOCK_COUNTS_MS; });
        for (auto &[peer, n] : nearby)
        {
            if (!n.hosts || now - n.heardAt > KNOCK_COUNTS_MS || now - n.since < DIRECT_FIRST_MS || direct(peer, now))
                continue;
            if (!hosting())
            {
                if ((hostPeer.empty() || n.rank.betterThan(hostRank())) && now - n.askedAt > ASK_MS)
                {
                    n.askedAt = now;
                    knock(peer, 'S');
                }
                continue;
            }
            if (n.rank.betterThan(myRank()))
            {
                // Same world, but they carried on without us because our connection broke? With
                // others still playing here, and nobody there, this is where it goes on.
                if (n.rank.epoch == world_->epoch() && n.active == 0 && activeGuests(now, peer) > 0 && now - backAt > KNOCK_COUNTS_MS)
                {
                    generation = n.rank.generation + 1;
                }
                else
                {
                    if (now - n.askedAt > ASK_MS)
                    {
                        n.askedAt = now;
                        knock(peer, 'S');
                    }
                    continue;
                }
            }
            listeners.try_emplace(peer, now);
        }
    }

    int activeGuests(double now, const std::string &besides = "") const
    {
        return (int)std::count_if(guests.begin(), guests.end(), [&](const auto &g) {
            auto heard = lastHeard.find(g.first);
            return g.first != besides && heard != lastHeard.end() && now - heard->second < AWAY_MS;
        });
    }

    // A host sent us its world over the backup
    void hostWrote(const std::string &peer, const HostNote &note, double now)
    {
        const Snapshot &s = note.world;
        Rank theirs{s.epoch, s.generation, s.hostId, peer};
        if (peer == hostPeer && s.epoch == hostEpoch)
        {
            if (guess) // or else we have it directly, which is better
                readHostNote(note, now);
            return;
        }
        if (peer == hostPeer)
        {
            hostLost(); // it switched to some other world; we carry on with ours
            hostWrote(peer, note, now);
            return;
        }
        if (hosting() ? !theirs.betterThan(myRank())
                      : (hostPeer.empty() ? s.epoch > hostEpoch || (s.epoch == hostEpoch && s.generation < snap.generation)
                                          : !theirs.betterThan(hostRank())))
        {
            if (hosting()) // ours is better: as good as a knock, so they'll get to see it
                knocked(peer, "H", theirs, 0, now);
            return;
        }
        followHost(peer, s);
        guess = std::make_unique<Guess>(myPid);
        readHostNote(note, now);
        lastNote = 0; // say hello right away
    }

    void readHostNote(const HostNote &note, double now)
    {
        const GuestLine *mine = nullptr;
        std::string me = shortId(takeString(js_self_id()));
        for (const GuestLine &line : note.guests)
        {
            if (line.peer == me)
                mine = &line;
        }
        if (mine)
        {
            myPid = mine->pid;
            full = mine->pid == 0;
        }
        othersOnBackup = (int)note.guests.size();
        lastFromHost = now;
        guess->arrived(note, mine, now);
    }

    void writeToHost(double now)
    {
        bool still = myX == notedX && myY == notedY;
        double wait = full ? LISTENING_MS / 3 : still && !guess->busy() ? QUIET_NOTE_MS : noteEvery(othersOnBackup);
        if (now - lastNote < wait)
            return;
        lastNote = now;
        notedX = myX;
        notedY = myY;
        post(hostPeer, encodeGuestNote(guess->note(full ? DEAD : myX, full ? DEAD : myY, myWalk.speed(), myCharacter, now)));
    }

    void guestWrote(const std::string &peer, const GuestNote &note, double now)
    {
        if (note.epoch != world_->epoch())
            return;
        listeners[peer] = now;
        lastHeard[peer] = now;
        if (!guests.count(peer))
            welcome(peer, note.epoch, note.pid);
        auto guest = guests.find(peer);
        FarGuest &f = far[peer];
        if (guest != guests.end())
            f.arrived(*world_, guest->second, note, now);
        else
            f.heard(note, now); // no room for them: they watch
    }

    void writeToGuests(double now)
    {
        std::erase_if(listeners, [now](const auto &l) { return now - l.second > LISTENING_MS; });
        std::erase_if(far, [&](const auto &f) { return !listeners.count(f.first) && !guests.count(f.first); });
        if (listeners.empty())
            return;
        HostNote note;
        note.world = snap;
        for (const PlayerState &p : snap.players)
        {
            Walk &walk = walks[p.id];
            walk.to(p.x, p.y, now);
            note.speeds.push_back(walk.speed());
        }
        if (now - lastNote < noteEvery((int)listeners.size()))
            return;
        lastNote = now;
        note.time = now;
        std::string to;
        for (auto &[peer, heard] : listeners)
        {
            to += (to.empty() ? "" : ",") + peer;
            auto f = far.find(peer);
            if (f == far.end())
                continue; // hasn't written to us yet
            auto guest = guests.find(peer);
            note.guests.push_back(f->second.line(shortId(peer), guest == guests.end() ? 0 : guest->second, now));
        }
        post(to, encodeHostNote(note));
    }

    static double noteEvery(int guestsOnBackup) { return guestsOnBackup >= CROWDED ? CROWDED_NOTE_MS : NOTE_MS; }

    void forgetFarGuests()
    {
        far.clear();
        listeners.clear();
        walks.clear();
    }

    std::string room;
    std::set<std::string> peers; // everyone we're connected to
    Snapshot snap;               // the world as we last saw it
    double snapTime = 0;
    int myPid = 0;
    int myCharacter = 0;
    float myX = DEAD, myY = DEAD;
    float sendTimer = 0;
    int shots = 0; // how many times we fired (for the tests)

    // Players the relays found us but we couldn't connect to: peer -> when that was last reported
    std::map<std::string, double> unreachable;

    // While hosting
    std::unique_ptr<World> world_;
    int generation = 0;
    float accumulator = 0;
    std::map<std::string, int> guests;       // peer -> player id
    std::map<std::string, double> lastHeard; // peer -> when they last sent us anything
    std::map<int, double> unclaimed;         // player id -> when we stop waiting for them

    // While a guest
    std::string hostPeer; // "" while looking for a new host
    double hostEpoch = 0;
    double lastFromHost = 0, searchingSince = 0, lastHello = 0, searchFor = SEARCH_TIMEOUT_MS;
    bool full = false;

    // On the backup connection
    struct Nearby // a player we've heard knocking
    {
        double since = 0, heardAt = -1e9, askedAt = -1e9;
        Rank rank{0, 0, 0, ""};
        int active = 0; // how many guests are playing there
        bool hosts = false;
    };
    std::map<std::string, Nearby> nearby;
    std::map<std::string, double> lastDirect; // peer -> when we last heard from them directly
    std::map<std::string, double> dropped;    // peer -> when the direct connection to them ended
    std::map<std::string, double> listeners;  // while hosting: who we write to -> when they last wrote
    std::map<std::string, FarGuest> far;      // ...and those who write back
    std::map<int, Walk> walks;                // player id -> which way they're walking
    std::unique_ptr<Guess> guess;             // while a guest: set if our host is on the backup
    Walk myWalk{50};
    float notedX = 0, notedY = 0; // where we were in our last note
    int othersOnBackup = 0;
    double lastNote = 0, nextKnock = 1e18; // no knocking until a relay listens
    double lastUpdate = 0, backAt = -1e9;  // our last frame, and when we last came back from being away
    int knocks = 0;
};

} // namespace

std::unique_ptr<Session> createSession(int argc, char *argv[])
{
    std::string room = "lobby";
    for (int i = 1; i + 1 < argc; i++)
    {
        if (std::string(argv[i]) == "--room")
            room = argv[i + 1];
    }
    // Room names travel in links; keep them to letters, digits and dashes.
    std::erase_if(room, [](char c) { return !std::isalnum((unsigned char)c) && c != '-'; });
    std::transform(room.begin(), room.end(), room.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    if (room.empty() || room.size() > 32)
        room = "lobby";
    return std::make_unique<P2PSession>(room);
}
