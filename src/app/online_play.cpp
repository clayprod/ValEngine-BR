// A match of a server in the hands of whoever plays: getting in, what its news do to the image and the sound, and the list of servers.
// What decides is the server; the rules of this side are in net/online_match.h.
#include "app/app.h"
#include "game/ui/language.h"
#include "net/stage.h"
#include <algorithm>
#include <cmath>

using wire::Event;

OnlineMatch* App::online() const { return onlineMatch; }

const char* App::whyOut(wire::No why) {
    switch (why) {
        case wire::No::Protocol: return tr("That server has another version. Update ClaysValEngine, or ask its owner to update it.");
        case wire::No::Full: return tr("The server is full.");
        case wire::No::Password: return tr("Wrong password.");
        case wire::No::Files: return tr("Your copy of this map is not the same as the one of the server. Update ClaysValEngine and read the maps again.");
        case wire::No::Map: return tr("The server plays a map that you have not added yet.");
        case wire::No::Kicked: return tr("You were taken out of the server.");
        case wire::No::Silent: return tr("The server does not answer.");
        case wire::No::Ping: return tr("Your ping is too high for this server.");
        default: return tr("The server closed.");
    }
}

// Back to the list, which says why.
void App::leaveServer(const std::string& why) {
    if (OnlineMatch* m = online()) m->link.leave();
    program.serverNotice = why;
    program.playPage = ServersPage;
    go(L"Menu");
}

void App::playOnline(const OnlineTarget& where) {
    if (!deathmatchView.isReady()) deathmatchView.init(renderer, dataFolder / L"Deathmatch.dm", deathmatchError);
    auto starts = deathmatchView.starts(textOf(level.name));
    if (starts.empty()) return leaveServer(tr("The deathmatch of this map could not be read from your VALORANT."));
    if (!onlineSocket.open(0)) return leaveServer(tr("Windows did not give a connection to the game."));
    drillFile.clear();
    retake.reset();
    editor.reset();
    bots.pilot = nullptr;
    target = where;
    parts.openForAll();
    const uint64_t files = makeStage(textOf(level.name), level.world(), level.map.fallZones, std::move(starts), statsFile)->files;
    auto m = std::make_unique<OnlineMatch>(level.world(), [this](ByteView b) { onlineSocket.send(target.at, b); });
    m->arm(statsOf);
    m->link.files = [this, files](const std::string& map) { return map == textOf(level.name) ? std::optional(files) : std::nullopt; };
    onlineMatch = m.get();
    drill = std::move(m);
    settings.botsEnabled = 1;
    changeMatch(nullptr);
    placeParts();
    drillTitle = where.name;
    onlineMatch->link.begin(where.player, where.password, now());
    chat.say(ChatLog::Channel::System, tr("Joining ") + where.name + "...", time);
    ui.menuOpen = ui.shopOpen = false;
}

// Once per frame, before anything else: what came, and what it changes here.
void App::pollOnline() {
    OnlineMatch* m = online();
    if (!m) return;
    std::array<uint8_t, 2048> b;
    Address from;
    const bool wasIn = m->isIn();
    for (int k = 0; k < 512; k++) {
        const size_t n = onlineSocket.receive(from, b);
        if (!n) break;
        if (from == target.at) m->link.got({b.data(), n}, now());
    }
    m->update(now());
    if (m->link.state() == Link::Out) return leaveServer(whyOut(m->link.why()));
    if (!m->isIn()) return;
    if (!wasIn) chat.say(ChatLog::Channel::System, tr("You are in. Enter writes in the chat."), time);
    if (m->link.map() != textOf(level.name)) {
        // the next map of the same server
        const OnlineTarget again = target;
        const auto known = std::find_if(gameMaps().begin(), gameMaps().end(), [&](const auto& q) { return textOf(q.first) == m->link.map(); });
        std::error_code e;
        if (known == gameMaps().end() || !std::filesystem::exists(dataFolder / (known->first + L".map"), e)) return leaveServer(whyOut(wire::No::Map));
        m->link.leave();
        go(known->first);
        program.next->online = again;
        return;
    }
    onlineNews();
    const wire::Snapshot& s = m->state();
    const bool born = m->correct(player, bots);
    if (born) {
        previousPlayer = shown = player;
        yaw = s.yaw;
        pitch = 0;
        bots.rise();
        botRenderer.letGo();
        matchMoment.toldShop = false;
        if (weapon.ready()) weapon.reset();
        bulletsOff = 0;
    }
    if (!s.alive && life > 0 && alive) {
        // nobody said who: it was the map
        life = 0;
        die(Body, {std::cos(yaw), std::sin(yaw), 0});
        chat.say(ChatLog::Channel::Match, tr("Killed by the fall"), time);
    }
    if (s.alive) life = float(s.health);
    if (s.alive && s.gun < kBotGuns && !request.reading && hand != 2) {
        // the one the server says is in the hands; what was just bought takes the time of the way there and back
        if (wantedWeapon == gunName(BotGun(s.gun))) gunOff = 0;
        else if ((gunOff += dt) > 1 && (born || m->mayBuy() == false)) use(gunName(BotGun(s.gun)), skinInUse[gunName(BotGun(s.gun))]), gunOff = 0;
    }
    if (s.alive && weapon.ready() && weapon.name() == gunName(BotGun(s.gun))) {
        // the ones still on their way to the server are not in its number
        weapon.reserve = s.reserve;
        if (weapon.bullets == s.bullets || fireAsked) bulletsOff = 0;
        else if ((bulletsOff += dt) > .4f) weapon.bullets = s.bullets, bulletsOff = 0;
    }
    for (const wire::Shot& q : std::exchange(m->link.shots, {})) {
        if (q.who == m->me() || q.who >= bots.list.size() || q.gun >= kBotGuns) continue;
        Bot& who = bots.list[q.who];
        who.tFlash = 0;
        who.nShot++;
        BotShot t;
        t.from = q.from, t.dir = q.dir, t.dist = q.dist;
        t.who = q.who, t.agent = who.agent, t.gun = BotGun(q.gun);
        t.foe = Bot::kNobody;
        bots.shots.push_back(t);
    }
}

void App::onlineNews() {
    OnlineMatch* m = online();
    const auto agentAt = [&](int place) { return place >= 0 && size_t(place) < bots.list.size() ? bots.list[size_t(place)].agent : -1; };
    const auto placeName = [&](int place) { return fighterOf(m->fighterOf(place)).name; };
    for (const Event& e : std::exchange(m->news, {})) {
        const bool head = e.flags & 1, wall = e.flags & 2, kills = e.flags & 4;
        const BotGun gun = e.gun < kBotGuns ? BotGun(e.gun) : BotGun::Vandal;
        switch (e.kind) {
            case Event::Struck: {
                Hit h;
                h.found = true, h.killed = kills;
                h.damage = e.amount, h.region = head ? Head : Body;
                h.who = -1, h.agent = agentAt(e.who);
                const Vec3 d = e.at - camera.eye;
                h.dist = std::sqrt(dot(d, d));
                hitEffect(h, e.at, d * (1 / std::max(1.f, h.dist)), 1);
                sound.play(botRenderer.sounds[head ? 1 : 0]);
                scoreboard.kill(h);
                break;
            }
            case Event::Hurt: {
                lastHurt = {e, now()};
                if (!alive) break;
                player.tag(wall ? Tag::ThroughWall : Tag::Bullet);
                measures.damageTaken += e.amount;
                if (!botRenderer.isSilenced(gun)) gameHud.danger(int(e.who), e.at, time);
                gameHud.hurt(e.at, time);
                if (narrates()) narrator.say(sound, kills ? narration.died() : narration.hurt(e.amount));
                break;
            }
            case Event::Killed: {
                const int by = m->fighterOf(e.who), who = m->fighterOf(e.other);
                if (by == 0 && who > 0) {
                    Hit h;
                    h.found = h.killed = true;
                    h.region = head ? Head : Body;
                    h.agent = agentAt(e.other), h.who = int(e.other);
                    if (e.other < bots.list.size()) {
                        const Vec3 d = bots.list[e.other].j.pos - player.pos;
                        h.dist = std::sqrt(dot(d, d));
                    }
                    Weapon::match.victim = botRenderer.agents.portrait(h.agent);
                    celebrateKill(weapon, head);
                    gameHud.killed({fighterOf(0), fighterOf(who), gunName(gun), head, wall, Weapon::match.inRound}, time);
                    narrateKill(h, false);
                    break;
                }
                gameHud.killed({fighterOf(by), fighterOf(who), by == who ? "Fall" : gunName(gun), head, wall}, time);
                if (who != 0) {
                    if (const AgentBody* a = narrates() ? botRenderer.agents.at(agentAt(e.other)) : nullptr; a && e.other < bots.list.size()) {
                        const Vec3 at = bots.list[e.other].j.pos, away = at - camera.eye;
                        narrator.deathOf(sound, a->file, std::sqrt(dot(away, away)), directionOf(at, camera.eye));
                    }
                    break;
                }
                if (life <= 0) break;
                life = 0;
                Vec3 dir{std::cos(yaw), std::sin(yaw), 0};
                const bool knows = lastHurt && lastHurt->first.who == e.who && now() - lastHurt->second < 1;
                if (knows) {
                    const Vec3 d = camera.eye - lastHurt->first.at;
                    dir = d * (1 / std::max(1.f, std::sqrt(dot(d, d))));
                }
                die(head ? Head : Body, dir);
                if (by == who) chat.say(ChatLog::Channel::Match, tr("Killed by the fall"), time);
                else chat.say(ChatLog::Channel::Match, tr("Killed by ") + placeName(e.who) + tr(" with the ") + tr(gunName(gun)), time);
                break;
            }
            case Event::Who:
                if (e.who != m->me()) chat.say(ChatLog::Channel::System, e.text + tr(" joined"), time);
                break;
            case Event::Gone: chat.say(ChatLog::Channel::System, e.text.empty() ? tr("Someone left") : e.text + tr(" left"), time); break;
            case Event::Chat: chat.say(ChatLog::Channel::All, placeName(e.who) + ": " + e.text, time); break;
            case Event::Notice: chat.say(ChatLog::Channel::System, e.text, time); break;
            default: break;
        }
    }
}

// In the place of the steps of a match of this computer. The steps of the player are said to the server, which plays them too.
void App::stepOnline(const Command& c, const MovementSettings& mov) {
    OnlineMatch* m = online();
    bots.rules = Deathmatch::place().bots;
    bots.rules.living = Room::kMostPlaces;
    bots.rules.playerOut = true;
    bots.rules.respawn = 0;
    const bool shows = botRenderer.isReady() && botRenderer.agents.ready(bots.rules.living);
    reloadAsked |= clicked[ActReload];
    const bool fires = (test.on ? testFires() : valid[ActFire] && !ui.shopOpen) && triggerReleased;
    fireAsked |= fires;
    for (; stepTime >= kStep; stepTime -= kStep) {
        previousPlayer = player;
        RoomInput i;
        i.forward = c.forward, i.side = c.side, i.yaw = yaw, i.pitch = pitch;
        i.jump = std::exchange(jumpRequested, false), i.crouch = c.crouch, i.walk = c.walk;
        i.fire = std::exchange(fireAsked, fires);
        i.reload = std::exchange(reloadAsked, false);
        i.aim = weapon.aiming() > .5f;
        i.knife = hand == 2;
        for (int g = 0; g < kBotGuns; g++)
            if (wantedWeapon == gunName(BotGun(g)) && g != m->state().gun) i.buys = g;
        m->move(player, i, bots);
        if (alive) playSteps(c, mov);
        m->follow(bots);
        Player away;
        away.pos = {0, 0, -1e5f};
        if (shows) bots.step(level.world(), away, settings.mov), bots.dressAll();
        bots.stepFallen(level.world(), player, kStep);
    }
    m->link.flush(now());
}

// The line being written in the chat, which takes the keyboard.
void App::onlineChat() {
    OnlineMatch* m = online();
    ui.mayWrite = m && m->isIn() && !ui.menuOpen && !ui.shopOpen;
    if (!ui.mayWrite) ui.writing = false;
    if (std::exchange(ui.written, false)) {
        if (m) m->link.say(textOf(ui.line));
        ui.line.clear();
    }
}

// The page of the main menu with the servers.
void App::homeServers() {
    HudArt& art = kit.art;
    ServerList& list = program.servers;
    if (!program.serversRead) {
        program.serversRead = true;
        list.read(settingsFile.parent_path() / L"servers.txt");
        std::snprintf(playerName, sizeof playerName, "%s", list.player.c_str());
    }
    list.update();
    constexpr float kX = 76, kTopY = 172, kRow = 62, kTall = 44;
    const float wide = kit.width() - 2 * kX;
    // who plays, and another server
    art.text(HudArt::Medium, 10, {kX, kTopY}, tr("YOUR NAME"), MenuKit::cream(.65f));
    if (kit.typing(playerName, sizeof playerName, tr("Name"), {kX, kTopY + 22}, {300, kTall}, 12)) list.player = wire::cleanText(playerName, 20), list.keep();
    art.text(HudArt::Medium, 10, {kX + 330, kTopY}, tr("ADD A SERVER"), MenuKit::cream(.65f));
    kit.typing(serverAddress, sizeof serverAddress, tr("Address, or address:port"), {kX + 330, kTopY + 22}, {420, kTall}, 12);
    if (kit.button(tr("ADD"), {kX + 764, kTopY + 22}, {140, kTall}, MenuKit::Look::Main, serverAddress[0] != 0) && list.add(serverAddress)) serverAddress[0] = 0, list.keep();
    art.text(HudArt::Medium, 10, {kX + 940, kTopY}, tr("PASSWORD, IF IT HAS ONE"), MenuKit::cream(.65f));
    kit.typing(serverPassword, sizeof serverPassword, tr("Password"), {kX + 940, kTopY + 22}, {300, kTall}, 12);

    float y = kTopY + 92;
    if (!program.serverNotice.empty()) y += kit.paragraph(HudArt::Regular, 12, {kX, y}, wide, program.serverNotice, MenuKit::red()) + 14;
    const float xMap = kX + wide * .42f, xMode = kX + wide * .58f, xPeople = kX + wide * .72f, xPing = kX + wide * .81f;
    for (const auto& [x, name] : std::initializer_list<std::pair<float, const char*>>{{kX + 20, tr("SERVER")}, {xMap, tr("MAP")}, {xMode, tr("MODE")}, {xPeople, tr("PLAYERS")}, {xPing, tr("PING")}})
        art.text(HudArt::Medium, 10, {x, y}, name, MenuKit::cream(.55f));
    y += 26;
    kit.beginArea("servers", {kX, y}, {wide, 940 - y});
    // the nearest first; the ones that do not answer, at the end
    std::vector<size_t> order(list.servers.size());
    for (size_t k = 0; k < order.size(); k++) order[k] = k;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const auto key = [&](const ServerList::Server& s) { return s.info ? s.ping / 10 : 100000; };
        return key(list.servers[a]) < key(list.servers[b]);
    });
    std::optional<size_t> joins, removes;
    float down = 0;
    for (const size_t k : order) {
        const ServerList::Server& s = list.servers[k];
        const float top = kit.areaTop() + down;
        down += kRow + 6;
        if (!kit.shows(top, kRow)) continue;
        const bool on = s.info && s.info->protocol == wire::kProtocol, full = on && s.info->people >= s.info->places;
        ImGui::PushID(int(k));
        ImGui::BeginDisabled(!on || full);
        if (kit.zone("join", {kX, top}, {wide - 130, kRow}, nullptr, HudArt::MenuHover, HudArt::MenuClick)) joins = k;
        ImGui::EndDisabled();
        const float w = on ? kit.warm() : 0, alpha = on ? 1.f : .45f;
        art.rect({kX, top}, {wide - 130, kRow}, MenuKit::cream(.07f + .05f * w));
        if (w > .01f) art.rect({kX, top}, {wide - 130, kRow}, MenuKit::green(.16f * w + .16f * kit.held()));
        art.rect({kX, top}, {3, kRow}, on ? MenuKit::green() : MenuKit::cream(.2f));
        art.text(HudArt::Medium, 14, {kX + 20, top + 10}, kit.shortened(HudArt::Medium, 14, s.info ? s.info->name : s.address, wide * .4f - 30), MenuKit::cream(alpha));
        const std::string under = !s.info ? s.lost ? tr("Does not answer") : tr("Asking...") : !on ? tr("Another version") : full ? tr("Full") : s.info->password ? tr("Needs a password") : s.address;
        art.text(HudArt::Regular, 10, {kX + 20, top + 36}, kit.shortened(HudArt::Regular, 10, under, wide * .4f - 30), MenuKit::cream(.6f * alpha));
        if (s.info) {
            const std::wstring map = windowText(s.info->map);
            art.text(HudArt::Medium, 12, {xMap, top + 22}, tr(mapTitle(map)), MenuKit::cream(.9f));
            art.text(HudArt::Regular, 12, {xMode, top + 22}, s.info->mode == "deathmatch" ? tr("DEATHMATCH") : s.info->mode, MenuKit::cream(.8f));
            art.text(HudArt::Medium, 12, {xPeople, top + 22}, std::to_string(s.info->people) + "/" + std::to_string(s.info->places) + (s.info->bots ? tr(" + bots") : ""), MenuKit::cream(.9f));
            art.text(HudArt::Medium, 12, {xPing, top + 22}, std::to_string(s.ping) + " ms", s.ping < 60 ? MenuKit::green() : s.ping < 120 ? MenuKit::cream() : MenuKit::red());
        }
        if (s.own && kit.button(tr("REMOVE"), {kX + wide - 118, top + 10}, {118, kRow - 20})) removes = k;
        ImGui::PopID();
    }
    if (order.empty()) kit.paragraph(HudArt::Regular, 12, {kX, kit.areaTop() + 8}, 760, tr("No servers yet. Write the address of one above, and it shows here with its ping before you join."), MenuKit::cream(.7f));
    kit.endArea(down);
    if (removes) list.remove(*removes), list.keep();
    else if (joins) {
        const ServerList::Server& s = list.servers[*joins];
        // the name of a file, and nothing else: it came from outside
        const auto known = std::find_if(gameMaps().begin(), gameMaps().end(), [&](const auto& m) { return textOf(m.first) == s.info->map; });
        std::error_code e;
        if (list.player.empty()) program.serverNotice = tr("Write your name first.");
        else if (known == gameMaps().end() || !std::filesystem::exists(dataFolder / (known->first + L".map"), e) || updates(known->first))
            program.serverNotice = tr("You do not have this map yet. Add it in MAPS: ") + std::string(known == gameMaps().end() ? s.info->map : tr(known->second));
        else {
            program.serverNotice.clear();
            OnlineTarget t{*s.at, s.info->name, list.player, serverPassword};
            go(known->first);
            program.next->online = t;
        }
    }
}
