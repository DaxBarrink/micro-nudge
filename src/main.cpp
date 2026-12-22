#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/cocos/draw_nodes/CCDrawNode.h>

#include "slc_loader.hpp"
#include "tuner.hpp"
#include "editor_menu.hpp"

#include <cmath>
#include <fstream>
#include <utility>

using namespace geode::prelude;

namespace {

constexpr float GAME_TICK_RATE = 240.0f;
constexpr int SPEEDUP = 20;
constexpr int MAX_ITERATIONS = 20000;

struct Runner {
    bool running = false;
    bool needReset = false;
    bool done = false; // current attempt finished (died or survived)
    bool died = false;
    int stage = 0; // 0 = record trail, 1 = tune spike A, 2 = tune spike B, 3 = finished
    int iterations = 0;
    double elapsed = 0.0;
    double endTime = 0.0;
    size_t next = 0;

    micro_nudge::BotReplay replay;
    std::vector<micro_nudge::Vec2> trail;
    micro_nudge::Spike spikes[2];
    GameObject* spikeNodes[2] = {nullptr, nullptr};
    CCPoint deathPos{0.0f, 0.0f};
};

Runner A;

CCDrawNode* makeSpikeArrowIcon() {
    auto node = CCDrawNode::create();
    node->setContentSize({32.f, 32.f});
    ccColor4F bg = {0.12f, 0.12f, 0.12f, 1.0f};
    ccColor4F white = {1.0f, 1.0f, 1.0f, 1.0f};
    ccColor4F yellow = {1.0f, 0.85f, 0.1f, 1.0f};

    node->drawCircle({16.f, 16.f}, 14.f, bg, 2.f, white, 32);

    CCPoint spike[3] = { {9.f, 8.f}, {23.f, 8.f}, {16.f, 23.f} };
    node->drawPolygon(spike, 3, white, 1.f, white);

    node->drawSegment({24.f, 8.f}, {24.f, 19.f}, 1.5f, yellow);
    CCPoint head[3] = { {20.f, 16.f}, {28.f, 16.f}, {24.f, 24.f} };
    node->drawPolygon(head, 3, yellow, 1.f, yellow);
    return node;
}

double actionTime(const micro_nudge::BotAction& a) {
    return static_cast<double>(a.frame) / A.replay.tps;
}

float distToDeath(const micro_nudge::Vec2& p) {
    return std::hypot(p.x - A.deathPos.x, p.y - A.deathPos.y);
}

void syncSpikeNode(int i) {
    if (A.spikeNodes[i]) {
        A.spikeNodes[i]->setPosition({A.spikes[i].pos.x, A.spikes[i].pos.y});
    }
}

void spawnSpike(PlayLayer* pl, int i) {
    if (!A.spikeNodes[i]) {
        A.spikeNodes[i] = GameObject::createWithKey(SPIKE_OBJECT_ID);
        if (!A.spikeNodes[i]) {
            log::info("micro-nudge: failed to create spike object");
            return;
        }
        A.spikeNodes[i]->m_objectID = SPIKE_OBJECT_ID;
        A.spikeNodes[i]->setScale(0.1f);
        A.spikeNodes[i]->setVisible(true);
        pl->m_objectLayer->addChild(A.spikeNodes[i]);
        log::info("micro-nudge: spike object {} added to object layer", i);
    }
    if (!A.spikeNodes[i]->getParent()) {
        pl->m_objectLayer->addChild(A.spikeNodes[i]);
    }
    syncSpikeNode(i);
}

void ensureSpikeNodes(PlayLayer* pl) {
    if (A.stage >= 1) spawnSpike(pl, 0);
    if (A.stage >= 2) spawnSpike(pl, 1);
}

void finish(const char* title, const char* msg) {
    A.running = false;
    FLAlertLayer::create(title, msg, "OK")->show();
}

int pickSpike() {
    int idx = -1;
    float best = 1e9f;
    for (int i = 0; i < 2; i++) {
        if (A.stage == 1 && i == 1) continue; // spike B not placed yet
        if (micro_nudge::isDone(A.spikes[i])) continue;
        float d = distToDeath(A.spikes[i].pos);
        if (d < best) {
            best = d;
            idx = i;
        }
    }
    if (idx == -1) { // everything is done but the bot still died: nearest spike
        for (int i = 0; i < 2; i++) {
            if (A.stage == 1 && i == 1) continue;
            float d = distToDeath(A.spikes[i].pos);
            if (d < best) {
                best = d;
                idx = i;
            }
        }
    }
    return idx == -1 ? 0 : idx;
}

void chooseAnchors() {
    size_t n = A.trail.size();
    A.spikes[0].anchor = A.trail[n / 3];
    A.spikes[1].anchor = A.trail[(2 * n) / 3];
    for (int i = 0; i < 2; i++) {
        A.spikes[i].pos = A.spikes[i].anchor;
        A.spikes[i].offset = 0.0f;
        A.spikes[i].phase = micro_nudge::Spike::Phase::Coarse;
    }
    micro_nudge::g_placeSpikes[0] = A.spikes[0];
    micro_nudge::g_placeSpikes[1] = A.spikes[1];
    micro_nudge::g_placeValid = true;
}

// Called when an attempt has finished (died or survived) and the level should
// be reset for the next iteration of the tuning loop.
void advance(PlayLayer* pl) {
    if (A.died) {
        if (A.stage == 0) {
            finish("micro-nudge", "Bot died while recording the trail. "
                                  "Use a bot that can beat the original level.");
            return;
        }
        int idx = pickSpike();
        micro_nudge::onDeath(A.spikes[idx]); // 1 unit / 0.01 away
        syncSpikeNode(idx);
    } else {
        if (A.stage == 0) {
            chooseAnchors(); // trail recorded -> place spike A on it
            A.stage = 1;
            spawnSpike(pl, 0);
        } else {
            int idx = (A.stage == 1) ? 0 : 1;
            micro_nudge::onPass(A.spikes[idx]); // 0.1 toward the player
            syncSpikeNode(idx);
            if (A.stage == 1 && micro_nudge::isDone(A.spikes[0])) {
                A.stage = 2;
                spawnSpike(pl, 1); // spike B joins once A is tuned
            } else if (A.stage == 2 && micro_nudge::isDone(A.spikes[1])) {
                A.stage = 3;
                finish("micro-nudge", "Spikes tuned: both survive at their "
                                      "closest surviving positions.");
                return;
            }
        }
    }
    if (++A.iterations > MAX_ITERATIONS) {
        finish("micro-nudge", "Stopped: too many iterations without a stable pass.");
        return;
    }
}

void start() {
    auto path = Mod::get()->getSaveDir() / "bot.slc";
    micro_nudge::BotReplay rep;
    std::string error;
    if (!micro_nudge::loadSlc(path.string(), rep, error)) {
        FLAlertLayer::create("micro-nudge",
            "Could not load bot.slc. Expected at:\n" + path.string() + "\n(" + error + ")",
            "OK")
            ->show();
        return;
    }
    if (rep.actions.empty() || rep.tps <= 0.0) {
        FLAlertLayer::create("micro-nudge", "bot.slc contains no player actions.", "OK")
            ->show();
        return;
    }

    A.replay = std::move(rep);
    A.endTime = actionTime(A.replay.actions.back()) + 1.0;
    A.trail.clear();
    A.stage = 0;
    A.iterations = 0;
    A.elapsed = 0.0;
    A.next = 0;
    A.done = false;
    A.died = false;
    A.needReset = true;

    for (int i = 0; i < 2; i++) {
        A.spikes[i] = micro_nudge::Spike{};
        A.spikes[i].dir = i == 0 ? micro_nudge::SpikeDir::Up : micro_nudge::SpikeDir::Down;
        if (A.spikeNodes[i]) {
            A.spikeNodes[i]->removeFromParent();
            A.spikeNodes[i] = nullptr;
        }
    }
    A.running = true;
}

} // namespace

class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (A.running) {
            A.elapsed += dt;
            while (A.next < A.replay.actions.size() &&
                   actionTime(A.replay.actions[A.next]) <= A.elapsed) {
                auto& a = A.replay.actions[A.next++];
                this->handleButton(a.holding, static_cast<int>(a.type), !a.player2);
            }
            if (A.stage == 0 && m_player1) {
                auto p = m_player1->getPosition();
                A.trail.push_back({p.x, p.y});
            }
            if (A.elapsed >= A.endTime && !A.done) {
                A.done = true; // survived to the end of the bot = pass
                A.needReset = true;
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};

class $modify(PlayLayer) {
    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (A.running && !A.done && !A.died) {
            A.died = true;
            A.done = true;
            A.needReset = true;
            if (p) A.deathPos = p->getPosition();
        }
        PlayLayer::destroyPlayer(p, o);
    }

    void levelComplete() {
        if (A.running) {
            A.done = true;
            A.died = false;
            A.needReset = true;
            return;
        }
        PlayLayer::levelComplete();
    }

    void update(float dt) {
        if (!A.running) return PlayLayer::update(dt);
        for (int k = 0; k < SPEEDUP && A.running; k++) {
            if (A.needReset) {
                if (A.done) advance(this);
                if (!A.running) break;
                A.needReset = false;
                this->resetLevel();
                A.next = 0;
                A.done = false;
                A.died = false;
                A.elapsed = 0.0;
                ensureSpikeNodes(this);
            }
            PlayLayer::update(1.f / GAME_TICK_RATE);
        }
    }
};

class $modify(PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto btn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Nudge"), [this](auto) {
                start();
                if (A.running) this->onResume(nullptr);
            });
        if (auto menu = this->getChildByID("right-button-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
    }
};

class $modify(EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();

        auto makeButton = []() {
            auto btn = CCMenuItemExt::createSpriteExtra(makeSpikeArrowIcon(), [](auto) {
                log::info("micro-nudge: settings button clicked");
                if (auto popup = SettingsPopup::create()) {
                    popup->show();
                }
            });
            btn->setContentSize({32.f, 32.f});
            return btn;
        };
        log::info("micro-nudge: editor pause button added");

        if (auto menu = getChildByID("right-button-menu")) {
            menu->addChild(makeButton());
            menu->updateLayout();
            return;
        }

        auto director = CCDirector::sharedDirector();
        auto size = director->getVisibleSize();
        auto origin = director->getVisibleOrigin();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto btn = makeButton();
        btn->setPosition({origin.x + size.width - 40.f, origin.y + 40.f});
        menu->addChild(btn);
        addChild(menu, 1000);
    }
};

$on_mod(Loaded) {
    log::info("micro-nudge loaded");
    log::info("micro-nudge bot path: {}", (Mod::get()->getSaveDir() / "bot.slc").string());
}
