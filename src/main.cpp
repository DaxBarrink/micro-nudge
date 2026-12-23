#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/cocos/draw_nodes/CCDrawNode.h>

#include "slc_loader.hpp"
#include "tuner.hpp"
#include "editor_menu.hpp"

#include <cmath>
#include <fstream>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace {

constexpr float GAME_TICK_RATE = 240.0f;
constexpr int SPEEDUP = 20;
constexpr int MAX_ITERATIONS = 20000;

struct TimedPoint {
    double t = 0.0;
    float x = 0.0f;
    float y = 0.0f;
};

struct Runner {
    bool running = false;
    bool needReset = false;
    bool done = false; // current attempt finished (died or survived)
    bool died = false;
    int stage = 0; // 0 = record trail, 1 = playtest with spikes
    int iterations = 0;
    double elapsed = 0.0;
    double endTime = 0.0;
    size_t next = 0;

    micro_nudge::BotReplay replay;
    std::vector<TimedPoint> trail1;
    std::vector<TimedPoint> trail2;
    std::vector<micro_nudge::Spike> spikes;
    std::vector<GameObject*> spikeNodes;
    CCPoint deathPos{0.0f, 0.0f};
};

Runner A;

std::string fmt2(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return std::string(buf);
}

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

micro_nudge::Vec2 positionAt(const std::vector<TimedPoint>& trail, double t) {
    if (trail.empty()) return {0.0f, 0.0f};
    const TimedPoint* best = &trail.front();
    for (auto const& p : trail) {
        if (p.t <= t) {
            best = &p;
        } else {
            break;
        }
    }
    return {best->x, best->y};
}

void clearSpikeNodes() {
    for (auto* node : A.spikeNodes) {
        if (node) node->removeFromParent();
    }
    A.spikeNodes.clear();
    A.spikes.clear();
}

GameObject* makeSpikeNode(PlayLayer* pl, micro_nudge::Vec2 pos) {
    auto obj = GameObject::createWithKey(SPIKE_OBJECT_ID);
    if (!obj) return nullptr;
    obj->m_objectID = SPIKE_OBJECT_ID;
    obj->setScale(0.1f);
    obj->setPosition({pos.x, pos.y});
    obj->setVisible(true);
    pl->m_objectLayer->addChild(obj);
    return obj;
}

void syncSpikeNode(size_t i) {
    if (i < A.spikeNodes.size() && A.spikeNodes[i]) {
        A.spikeNodes[i]->setPosition({A.spikes[i].pos.x, A.spikes[i].pos.y});
    }
}

void buildSpikes(PlayLayer* pl) {
    clearSpikeNodes();
    for (auto const& action : A.replay.actions) {
        double t = actionTime(action);
        auto const& trail = action.player2 ? A.trail2 : A.trail1;
        auto pos = positionAt(trail, t);
        for (int k = 0; k < 2; k++) {
            micro_nudge::Spike s;
            s.anchor = pos;
            s.pos = pos;
            s.dir = (k == 0) ? micro_nudge::SpikeDir::Up : micro_nudge::SpikeDir::Down;
            A.spikes.push_back(s);
            A.spikeNodes.push_back(makeSpikeNode(pl, pos));
        }
    }
    micro_nudge::g_placeSpikes = A.spikes;
    micro_nudge::g_placeValid = !A.spikes.empty();
    log::info("micro-nudge: built {} spikes", A.spikes.size());
}

int pickSpike() {
    int idx = -1;
    float best = 1e9f;
    for (size_t i = 0; i < A.spikes.size(); i++) {
        if (micro_nudge::isDone(A.spikes[i])) continue;
        float d = std::hypot(A.spikes[i].pos.x - A.deathPos.x,
                             A.spikes[i].pos.y - A.deathPos.y);
        if (d < best) {
            best = d;
            idx = static_cast<int>(i);
        }
    }
    if (idx == -1 && !A.spikes.empty()) idx = 0;
    return idx;
}

void finish(const char* title, const char* msg) {
    A.running = false;
    FLAlertLayer::create(title, msg, "OK")->show();
}

// Called when an attempt has finished (died or survived).
void advance(PlayLayer* pl) {
    if (A.stage == 0) {
        if (A.died) {
            finish("micro-nudge", "Bot died while recording the trail.");
            return;
        }
        buildSpikes(pl);
        A.stage = 1;
    } else {
        if (A.died) {
            int idx = pickSpike();
            if (idx >= 0) {
                auto phase = A.spikes[idx].phase;
                float units =
                    (phase == micro_nudge::Spike::Phase::Coarse) ? 1.0f : 0.01f;
                micro_nudge::onDeath(A.spikes[idx]);
                syncSpikeNode(static_cast<size_t>(idx));
                std::string unitsText = (units == 1.0f) ? "1" : fmt2(units);
                FLAlertLayer::create("micro-nudge",
                    "Moved spike " + unitsText + " units", "OK")->show();
            }
        } else {
            finish("micro-nudge", "Level passed");
            return;
        }
    }
    if (++A.iterations > MAX_ITERATIONS) {
        finish("micro-nudge", "Stopped: too many iterations.");
        return;
    }
}

bool startAutoRun(std::string const& path) {
    micro_nudge::BotReplay rep;
    std::string error;
    if (!micro_nudge::loadSlc(path, rep, error) || rep.actions.empty()) {
        FLAlertLayer::create("micro-nudge",
            "Could not load macro at:\n" + path + "\n(" + error + ")", "OK")->show();
        return false;
    }
    A.replay = std::move(rep);
    A.endTime = actionTime(A.replay.actions.back()) + 1.0;
    A.trail1.clear();
    A.trail2.clear();
    clearSpikeNodes();
    A.stage = 0;
    A.iterations = 0;
    A.elapsed = 0.0;
    A.next = 0;
    A.done = false;
    A.died = false;
    A.needReset = true;
    A.running = true;
    return true;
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
            if (A.stage == 0) {
                if (m_player1) {
                    auto p = m_player1->getPosition();
                    A.trail1.push_back({A.elapsed, p.x, p.y});
                }
                if (m_player2) {
                    auto p = m_player2->getPosition();
                    A.trail2.push_back({A.elapsed, p.x, p.y});
                }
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
                for (auto* node : A.spikeNodes) {
                    if (node && !node->getParent()) {
                        m_objectLayer->addChild(node);
                    }
                }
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
                auto path = Mod::get()->getSaveDir() / "bot.slc";
                if (startAutoRun(path.string()) && A.running) {
                    this->onResume(nullptr);
                }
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

        auto settingsBtn = CCMenuItemExt::createSpriteExtra(makeSpikeArrowIcon(), [](auto) {
            log::info("micro-nudge: settings button clicked");
            if (auto popup = SettingsPopup::create()) {
                popup->show();
            }
        });
        settingsBtn->setContentSize({32.f, 32.f});

        auto autoBtn = CCMenuItemExt::createSpriteExtra(
            ButtonSprite::create("Auto"), [](auto) {
                log::info("micro-nudge: auto playtest button clicked");
                async::spawn(file::pick(file::PickMode::OpenFile, file::FilePickOptions {
                    .filters = { file::FilePickOptions::Filter {
                        .description = "SLC Replays",
                        .files = { "*.slc" },
                    }}
                }), [](Result<std::optional<asp::fs::Path>> result) {
                    if (result.isOk() && result.unwrap().has_value()) {
                        auto path = std::move(result).unwrap().value();
                        if (startAutoRun(path.string())) {
                            if (auto editor = LevelEditorLayer::get()) {
                                editor->onPlaytest();
                            }
                        }
                    } else if (!result.isOk()) {
                        FLAlertLayer::create("Unable to Select File", result.unwrapErr(), "OK")
                            ->show();
                    }
                });
            });

        if (auto menu = getChildByID("right-button-menu")) {
            menu->addChild(settingsBtn);
            menu->addChild(autoBtn);
            menu->updateLayout();
            return;
        }

        auto director = CCDirector::sharedDirector();
        auto size = director->getVisibleSize();
        auto origin = director->getVisibleOrigin();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        settingsBtn->setPosition({origin.x + size.width - 70.f, origin.y + 40.f});
        autoBtn->setPosition({origin.x + size.width - 30.f, origin.y + 40.f});
        menu->addChild(settingsBtn);
        menu->addChild(autoBtn);
        addChild(menu, 1000);
    }
};

$on_mod(Loaded) {
    log::info("micro-nudge loaded");
    log::info("micro-nudge bot path: {}", (Mod::get()->getSaveDir() / "bot.slc").string());
}
